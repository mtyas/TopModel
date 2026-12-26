#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "../UI/Controls/ControlInfo.h"
#include <cmath>
#include <iostream>
#include <memory>
#include <vector>

/** Switches between A and B with random settings, and opens the window on some of them. Returns the number of failures */
template <typename Processor>
int testABCompare(const juce::String& ignoredName = {})
{
    const juce::ScopedJuceInitialiser_GUI init;
    int failures = 0;
    const auto check = [&](bool passed, const char* what)
    {
        if (!passed)
        {
            std::cout << "  A/B: " << what << " - FAILED" << std::endl;
            ++failures;
        }
    };
    juce::Random random(5);
    const auto scramble = [&](Processor& p)
    {
        for (auto* q : p.getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(q))
                r->setValueNotifyingHost(r->convertTo0to1(r->convertFrom0to1(random.nextFloat())));
    };
    const auto values = [](Processor& p)
    {
        std::vector<float> v;
        for (auto* q : p.getParameters())
            v.push_back(q->getValue());
        return v;
    };

    auto owned = std::make_unique<Processor>();
    auto& p = *owned;
    p.prepareToPlay(48000.0, 256);
    const auto same = [&](const std::vector<float>& a, const std::vector<float>& b)
    {
        for (size_t i = 0; i < a.size(); ++i)
            if (std::abs(a[i] - b[i]) > 0.002f && (ignoredName.isEmpty() || !p.getParameters()[(int) i]->getName(64).contains(ignoredName)))
                return false;
        return true;
    };

    auto& ab = p.getABCompare();
    scramble(p);
    const auto a = values(p);
    ab.toggle();
    check(ab.isB() && same(values(p), a), "B starts as a copy of A");
    scramble(p);
    const auto b = values(p);
    ab.toggle();
    check(!ab.isB() && same(values(p), a) && !same(a, b), "A comes back");
    ab.toggle();
    check(ab.isB() && same(values(p), b), "B comes back");
    ab.copyToOther();
    ab.toggle();
    check(same(values(p), b), "B was copied to A");

    juce::MemoryBlock project;
    p.getStateInformation(project);
    ab.toggle();
    p.setStateInformation(project.getData(), (int) project.getSize());
    check(!ab.isB(), "a project opens on A");

    for (int i = 0; i < 4; ++i)
    {
        scramble(p);
        std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditorIfNeeded());
        check(editor != nullptr && editor->getWidth() > 0, "the window opens on random settings");
        scramble(p);
        p.editorBeingDeleted(editor.get());
    }

    // The window keeps its size with the project
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditorIfNeeded());
        editor->setSize(1500, 900);
        juce::MemoryBlock saved;
        p.getStateInformation(saved);
        editor->setSize(1200, 800);
        p.editorBeingDeleted(editor.get());
        editor.reset();
        p.setStateInformation(saved.getData(), (int) saved.getSize());
        editor.reset(p.createEditorIfNeeded());
        check(editor->getWidth() == 1500 && editor->getHeight() == 900, "the window size comes back with the project");
        p.editorBeingDeleted(editor.get());
    }

    // What a knob shows can be typed back in
    for (auto* param : p.getParameters())
    {
        const auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(param);
        if (ranged == nullptr || dynamic_cast<const juce::AudioParameterFloat*>(ranged) == nullptr) continue;
        const auto id = ranged->getParameterID();
        for (const auto effect : { ModelKeys::ControlInfo::Effect::Other, ModelKeys::ControlInfo::Effect::Delay, ModelKeys::ControlInfo::Effect::WowFlutter })
            for (const float at : { 0.0f, 0.37f, 1.0f })
            {
                const auto unit = ModelKeys::ControlInfo::unitOf(id, effect);
                const auto text = ModelKeys::ControlInfo::text(ranged->convertFrom0to1(at), unit);
                const auto again = ModelKeys::ControlInfo::text(ModelKeys::ControlInfo::value(text, unit), unit);
                check(text == again, ("typing " + text + " into " + id + " gave " + again).toRawUTF8());
            }
    }
    return failures;
}
