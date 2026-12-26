#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../CustomLookAndFeel.h"
#include "../PresetBox.h"
#include "../Controls/CustomRotarySlider.h"
#include "../../PluginProcessor.h"
#include "PlayPanel.h"
#include <utility>

namespace ModelKeys
{
    class HeaderBar : public juce::Component,
                      public PresetManager::Listener,
                      private juce::Timer
    {
    public:
        HeaderBar(PluginProcessor& p)
            : processor(p),
              masterSlider("masterGain", "MASTER", p.getMidiLearnManager())
        {
            // Title
            addAndMakeVisible(masterSlider);
            masterAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor.getAPVTS(), "masterGain", masterSlider);

            // Preset Controls
            addAndMakeVisible(presetBox);
            presetBox.setTooltip("The presets, by category, with search and favourites");
            presetBox.setTextWhenNothingSelected("Presets");
            presetBox.onChange = [this]()
            {
                if (const int index = presetBox.getSelectedId() - 1; index >= 0)
                    processor.getPresetManager().selectPreset(index);
            };
            presetBox.isOwn = [this](int id) { return processor.getPresetManager().isOwn(id - 1); };
            presetBox.remove = [this](int id) { processor.getPresetManager().deletePreset(id - 1); };
            presetBox.rename = [this](int id, const juce::String& name) { processor.getPresetManager().renamePreset(id - 1, name.toStdString()); };
            presetBox.describe = [this](int id)
            {
                const auto& all = processor.getPresetManager().getAllPresets();
                return id >= 1 && id <= static_cast<int>(all.size()) ? juce::String::fromUTF8(all[static_cast<size_t>(id - 1)].about.c_str()) : juce::String();
            };

            addAndMakeVisible(prevBtn);
            prevBtn.setButtonText("<");
            prevBtn.setTooltip("Previous preset, among those the browser shows");
            prevBtn.onClick = [this]() { presetBox.step(-1); };

            addAndMakeVisible(nextBtn);
            nextBtn.setButtonText(">");
            nextBtn.setTooltip("Next preset, among those the browser shows");
            nextBtn.onClick = [this]() { presetBox.step(1); };

            addAndMakeVisible(saveBtn);
            saveBtn.setButtonText("SAVE");
            saveBtn.setTooltip("Save this sound as a preset of your own");
            saveBtn.onClick = [this]() { promptSavePreset(); };

            // Undo / Redo
            addAndMakeVisible(abBtn);
            addAndMakeVisible(undoBtn);
            undoBtn.setButtonText("UNDO");
            undoBtn.onClick = [this]() { processor.undoLastChange(); };

            addAndMakeVisible(redoBtn);
            redoBtn.setButtonText("REDO");
            redoBtn.onClick = [this]() { processor.getUndoManager().redo(); };

            // MIDI Learn Toggle
            addAndMakeVisible(learnBtn);
            learnBtn.setButtonText("MIDI LEARN");
            learnBtn.setTooltip("Click a knob on screen, then move one on your keyboard");
            learnBtn.setClickingTogglesState(true);
            learnBtn.onClick = [this]()
            {
                processor.getMidiLearnManager().setLearnActive(learnBtn.getToggleState());
            };

            // Rolls, strumming, audio input, tuning, MPE
            addAndMakeVisible(playBtn);
            playBtn.setButtonText("PLAY...");
            playBtn.setTooltip("Rolls, strumming, audio input, tuning, MPE and aftertouch");
            playBtn.onClick = [this]()
            {
                juce::CallOutBox::launchAsynchronously(std::make_unique<PlayPanel>(processor), playBtn.getScreenBounds(), nullptr);
            };

            // Polyphony Selector
            addAndMakeVisible(polyBox);
            polyBox.setTooltip("How many notes can sound at once");
            polyBox.addItem("Mono", 1);
            polyBox.addItem("2 Voices", 2);
            polyBox.addItem("4 Voices", 4);
            polyBox.addItem("8 Voices", 8);
            polyBox.addItem("12 Voices", 12);
            polyBox.addItem("16 Voices", 16);
            polyBox.setSelectedId(16, juce::dontSendNotification);
            polyBox.onChange = [this]()
            {
                if (auto* param = processor.getAPVTS().getParameter("polyphony"))
                {
                    auto range = processor.getAPVTS().getParameterRange("polyphony");
                    param->setValueNotifyingHost(range.convertTo0to1(static_cast<float>(polyBox.getSelectedId())));
                }
            };

            processor.getPresetManager().addListener(this);
            updatePresetBoxes();

            startTimerHz(25);
        }

        ~HeaderBar() override
        {
            processor.getPresetManager().removeListener(this);
            stopTimer();
        }

        void presetChanged(const Preset& newPreset, int presetIndex) override
        {
            juce::ignoreUnused(newPreset);
            presetBox.setSelectedId(presetIndex + 1, juce::dontSendNotification);
        }

        void presetListUpdated() override
        {
            updatePresetBoxes();
        }

        void timerCallback() override
        {
            // Sync Undo/Redo button states
            undoBtn.setEnabled(processor.getUndoManager().canUndo());
            redoBtn.setEnabled(processor.getUndoManager().canRedo());

            // Sync Learn button state
            if (learnBtn.getToggleState() != processor.getMidiLearnManager().getLearnActive())
                learnBtn.setToggleState(processor.getMidiLearnManager().getLearnActive(), juce::dontSendNotification);

            // Sync polyphony if changed via host automation
            const int poly = static_cast<int>(*processor.getAPVTS().getRawParameterValue("polyphony"));
            if (polyBox.getSelectedId() != poly)
                polyBox.setSelectedId(poly, juce::dontSendNotification);

            repaint();
        }

        void paint(juce::Graphics& g) override
        {
            auto bounds = getLocalBounds().toFloat();

            // Background banner
            g.setColour(CustomLookAndFeel::bgPanel);
            g.fillRect(bounds);

            g.setColour(CustomLookAndFeel::borderSubtle);
            g.drawLine(0.0f, bounds.getBottom(), bounds.getRight(), bounds.getBottom(), 1.0f);

            // Glowing TopModel Brand Emblem
            g.setFont(juce::FontOptions(22.0f).withStyle("Bold"));
            g.setColour(CustomLookAndFeel::accentAmber);
            g.drawText("TOPMODEL", 18, 12, 150, 24, juce::Justification::centredLeft, false);

            g.setFont(juce::FontOptions(9.0f).withStyle("Bold"));
            g.setColour(CustomLookAndFeel::accentCyan);
            g.drawText("PHYSICAL MODELLING BY MTYAS", 19, 36, 320, 12, juce::Justification::centredLeft, false);

            // Draw Master Peak Meters next to Master Slider
            auto meterArea = juce::Rectangle<float>(bounds.getRight() - 24.0f, 14.0f, 8.0f, bounds.getHeight() - 28.0f);
            g.setColour(CustomLookAndFeel::bgDark);
            g.fillRoundedRectangle(meterArea, 2.0f);

            const float pL = processor.getMeterLevelL();
            const float pR = processor.getMeterLevelR();
            const float maxP = std::clamp(std::max(pL, pR), 0.0f, 1.0f);
            const float fillH = meterArea.getHeight() * maxP;

            auto fillRect = meterArea.removeFromBottom(fillH);
            g.setColour(maxP > 0.95f ? juce::Colours::red : (maxP > 0.75f ? CustomLookAndFeel::accentAmber : CustomLookAndFeel::accentCyan));
            g.fillRoundedRectangle(fillRect, 2.0f);

            // Polyphony label
            g.setFont(juce::FontOptions(10.0f).withStyle("Bold"));
            g.setColour(CustomLookAndFeel::textDimmed);
            g.drawText("VOICES", polyBox.getX(), polyBox.getY() - 14, polyBox.getWidth(), 12, juce::Justification::centred, false);
        }

        void resized() override
        {
            auto area = getLocalBounds().reduced(8, 4);

            // Left: Title branding takes 225px
            area.removeFromLeft(getWidth() < 1200 ? 175 : 225);

            // Master volume on far right
            auto rightArea = area.removeFromRight(85);
            masterSlider.setBounds(rightArea.removeFromLeft(60).expanded(0, 2));

            // Polyphony box
            auto polyArea = area.removeFromRight(95);
            polyBox.setBounds(polyArea.withSizeKeepingCentre(88, 26));

            // Undo / Redo buttons
            auto undoArea = area.removeFromRight(144);
            undoBtn.setBounds(undoArea.removeFromLeft(48).withSizeKeepingCentre(44, 26));
            redoBtn.setBounds(undoArea.removeFromLeft(48).withSizeKeepingCentre(44, 26));
            abBtn.setBounds(undoArea.removeFromLeft(40).withSizeKeepingCentre(36, 26));

            playBtn.setBounds(area.removeFromRight(64).withSizeKeepingCentre(58, 26));

            // MIDI Learn toggle button
            auto learnArea = area.removeFromRight(95);
            learnBtn.setBounds(learnArea.withSizeKeepingCentre(88, 26));

            // Generous spacing before preset controls
            area.removeFromLeft(12);
            area.removeFromRight(12);

            // Preset Bar in center - well spaced out and fully readable
            auto presetArea = area.reduced(4, 6);
            const int listWidth = juce::jlimit(120, 320, presetArea.getWidth() - 116);
            presetArea = presetArea.withSizeKeepingCentre(std::min(presetArea.getWidth(), listWidth + 116), 26);
            prevBtn.setBounds(presetArea.removeFromLeft(24));
            presetArea.removeFromLeft(4);
            presetBox.setBounds(presetArea.removeFromLeft(listWidth));
            presetArea.removeFromLeft(4);
            nextBtn.setBounds(presetArea.removeFromLeft(24));
            presetArea.removeFromLeft(8);
            saveBtn.setBounds(presetArea.removeFromLeft(52));
        }

    private:
        void updatePresetBoxes()
        {
            auto& pm = processor.getPresetManager();
            presetBox.clear(juce::dontSendNotification);
            const auto& all = pm.getAllPresets();
            for (const auto& category : pm.getCategories())
            {
                bool first = true;
                for (size_t i = 0; i < all.size(); ++i)
                    if (all[i].category == category)
                    {
                        if (std::exchange(first, false))
                            presetBox.addSectionHeading(category);
                        presetBox.addItem(all[i].name, static_cast<int>(i) + 1);
                    }
            }
            presetBox.setSelectedId(pm.getCurrentPresetIndex() + 1, juce::dontSendNotification);
        }

        void promptSavePreset()
        {
            auto& pm = processor.getPresetManager();
            const auto* current = pm.getCurrentPreset();
            const bool own = pm.isOwn(pm.getCurrentPresetIndex());
            PresetBox::askToSave(*this, current != nullptr ? juce::String(current->name) : "My sound", pm.getOwnCategories(), own ? juce::String(current->category) : juce::String(),
                                 [this](const juce::String& name, const juce::String&)
                                 {
                                     const auto& all = processor.getPresetManager().getAllPresets();
                                     return std::any_of(all.begin(), all.end(), [&](const Preset& p) { return name == juce::String(p.name); });
                                 },
                                 [this](const juce::String& name, const juce::String& category)
                                 {
                                     if (!processor.getPresetManager().saveUserPreset(name.toStdString(), category.toStdString()))
                                         juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Could not save the preset", "Check that the presets folder can be written to.");
                                 });
        }

        PluginProcessor& processor;

        PresetBox presetBox { "TopModel" };
        juce::TextButton prevBtn;
        juce::TextButton nextBtn;
        juce::TextButton saveBtn;

        juce::TextButton undoBtn;
        ABButton abBtn { processor.getABCompare() };
        juce::TextButton redoBtn;
        juce::TextButton learnBtn, playBtn;

        juce::ComboBox polyBox;
        CustomRotarySlider masterSlider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> masterAttach;
    };
}
