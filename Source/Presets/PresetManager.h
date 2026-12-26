#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_data_structures/juce_data_structures.h>
#include "FactoryPresets.h"
#include <memory>

namespace ModelKeys
{
    class PresetManager
    {
    public:
        class Listener
        {
        public:
            virtual ~Listener() = default;
            virtual void presetChanged(const Preset& newPreset, int presetIndex) = 0;
            virtual void presetListUpdated() = 0;
        };

        PresetManager(juce::AudioProcessorValueTreeState& apvts, juce::UndoManager& undoManager);
        ~PresetManager() = default;

        void addListener(Listener* listener);
        void removeListener(Listener* listener);

        void initialize();

        const std::vector<Preset>& getAllPresets() const noexcept { return presets; }
        const std::vector<std::string>& getCategories() const noexcept { return categories; }

        int getCurrentPresetIndex() const noexcept { return currentPresetIndex; }
        const Preset* getCurrentPreset() const;

        void selectPreset(int index);
        void selectPresetByName(const std::string& name);
        void nextPreset(const std::string& categoryFilter = "All");
        void prevPreset(const std::string& categoryFilter = "All");

        /** Saved by the user, or a factory preset that the user has replaced. */
        bool isOwn(int index) const;
        juce::StringArray getOwnCategories() const;
        bool renamePreset(int index, const std::string& newName);

        bool saveUserPreset(const std::string& name, const std::string& category = "User");
        bool deletePreset(int index);
        bool deletePresetByName(const std::string& name);
        bool deleteUserPreset(const std::string& name) { return deletePresetByName(name); }
        void restoreFactoryPresets();

        /** Up to version 1.1 the flutter had no controls of its own. This is what the Rate knob made of it. */
        static float oldFlutterRate(float rateKnob) { return juce::jlimit(1.0f, 60.0f, 5.5f + 4.0f * rateKnob); }

        void applyPresetToAPVTS(const Preset& preset);

        // The recorded body lives in the state beside the parameters
        static constexpr const char* bodyRecordingProperty = "bodyRecording";
        static constexpr const char* bodyRecordingNameProperty = "bodyRecordingName";
        static constexpr const char* presetNameProperty = "presetName";
        /** Shows the name of the preset that the project was made from. */
        void projectLoaded();
        void setBodyRecording(const juce::String& data, const juce::String& name);

    private:
        void refreshPresetList();
        juce::File getUserPresetDirectory();
        juce::File getDeletedPresetsFile();

        juce::AudioProcessorValueTreeState& state;
        juce::UndoManager& undo;

        std::vector<Preset> presets;
        std::vector<std::string> categories;
        std::vector<std::string> own; // names
        int currentPresetIndex = 0;
        std::shared_ptr<int> life = std::make_shared<int>(0);

        juce::ListenerList<Listener> listeners;
    };
}
