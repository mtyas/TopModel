#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../CustomLookAndFeel.h"
#include "../Controls/CustomRotarySlider.h"
#include "PanelGraphs.h"
#include "../../PluginProcessor.h"
#include <vector>

namespace ModelKeys
{
    class ResonatorPanel : public juce::Component, private juce::AudioProcessorValueTreeState::Listener
    {
    public:
        ResonatorPanel(PluginProcessor& p)
            : processor(p),
              decaySlider("decayTime", "DECAY", p.getMidiLearnManager()),
              brightSlider("brightness", "BRIGHTNESS", p.getMidiLearnManager()),
              inharmSlider("inharmonicity", "INHARMONIC", p.getMidiLearnManager()),
              damperSlider("damperRelease", "DAMPER", p.getMidiLearnManager()),
              bloomSlider("beatingBloom", "BLOOM", p.getMidiLearnManager()),
              materialSlider("materialBalance", "MATERIAL", p.getMidiLearnManager()),
              pitchDropSlider("pitchDropAmount", "PITCH BEND", p.getMidiLearnManager()),
              pitchDecaySlider("pitchDropDecay", "BEND TIME", p.getMidiLearnManager()),
              morphSlider("morph", "MORPH", p.getMidiLearnManager()),
              amountSlider("prepAmount", "SIZE", p.getMidiLearnManager()),
              placeSlider("prepPos", "PLACE", p.getMidiLearnManager())
        {
            addAndMakeVisible(typeBox);
            typeBox.addItem("String (Harmonic)", 1);
            typeBox.addItem("Clamped Tine (Rhodes)", 2);
            typeBox.addItem("Free Bar (Marimba)", 3);
            typeBox.addItem("Membrane (Drum/Tension)", 4);
            typeBox.addItem("Plate (Metallic)", 5);
            typeBox.addItem("Clamped Reed (Wurlitzer)", 6);
            typeBox.addItem("Steel Pan (Caribbean)", 7);

            typeAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                processor.getAPVTS(), "resonatorType", typeBox);

            addAndMakeVisible(morphBox);
            morphBox.addItemList({ "Morph: String", "Morph: Tine", "Morph: Bar", "Morph: Membrane", "Morph: Plate", "Morph: Reed", "Morph: Steel Pan" }, 1);
            morphBox.setTooltip("The shape the MORPH knob turns this resonator into");
            morphBox.setTitle("Morph to");
            morphAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                processor.getAPVTS(), "morphTo", morphBox);
            addAndMakeVisible(objectBox);
            objectBox.addItemList({ "Not prepared", "Rubber", "Bolt", "Screw", "Paper" }, 1);
            objectBox.setTooltip("Something fixed to the string: rubber mutes it, a bolt weighs it down, a screw stiffens it, paper buzzes");
            objectBox.setTitle("Prepared with");
            objectAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                processor.getAPVTS(), "prepObject", objectBox);

            addAndMakeVisible(partials);
            addAndMakeVisible(ringing);
            addChildComponent(pitchFall);

            auto setupSlider = [this](CustomRotarySlider& slider, std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& attach, const juce::String& paramId)
            {
                addChildComponent(slider);
                slider.setAccent(CustomLookAndFeel::accentCyan);
                attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                    processor.getAPVTS(), paramId, slider);
            };

            setupSlider(decaySlider, decayAttach, "decayTime");
            setupSlider(brightSlider, brightAttach, "brightness");
            setupSlider(inharmSlider, inharmAttach, "inharmonicity");
            setupSlider(damperSlider, damperAttach, "damperRelease");
            setupSlider(bloomSlider, bloomAttach, "beatingBloom");
            setupSlider(materialSlider, materialAttach, "materialBalance");
            setupSlider(pitchDropSlider, pitchDropAttach, "pitchDropAmount");
            setupSlider(pitchDecaySlider, pitchDecayAttach, "pitchDropDecay");

            setupSlider(morphSlider, morphKnobAttach, "morph");
            setupSlider(amountSlider, amountAttach, "prepAmount");
            setupSlider(placeSlider, placeAttach, "prepPos");

            processor.getAPVTS().addParameterListener("resonatorType", this);
            processor.getAPVTS().addParameterListener("prepObject", this);

            typeBox.onChange = [this]() { updateControls(); };
            objectBox.onChange = [this]() { updateControls(); };
            updateControls();
        }

        ~ResonatorPanel() override
        {
            processor.getAPVTS().removeParameterListener("resonatorType", this);
            processor.getAPVTS().removeParameterListener("prepObject", this);
        }

        void parameterChanged(const juce::String& parameterID, float newValue) override
        {
            juce::ignoreUnused(parameterID, newValue);
            juce::MessageManager::callAsync([safe = juce::Component::SafePointer<ResonatorPanel>(this)]() { if (safe != nullptr) safe->updateControls(); });
        }

        void updateControls()
        {
            const auto resType = static_cast<ResonatorType>(static_cast<int>(*processor.getAPVTS().getRawParameterValue("resonatorType")));

            // Hide all sliders
            decaySlider.setVisible(false);
            brightSlider.setVisible(false);
            inharmSlider.setVisible(false);
            damperSlider.setVisible(false);
            bloomSlider.setVisible(false);
            materialSlider.setVisible(false);
            pitchDropSlider.setVisible(false);
            pitchDecaySlider.setVisible(false);
            amountSlider.setVisible(false);
            placeSlider.setVisible(false);

            activeSliders.clear();

            switch (resType)
            {
                case ResonatorType::String:
                    decaySlider.setLabelText("DECAY");
                    brightSlider.setLabelText("BRIGHTNESS");
                    inharmSlider.setLabelText("INHARMONIC");
                    bloomSlider.setLabelText("BEAT / BLOOM");
                    damperSlider.setLabelText("DAMPER");
                    activeSliders = { &decaySlider, &brightSlider, &inharmSlider, &bloomSlider, &damperSlider };
                    break;

                case ResonatorType::ClampedTine:
                    decaySlider.setLabelText("DECAY");
                    brightSlider.setLabelText("TINE BELL");
                    materialSlider.setLabelText("TONEBAR SUSTAIN");
                    bloomSlider.setLabelText("BLOOM");
                    damperSlider.setLabelText("DAMPER");
                    activeSliders = { &decaySlider, &brightSlider, &materialSlider, &bloomSlider, &damperSlider };
                    break;

                case ResonatorType::ClampedReed:
                    decaySlider.setLabelText("DECAY");
                    brightSlider.setLabelText("REED BITE");
                    materialSlider.setLabelText("REED DAMPING");
                    bloomSlider.setLabelText("BLOOM");
                    damperSlider.setLabelText("DAMPER");
                    activeSliders = { &decaySlider, &brightSlider, &materialSlider, &bloomSlider, &damperSlider };
                    break;

                case ResonatorType::FreeBar:
                    decaySlider.setLabelText("DECAY");
                    brightSlider.setLabelText("BRIGHTNESS");
                    materialSlider.setLabelText("WOOD DAMPING");
                    bloomSlider.setLabelText("RESONANCE");
                    damperSlider.setLabelText("MALLET DAMPER");
                    activeSliders = { &decaySlider, &brightSlider, &materialSlider, &bloomSlider, &damperSlider };
                    break;

                case ResonatorType::Membrane:
                    decaySlider.setLabelText("DECAY");
                    pitchDropSlider.setLabelText("PITCH BEND");
                    pitchDecaySlider.setLabelText("BEND TIME");
                    brightSlider.setLabelText("TENSION / TONE");
                    damperSlider.setLabelText("MUFFLE");
                    activeSliders = { &decaySlider, &pitchDropSlider, &pitchDecaySlider, &brightSlider, &damperSlider };
                    break;

                case ResonatorType::Plate:
                    decaySlider.setLabelText("DECAY");
                    brightSlider.setLabelText("BRIGHTNESS");
                    inharmSlider.setLabelText("METALLIC DENSITY");
                    bloomSlider.setLabelText("BLOOM");
                    damperSlider.setLabelText("DAMPING");
                    activeSliders = { &decaySlider, &brightSlider, &inharmSlider, &bloomSlider, &damperSlider };
                    break;

                case ResonatorType::SteelPan:
                    decaySlider.setLabelText("DECAY");
                    brightSlider.setLabelText("METALLIC RING");
                    materialSlider.setLabelText("RIM DAMPING");
                    bloomSlider.setLabelText("PAN BLOOM");
                    damperSlider.setLabelText("DAMPING");
                    activeSliders = { &decaySlider, &brightSlider, &materialSlider, &bloomSlider, &damperSlider };
                    break;
            }

            pitchFall.setVisible(resType == ResonatorType::Membrane);
            activeSliders.push_back(&morphSlider);
            if (*processor.getAPVTS().getRawParameterValue("prepObject") > 0.5f)
            {
                activeSliders.push_back(&amountSlider);
                activeSliders.push_back(&placeSlider);
            }

            for (auto* s : activeSliders)
                s->setVisible(true);

            resized();
        }

        void paint(juce::Graphics& g) override
        {
            auto bounds = getLocalBounds().toFloat().reduced(2.0f);

            g.setColour(CustomLookAndFeel::bgPanel);
            g.fillRoundedRectangle(bounds, 6.0f);

            g.setColour(CustomLookAndFeel::borderSubtle);
            g.drawRoundedRectangle(bounds, 6.0f, 1.0f);

            g.setFont(juce::FontOptions(12.0f).withStyle("Bold"));
            g.setColour(CustomLookAndFeel::accentCyan);
            g.drawText("RESONATOR", static_cast<int>(bounds.getX()) + 10, static_cast<int>(bounds.getY()) + 6, 180, 16, juce::Justification::left, false);
        }

        void resized() override
        {
            auto area = getLocalBounds().reduced(8);
            area.removeFromTop(20);

            auto lists = area.removeFromTop(24).reduced(4, 0);
            const int listWidth = lists.getWidth();
            objectBox.setBounds(lists.removeFromRight(listWidth * 27 / 100));
            lists.removeFromRight(6);
            morphBox.setBounds(lists.removeFromRight(listWidth * 29 / 100));
            lists.removeFromRight(6);
            typeBox.setBounds(lists);
            area.removeFromTop(6);

            auto pictures = takeGraphArea(area);
            vibration = pictures.removeFromLeft(pictures.getWidth() * 48 / 100);
            pictures.removeFromLeft(6);
            const int count = pitchFall.isVisible() ? 3 : 2, width = (pictures.getWidth() - 6 * (count - 1)) / count;
            partials.setBounds(pictures.removeFromLeft(width));
            pictures.removeFromLeft(6);
            ringing.setBounds(pictures.removeFromLeft(width));
            pictures.removeFromLeft(6);
            pitchFall.setBounds(pictures);

            layOutKnobs(area, { activeSliders.begin(), activeSliders.end() }, 10);
        }

        /** The place for the moving picture of the string. */
        juce::Rectangle<int> getVibrationArea() const noexcept { return vibration; }

    private:
        juce::Rectangle<int> vibration;
        PluginProcessor& processor;

        juce::ComboBox typeBox;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeAttach;

        CustomRotarySlider decaySlider;
        CustomRotarySlider brightSlider;
        CustomRotarySlider inharmSlider;
        CustomRotarySlider damperSlider;
        CustomRotarySlider bloomSlider;
        CustomRotarySlider materialSlider;
        CustomRotarySlider pitchDropSlider;
        CustomRotarySlider pitchDecaySlider;
        CustomRotarySlider morphSlider, amountSlider, placeSlider;
        juce::ComboBox morphBox, objectBox;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> morphAttach, objectAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> morphKnobAttach, amountAttach, placeAttach;

        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> decayAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> brightAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inharmAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> damperAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bloomAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> materialAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> pitchDropAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> pitchDecayAttach;

        std::vector<CustomRotarySlider*> activeSliders;
        PartialsGraph partials { processor };
        DecayGraph ringing { processor };
        PitchFallGraph pitchFall { processor };
    };
}
