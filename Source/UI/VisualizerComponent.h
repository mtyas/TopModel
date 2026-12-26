#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "CustomLookAndFeel.h"
#include "../PluginProcessor.h"
#include <array>

namespace ModelKeys
{
    class VisualizerComponent : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        VisualizerComponent(PluginProcessor& p);
        ~VisualizerComponent() override;

        void paint(juce::Graphics& g) override;
        void resized() override;

        void mouseDown(const juce::MouseEvent& e) override;
        void mouseDrag(const juce::MouseEvent& e) override;
        void mouseUp(const juce::MouseEvent& e) override;
        void mouseMove(const juce::MouseEvent& e) override;
        void mouseExit(const juce::MouseEvent& e) override;
        void mouseDoubleClick(const juce::MouseEvent& e) override;

    private:
        void timerCallback() override;

        PluginProcessor& processor;
        float animPhase = 0.0f;
        float bowDrawPhase = 0.0f;
        float impactAnim = 0.0f;
        bool lastVoiceActive = false;
        std::array<float, 8> smoothedAmps { 0.0f };
        float smoothedEnergy = 0.0f;

        // What can be moved along the string, and what moving it up and down turns
        enum class Part { None, Exciter, Pickup, Object };
        Part partAt(juce::Point<float> position) const;
        std::pair<juce::String, juce::String> parametersOf(Part part) const;
        float where(Part part) const;
        juce::Rectangle<float> plot() const;
        juce::String describe(Part part) const;

        Part hovered = Part::None, dragged = Part::None;
        std::unique_ptr<juce::ParameterAttachment> along, across;
        juce::Point<float> lastPosition;
        float alongValue = 0.0f, acrossValue = 0.0f;
    };
}
