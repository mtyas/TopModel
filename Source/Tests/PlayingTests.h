#pragma once
#include "../PluginProcessor.h"
#include <functional>
#include <iostream>

// Re-striking, dampers and pedals, rolls, strumming, MPE, tuning, the audio input and saved MIDI maps
struct PlayingTests
{
    static constexpr double rate = 44100.0;
    static constexpr int block = 256;
    int passed = 0, total = 0;

    void check(bool ok, const juce::String& what, const juce::String& numbers = {})
    {
        ++total;
        passed += ok ? 1 : 0;
        (ok ? std::cout : std::cerr) << (ok ? "  ✓ " : "  ✗ ") << what << (numbers.isEmpty() ? "" : " (" + numbers + ")") << std::endl;
    }

    struct Player
    {
        explicit Player(bool withInput = false)
        {
            if (withInput)
            {
                auto layout = p.getBusesLayout();
                layout.inputBuses.getReference(0) = juce::AudioChannelSet::stereo();
                p.setBusesLayout(layout);
            }
            p.prepareToPlay(rate, block);
            set("bodyType", 0); set("chorusMix", 0); set("reverbMix", 0); set("preampDrive", 0); // the string alone
            set("beatingBloom", 0); set("inharmonicity", 0); set("pitchDropAmount", 0); set("decayTime", 4); set("damperRelease", 0.3f);
        }
        void set(const char* id, float value)
        {
            auto* param = p.getAPVTS().getParameter(id);
            jassert(param != nullptr);
            param->setValueNotifyingHost(param->convertTo0to1(value));
        }
        // Events are given in seconds from now
        void at(double seconds, const juce::MidiMessage& m) { events.addEvent(m, static_cast<int>(seconds * rate)); }
        std::vector<float> play(double seconds, const std::function<float(int)>& in = {})
        {
            std::vector<float> out;
            const int n = static_cast<int>(seconds * rate);
            juce::AudioBuffer<float> buffer(2, block);
            for (int start = 0; start < n; start += block)
            {
                juce::MidiBuffer midi;
                midi.addEvents(events, start, block, -start);
                for (int i = 0; i < block; ++i)
                    for (int ch = 0; ch < 2; ++ch)
                        buffer.setSample(ch, i, in ? in(start + i) : 0.0f);
                p.processBlock(buffer, midi);
                out.insert(out.end(), buffer.getReadPointer(0), buffer.getReadPointer(0) + block);
            }
            events.clear();
            return out;
        }
        int sounding() const
        {
            int n = 0;
            for (const auto& v : const_cast<ModelKeys::PluginProcessor&>(p).getVoiceManager().getVoices()) n += v.isActive() ? 1 : 0;
            return n;
        }
        ModelKeys::PluginProcessor p;
        juce::MidiBuffer events;
    };

    static float level(const std::vector<float>& x, double from, double to)
    {
        double sum = 0.0;
        const auto a = static_cast<size_t>(from * rate), b = std::min(x.size(), static_cast<size_t>(to * rate));
        for (size_t i = a; i < b; ++i) sum += x[i] * x[i];
        return static_cast<float>(std::sqrt(sum / static_cast<double>(std::max<size_t>(1, b - a))));
    }

    // Strength of one frequency
    static float tone(const std::vector<float>& x, double hz, double from, double to)
    {
        double re = 0.0, im = 0.0;
        const auto a = static_cast<size_t>(from * rate), b = std::min(x.size(), static_cast<size_t>(to * rate));
        for (size_t i = a; i < b; ++i)
        {
            const double t = static_cast<double>(i - a), w = 0.5 - 0.5 * std::cos(2.0 * juce::MathConstants<double>::pi * t / static_cast<double>(b - a));
            re += w * x[i] * std::cos(2.0 * juce::MathConstants<double>::pi * hz * t / rate);
            im += w * x[i] * std::sin(2.0 * juce::MathConstants<double>::pi * hz * t / rate);
        }
        return static_cast<float>(std::sqrt(re * re + im * im) / static_cast<double>(b - a));
    }

    static double pitchNear(const std::vector<float>& x, double hz, double from, double to)
    {
        double best = 0.0;
        float bestLevel = -1.0f;
        for (double cents = -80.0; cents <= 80.0; cents += 2.0)
            if (const float l = tone(x, hz * std::exp2(cents / 1200.0), from, to); l > bestLevel) { bestLevel = l; best = cents; }
        return best;
    }

    static juce::String db(float a, float b) { return juce::String(20.0f * std::log10(std::max(a, 1.0e-9f) / std::max(b, 1.0e-9f)), 1) + " dB"; }
    using M = juce::MidiMessage;

    void run()
    {
        std::cout << "\n[PLAYING] Re-strikes, pedals, rolls, strumming, MPE, tuning, audio input..." << std::endl;
        {
            Player a;
            for (int i = 0; i < 6; ++i) { a.at(i * 0.15, M::noteOn(1, 60, 0.8f)); a.at(i * 0.15 + 0.1, M::noteOff(1, 60, 0.5f)); }
            const auto x = a.play(1.0);
            check(a.sounding() <= 1, "a key has one string, however often it is struck", juce::String(a.sounding()) + " sounding");
            float jump = 0.0f, usual = 0.0f;
            // Around the second stroke: no step bigger than the string's own movement
            const auto s = static_cast<size_t>(0.15 * rate);
            for (size_t i = s - 400; i < s - 1; ++i) usual = std::max(usual, std::abs(x[i + 1] - x[i]));
            for (size_t i = s - 1; i < s + 3; ++i) jump = std::max(jump, std::abs(x[i + 1] - x[i]));
            check(jump < usual * 2.0f + 0.002f, "the re-strike starts without a click", juce::String(jump, 4) + " against " + juce::String(usual, 4));
        }
        {
            auto after = [](int pedal, float releaseVelocity)
            {
                Player a;
                a.at(0.0, M::controllerEvent(1, 64, pedal));
                a.at(0.01, M::noteOn(1, 48, 0.8f));
                a.at(0.4, M::noteOff(1, 48, releaseVelocity));
                const auto x = a.play(1.3);
                return level(x, 0.9, 1.2);
            };
            const float up = after(0, 0.5f), half = after(42, 0.5f), down = after(127, 0.5f), low = after(15, 0.5f);
            check(down > half * 2.0f && half > up * 3.0f, "a half pedal damps partly", "against full pedal: half " + db(half, down) + ", none " + db(up, down));
            check(std::abs(low - up) < up * 0.01f + 1.0e-7f, "a pedal at rest does nothing");
            const float quick = after(0, 0.95f), slow = after(0, 0.1f), none = after(0, 0.0f);
            check(quick < up && slow > up * 1.05f && std::abs(none - up) < up * 0.01f + 1.0e-7f, "how fast a key is let go sets how hard it is damped", "quick " + db(quick, up) + ", slow " + db(slow, up));
        }
        {
            auto caught = [](bool pedal)
            {
                Player a;
                a.at(0.0, M::noteOn(1, 40, 0.9f));
                a.at(0.3, M::noteOff(1, 40, 0.5f));
                if (pedal) a.at(0.36, M::controllerEvent(1, 64, 127));
                return level(a.play(1.2), 0.9, 1.1);
            };
            check(caught(true) > caught(false) * 5.0f, "the pedal catches a string that still rings", db(caught(true), caught(false)));
        }
        {
            Player a;
            a.at(0.0, M::noteOn(1, 48, 0.8f));
            a.at(0.1, M::controllerEvent(1, 66, 127));
            a.at(0.2, M::noteOn(1, 60, 0.8f));
            a.at(0.3, M::noteOff(1, 48, 0.5f)); a.at(0.3, M::noteOff(1, 60, 0.5f));
            const auto x = a.play(1.5);
            const float kept = tone(x, 130.81, 1.0, 1.4), damped = tone(x, 261.63 * 3, 1.0, 1.4);
            a.at(0.0, M::controllerEvent(1, 66, 0));
            const auto y = a.play(1.5);
            check(kept > damped * 20.0f && level(y, 1.2, 1.4) < level(x, 1.2, 1.4) * 0.1f, "the middle pedal holds only the keys that were down");
            Player soft, hard;
            soft.at(0.0, M::controllerEvent(1, 67, 127));
            for (auto* p : { &soft, &hard }) p->at(0.01, M::noteOn(1, 60, 0.8f));
            const auto s = soft.play(0.5), h = hard.play(0.5);
            check(level(s, 0.0, 0.4) < level(h, 0.0, 0.4) * 0.9f, "the soft pedal is softer", db(level(s, 0.0, 0.4), level(h, 0.0, 0.4)));
        }
        {
            Player a;
            a.set("rollRate", 8.0f); a.set("decayTime", 0.15f);
            a.at(0.0, M::noteOn(1, 72, 0.8f));
            a.at(1.5, M::noteOff(1, 72, 0.5f));
            const auto x = a.play(2.5);
            int strokes = 0;
            bool wasLow = true;
            for (double t = 0.0; t < 1.5; t += 0.01)
            {
                const float now = level(x, t, t + 0.01), before = t > 0.0 ? level(x, t - 0.01, t) : 0.0f;
                if (wasLow && now > before * 1.3f + 0.0005f) { ++strokes; wasLow = false; }
                else if (now < before) wasLow = true;
            }
            check(strokes >= 11 && strokes <= 13 && level(x, 2.2, 2.4) < 0.001f, "a held key rolls and stops when let go", juce::String(strokes) + " strokes in 1.5 s at 8 a second");
        }
        {
            Player a;
            a.set("strumTime", 60.0f);
            const int notes[] = { 48, 55, 64 };
            for (int n : notes) { a.at(0.0, M::noteOn(1, n, 0.8f)); a.at(0.04, M::noteOff(1, n, 0.5f)); }
            const auto x = a.play(1.0);
            // When each string starts, to the nearest block
            Player held;
            held.set("strumTime", 60.0f);
            for (int n : notes) held.at(0.0, M::noteOn(1, n, 0.8f));
            double starts[3] {};
            int seen = 0;
            for (int i = 0; i < 60 && seen < 3; ++i)
            {
                held.play(block / rate);
                while (seen < std::min(3, held.sounding())) starts[seen++] = i * block / rate;
            }
            check(seen == 3 && std::abs(starts[1] - starts[0] - 0.06) < 0.008 && std::abs(starts[2] - starts[1] - 0.06) < 0.008, "a chord is strummed evenly",
                  juce::String(starts[1] - starts[0], 3) + " s, " + juce::String(starts[2] - starts[1], 3) + " s");
            check(level(x, 0.8, 1.0) < level(x, 0.0, 0.3) * 0.05f, "strummed notes that were let go early end too");
        }
        {
            Player a;
            a.set("mpe", 1.0f); a.set("mpeBend", 48.0f);
            a.at(0.0, M::noteOn(2, 60, 0.8f)); a.at(0.0, M::noteOn(3, 67, 0.8f));
            a.at(0.05, M::pitchWheel(2, 8192 + 8192 * 4 / 48)); // one key up a major third
            const auto x = a.play(1.0);
            const double e = 440.0 * std::exp2((64 - 69) / 12.0), g = 440.0 * std::exp2((67 - 69) / 12.0), c = 440.0 * std::exp2((60 - 69) / 12.0);
            check(tone(x, e, 0.4, 0.9) > tone(x, c, 0.4, 0.9) * 10.0f && tone(x, g, 0.4, 0.9) > tone(x, c, 0.4, 0.9) * 10.0f && std::abs(pitchNear(x, e, 0.4, 0.9)) < 5.0,
                  "MPE bends one key and leaves the other");
            auto bowed = [](float pressure)
            {
                Player b;
                b.set("mpe", 1.0f); b.set("exciterType", 2.0f);
                b.at(0.0, M::noteOn(2, 55, 0.6f));
                b.at(0.01, M::channelPressureChange(2, static_cast<int>(pressure * 127.0f)));
                return level(b.play(1.0), 0.5, 1.0);
            };
            check(bowed(1.0f) > bowed(0.0f) * 1.2f, "pressure leans on the bow", db(bowed(1.0f), bowed(0.0f)));
        }
        {
            Player a;
            a.p.getTuning().setScale(NoteTuning::getEqualScale(19), "19 equal steps");
            a.at(0.0, M::noteOn(1, 70, 0.8f));
            const auto x = a.play(1.0);
            const double expected = 440.0 * std::exp2(1.0 / 19.0);
            check(std::abs(pitchNear(x, expected, 0.3, 0.9)) < 5.0, "notes follow the tuning", juce::String(pitchNear(x, expected, 0.3, 0.9)) + " cents off");

            auto& learn = a.p.getMidiLearnManager();
            learn.assignCC(33, "brightness");
            juce::MemoryBlock state;
            a.p.getStateInformation(state);
            learn.clearCC(33);
            Player b;
            const bool unknown = b.p.getMidiLearnManager().getCCForParameter("brightness") != 33;
            b.p.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
            check(unknown && b.p.getMidiLearnManager().getCCForParameter("brightness") == 33 && b.p.getTuning().getName() == "19 equal steps", "MIDI map and tuning are saved in the project");
            Player c;
            check(c.p.getMidiLearnManager().getCCForParameter("brightness") != 33, "opening a project doesn't change the map of new instances");
        }
        {
            auto shaken = [](double hz, float mode, float level01)
            {
                Player a(true);
                a.set("inputMode", mode);
                a.at(0.0, M::noteOn(1, 57, 0.8f)); // 220 Hz
                return a.play(3.0, [=](int i) { return level01 * std::sin(static_cast<float>(2.0 * juce::MathConstants<double>::pi * hz * i / rate)); });
            };
            const auto onPitch = shaken(220.0, 2.0f, 0.3f), offPitch = shaken(207.0, 2.0f, 0.3f), off = shaken(220.0, 0.0f, 0.3f), struck = shaken(220.0, 0.0f, 0.0f), quiet = shaken(220.0, 2.0f, 0.0f);
            const float a = level(onPitch, 2.0, 3.0), reference = level(struck, 0.1, 0.4);
            float peak = 0.0f;
            for (float v : onPitch) peak = std::max(peak, std::abs(v));
            check(a > level(offPitch, 2.0, 3.0) * 6.0f, "sound at a string's pitch makes it sing, other sound hardly", "off pitch " + db(level(offPitch, 2.0, 3.0), a));
            check(a > reference * 0.3f && a < reference * 6.0f && peak < 0.97f, "about as loud as a struck note", db(a, reference) + ", peak " + juce::String(peak, 2));
            check(off == struck && level(quiet, 0.0, 3.0) < 1.0e-6f, "nothing leaks when the input is off, and nothing sounds without input");
            const auto loud = shaken(220.0, 1.0f, 1.0f);
            float worst = 0.0f;
            for (size_t i = 1; i < loud.size(); ++i) worst = std::max(worst, std::abs(loud[i] - loud[i - 1]));
            check(worst < 0.5f, "a loud input doesn't make the string jump", juce::String(worst, 3));
        }
        runShapes();
    }

    void runShapes()
    {
        std::cout << "\n[SHAPES] Morphing and prepared strings..." << std::endl;
        using Set = std::initializer_list<std::pair<const char*, float>>;
        auto note = [](Set values, double seconds = 1.5, int key = 57)
        {
            Player a;
            for (const auto& [id, value] : values) a.set(id, value);
            a.at(0.0, M::noteOn(1, key, 0.8f));
            return a.play(seconds);
        };
        auto difference = [](const std::vector<float>& x, const std::vector<float>& y)
        {
            float d = 0.0f;
            for (size_t i = 0; i < std::min(x.size(), y.size()); ++i) d = std::max(d, std::abs(x[i] - y[i]));
            return d;
        };
        const auto string = note({}), plate = note({ { "resonatorType", 4 } });
        check(difference(string, note({ { "morphTo", 0 } })) == 0.0f, "a string morphing to a string is that string");
        check(difference(string, note({ { "morphTo", 4 } })) < 0.002f, "at 0 % nothing changes", juce::String(difference(string, note({ { "morphTo", 4 } })), 5));
        {
            // Not sample by sample: the string's stretch moves in small steps, and rounding decides when
            const auto morphed = note({ { "morphTo", 4 }, { "morph", 1 } });
            float worst = 0.0f;
            const auto compare = [&](float a, float b) { worst = std::max(worst, std::abs(20.0f * std::log10(a / b))); };
            for (double from : { 0.0, 0.3, 0.6, 0.9 }) compare(level(morphed, from, from + 0.3), level(plate, from, from + 0.3));
            for (int i = 0; i < 4; ++i)
            {
                const double hz = 220.0 * ModelKeys::ModalProfiles::PlateRatios[i] * (1.0 - (i > 0 ? 0.5 * 0.25 * i : 0.0));
                compare(tone(morphed, hz, 0.02, 0.3), tone(plate, hz, 0.02, 0.3));
            }
            check(worst < 0.5f, "at 100 % it is the other shape", "within " + juce::String(worst, 3) + " dB");
        }
        {
            // The second partial: 2.0 on the string, somewhere else on the bar, and in between halfway
            const auto half = note({ { "morphTo", 2 }, { "morph", 0.5f } });
            const double bar = ModelKeys::ModalProfiles::FreeBarRatios[1] * (1.0 - 0.5 * 0.15), middle = 220.0 * std::sqrt(2.0 * bar);
            const float at = tone(half, middle, 0.02, 0.3), aside = std::max(tone(half, 440.0, 0.02, 0.3), tone(half, 220.0 * bar, 0.02, 0.3));
            check(at > aside * 2.0f, "halfway, the partials are halfway", juce::String(middle, 0) + " Hz, " + db(at, aside) + " over both ends");
        }
        {
            Player a;
            a.set("morphTo", 6);
            a.at(0.0, M::noteOn(1, 57, 0.8f));
            const auto before = a.play(0.5);
            a.set("morph", 1);
            const auto after = a.play(0.5);
            float usual = 0.0f, worst = std::abs(after[0] - before.back());
            for (size_t i = before.size() - 4000; i < before.size(); ++i) usual = std::max(usual, std::abs(before[i] - before[i - 1]));
            for (size_t i = 1; i < 4000; ++i) worst = std::max(worst, std::abs(after[i] - after[i - 1]));
            check(worst < usual * 3.0f && level(after, 0.1, 0.4) > 0.0005f, "turning the knob moves a sounding note without a click", juce::String(worst, 4) + " against " + juce::String(usual, 4));
            a.at(0.0, M::noteOff(1, 57, 0.5f));
            const auto off = a.play(1.0);
            check(level(off, 0.7, 1.0) < level(after, 0.1, 0.4) * 0.2f, "its damper still works", db(level(off, 0.7, 1.0), level(after, 0.1, 0.4)));
        }
        {
            const auto rubber = note({ { "prepObject", 1 }, { "prepAmount", 0.8f } }), bolt = note({ { "prepObject", 2 } }), screw = note({ { "prepObject", 3 } });
            const auto paper = note({ { "prepObject", 4 }, { "prepAmount", 0.8f } });
            check(level(rubber, 0.8, 1.2) < level(string, 0.8, 1.2) * 0.3f, "rubber mutes", db(level(rubber, 0.8, 1.2), level(string, 0.8, 1.2)));
            const float share = std::pow(std::sin(3.14159265f * 0.14f), 2.0f) * 0.5f;
            const double lower = -600.0 * std::log2(1.0 + 1.2 * share), higher = 600.0 * std::log2(1.0 + 0.8 * share);
            check(std::abs(pitchNear(bolt, 220.0 * std::exp2(lower / 1200.0), 0.2, 1.2)) < 6.0 && std::abs(pitchNear(screw, 220.0 * std::exp2(higher / 1200.0), 0.2, 1.2)) < 6.0,
                  "a bolt lowers the note, a screw raises it", juce::String(lower, 0) + " and +" + juce::String(higher, 0) + " cents");
            // The buzz is noise between the partials
            auto between = [this_ = this](const std::vector<float>& x) { juce::ignoreUnused(this_); float s = 0.0f; for (double f = 2310.0; f < 5000.0; f += 220.0) s += tone(x, f, 0.1, 0.5); return s; };
            check(between(paper) > between(string) * 4.0f, "paper buzzes", db(between(paper), between(string)));
        }
        {
            float loudest = 0.0f;
            bool finite = true;
            for (int from = 0; from < 7; ++from)
                for (int object = 0; object < 5; ++object)
                {
                    Player a;
                    a.set("resonatorType", static_cast<float>(from)); a.set("morphTo", static_cast<float>((from + 1 + object) % 7)); a.set("morph", 0.5f);
                    a.set("prepObject", static_cast<float>(object)); a.set("prepAmount", 1); a.set("prepPos", 0.5f); a.set("decayTime", 12);
                    for (int k : { 24, 48, 60, 108 }) a.at(0.0, M::noteOn(1, k, 1.0f));
                    const auto x = a.play(0.6);
                    for (float v : x) { finite = finite && std::isfinite(v); loudest = std::max(loudest, std::abs(v)); }
                }
            check(finite && loudest <= 0.985f, "all shapes with all objects stay in range", "peak " + juce::String(loudest, 2));
        }
        {
            Player a, b;
            juce::MemoryBlock state;
            a.p.getStateInformation(state);
            // A project from before these controls
            auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
            for (int i = xml->getNumChildElements(); --i >= 0;)
                if (auto* e = xml->getChildElement(i); e->getStringAttribute("id").startsWith("morph") || e->getStringAttribute("id").startsWith("prep"))
                    xml->removeChildElement(e, true);
            juce::AudioProcessor::copyXmlToBinary(*xml, state);
            b.set("morph", 0.7f); b.set("prepObject", 2);
            b.p.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
            check(*b.p.getAPVTS().getRawParameterValue("morph") == 0.0f && *b.p.getAPVTS().getRawParameterValue("prepObject") == 0.0f, "older projects open without morph or objects");
        }
    }
};
