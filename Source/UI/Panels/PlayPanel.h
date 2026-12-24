#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../CustomLookAndFeel.h"
#include "../Controls/CustomRotarySlider.h"
#include "../../PluginProcessor.h"
#include "../../Tuning/TuningButton.h"

namespace ModelKeys
{
    // How the instrument is played: rolls, strumming, audio input, tuning and keyboard settings
    class PlayPanel : public juce::Component, private juce::Timer
    {
    public:
        explicit PlayPanel(PluginProcessor& p)
            : processor(p), tuning(p.getTuning(), "Standard"),
              roll("rollRate", "ROLL", p.getMidiLearnManager()), strum("strumTime", "STRUM", p.getMidiLearnManager()),
              level("inputLevel", "INPUT LEVEL", p.getMidiLearnManager()), touch("aftertouch", "AFTERTOUCH", p.getMidiLearnManager()),
              bend("bendRange", "BEND RANGE", p.getMidiLearnManager()), mpeBend("mpeBend", "MPE BEND", p.getMidiLearnManager())
        {
            auto& state = p.getAPVTS();
            for (auto* s : { &roll, &strum, &level, &touch, &bend, &mpeBend })
            {
                addAndMakeVisible(s);
                attachments.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(state, s->getParameterId(), *s));
                s->setPopupDisplayEnabled(true, true, this);
            }
            roll.setTooltip("Strikes a held key again and again, like a marimba roll or a mandolin tremolo. Not for the bow.");
            strum.setTooltip("Plays the notes of a chord one after the other, in the order they arrive");
            touch.setTooltip("How much aftertouch presses the bow or adds vibrato. MPE pressure always works.");
            input.addItemList({ "Off", "With the exciter", "Instead of the exciter" }, 1);
            input.setTooltip("Lets the sound on the plugin's audio input (sidechain) shake the strings of the keys you hold");
            addAndMakeVisible(input);
            inputAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(state, "inputMode", input);
            mpe.setTooltip("For MPE keyboards: every key gets its own bend and pressure, and the slide position moves the strike point");
            addAndMakeVisible(mpe);
            mpeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(state, "mpe", mpe);
            tuning.onTuningChanged = [&p] { p.projectChanged(); };
            addAndMakeVisible(tuning);
            setSize(420, 268);
            timerCallback();
            startTimerHz(5);
        }

        void paint(juce::Graphics& g) override
        {
            g.fillAll(CustomLookAndFeel::bgPanel);
            g.setFont(juce::FontOptions(11.0f).withStyle("Bold"));
            const auto label = [&](const juce::String& text, juce::Colour colour, int x, int y, int w)
            {
                g.setColour(colour);
                g.drawText(text, x, y, w, 16, juce::Justification::centredLeft, true);
            };
            label("PLAYING", CustomLookAndFeel::accentAmber, 12, 8, 120);
            label("AUDIO INPUT", CustomLookAndFeel::accentCyan, 216, 8, 190);
            label("KEYBOARD", CustomLookAndFeel::accentAmber, 12, 138, 120);
            g.setFont(juce::FontOptions(11.0f));
            if (inputMissing)
                label("Connect a sidechain in your DAW", CustomLookAndFeel::textDimmed, 216, 62, 196);
        }

        void resized() override
        {
            roll.setBounds(12, 28, 92, 96);
            strum.setBounds(108, 28, 92, 96);
            input.setBounds(216, 32, 192, 26);
            level.setBounds(262, 58, 100, inputMissing ? 0 : 70);
            level.setVisible(!inputMissing);
            touch.setBounds(12, 158, 92, 96);
            bend.setBounds(108, 158, 92, 96);
            mpe.setBounds(216, 160, 90, 26);
            mpeBend.setBounds(316, 158, 92, 96);
            tuning.setBounds(216, 206, 92, 28);
        }

    private:
        void timerCallback() override
        {
            tuning.setButtonText(processor.getTuning().isMtsConnected() ? juce::String("MTS-ESP") : "Tuning: " + processor.getTuning().getName());
            const bool missing = !processor.hasAudioInput();
            if (missing != inputMissing)
            {
                inputMissing = missing;
                resized();
                repaint();
            }
        }

        PluginProcessor& processor;
        TuningButton tuning;
        CustomRotarySlider roll, strum, level, touch, bend, mpeBend;
        juce::ComboBox input;
        juce::ToggleButton mpe { "MPE" };
        std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> attachments;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> inputAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> mpeAttachment;
        bool inputMissing = false;
    };
}
