#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_data_structures/juce_data_structures.h>
#include <array>
#include <atomic>
#include <string>

namespace ModelKeys
{
    /**
     * Maps MIDI controllers to parameters.
     *
     * handleMidiMessage() runs on the audio thread: it only touches atomics and never locks,
     * allocates or writes files. A newly learned mapping is flagged and written to disk by a
     * message-thread timer.
     */
    class MidiLearnManager : private juce::Timer
    {
    public:
        explicit MidiLearnManager(juce::AudioProcessorValueTreeState& state)
            : apvts(state)
        {
            loadMappings();
            startTimerHz(4);
        }

        ~MidiLearnManager() override
        {
            stopTimer();
            onChange = nullptr;
            saveIfChanged();
        }

        void setLearnActive(bool active) noexcept { isLearnActive.store(active); }
        bool getLearnActive() const noexcept { return isLearnActive.load(); }

        void setTargetParameter(const std::string& paramId) { target.store(apvts.getParameter(paramId)); }

        std::string getTargetParameter() const { return idOf(target.load()); }

        int getCCForParameter(const std::string& paramId) const
        {
            if (auto* param = apvts.getParameter(paramId))
                for (int cc = 0; cc < 128; ++cc)
                    if (ccMap[static_cast<size_t>(cc)].load() == param)
                        return cc;
            return -1;
        }

        void assignCC(int cc, const std::string& paramId)
        {
            if (auto* param = apvts.getParameter(paramId))
            {
                assign(cc, param);
                saveIfChanged();
            }
        }

        void clearCC(int cc)
        {
            if (cc >= 0 && cc < 128)
            {
                ccMap[static_cast<size_t>(cc)].store(nullptr);
                changed.store(true);
                saveIfChanged();
            }
        }

        void clearParameter(const std::string& paramId)
        {
            if (auto* param = apvts.getParameter(paramId))
            {
                for (auto& slot : ccMap)
                    if (slot.load() == param)
                        slot.store(nullptr);
                changed.store(true);
                saveIfChanged();
            }
        }

        // Called from processBlock with MIDI messages. Returns true if the message was used up.
        bool handleMidiMessage(const juce::MidiMessage& msg) noexcept
        {
            if (!msg.isController())
                return false;

            const int cc = msg.getControllerNumber();

            // Channel mode messages (all notes off, all sound off, ...) must always get through
            if (cc >= 120)
                return false;

            if (isLearnActive.load(std::memory_order_relaxed))
            {
                if (auto* param = target.load())
                {
                    assign(cc, param);
                    isLearnActive.store(false);
                    return true;
                }
            }

            if (auto* param = ccMap[static_cast<size_t>(cc)].load(std::memory_order_relaxed))
            {
                param->setValueNotifyingHost(static_cast<float>(msg.getControllerValue()) / 127.0f);
                return true;
            }

            return false;
        }

    private:
        static std::string idOf(const juce::RangedAudioParameter* param)
        {
            return param != nullptr ? param->paramID.toStdString() : std::string();
        }

        void assign(int cc, juce::RangedAudioParameter* param) noexcept
        {
            if (cc < 0 || cc >= 128) return;
            for (auto& slot : ccMap)
                if (slot.load() == param)
                    slot.store(nullptr);
            ccMap[static_cast<size_t>(cc)].store(param);
            changed.store(true);
        }

        void timerCallback() override { saveIfChanged(); }

        // Only writes when this instance changed something, so closing one instance can't
        // overwrite mappings that another instance has learned since.
        void saveIfChanged()
        {
            if (changed.exchange(false))
            {
                saveMappings();
                if (onChange) onChange();
            }
        }

        static juce::File getConfigFile()
        {
            auto base = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
            auto topModelDir = base.getChildFile("TopModel");
            if (topModelDir.exists())
                return topModelDir.getChildFile("midi_mappings.xml");
            auto legacyDir = base.getChildFile("ModelKeys");
            if (legacyDir.getChildFile("midi_mappings.xml").existsAsFile())
                return legacyDir.getChildFile("midi_mappings.xml");
            return topModelDir.getChildFile("midi_mappings.xml");
        }

        void saveMappings() const
        {
            const auto file = getConfigFile();
            file.getParentDirectory().createDirectory();
            createXml()->writeTo(file);
        }

    public:
        static constexpr const char* xmlTag = "TopModelMidiMappings";

        // Called after a mapping was learned, assigned or cleared
        std::function<void()> onChange;

        std::unique_ptr<juce::XmlElement> createXml() const
        {
            auto result = std::make_unique<juce::XmlElement>(xmlTag);
            auto& xml = *result;
            for (int cc = 0; cc < 128; ++cc)
            {
                if (auto* param = ccMap[static_cast<size_t>(cc)].load())
                {
                    auto* item = xml.createNewChildElement("Mapping");
                    item->setAttribute("cc", cc);
                    item->setAttribute("param", param->paramID);
                }
            }
            return result;
        }

        // The map saved in a project replaces the one in use, but not the one new instances start with
        void loadFromProject(const juce::XmlElement& xml)
        {
            for (auto& slot : ccMap)
                slot.store(nullptr);
            loadFrom(xml);
        }

    private:

        void loadMappings()
        {
            const auto file = getConfigFile();
            if (!file.existsAsFile())
                return;

            const auto xml = juce::parseXML(file);
            if (xml != nullptr && (xml->hasTagName(xmlTag) || xml->hasTagName("ModelKeysMidiMappings")))
                loadFrom(*xml);
        }

        void loadFrom(const juce::XmlElement& xml)
        {
            for (auto* child : xml.getChildWithTagNameIterator("Mapping"))
            {
                const int cc = child->getIntAttribute("cc", -1);
                if (cc >= 0 && cc < 128)
                    ccMap[static_cast<size_t>(cc)].store(apvts.getParameter(child->getStringAttribute("param")));
            }
        }

        juce::AudioProcessorValueTreeState& apvts;
        std::atomic<bool> isLearnActive { false };
        std::atomic<bool> changed { false };
        std::atomic<juce::RangedAudioParameter*> target { nullptr };
        std::array<std::atomic<juce::RangedAudioParameter*>, 128> ccMap {};

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MidiLearnManager)
    };
}
