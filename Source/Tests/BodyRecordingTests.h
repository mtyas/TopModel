#pragma once
#include <atomic>
#include <thread>

#include "../PluginProcessor.h"

/** The body as a recording: reading files, sound, knobs, saving, undo. check(bool, String) */
template <typename Check>
void testBodyRecording(Check&& check)
{
    using ModelKeys::BodyRecording;
    const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("bodyRecording", "");
    folder.createDirectory();
    const auto write = [&](const juce::String& name, const juce::AudioBuffer<float>& audio, double rate)
    {
        const auto file = folder.getChildFile(name);
        juce::WavAudioFormat wav;
        auto stream = file.createOutputStream();
        std::unique_ptr<juce::AudioFormatWriter> writer(wav.createWriterFor(stream.get(), rate, static_cast<unsigned int>(audio.getNumChannels()), 24, {}, 0));
        if (writer != nullptr)
        {
            stream.release();
            writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples());
        }
        return file;
    };
    // A ring at 200 Hz, a tenth of a second after the start of the file
    const auto ring = [](double rate, double seconds)
    {
        juce::AudioBuffer<float> audio(1, static_cast<int>(rate * seconds));
        audio.clear();
        for (int i = static_cast<int>(rate * 0.1), n = 0; i < audio.getNumSamples(); ++i, ++n)
            audio.setSample(0, i, 0.4f * static_cast<float>(std::cos(juce::MathConstants<double>::twoPi * 200.0 * n / rate) * std::exp(-n / (rate * 0.15))));
        return audio;
    };
    const auto file = write("tap.wav", ring(44100.0, 1.0), 44100.0);

    juce::String error;
    const auto data = BodyRecording::fromFile(file, error);
    check(data.isNotEmpty() && error.isEmpty(), "a WAV file becomes " + juce::String(data.length() / 1024) + " KB of text");
    juce::AudioBuffer<float> quiet(2, 1000);
    quiet.clear();
    check(BodyRecording::fromFile(write("silent.wav", quiet, 48000.0), error).isEmpty() && error.contains("silent"), "a silent file is refused");
    folder.getChildFile("text.wav").replaceWithText("not audio");
    check(BodyRecording::fromFile(folder.getChildFile("text.wav"), error).isEmpty() && error.contains("can't be read"), "a broken file is refused");
    const auto longData = BodyRecording::fromFile(write("long.wav", ring(48000.0, 12.0), 48000.0), error);
    check(longData.isNotEmpty() && longData.length() < 400 * 1024, "a long file is cut: " + juce::String(longData.length() / 1024) + " KB");

    // What an impulse becomes. The engine loads in the background, so prepare last
    const auto respond = [&](const juce::String& text, double rate, float size, float resonance, float mix)
    {
        BodyRecording body;
        body.setShape(size, resonance);
        body.setData(text);
        body.prepare(rate, 512);
        std::vector<float> out;
        for (int b = 0; b < 100; ++b)
        {
            std::vector<float> in(512, 0.0f), l(512, 0.0f), r(512, 0.0f);
            if (b == 4) in[0] = 1.0f; // the mix has settled by then
            body.process(in.data(), in.data(), l.data(), r.data(), 512, mix);
            if (b >= 4) out.insert(out.end(), l.begin(), l.end());
        }
        return out;
    };
    const auto pitch = [](const std::vector<float>& x, double rate)
    {
        double best = 0.0, at = 0.0;
        for (double f = 60.0; f < 600.0; f += 2.0)
        {
            double re = 0.0, im = 0.0;
            for (size_t i = 0; i < 12000; ++i)
            {
                re += x[i] * std::cos(juce::MathConstants<double>::twoPi * f * static_cast<double>(i) / rate);
                im += x[i] * std::sin(juce::MathConstants<double>::twoPi * f * static_cast<double>(i) / rate);
            }
            if (re * re + im * im > best) { best = re * re + im * im; at = f; }
        }
        return at;
    };
    const auto energy = [](const std::vector<float>& x, size_t from) { double e = 0.0; for (size_t i = from; i < x.size(); ++i) e += x[i] * x[i]; return e; };

    const auto normal = respond(data, 48000.0, 1.0f, 1.0f, 1.0f);
    const auto at96 = respond(data, 96000.0, 1.0f, 1.0f, 1.0f);
    const auto large = respond(data, 48000.0, 2.0f, 1.0f, 1.0f);
    const auto damped = respond(data, 48000.0, 1.0f, 0.3f, 1.0f);
    check(std::abs(pitch(normal, 48000.0) - 200.0) <= 4.0 && std::abs(pitch(at96, 96000.0) - 200.0) <= 6.0, "rings at its own pitch at 48 and 96 kHz: " + juce::String(pitch(normal, 48000.0)) + ", " + juce::String(pitch(at96, 96000.0)) + " Hz");
    check(std::abs(pitch(large, 48000.0) - 100.0) <= 4.0, "twice the size, an octave lower: " + juce::String(pitch(large, 48000.0)) + " Hz");
    check(energy(damped, 4800) < 0.05 * energy(normal, 4800), "less resonance rings shorter");
    check(std::abs(energy(normal, 0) - 1.0) < 0.15 && std::abs(energy(damped, 0) - 1.0) < 0.15, "loudness stays: " + juce::String(energy(normal, 0), 2) + ", " + juce::String(energy(damped, 0), 2));
    const auto start = std::distance(normal.begin(), std::find_if(normal.begin(), normal.end(), [](float v) { return std::abs(v) > 0.002f; }));
    check(start < 48, "no delay: it starts after " + juce::String(static_cast<int>(start)) + " samples");
    const auto half = respond(data, 48000.0, 1.0f, 1.0f, 0.0f);
    check(std::abs(half[0] - 1.0f) < 1.0e-4f && energy(half, 1) < 1.0e-6, "mix at zero leaves the strings alone");

    // In the plugin
    const juce::ScopedJuceInitialiser_GUI gui;
    auto plugin = std::make_unique<ModelKeys::PluginProcessor>();
    const auto render = [](ModelKeys::PluginProcessor& p)
    {
        p.prepareToPlay(48000.0, 256);
        std::vector<float> out;
        juce::AudioBuffer<float> audio(2, 256);
        for (int b = 0; b < 100; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 0);
            if (b == 50) midi.addEvent(juce::MidiMessage::noteOn(1, 64, 0.8f), 100); // splits a block
            audio.clear();
            p.processBlock(audio, midi);
            out.insert(out.end(), audio.getReadPointer(0), audio.getReadPointer(0) + 256);
        }
        p.releaseResources();
        return out;
    };
    const auto difference = [](const std::vector<float>& a, const std::vector<float>& b)
    {
        double d = 0.0, e = 1.0e-12;
        for (size_t i = 0; i < a.size(); ++i) { d += (a[i] - b[i]) * (a[i] - b[i]); e += a[i] * a[i]; }
        return std::sqrt(d / e);
    };
    const auto modelled = render(*plugin);
    plugin->setBodyRecording(data, "tap");
    const auto recorded = render(*plugin);
    bool sane = true;
    for (float v : recorded) sane = sane && std::isfinite(v) && std::abs(v) <= 1.0f;
    check(sane && difference(modelled, recorded) > 0.2, "the plugin sounds different with it: " + juce::String(difference(modelled, recorded), 2));

    juce::MemoryBlock state;
    plugin->getStateInformation(state);
    auto other = std::make_unique<ModelKeys::PluginProcessor>();
    other->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    check(other->getBodyRecordingName() == "tap" && difference(recorded, render(*other)) < 0.02, "a project brings it back");

    plugin->getUndoManager().undo();
    check(plugin->getBodyRecordingName().isEmpty() && difference(modelled, render(*plugin)) < 0.02, "undo removes it");
    plugin->getUndoManager().redo();
    check(plugin->getBodyRecordingName() == "tap" && plugin->getVoiceManager().getBodyRecording().isActive(), "redo brings it back");

    auto& presets = plugin->getPresetManager();
    check(presets.saveUserPreset("Body recording test", "User"), "preset saved");
    presets.selectPreset(presets.getCurrentPresetIndex() == 0 ? 1 : 0);
    check(plugin->getBodyRecordingName().isEmpty() && !plugin->getVoiceManager().getBodyRecording().isActive(), "a factory preset has its own body");
    presets.selectPresetByName("Body recording test");
    check(plugin->getBodyRecordingName() == "tap" && plugin->getVoiceManager().getBodyRecording().isActive(), "a user preset brings it back");
    presets.deleteUserPreset("Body recording test");

    // While it plays: switching must not click or stop the sound
    plugin->prepareToPlay(48000.0, 256);
    float jump = 0.0f, last = 0.0f;
    for (int b = 0; b < 200; ++b)
    {
        juce::AudioBuffer<float> audio(2, 256);
        audio.clear();
        juce::MidiBuffer midi;
        if (b == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 48, 0.6f), 0);
        if (b == 60) plugin->setBodyRecording({}, {});
        if (b == 120) plugin->setBodyRecording(data, "tap");
        plugin->processBlock(audio, midi);
        for (int i = 0; i < 256; ++i)
        {
            const float v = audio.getSample(0, i);
            if (b > 30) jump = juce::jmax(jump, std::abs(v - last));
            last = v;
        }
    }
    check(jump < 0.12f, "switching while a note sounds makes no click (largest step " + juce::String(jump, 3) + ")");
    folder.deleteRecursively();
}

/** The knobs of the body turn (in the window's thread) while the audio thread plays through it */
template <typename Check>
void testBodyRecordingWhilePlaying(Check&& check)
{
    ModelKeys::BodyRecording body;
    juce::AudioBuffer<float> hit(1, 400);
    for (int i = 0; i < 400; ++i)
        hit.setSample(0, i, std::exp(-0.02f * static_cast<float>(i)) * std::sin(0.3f * static_cast<float>(i)));
    const auto data = ModelKeys::BodyRecording::encode(hit, 48000.0);

    bool finite = true;
    float loudest = 0.0f;
    for (int round = 0; round < 4; ++round)
    {
        body.prepare(48000.0, 64);
        body.setData(data);
        std::atomic<bool> stop { false };
        std::thread audio([&]
        {
            juce::AudioBuffer<float> dry(2, 64), wet(2, 64);
            while (!stop)
            {
                dry.clear();
                dry.setSample(0, 0, 0.5f);
                wet.clear();
                body.process(dry.getReadPointer(0), dry.getReadPointer(1), wet.getWritePointer(0), wet.getWritePointer(1), 64, 1.0f);
                finite = finite && std::isfinite(wet.getMagnitude(0, 64));
                loudest = juce::jmax(loudest, wet.getMagnitude(0, 64));
            }
        });
        const auto until = juce::Time::getMillisecondCounter() + 250;
        for (int i = 0; juce::Time::getMillisecondCounter() < until; ++i)
            body.setShape(0.8f + 0.01f * static_cast<float>(i % 40), 0.5f);
        stop = true;
        audio.join();
    }
    check(finite && loudest > 0.01f && loudest < 4.0f, "A recorded body can be reshaped while it plays");
}
