#pragma once

#include "Voice.h"
#include "BodyModel.h"
#include "BodyRecording.h"
#include "FX/ChorusTremolo.h"
#include "FX/PreampDrive.h"
#include "FX/PlateReverb.h"
#include "PhysicalConstants.h"
#include <array>
#include <vector>
#include <algorithm>

namespace ModelKeys
{
    class VoiceManager
    {
    public:
        VoiceManager() = default;

        void prepare(double sampleRate, int samplesPerBlock)
        {
            fs = sampleRate > 0.0 ? sampleRate : 44100.0;
            uint32_t seed = 0x1A2B3C4Du;
            for (auto& v : voices)
            {
                v.setNoteSeed(seed += 0x6D2B79F5u);
                v.prepare(fs);
            }

            bodyL.prepare(fs);
            bodyR.prepare(fs);
            bodyRecording.prepare(fs, samplesPerBlock);
            for (auto& d : dry)
                d.assign(static_cast<size_t>(std::max(1, samplesPerBlock)), 0.0f);
            chorusTremolo.prepare(fs);
            preamp.prepare(fs);
            reverb.prepare(fs);

            reset();
        }

        void reset()
        {
            sustainPedalDown = false;
            softPedalDown = false;
            pedalLift = 0.0f;
            channelPressure = 0.0f;
            numPending = 0;
            strumDelay = 0;
            samplesSinceNoteOn = 1 << 30;
            noteBends.fill(0.0f);
            rollCounters.fill(0);
            autoOffs.fill(0);
            leftHand.fill(false);
            for (auto& v : voices)
                v.reset();

            bodyL.reset();
            bodyR.reset();
            bodyRecording.reset();
            chorusTremolo.reset();
            preamp.reset();
            reverb.reset();

            pitchBendSemitones = 0.0f;
            smoothPolyScale = 1.0f;
        }

        void setPolyphony(int maxVoices)
        {
            const int newLimit = std::clamp(maxVoices, 1, MAX_VOICES);
            // Voices above the limit are no longer rendered or released, so silence them now;
            // otherwise they would come back as stuck notes when the limit is raised again
            for (int i = newLimit; i < polyphonyLimit; ++i)
                voices[i].reset();
            polyphonyLimit = newLimit;
        }

        void setPitchBend(float semitones)
        {
            pitchBendSemitones = semitones;
            for (int i = 0; i < polyphonyLimit; ++i)
                if (voices[i].isActive())
                    updateBend(i);
        }

        // MPE: the bend, pressure or slide of one key
        void setNoteExpression(int channel, float bendSemitones, float pressure)
        {
            for (int i = 0; i < polyphonyLimit; ++i)
                if (voices[i].isActive() && voices[i].getChannel() == channel)
                {
                    // A released string keeps ringing at its pitch while the finger moves on
                    if (voices[i].isReleasing()) continue;
                    noteBends[i] = bendSemitones;
                    updateBend(i);
                    voices[i].setPressure(pressure);
                }
        }

        // Aftertouch without MPE; note -1 means every key
        void setPressure(int note, float pressure)
        {
            if (note < 0) channelPressure = pressure;
            for (int i = 0; i < polyphonyLimit; ++i)
                if (voices[i].isActive() && (note < 0 || voices[i].getMidiNote() == note))
                    voices[i].setPressure(pressure);
        }

        void setSoftPedal(bool down) noexcept { softPedalDown = down; }

        void setSostenutoPedal(bool down, float damperFactor = 0.35f)
        {
            for (int i = 0; i < polyphonyLimit; ++i)
            {
                auto& v = voices[i];
                if (!v.isActive()) continue;
                if (down)
                    v.setSostenuto(!v.isReleasing() && !v.isHeldByPedal());
                else if (v.isSostenuto())
                {
                    v.setSostenuto(false);
                    if (v.isHeldByPedal() && !sustainPedalDown)
                    {
                        v.setHeldByPedal(false);
                        v.noteOff(0.5f, damperFactor, 1.0f - pedalLift);
                    }
                }
            }
        }

        // strokesPerSecond 0: one stroke per key. strumSeconds spreads the notes of a chord.
        void configurePlaying(float strokesPerSecond, float strumSeconds) noexcept
        {
            rollPeriod = strokesPerSecond > 0.0f ? std::max(1, static_cast<int>(fs / strokesPerSecond)) : 0;
            strumStep = static_cast<int>(strumSeconds * fs);
        }

        // A string drives itself from this signal while its key is down (null: no input)
        void setInput(const float* mono, float level) noexcept { input = mono; inputLevel = level; }

        void setModWheel(float mw)
        {
            modWheel = std::clamp(mw, 0.0f, 1.0f);
            for (int i = 0; i < polyphonyLimit; ++i)
            {
                voices[i].setModWheel(modWheel);
            }
        }

        void noteOn(int note, float velocity,
                    ExciterType excType, float hardness, float contactPos, float stiffness,
                    float bowSpeed, float bowForce,
                    float strikeClick, float rosinGrit,
                    float particleDensity, float particleScatter,
                    ResonatorType resType, float decayTime, float brightness, float inharmonicity,
                    float pickupPos,
                    float pitchDropAmount, float pitchDropDecay,
                    float beatingBloom, float materialBalance,
                    PickupType pkType, float pickupDrive, float pickupTone)
        {
            NoteSettings settings { excType, hardness, contactPos, stiffness, bowSpeed, bowForce,
                                    strikeClick, rosinGrit, particleDensity, particleScatter,
                                    resType, decayTime, brightness, inharmonicity, pickupPos,
                                    pitchDropAmount, pitchDropDecay, beatingBloom, materialBalance,
                                    pkType, pickupDrive, pickupTone };
            noteOn(note, velocity, settings);
        }

        // Moves the notes that are sounding too
        void setMorph(float amount) noexcept
        {
            for (auto& v : voices)
                if (v.isActive())
                    v.setMorph(amount);
        }

        void noteOn(int note, float velocity, const NoteSettings& settings, const NotePlay& play = {})
        {
            // Strum: keys pressed together sound one after the other
            const bool together = samplesSinceNoteOn < static_cast<int64_t>(0.03 * fs);
            strumDelay = (strumStep > 0 && together) ? strumDelay + strumStep : 0;
            strumDelay = std::max(0, strumDelay - (together ? static_cast<int>(samplesSinceNoteOn) : 0));
            samplesSinceNoteOn = 0;
            if (strumDelay > 0 && numPending < static_cast<int>(pending.size()))
                pending[static_cast<size_t>(numPending++)] = { note, velocity, settings, play, strumDelay, strumDelay, -1, 0.5f, 0.35f };
            else
                startNote(note, velocity, settings, play);
        }

    private:
        void startNote(int note, float velocity, NoteSettings settings, NotePlay play)
        {
            if (softPedalDown)
            {
                // Una corda: fewer strings and softer felt. Soft felt also stays on the string longer,
                // which pushes it harder, so the strike has to be much lighter to come out quieter.
                velocity *= 0.55f;
                settings.hardness *= 0.8f;
                settings.strikeClick *= 0.6f;
            }
            if (play.channel == 0)
                play.pressure = std::max(play.pressure, channelPressure);
            const float bendFactor = std::pow(2.0f, (pitchBendSemitones + play.noteBend) / 12.0f);

            int bestIdx = -1;

            // 0. A key has only one string: strike it again if it still sounds
            for (int i = 0; i < polyphonyLimit; ++i)
            {
                if (voices[i].isActive() && voices[i].getMidiNote() == note && voices[i].getChannel() == play.channel)
                {
                    bestIdx = i;
                    break;
                }
            }

            // 1. Look for an inactive voice within limit
            for (int i = 0; bestIdx == -1 && i < polyphonyLimit; ++i)
            {
                if (!voices[i].isActive())
                    bestIdx = i;
            }

            // 2. If all active, find releasing voice with lowest energy
            if (bestIdx == -1)
            {
                float lowestEnergy = 1e9f;
                for (int i = 0; i < polyphonyLimit; ++i)
                {
                    if (voices[i].isReleasing() && voices[i].getEnergy() < lowestEnergy)
                    {
                        lowestEnergy = voices[i].getEnergy();
                        bestIdx = i;
                    }
                }
            }

            // 3. If pedal is down, steal a voice held only by the pedal with lowest energy
            if (bestIdx == -1 && sustainPedalDown)
            {
                float lowestPedalEnergy = 1e9f;
                for (int i = 0; i < polyphonyLimit; ++i)
                {
                    if (voices[i].isHeldByPedal() && voices[i].getEnergy() < lowestPedalEnergy)
                    {
                        lowestPedalEnergy = voices[i].getEnergy();
                        bestIdx = i;
                    }
                }
            }

            // 4. If all sustaining by fingers, steal oldest voice
            if (bestIdx == -1)
            {
                uint64_t oldestAge = 0;
                for (int i = 0; i < polyphonyLimit; ++i)
                {
                    if (voices[i].getAge() > oldestAge)
                    {
                        oldestAge = voices[i].getAge();
                        bestIdx = i;
                    }
                }
            }

            if (bestIdx >= 0 && bestIdx < polyphonyLimit)
            {
                noteBends[bestIdx] = play.noteBend;
                rollCounters[bestIdx] = rollPeriod;
                autoOffs[bestIdx] = 0;
                voices[bestIdx].noteOn(note, velocity, settings, play, bendFactor, modWheel);
            }
        }

        void updateBend(int i)
        {
            voices[i].setPitchBendFactor(std::pow(2.0f, (pitchBendSemitones + noteBends[i]) / 12.0f));
        }

        // Strummed notes that are due, rolls, and strummed notes let go before they sounded
        void advancePlaying()
        {
            ++samplesSinceNoteOn;
            for (int p = 0; p < numPending;)
            {
                auto& n = pending[static_cast<size_t>(p)];
                if (--n.delay > 0) { ++p; continue; }
                const auto due = n;
                for (int q = p + 1; q < numPending; ++q)
                    pending[static_cast<size_t>(q - 1)] = pending[static_cast<size_t>(q)];
                --numPending;
                startNote(due.note, due.velocity, due.settings, due.play);
                if (due.heldFor >= 0)
                    for (int i = 0; i < polyphonyLimit; ++i)
                        if (voices[i].isActive() && voices[i].getMidiNote() == due.note && voices[i].getChannel() == due.play.channel)
                        {
                            autoOffs[i] = std::max(1, due.heldFor);
                            autoOffVelocity = due.releaseVelocity;
                            autoOffDamper = due.damper;
                        }
            }

            for (int i = 0; i < polyphonyLimit; ++i)
            {
                auto& v = voices[i];
                if (!v.isActive()) continue;
                if (autoOffs[i] > 0 && --autoOffs[i] == 0)
                    releaseVoice(i, autoOffVelocity, autoOffDamper);
                // A bow is already moving; everything else can be played as a roll
                if (rollPeriod > 0 && !v.isReleasing() && !v.isHeldByPedal() && v.getSettings().excType != ExciterType::Bow && --rollCounters[i] <= 0)
                {
                    // Two hands: every other stroke a little lighter and never quite on time
                    rollSeed = rollSeed * 1664525u + 1013904223u;
                    const float random = static_cast<float>(rollSeed >> 8) / 16777216.0f;
                    leftHand[i] = !leftHand[i];
                    rollCounters[i] = std::max(1, static_cast<int>(static_cast<float>(rollPeriod) * (0.96f + 0.08f * random)));
                    v.strikeAgain(std::clamp(v.getPlayedVelocity() * ((leftHand[i] ? 0.86f : 1.0f) - 0.08f * random), 0.02f, 1.0f));
                }
            }
        }

        void releaseVoice(int i, float releaseVelocity, float damperFactor)
        {
            if (sustainPedalDown || voices[i].isSostenuto())
                voices[i].setHeldByPedal(true);
            else
                voices[i].noteOff(releaseVelocity, damperFactor, 1.0f - pedalLift);
        }

    public:
        void noteOff(int note, float releaseVelocity = 0.5f, float damperFactor = 0.35f, int channel = 0)
        {
            // Not strummed yet: it will sound for as long as the key was down
            for (int p = 0; p < numPending; ++p)
            {
                auto& n = pending[static_cast<size_t>(p)];
                if (n.note == note && n.play.channel == channel && n.heldFor < 0)
                {
                    n.heldFor = std::max(1, n.fullDelay - n.delay);
                    n.releaseVelocity = releaseVelocity;
                    n.damper = damperFactor;
                    return;
                }
            }
            for (int i = 0; i < polyphonyLimit; ++i)
                if (voices[i].isActive() && voices[i].getMidiNote() == note && voices[i].getChannel() == channel && !voices[i].isReleasing())
                    releaseVoice(i, releaseVelocity, damperFactor);
        }

        void setSustainPedal(bool isDown, float damperFactor = 0.35f) { setSustainPedal(isDown ? 1.0f : 0.0f, damperFactor); }

        // Continuous pedals: from about a fifth of the way down the dampers start to lift, and halfway they are clear
        void setSustainPedal(float position, float damperFactor = 0.35f)
        {
            pedalLift = std::clamp((position - 0.18f) / 0.32f, 0.0f, 1.0f);
            const bool isDown = pedalLift >= 1.0f;
            // Strings that are still ringing after their key was let go feel the pedal too
            for (int i = 0; i < polyphonyLimit; ++i)
                voices[i].setDamper(1.0f - pedalLift);
            sustainPedalDown = isDown;
            if (!sustainPedalDown)
            {
                // Pedal released: release all voices that were held solely by the pedal
                for (int i = 0; i < polyphonyLimit; ++i)
                {
                    if (voices[i].isActive() && voices[i].isHeldByPedal() && !voices[i].isSostenuto())
                    {
                        voices[i].setHeldByPedal(false);
                        voices[i].noteOff(0.5f, damperFactor, 1.0f - pedalLift);
                    }
                }
            }
        }

        bool isSustainPedalDown() const noexcept { return sustainPedalDown; }

        void allNotesOff(float damperFactor = 0.2f)
        {
            sustainPedalDown = false;
            pedalLift = 0.0f;
            numPending = 0;
            for (auto& v : voices)
            {
                v.setHeldByPedal(false);
                v.setSostenuto(false);
                if (v.isActive())
                    v.noteOff(0.5f, damperFactor);
            }
        }

        // Configure Body & FX
        void configureBody(BodyType type, float size, float resonance, float mix)
        {
            currentBodyResonance = (type != BodyType::Off || bodyRecording.isActive()) ? resonance : 0.0f;
            currentBodyMix = mix;

            // When sustain pedal is held, acoustic grand piano dampers lift across all 88 strings,
            // creating an authentic sympathetic resonance soundboard bloom
            const float effRes = sustainPedalDown ? std::min(1.0f, resonance * 1.15f + 0.05f) : resonance;
            const float effMix = sustainPedalDown ? std::min(1.0f, mix * 1.08f) : mix;
            recordingMix = effMix;
            bodyL.configure(type, size, effRes, effMix);
            bodyR.configure(type, size, effRes, effMix);
        }

        void configurePreamp(PreampType type, float drive, float tone, float level, bool enabled = true)
        {
            preamp.configure(type, drive, tone, level, enabled);
        }

        void configurePreamp(float drive, float tone, float level, bool enabled = true)
        {
            preamp.configure(drive, tone, level, enabled);
        }

        void configureChorusTremolo(ChorusTremolo::Mode mode, float rate, float depth, float mix, bool enabled = true)
        {
            chorusTremolo.configure(mode, rate, depth, mix, enabled);
        }

        void configureChorusTremolo(ChorusTremolo::Mode mode, float rate, float depth, float mix, const ChorusTremolo::Motion& motion)
        {
            chorusTremolo.configure(mode, rate, depth, mix, motion);
        }

        void configureReverb(PlateReverb::Type type, float size, float damping, float mix, bool enabled = true)
        {
            reverb.configure(type, size, damping, mix, enabled);
        }

        void configureReverb(float size, float damping, float mix, bool enabled = true)
        {
            reverb.configure(size, damping, mix, enabled);
        }

        BodyRecording& getBodyRecording() noexcept { return bodyRecording; }

        // Render audio block
        void processBlock(float* leftOut, float* rightOut, int numSamples, float masterGain)
        {
            // Hosts may send more than they announced
            for (const int largest = static_cast<int>(dry[0].size()); numSamples > 0;)
            {
                const int n = std::min(numSamples, largest);
                if (n <= 0)
                    return;
                renderBlock(leftOut, rightOut, n, masterGain);
                leftOut += n;
                rightOut += n;
                numSamples -= n;
                if (input != nullptr)
                    input += n;
            }
        }

        int getActiveVoiceCount() const noexcept { return currentActiveVoiceCount; }
        const std::array<Voice, MAX_VOICES>& getVoices() const noexcept { return voices; }

    private:
        void renderBlock(float* leftOut, float* rightOut, int numSamples, float masterGain)
        {
            // Sympathetic bridge coupling factor: active notes mutually drive each other through the soundboard
            // Doubled when sustain pedal lifts all dampers across the acoustic soundboard
            const float baseCoupling = currentBodyResonance * currentBodyMix * 0.010f;
            const float effCoupling = sustainPedalDown ? (baseCoupling * 2.2f) : baseCoupling;

            for (int s = 0; s < numSamples; ++s)
            {
                advancePlaying();
                const float in = input != nullptr ? input[s] * inputLevel : 0.0f;

                // 1. Calculate aggregate bridge velocity from previous sample of active voices
                float aggregateBridgeVel = 0.0f;
                int activeCount = 0;

                for (int i = 0; i < polyphonyLimit; ++i)
                {
                    if (voices[i].isActive())
                    {
                        aggregateBridgeVel += voices[i].getContactVelocity();
                        activeCount++;
                    }
                }

                currentActiveVoiceCount = activeCount;

                float voiceSumL = 0.0f;
                float voiceSumR = 0.0f;

                for (int i = 0; i < polyphonyLimit; ++i)
                {
                    if (voices[i].isActive())
                    {
                        // Sympathetic force is the bridge energy from OTHER vibrating notes
                        const float otherNotesBridgeVel = aggregateBridgeVel - voices[i].getContactVelocity();
                        const float sympatheticForce = effCoupling * otherNotesBridgeVel;

                        const float vOut = voices[i].processSample(sympatheticForce, voices[i].isReleasing() ? 0.0f : in);
                        const int note = voices[i].getMidiNote();
                        // Authentic keyboard stereo spread: A0 (-0.35) -> C4 (0.0) -> C8 (+0.35)
                        const float pan = (note >= 0) ? std::clamp((note - 60) * (0.35f / 48.0f), -0.35f, 0.35f) : 0.0f;
                        voiceSumL += vOut * (1.0f - pan);
                        voiceSumR += vOut * (1.0f + pan);
                    }
                }

                // Polyphony headroom scale factor: preserves clear headroom when playing dense chords
                const float targetPolyScale = (activeCount > 1) ? (1.0f / std::sqrt(static_cast<float>(activeCount))) : 1.0f;
                // Slewed over ~35ms at 44.1kHz (alpha = 0.0015) to prevent instantaneous step jumps / clicks when voices finish releasing
                smoothPolyScale += 0.0015f * (targetPolyScale - smoothPolyScale);
                dry[0][static_cast<size_t>(s)] = voiceSumL * smoothPolyScale;
                dry[1][static_cast<size_t>(s)] = voiceSumR * smoothPolyScale;
            }

            // Pass summed voices through the body: the stereo acoustic resonator, or a recorded one
            const float* dryL = dry[0].data();
            const float* dryR = dry[1].data();
            if (!bodyRecording.isActive() || bodyRecording.getAmount() < 1.0f)
                for (int s = 0; s < numSamples; ++s)
                {
                    leftOut[s]  = bodyL.processSample(dryL[s]);
                    rightOut[s] = bodyR.processSample(dryR[s]);
                }
            else
                for (float* out : { leftOut, rightOut })
                    std::fill(out, out + numSamples, 0.0f);
            bodyRecording.process(dryL, dryR, leftOut, rightOut, numSamples, recordingMix);

            float check = 0.0f;
            for (int s = 0; s < numSamples; ++s)
            {
                float sampleL = leftOut[s];
                float sampleR = rightOut[s];

                // Preamp drive
                preamp.process(sampleL, sampleR);

                // Chorus / Tremolo
                chorusTremolo.process(sampleL, sampleR);

                // Plate Reverb
                reverb.process(sampleL, sampleR);

                // Master volume gain
                sampleL *= masterGain;
                sampleR *= masterGain;

                // Smooth musical soft-saturator (prevents harsh digital clipping or DAW automute)
                leftOut[s]  = softLimit(sampleL);
                rightOut[s] = softLimit(sampleR);
                check += sampleL * 0.0f + sampleR * 0.0f; // stays 0, unless something isn't a number any more
            }

            // Whatever went wrong must not silence the plugin until the project is loaded again
            if (!(check == 0.0f))
            {
                std::fill(leftOut, leftOut + numSamples, 0.0f);
                std::fill(rightOut, rightOut + numSamples, 0.0f);
                for (auto& v : voices)
                    v.reset();
                bodyL.reset();
                bodyR.reset();
                preamp.reset();
                chorusTremolo.reset();
                reverb.reset();
                numPending = 0;
            }
        }

        static inline float softLimit(float x)
        {
            // Mathematically C1-continuous soft limiter:
            // 1. Strictly linear f(x) = x for |x| <= 0.75 (zero distortion, derivative 1.0)
            // 2. Smooth hyperbolic saturation above 0.75 asymptotically leveling off to 0.98
            // 3. Matching value and first derivative at x = 0.75: zero jump discontinuity or buzzy glitch
            constexpr float T = 0.75f;
            constexpr float M = 0.98f;
            constexpr float range = M - T; // 0.23f

            const float absX = std::abs(x);
            if (absX <= T)
                return x;

            const float sign = (x >= 0.0f) ? 1.0f : -1.0f;
            return sign * (T + range * std::tanh((absX - T) / range));
        }

        double fs = 44100.0;
        int polyphonyLimit = 16;
        float pitchBendSemitones = 0.0f;
        float modWheel = 0.0f;
        int currentActiveVoiceCount = 0;
        bool sustainPedalDown = false, softPedalDown = false;
        float pedalLift = 0.0f;       // 0: dampers down, 1: fully lifted
        float channelPressure = 0.0f;

        struct PendingNote
        {
            int note = 0;
            float velocity = 0.0f;
            NoteSettings settings;
            NotePlay play;
            int delay = 0, fullDelay = 0;
            int heldFor = -1;         // samples the key was down, once it has been let go
            float releaseVelocity = 0.5f, damper = 0.35f;
        };
        std::array<PendingNote, MAX_VOICES> pending;
        int numPending = 0, strumStep = 0, strumDelay = 0, rollPeriod = 0;
        int64_t samplesSinceNoteOn = 1 << 30;
        std::array<float, MAX_VOICES> noteBends {};
        std::array<int, MAX_VOICES> rollCounters {}, autoOffs {};
        std::array<bool, MAX_VOICES> leftHand {};
        float autoOffVelocity = 0.5f, autoOffDamper = 0.35f;
        uint32_t rollSeed = 0x51ED270Bu;
        const float* input = nullptr;
        float inputLevel = 0.0f;

        float smoothPolyScale = 1.0f;
        float currentBodyResonance = 0.85f;
        float currentBodyMix = 0.85f;

        std::array<Voice, MAX_VOICES> voices;
        BodyModel bodyL;
        BodyModel bodyR;
        BodyRecording bodyRecording;
        std::array<std::vector<float>, 2> dry; // the strings before the body
        float recordingMix = 0.85f;
        PreampDrive preamp;
        ChorusTremolo chorusTremolo;
        PlateReverb reverb;
    };
}
