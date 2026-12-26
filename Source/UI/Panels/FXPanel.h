#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../CustomLookAndFeel.h"
#include "../Controls/CustomRotarySlider.h"
#include "PanelGraphs.h"
#include "../../PluginProcessor.h"

namespace ModelKeys
{
    class FXPanel : public juce::Component, private juce::Timer
    {
    public:
        FXPanel(PluginProcessor& p)
            : processor(p),
              preampDriveSlider("preampDrive", "DRIVE", p.getMidiLearnManager()),
              preampToneSlider("preampTone", "TONE", p.getMidiLearnManager()),
              preampLevelSlider("preampLevel", "LEVEL", p.getMidiLearnManager()),
              chorusRateSlider("chorusRate", "RATE", p.getMidiLearnManager()),
              chorusDepthSlider("chorusDepth", "DEPTH", p.getMidiLearnManager()),
              chorusMixSlider("chorusMix", "MIX", p.getMidiLearnManager()),
              chanceSlider("modChance", "RANDOM", p.getMidiLearnManager()),
              flutterSlider("flutterDepth", "FLUTTER", p.getMidiLearnManager()),
              flutterRateSlider("flutterRate", "FLUTTER RATE", p.getMidiLearnManager()),
              reverbSizeSlider("reverbSize", "SIZE", p.getMidiLearnManager()),
              reverbDampSlider("reverbDamp", "DAMP", p.getMidiLearnManager()),
              reverbMixSlider("reverbMix", "MIX", p.getMidiLearnManager())
        {
            for (auto* graph : std::initializer_list<juce::Component*> { &preampGraph, &modulationGraph, &reverbGraph })
                addAndMakeVisible(graph);
            for (auto* s : { &chorusRateSlider, &chorusDepthSlider, &chorusMixSlider, &chanceSlider, &flutterSlider, &flutterRateSlider })
                s->setAccent(CustomLookAndFeel::accentCyan);
            for (auto* s : { &reverbSizeSlider, &reverbDampSlider, &reverbMixSlider })
                s->setAccent(juce::Colour(0xffb9a7ff));

            // Section 1: Preamp Saturation
            addAndMakeVisible(preampModeBox);
            // In the order of the parameter's places between 0 and 1 (see GrownChoice), which is also from gentle to rough
            const auto names = PluginProcessor::getPreampNames();
            const auto* preampParameter = processor.getAPVTS().getParameter("preampMode");
            for (int i = 0; i < names.size(); ++i)
                preampModeBox.addItem(names[juce::roundToInt(preampParameter->convertFrom0to1(static_cast<float>(i) / static_cast<float>(names.size() - 1)))], i + 1);
            preampModeAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                processor.getAPVTS(), "preampMode", preampModeBox);

            addAndMakeVisible(preampDriveSlider);
            preampDriveAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor.getAPVTS(), "preampDrive", preampDriveSlider);

            addAndMakeVisible(preampToneSlider);
            preampToneAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor.getAPVTS(), "preampTone", preampToneSlider);

            addAndMakeVisible(preampLevelSlider);
            preampLevelAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor.getAPVTS(), "preampLevel", preampLevelSlider);

            // Section 2: Modulation Multi-FX
            addAndMakeVisible(modModeBox);
            modModeBox.addItem("Chorus", 1);
            modModeBox.addItem("Tremolo", 2);
            modModeBox.addItem("Flanger", 3);
            modModeBox.addItem("Ensemble", 4);
            modModeBox.addItem("Phaser", 5);
            modModeBox.addItem("Wow & Flutter", 6);
            modModeBox.addItem("Tape Delay", 7);
            modModeAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                processor.getAPVTS(), "chorusTremoloMode", modModeBox);

            shapeBox.addItemList(PluginProcessor::getShapeNames(), 1);
            shapeBox.setTooltip("The path of the movement. Wander glides between random places, Steps jumps from one to the next");
            syncBox.addItemList(PluginProcessor::getSyncNames(), 1);
            syncBox.setTooltip("Ties the time between echoes to the tempo of the song. The right side plays three quarters of it");
            addChildComponent(shapeBox);
            addChildComponent(syncBox);
            shapeAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.getAPVTS(), "modShape", shapeBox);
            syncAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.getAPVTS(), "delaySync", syncBox);
            for (auto* s : { &chanceSlider, &flutterSlider, &flutterRateSlider })
            {
                addChildComponent(s);
                moreAttach.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.getAPVTS(), s->getParameterId(), *s));
            }

            addAndMakeVisible(chorusRateSlider);
            chorusRateAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor.getAPVTS(), "chorusRate", chorusRateSlider);

            addAndMakeVisible(chorusDepthSlider);
            chorusDepthAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor.getAPVTS(), "chorusDepth", chorusDepthSlider);

            addAndMakeVisible(chorusMixSlider);
            chorusMixAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor.getAPVTS(), "chorusMix", chorusMixSlider);

            // Section 3: Reverb Types (Plate, Room, Hall, Spring)
            addAndMakeVisible(reverbTypeBox);
            reverbTypeBox.addItem("Plate", 1);
            reverbTypeBox.addItem("Room", 2);
            reverbTypeBox.addItem("Hall", 3);
            reverbTypeBox.addItem("Spring", 4);
            reverbTypeAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                processor.getAPVTS(), "reverbType", reverbTypeBox);

            addAndMakeVisible(reverbSizeSlider);
            reverbSizeAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor.getAPVTS(), "reverbSize", reverbSizeSlider);

            addAndMakeVisible(reverbDampSlider);
            reverbDampAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor.getAPVTS(), "reverbDamp", reverbDampSlider);

            addAndMakeVisible(reverbMixSlider);
            reverbMixAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor.getAPVTS(), "reverbMix", reverbMixSlider);

            timerCallback();
            startTimerHz(10);
        }

        ~FXPanel() override = default;

        void paint(juce::Graphics& g) override
        {
            auto bounds = getLocalBounds().toFloat().reduced(2.0f);

            g.setColour(CustomLookAndFeel::bgPanel);
            g.fillRoundedRectangle(bounds, 6.0f);

            g.setColour(CustomLookAndFeel::borderSubtle);
            g.drawRoundedRectangle(bounds, 6.0f, 1.0f);

            const auto split = sections();
            for (const int x : { split[1].getX(), split[2].getX() })
                g.drawLine(static_cast<float>(x), bounds.getY() + 8.0f, static_cast<float>(x), bounds.getBottom() - 8.0f, 1.0f);

            g.setFont(juce::FontOptions(12.0f).withStyle("Bold"));
            g.setColour(CustomLookAndFeel::accentAmber);
            g.drawText("PREAMP", split[0].getX() + 10, static_cast<int>(bounds.getY()) + 6, 130, 16, juce::Justification::left, false);

            g.setColour(CustomLookAndFeel::accentCyan);
            g.drawText("MODULATION FX", split[1].getX() + 10, static_cast<int>(bounds.getY()) + 6, 130, 16, juce::Justification::left, false);

            g.setColour(juce::Colour(0xffb9a7ff));
            g.drawText("REVERB", split[2].getX() + 10, static_cast<int>(bounds.getY()) + 6, 140, 16, juce::Justification::left, false);
        }

        void resized() override
        {
            const auto split = sections();
            const auto inner = [&split](size_t i) { return split[i].reduced(6, 0).withTrimmedTop(26).withTrimmedBottom(8); };

            const auto simple = [](juce::Rectangle<int> r, juce::ComboBox& box, juce::Component& picture, const std::vector<juce::Component*>& knobs)
            {
                box.setBounds(r.removeFromTop(24).reduced(2, 0));
                r.removeFromTop(6);
                picture.setBounds(takeGraphArea(r));
                layOutKnobs(r, knobs, 3);
            };
            simple(inner(0), preampModeBox, preampGraph, { &preampDriveSlider, &preampToneSlider, &preampLevelSlider });
            simple(inner(2), reverbTypeBox, reverbGraph, { &reverbSizeSlider, &reverbDampSlider, &reverbMixSlider });

            auto r = inner(1);
            auto lists = r.removeFromTop(24).reduced(2, 0);
            modModeBox.setBounds(lists.removeFromLeft(lists.getWidth() / 2 - 3));
            lists.removeFromLeft(6);
            shapeBox.setBounds(lists);
            syncBox.setBounds(lists);
            r.removeFromTop(6);
            const int perRow = modKnobs.size() > 4 ? 3 : 4;
            modulationGraph.setBounds(takeGraphArea(r, modKnobs.size() > 4 ? 2 : 1));
            layOutKnobs(r, modKnobs, perRow);
        }

    private:
        PluginProcessor& processor;

        // The modulation effects have the most to turn, so they get the most room
        std::array<juce::Rectangle<int>, 3> sections() const
        {
            auto r = getLocalBounds().reduced(2, 0);
            const int side = r.getWidth() * 29 / 100;
            const auto first = r.removeFromLeft(side), last = r.removeFromRight(side);
            return { first, r, last };
        }

        void timerCallback() override
        {
            const auto mode = static_cast<ModulationType>(static_cast<int>(processor.getAPVTS().getRawParameterValue("chorusTremoloMode")->load()));
            const bool echo = mode == ModulationType::Delay, tape = mode == ModulationType::WowFlutter;
            const auto effect = echo ? ControlInfo::Effect::Delay : (tape ? ControlInfo::Effect::WowFlutter : ControlInfo::Effect::Other);
            const float synced = echo ? PluginProcessor::syncedDelay(static_cast<int>(*processor.getAPVTS().getRawParameterValue("delaySync")), processor.getTempo()) : 0.0f;
            chorusRateSlider.setDecidedElsewhere(synced > 0.0f ? juce::String(juce::roundToInt(synced * 1000.0f)) + " ms" : juce::String());
            if (!modKnobs.empty() && mode == shownMode)
                return;
            shownMode = mode;
            chorusRateSlider.setEffect(effect);
            chorusRateSlider.setLabelText(echo ? "TIME" : (tape ? "WOW RATE" : "RATE"));
            chorusDepthSlider.setLabelText(echo ? "REPEATS" : (tape ? "WOW" : "DEPTH"));
            chanceSlider.setLabelText(echo ? "WOBBLE" : "RANDOM");
            chanceSlider.setVisible(true);
            flutterSlider.setVisible(tape);
            flutterRateSlider.setVisible(tape);
            shapeBox.setVisible(!echo);
            syncBox.setVisible(echo);
            modKnobs = tape ? std::vector<juce::Component*> { &chorusDepthSlider, &chorusRateSlider, &chanceSlider, &flutterSlider, &flutterRateSlider, &chorusMixSlider }
                            : std::vector<juce::Component*> { &chorusRateSlider, &chorusDepthSlider, &chanceSlider, &chorusMixSlider };
            resized();
        }

        std::vector<juce::Component*> modKnobs;
        ModulationType shownMode = ModulationType::Chorus;

        PreampGraph preampGraph { processor };
        ModulationGraph modulationGraph { processor };
        ReverbGraph reverbGraph { processor };

        juce::ComboBox preampModeBox;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> preampModeAttach;
        CustomRotarySlider preampDriveSlider;
        CustomRotarySlider preampToneSlider;
        CustomRotarySlider preampLevelSlider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> preampDriveAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> preampToneAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> preampLevelAttach;

        juce::ComboBox modModeBox;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modModeAttach;
        CustomRotarySlider chorusRateSlider;
        CustomRotarySlider chorusDepthSlider;
        CustomRotarySlider chorusMixSlider;
        CustomRotarySlider chanceSlider, flutterSlider, flutterRateSlider;
        juce::ComboBox shapeBox, syncBox;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> shapeAttach, syncAttach;
        std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> moreAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> chorusRateAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> chorusDepthAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> chorusMixAttach;

        juce::ComboBox reverbTypeBox;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> reverbTypeAttach;
        CustomRotarySlider reverbSizeSlider;
        CustomRotarySlider reverbDampSlider;
        CustomRotarySlider reverbMixSlider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> reverbSizeAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> reverbDampAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> reverbMixAttach;
    };
}
