#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>

namespace ModelKeys
{
    /** How a control's value is written and read, and what it does in one sentence. */
    struct ControlInfo
    {
        enum class Unit { Percent, Seconds, Milliseconds, Semitones, Hertz, Decibels, Echo, Wow };

        /** The Rate knob means something else to some effects. */
        enum class Effect { Other, Delay, WowFlutter };

        static Unit unitOf(const juce::String& id, Effect effect = Effect::Other)
        {
            if (id == "decayTime") return Unit::Seconds;
            if (id == "pitchDropDecay" || id == "particleScatter") return Unit::Milliseconds;
            if (id == "pitchDropAmount") return Unit::Semitones;
            if (id == "chorusRate") return effect == Effect::Delay ? Unit::Echo : (effect == Effect::WowFlutter ? Unit::Wow : Unit::Hertz);
            if (id == "flutterRate") return Unit::Hertz;
            if (id == "masterGain" || id == "preampLevel") return Unit::Decibels;
            return Unit::Percent;
        }

        static juce::String text(double v, Unit unit)
        {
            const auto num = [](double x, int decimals)
            {
                const auto s = decimals == 0 ? juce::String(juce::roundToInt(x)) : juce::String(x, decimals);
                return s.containsAnyOf("123456789") ? s : s.trimCharactersAtStart("-"); // never "-0.0"
            };
            switch (unit)
            {
                case Unit::Percent:      return num(v * 100.0, 0) + " %";
                case Unit::Seconds:      return num(v, 2) + " s";
                case Unit::Milliseconds: return num(v, v < 10.0 ? 1 : 0) + " ms";
                case Unit::Semitones:    return num(v, 1) + " st";
                case Unit::Hertz:        return num(v, 2) + " Hz";
                case Unit::Echo:         return num(40.0 + v / 12.0 * 760.0, 0) + " ms"; // as in ChorusTremolo::delayAt
                case Unit::Wow:          return num(0.4 + 0.6 * v, 2) + " Hz";           // as in ChorusTremolo::wowRateAt
                case Unit::Decibels:     return v < 0.0005 ? juce::String("Off") : num(20.0 * std::log10(v), 1) + " dB";
            }
            return {};
        }

        static double value(const juce::String& t, Unit unit)
        {
            const double v = t.retainCharacters("-0123456789.").getDoubleValue();
            switch (unit)
            {
                case Unit::Percent:      return v / 100.0;
                case Unit::Seconds:      return t.containsIgnoreCase("ms") ? v / 1000.0 : v;
                case Unit::Milliseconds: return t.containsIgnoreCase("s") && !t.containsIgnoreCase("ms") ? v * 1000.0 : v;
                case Unit::Echo:         return (v - 40.0) / 760.0 * 12.0;
                case Unit::Wow:          return (v - 0.4) / 0.6;
                case Unit::Decibels:     return t.containsIgnoreCase("off") ? 0.0 : std::pow(10.0, v / 20.0);
                case Unit::Semitones:
                case Unit::Hertz:        break;
            }
            return v;
        }

        static juce::String help(const juce::String& id)
        {
            static const std::map<juce::String, juce::String> texts {
                { "hardness", "How hard the thing that touches the string is: soft felt to bare wood or metal. Above 70% you also hear it hit" },
                { "contactPos", "Where it is struck, plucked or bowed. You can also drag the orange tool in the picture at the top" },
                { "stiffness", "How suddenly the pick lets go" },
                { "strikeClick", "The knock of the tool itself at the start of the note" },
                { "bowSpeed", "How fast the bow is drawn" },
                { "bowForce", "How hard the bow presses" },
                { "rosinGrit", "How much the bow hair grips and rasps" },
                { "particleDensity", "How many grains hit the string" },
                { "particleScatter", "How long the grains keep falling" },
                { "decayTime", "How long the note rings" },
                { "brightness", "How strong the high partials are" },
                { "inharmonicity", "Pushes the partials away from a harmonic series: towards piano wire, then bells" },
                { "damperRelease", "What is left ringing when you let go of the key" },
                { "beatingBloom", "Two slightly different vibrations that swell and beat against each other" },
                { "materialBalance", "What it is made of, and how fast that swallows the high partials" },
                { "pitchDropAmount", "How far the pitch falls after a hard stroke" },
                { "pitchDropDecay", "How long that fall takes" },
                { "morph", "Turns this resonator into the one in the Morph list, also while a note rings" },
                { "prepAmount", "How big the object on the string is" },
                { "prepPos", "Where the object sits. You can also drag it in the picture at the top" },
                { "bodySize", "Bigger bodies sound deeper" },
                { "bodyResonance", "How strongly the body rings" },
                { "bodyMix", "From the bare string to the sound of the body" },
                { "pickupPos", "Where the pickup or microphone is. You can also drag it in the picture at the top" },
                { "pickupDrive", "How hard the pickup is driven: a bark on loud notes" },
                { "pickupTone", "From dark to bright" },
                { "preampDrive", "Overdrive of the preamp" },
                { "preampTone", "Low-pass filter of the preamp" },
                { "preampLevel", "Loudness after the preamp" },
                { "chorusRate", "Speed of the effect; for Tape Delay the time between echoes; for Wow & Flutter the speed of the slow wow" },
                { "chorusDepth", "Depth of the effect; for Tape Delay how often it repeats; for Wow & Flutter how far the slow wow goes" },
                { "modChance", "Chance: every turn a little faster or slower, wider or narrower than the last. For Tape Delay, how unsteadily the tape runs" },
                { "flutterDepth", "How strong the quick trembling of the tape is" },
                { "flutterRate", "How quick that trembling is" },
                { "chorusMix", "How much of the effect you hear" },
                { "reverbSize", "Size of the space, and with it how long it rings" },
                { "reverbDamp", "How fast the space swallows the high notes" },
                { "reverbMix", "How much of the space you hear" },
                { "masterGain", "Output volume" }
            };
            const auto it = texts.find(id);
            return it != texts.end() ? it->second : juce::String();
        }
    };
}
