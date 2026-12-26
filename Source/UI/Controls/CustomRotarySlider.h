#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../../Midi/MidiLearnManager.h"
#include "../CustomLookAndFeel.h"
#include "ControlInfo.h"

namespace ModelKeys
{
    /** A dial with its name and value. Drag to turn it (Shift: finely), double-click for the default,
        click the value to type one, right-click for the rest. */
    class CustomRotarySlider : public juce::Slider
    {
    public:
        CustomRotarySlider(const juce::String& paramId, const juce::String& labelText, MidiLearnManager& midiLearn)
            : parameterId(paramId), label(labelText), midiManager(midiLearn)
        {
            setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            setName(paramId);
            setTitle(labelText);
            setHelpText(ControlInfo::help(paramId));
            setTooltip(ControlInfo::help(paramId));
            setRepaintsOnMouseActivity(true);
        }

        ~CustomRotarySlider() override = default;

        const juce::String& getParameterId() const noexcept { return parameterId; }
        const juce::String& getLabelText() const noexcept { return label; }
        void setLabelText(const juce::String& newLabel) { label = newLabel; setTitle(newLabel); repaint(); }

        void setAccent(juce::Colour c) { setColour(juce::Slider::rotarySliderFillColourId, c); }

        void setEffect(ControlInfo::Effect e) { if (effect != e) { effect = e; repaint(); } }

        /** While something else decides the value: shows `text` instead, and doesn't turn. Empty: back to normal. */
        void setDecidedElsewhere(const juce::String& text)
        {
            if (text == decided) return;
            decided = text;
            setEnabled(decided.isEmpty());
            setAlpha(decided.isEmpty() ? 1.0f : 0.55f);
            repaint();
        }

        juce::String getTextFromValue(double v) override { return ControlInfo::text(v, ControlInfo::unitOf(parameterId, effect)); }
        double getValueFromText(const juce::String& t) override { return ControlInfo::value(t, ControlInfo::unitOf(parameterId, effect)); }

        void paint(juce::Graphics& g) override
        {
            const auto dial = dialArea();
            const auto range = getRotaryParameters();
            getLookAndFeel().drawRotarySlider(g, dial.getX(), dial.getY(), dial.getWidth(), dial.getHeight(),
                                              static_cast<float>(valueToProportionOfLength(getValue())),
                                              range.startAngleRadians, range.endAngleRadians, *this);

            g.setFont(juce::FontOptions(11.0f).withStyle("Bold"));
            g.setColour(isMouseOverOrDragging() ? CustomLookAndFeel::textBright : CustomLookAndFeel::textDimmed);
            g.drawFittedText(label, getLocalBounds().withTop(dial.getBottom()).withHeight(textHeight), juce::Justification::centred, 1, 0.75f);

            const auto valueBox = valueArea();
            if (valueBox.contains(getMouseXYRelative()) && isMouseOver())
            {
                g.setColour(CustomLookAndFeel::bgCard.brighter(0.1f));
                g.fillRoundedRectangle(valueBox.toFloat().withSizeKeepingCentre(static_cast<float>(std::min(64, valueBox.getWidth())), static_cast<float>(textHeight)), 3.0f);
            }
            g.setFont(juce::FontOptions(12.0f));
            g.setColour(CustomLookAndFeel::textBright);
            g.drawFittedText(decided.isEmpty() ? getTextFromValue(getValue()) : decided, valueBox, juce::Justification::centred, 1, 0.8f);

            // Draw MIDI CC badge if mapped
            const int cc = midiManager.getCCForParameter(parameterId.toStdString());
            if (cc >= 0)
            {
                const auto badgeArea = juce::Rectangle<int>(2, dial.getY(), 30, 13);
                g.setColour(CustomLookAndFeel::bgCard);
                g.fillRoundedRectangle(badgeArea.toFloat(), 3.0f);
                g.setColour(CustomLookAndFeel::accentAmber);
                g.drawRoundedRectangle(badgeArea.toFloat(), 3.0f, 1.0f);
                g.setFont(juce::FontOptions(9.0f));
                g.drawFittedText("CC" + juce::String(cc), badgeArea, juce::Justification::centred, 1);
            }

            // Draw glowing border if active learn target
            if (midiManager.getLearnActive() && midiManager.getTargetParameter() == parameterId.toStdString())
            {
                g.setColour(CustomLookAndFeel::accentCyan);
                g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), 4.0f, 1.8f);
            }
        }

        void mouseMove(const juce::MouseEvent& e) override
        {
            juce::Slider::mouseMove(e);
            const bool onValue = valueArea().contains(e.getPosition());
            setMouseCursor(onValue ? juce::MouseCursor::IBeamCursor : juce::MouseCursor::NormalCursor);
            repaint();
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            typing = false;
            if (e.mods.isPopupMenu())
            {
                showContextMenu();
                return;
            }

            if (midiManager.getLearnActive())
            {
                midiManager.setTargetParameter(parameterId.toStdString());
                repaint();
                return;
            }

            typing = valueArea().contains(e.getPosition()); // unless this turns out to be a drag

            setMouseDragSensitivity(e.mods.isShiftDown() ? 1500 : 220);
            juce::Slider::mouseDown(e);
        }

        void mouseDrag(const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu()) return;
            if (e.mouseWasDraggedSinceMouseDown()) typing = false;
            juce::Slider::mouseDrag(e);
        }
        void mouseUp(const juce::MouseEvent& e) override
        {
            juce::Slider::mouseUp(e);
            if (typing && !e.mods.isPopupMenu()) typeValue();
        }
        void mouseDoubleClick(const juce::MouseEvent& e) override { if (!valueArea().contains(e.getPosition())) juce::Slider::mouseDoubleClick(e); }

    private:
        static constexpr int textHeight = 14;

        // The dial, its name and its value stay together, however tall the space is
        juce::Rectangle<int> dialArea() const
        {
            const auto r = getLocalBounds();
            const int size = std::max(12, std::min({ r.getWidth(), r.getHeight() - 2 * textHeight, 84 }));
            return { r.getCentreX() - size / 2, (r.getHeight() - size - 2 * textHeight) / 2, size, size };
        }
        juce::Rectangle<int> valueArea() const { return getLocalBounds().withTop(dialArea().getBottom() + textHeight).withHeight(textHeight); }

        void typeValue()
        {
            editor = std::make_unique<juce::TextEditor>();
            editor->setJustification(juce::Justification::centred);
            editor->setFont(juce::FontOptions(12.0f));
            editor->setBorder({ 0, 0, 0, 0 });
            editor->setIndents(2, 0);
            editor->setColour(juce::TextEditor::backgroundColourId, CustomLookAndFeel::bgDark);
            editor->setColour(juce::TextEditor::textColourId, CustomLookAndFeel::textBright);
            editor->setColour(juce::TextEditor::focusedOutlineColourId, CustomLookAndFeel::accentAmber);
            editor->setText(getTextFromValue(getValue()), false);
            addAndMakeVisible(*editor);
            editor->setBounds(valueArea().withSizeKeepingCentre(std::min(72, getWidth()), textHeight + 3).constrainedWithin(getLocalBounds()));
            const auto finish = [safe = juce::Component::SafePointer<CustomRotarySlider>(this)](bool use)
            {
                if (safe == nullptr || safe->editor == nullptr) return;
                const auto t = safe->editor->getText();
                if (use && t.containsAnyOf("0123456789fF"))
                {
                    juce::Slider::ScopedDragNotification gesture(*safe);
                    safe->setValue(safe->getValueFromText(t), juce::sendNotificationSync);
                }
                // The editor is still running this function
                juce::MessageManager::callAsync([safe] { if (safe != nullptr) safe->editor.reset(); });
            };
            editor->onReturnKey = [finish] { finish(true); };
            editor->onFocusLost = [finish] { finish(true); };
            editor->onEscapeKey = [finish] { finish(false); };
            editor->selectAll();
            editor->grabKeyboardFocus();
        }

        void showContextMenu()
        {
            juce::PopupMenu menu;
            const int cc = midiManager.getCCForParameter(parameterId.toStdString());

            menu.addSectionHeader(label);
            menu.addItem(3, "Reset to " + getTextFromValue(getDoubleClickReturnValue()));
            menu.addItem(4, "Type a value...");
            menu.addSeparator();
            menu.addItem(1, "MIDI learn: then move a knob on your keyboard");
            if (cc >= 0)
            {
                menu.addItem(2, "Clear MIDI CC " + juce::String(cc));
            }

            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this),
                [safe = juce::Component::SafePointer<CustomRotarySlider>(this)](int result)
                {
                    if (safe == nullptr) return;
                    auto& s = *safe;
                    if (result == 1)
                    {
                        s.midiManager.setTargetParameter(s.parameterId.toStdString());
                        s.midiManager.setLearnActive(true);
                    }
                    else if (result == 2)
                    {
                        s.midiManager.clearParameter(s.parameterId.toStdString());
                    }
                    else if (result == 3)
                    {
                        juce::Slider::ScopedDragNotification gesture(s);
                        s.setValue(s.getDoubleClickReturnValue(), juce::sendNotificationSync);
                    }
                    else if (result == 4)
                    {
                        s.typeValue();
                    }
                    s.repaint();
                });
        }

        juce::String parameterId;
        juce::String label;
        MidiLearnManager& midiManager;
        std::unique_ptr<juce::TextEditor> editor;
        bool typing = false;
        ControlInfo::Effect effect = ControlInfo::Effect::Other;
        juce::String decided;
    };
}
