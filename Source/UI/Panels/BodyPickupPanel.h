#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../CustomLookAndFeel.h"
#include "../Controls/CustomRotarySlider.h"
#include "PanelGraphs.h"
#include "../../PluginProcessor.h"

namespace ModelKeys
{
    class BodyPickupPanel : public juce::Component,
                            public juce::FileDragAndDropTarget,
                            private juce::Timer
    {
    public:
        BodyPickupPanel(PluginProcessor& p)
            : bodyGraph(p), pickupGraph(p), processor(p),
              bodySizeSlider("bodySize", "SIZE", p.getMidiLearnManager()),
              bodyResonanceSlider("bodyResonance", "RESONANCE", p.getMidiLearnManager()),
              bodyMixSlider("bodyMix", "BODY MIX", p.getMidiLearnManager()),
              pickupPosSlider("pickupPos", "POSITION", p.getMidiLearnManager()),
              pickupDriveSlider("pickupDrive", "BARK / DRIVE", p.getMidiLearnManager()),
              pickupToneSlider("pickupTone", "TONE", p.getMidiLearnManager())
        {
            addAndMakeVisible(bodyGraph);
            addAndMakeVisible(pickupGraph);
            for (auto* s : { &pickupPosSlider, &pickupDriveSlider, &pickupToneSlider })
                s->setAccent(CustomLookAndFeel::accentOrange);

            // Body Controls
            addAndMakeVisible(bodyTypeBox);
            bodyTypeBox.addItem("Body: Off", 1);
            bodyTypeBox.addItem("Acoustic Guitar", 2);
            bodyTypeBox.addItem("Piano Soundboard", 3);
            bodyTypeBox.addItem("Violin Body", 4);
            bodyTypeBox.addItem("Rhodes Tonebar", 5);
            bodyTypeBox.addItem("Drum Shell", 6);
            bodyTypeBox.addItem("Wurli Reed Bar", 7);
            bodyTypeBox.addItem("Harp Soundbox", 8);
            bodyTypeBox.addItem("Marimba Resonator", 9);
            bodyTypeBox.addItem("Steel Drum Barrel", 10);

            bodyTypeAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                processor.getAPVTS(), "bodyType", bodyTypeBox);

            addAndMakeVisible(bodySizeSlider);
            bodySizeAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor.getAPVTS(), "bodySize", bodySizeSlider);

            addAndMakeVisible(bodyResonanceSlider);
            bodyResonanceAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor.getAPVTS(), "bodyResonance", bodyResonanceSlider);

            addAndMakeVisible(bodyMixSlider);
            bodyMixAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor.getAPVTS(), "bodyMix", bodyMixSlider);

            // A recording in place of the modelled body
            addAndMakeVisible(loadButton);
            loadButton.setTooltip("Use a recording as the body: a tap on a guitar, a cabinet, a bucket (WAV, AIFF or FLAC, up to 2 seconds are used).\nYou can also drop the file here");
            loadButton.onClick = [this]
            {
                if (processor.getBodyRecordingName().isNotEmpty()) processor.setBodyRecording({}, {});
                else chooseRecording();
                showRecording();
            };
            addChildComponent(recordingButton);
            recordingButton.setTooltip("The recording in use as the body. Click to choose another");
            recordingButton.onClick = [this] { chooseRecording(); };
            showRecording();
            startTimerHz(5);

            // Pickup Controls
            addAndMakeVisible(pickupTypeBox);
            pickupTypeBox.addItem("Electromagnetic (Bark)", 1);
            pickupTypeBox.addItem("Piezo (Contact)", 2);
            pickupTypeBox.addItem("Microphone (Air)", 3);
            pickupTypeBox.addItem("Electrostatic (Wurli)", 4);
            pickupTypeBox.addItem("Clavinet Dual-Coil", 5);

            pickupTypeAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                processor.getAPVTS(), "pickupType", pickupTypeBox);

            addAndMakeVisible(pickupPosSlider);
            pickupPosAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor.getAPVTS(), "pickupPos", pickupPosSlider);

            addAndMakeVisible(pickupDriveSlider);
            pickupDriveAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor.getAPVTS(), "pickupDrive", pickupDriveSlider);

            addAndMakeVisible(pickupToneSlider);
            pickupToneAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor.getAPVTS(), "pickupTone", pickupToneSlider);
        }

        ~BodyPickupPanel() override = default;

        void paint(juce::Graphics& g) override
        {
            auto bounds = getLocalBounds().toFloat().reduced(2.0f);

            g.setColour(CustomLookAndFeel::bgPanel);
            g.fillRoundedRectangle(bounds, 6.0f);

            g.setColour(CustomLookAndFeel::borderSubtle);
            g.drawRoundedRectangle(bounds, 6.0f, 1.0f);

            // Sub-divider in the middle between Body and Pickup
            const float midX = bounds.getCentreX();
            g.setColour(CustomLookAndFeel::borderSubtle);
            g.drawLine(midX, bounds.getY() + 8.0f, midX, bounds.getBottom() - 8.0f, 1.0f);

            g.setFont(juce::FontOptions(12.0f).withStyle("Bold"));
            g.setColour(CustomLookAndFeel::accentAmber);
            g.drawText("BODY", static_cast<int>(bounds.getX()) + 10, static_cast<int>(bounds.getY()) + 6, 200, 16, juce::Justification::left, false);

            if (fileOver)
            {
                g.setColour(CustomLookAndFeel::accentAmber);
                g.drawRoundedRectangle(bounds.withRight(midX).reduced(1.0f), 6.0f, 2.0f);
            }

            g.setColour(CustomLookAndFeel::accentOrange);
            g.drawText("PICKUP", static_cast<int>(midX) + 10, static_cast<int>(bounds.getY()) + 6, 200, 16, juce::Justification::left, false);
        }

        void resized() override
        {
            auto area = getLocalBounds().reduced(8);
            area.removeFromTop(20);

            auto bodyArea = area.removeFromLeft(area.getWidth() / 2).reduced(4, 0);
            auto pickupArea = area.reduced(4, 0);

            // Body half
            auto bodyTop = bodyArea.removeFromTop(24).reduced(2, 0);
            loadButton.setBounds(bodyTop.removeFromRight(62));
            bodyTop.removeFromRight(4);
            bodyTypeBox.setBounds(bodyTop);
            recordingButton.setBounds(bodyTop);
            bodyArea.removeFromTop(6);
            bodyGraph.setBounds(takeGraphArea(bodyArea));
            const int bKnobW = bodyArea.getWidth() / 3;
            bodySizeSlider.setBounds(bodyArea.removeFromLeft(bKnobW).reduced(2));
            bodyResonanceSlider.setBounds(bodyArea.removeFromLeft(bKnobW).reduced(2));
            bodyMixSlider.setBounds(bodyArea.removeFromLeft(bKnobW).reduced(2));

            // Pickup half
            pickupTypeBox.setBounds(pickupArea.removeFromTop(24).reduced(2, 0));
            pickupArea.removeFromTop(6);
            pickupGraph.setBounds(takeGraphArea(pickupArea));
            const int pKnobW = pickupArea.getWidth() / 3;
            pickupPosSlider.setBounds(pickupArea.removeFromLeft(pKnobW).reduced(2));
            pickupDriveSlider.setBounds(pickupArea.removeFromLeft(pKnobW).reduced(2));
            pickupToneSlider.setBounds(pickupArea.removeFromLeft(pKnobW).reduced(2));
        }

        bool isInterestedInFileDrag(const juce::StringArray& files) override
        {
            return files.size() == 1 && juce::File(files[0]).hasFileExtension(extensions);
        }
        void fileDragEnter(const juce::StringArray&, int, int) override { fileOver = true; repaint(); }
        void fileDragExit(const juce::StringArray&) override { fileOver = false; repaint(); }
        void filesDropped(const juce::StringArray& files, int, int) override
        {
            fileOver = false;
            repaint();
            useRecording(juce::File(files[0]));
        }

        void useRecording(const juce::File& file)
        {
            juce::String error;
            const auto data = BodyRecording::fromFile(file, error);
            if (data.isEmpty())
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, "Body recording", error, "OK", this);
            else
                processor.setBodyRecording(data, file.getFileNameWithoutExtension());
            showRecording();
        }

    private:
        static constexpr const char* extensions = "wav;aif;aiff;flac;ogg";

        void chooseRecording()
        {
            chooser = std::make_unique<juce::FileChooser>("Recording of a body", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg", this);
            chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                 [safe = juce::Component::SafePointer<BodyPickupPanel>(this)](const juce::FileChooser& fc)
            {
                if (safe != nullptr && fc.getResult() != juce::File())
                    safe->useRecording(fc.getResult());
            });
        }

        // Undo, presets and projects change it too
        void timerCallback() override { showRecording(); }
        void showRecording()
        {
            const auto name = processor.getBodyRecordingName();
            if (recordingButton.getButtonText() != name)
                bodyGraph.repaint();
            loadButton.setButtonText(name.isEmpty() ? "LOAD..." : "REMOVE");
            recordingButton.setButtonText(name);
            recordingButton.setVisible(name.isNotEmpty());
            bodyTypeBox.setVisible(name.isEmpty());
        }

        BodyGraph bodyGraph;
        PickupGraph pickupGraph;
        juce::TextButton loadButton, recordingButton;
        std::unique_ptr<juce::FileChooser> chooser;
        bool fileOver = false;

        PluginProcessor& processor;

        juce::ComboBox bodyTypeBox;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> bodyTypeAttach;
        CustomRotarySlider bodySizeSlider;
        CustomRotarySlider bodyResonanceSlider;
        CustomRotarySlider bodyMixSlider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bodySizeAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bodyResonanceAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bodyMixAttach;

        juce::ComboBox pickupTypeBox;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> pickupTypeAttach;
        CustomRotarySlider pickupPosSlider;
        CustomRotarySlider pickupDriveSlider;
        CustomRotarySlider pickupToneSlider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> pickupPosAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> pickupDriveAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> pickupToneAttach;
    };
}
