#pragma once

#include "ExciterModel.h"
#include "ResonatorModel.h"
#include "PickupModel.h"
#include "PhysicalConstants.h"
#include <cmath>

namespace ModelKeys
{
    // The sound of a note, as the knobs were when it was struck
    struct NoteSettings
    {
        ExciterType excType = ExciterType::Strike;
        float hardness = 0.5f, contactPos = 0.2f, stiffness = 0.5f, bowSpeed = 0.5f, bowForce = 0.5f;
        float strikeClick = 0.35f, rosinGrit = 0.35f, particleDensity = 0.6f, particleScatter = 25.0f;
        ResonatorType resType = ResonatorType::String;
        float decayTime = 3.0f, brightness = 0.65f, inharmonicity = 0.1f, pickupPos = 0.85f;
        float pitchDropAmount = 7.0f, pitchDropDecay = 60.0f, beatingBloom = 0.3f, materialBalance = 0.5f;
        PickupType pkType = PickupType::Electromagnetic;
        float pickupDrive = 0.3f, pickupTone = 0.6f;
        bool silentStrike = false;   // only the audio input drives the string
        ResonatorModel::Extras extras; // a second shape to morph to, and an object fixed to the string
    };

    // How a key was played, beyond its number and velocity
    struct NotePlay
    {
        float frequency = 0.0f;      // 0: equal temperament
        int channel = 0;             // MPE channel, or 0
        float noteBend = 0.0f;       // semitones, on top of the pitch wheel
        float pressure = 0.0f;
        float slide = 0.5f;          // moves the strike position
    };

    class Voice
    {
    public:
        Voice() = default;

        void prepare(double sampleRate)
        {
            fs = sampleRate > 0.0 ? sampleRate : 44100.0;
            exciter.prepare(fs);
            resonator.prepare(fs);
            pickup.prepare(fs);
            joinDecay = static_cast<float>(std::exp(-1.0 / (0.0015 * fs)));
            reset();
        }

        void reset()
        {
            active = false;
            releasing = false;
            heldByPedal = false;
            fadeGain = 1.0f;
            midiNote = -1;
            velocity = 0.0f;
            age = 0;
            releaseCounter = 0;
            contactVelocityFeedback = 0.0f;
            currentPitchBendFactor = 1.0f;
            noteDetuneRatio = 1.0f;
            modWheelAmount = 0.0f;
            vibPhase = 0.0f;
            driftPhase = 0.0f;
            sostenuto = false;
            pressure = 0.0f;
            frequency = 0.0f;
            noteAge = 0;
            joinOutput = false;
            joinOffset = lastOutput = 0.0f;
            exciter.reset();
            resonator.reset();
            pickup.reset();
        }

        void noteOn(int note, float vel, const NoteSettings& s, const NotePlay& play, float pitchBendFactor, float modWheel)
        {
            settings = s;
            channel = play.channel;
            frequency = play.frequency;
            sostenuto = false;
            setPressure(play.pressure);
            noteOn(note, vel, s.excType, s.hardness, std::clamp(s.contactPos + (play.slide - 0.5f) * 0.8f, 0.02f, 0.98f), s.stiffness,
                   s.bowSpeed, s.bowForce, s.strikeClick, s.rosinGrit, s.particleDensity, s.particleScatter,
                   s.resType, s.decayTime, s.brightness, s.inharmonicity, s.pickupPos,
                   s.pitchDropAmount, s.pitchDropDecay, s.beatingBloom, s.materialBalance,
                   s.pkType, s.pickupDrive, s.pickupTone, pitchBendFactor, modWheel);
        }

        // The next stroke of a roll on a key that is still held
        void strikeAgain(float vel)
        {
            const float bend = currentPitchBendFactor, wheel = modWheelAmount;
            const bool held = heldByPedal, wasSostenuto = sostenuto;
            const uint64_t realAge = noteAge;
            const float originalVelocity = playedVelocity;
            NotePlay play;
            play.frequency = frequency;
            play.channel = channel;
            play.pressure = pressure;
            noteOn(midiNote, vel, settings, play, bend, wheel);
            heldByPedal = held;
            sostenuto = wasSostenuto;
            noteAge = realAge;
            playedVelocity = originalVelocity;
        }

        void noteOn(int note, float vel,
                    ExciterType excType, float hardness, float contactPos, float stiffness,
                    float bowSpeed, float bowForce,
                    float strikeClick, float rosinGrit,
                    float particleDensity, float particleScatter,
                    ResonatorType resType, float decayTime, float brightness, float inharmonicity,
                    float pickupPos,
                    float pitchDropAmount, float pitchDropDecay,
                    float beatingBloom, float materialBalance,
                    PickupType pkType, float pickupDrive, float pickupTone,
                    float pitchBendFactor = 1.0f,
                    float modWheel = 0.0f)
        {
            const bool isRestrike = active && (midiNote == note) && (resonator.getTotalEnergy() > 0.0005f);
            if (isRestrike)
            {
                // Preserve vibrating string phase & energy on re-strike (precedent state handover)
                resonator.softRetrigger(0.35f);
            }
            else
            {
                resonator.reset();
                pickup.reset();
            }
            // The string may have been moving, here or as another note: join the two without a step
            joinOutput = active;

            // Felt compaction memory: rapid successive strikes (< 250ms) leave felt compacted,
            // producing more articulate, biting, punchy re-strikes
            float compactionBoost = 0.0f;
            if (age > 0 && age < static_cast<uint64_t>(0.25 * fs) && midiNote == note)
            {
                const float timeNorm = static_cast<float>(age) / static_cast<float>(0.25 * fs);
                compactionBoost = (1.0f - timeNorm) * 0.12f;
            }

            midiNote = note;
            velocity = vel;
            active = true;
            releasing = false;
            heldByPedal = false;
            isDeclicking = false;
            declickSamplesLeft = 0;
            fadeGain = 1.0f;
            age = 0;
            noteAge = 0;
            playedVelocity = vel;
            releaseCounter = 0;
            contactVelocityFeedback = 0.0f;
            currentPitchBendFactor = pitchBendFactor;
            modWheelAmount = modWheel;

            // High-quality per-note pseudo-random seed (deterministic & thread-safe)
            // (kept per voice: a shared static would be a data race between plugin instances
            // and would make every bounce come out slightly different)
            noteSeed += 0x6D2B79F5u;
            uint32_t seed = static_cast<uint32_t>(note) * 1973u + static_cast<uint32_t>(vel * 1000.0f) * 9277u + noteSeed;
            if (seed == 0) seed = 0x1A2B3C4Du;
            auto nextRnd = [&seed]() -> float {
                seed ^= seed << 13;
                seed ^= seed >> 17;
                seed ^= seed << 5;
                return (seed & 0x00FFFFFF) / static_cast<float>(0x01000000); // 0.0 to 1.0
            };

            // Organic touch micro-variations
            const float posJitter = (nextRnd() * 2.0f - 1.0f) * 0.015f * contactPos;
            const float effContactPos = std::clamp(contactPos + posJitter, 0.02f, 0.98f);

            const float hardJitter = (nextRnd() * 2.0f - 1.0f) * 0.020f * hardness;
            const float effHardness = std::clamp(hardness + hardJitter + compactionBoost, 0.02f, 0.98f);
            const float effClick = std::clamp(strikeClick + compactionBoost * 0.40f, 0.0f, 1.0f);

            // Subtle micro-detune: +/- 0.40 cents per note strike
            const float detuneCents = (nextRnd() * 2.0f - 1.0f) * 0.40f;
            noteDetuneRatio = std::pow(2.0f, detuneCents / 1200.0f);

            vibPhase = nextRnd() * 6.2831853f;
            driftPhase = nextRnd() * 6.2831853f;

            // Calculate MIDI note fundamental frequency in Hz with pitch bend and micro-detune
            const float baseFreq = frequency > 0.0f ? frequency : 440.0f * std::pow(2.0f, (note - 69) / 12.0f);
            const float freq = baseFreq * pitchBendFactor * noteDetuneRatio;

            // Setup exciter
            exciter.trigger(freq, velocity, excType, effHardness, effContactPos, stiffness,
                            bowSpeed, bowForce, effClick, rosinGrit,
                            particleDensity, particleScatter);
            exciter.setPitchBendFactor(pitchBendFactor);

            // Setup resonator (starts at initial bent frequency ratio, ready for dynamic real-time bend)
            resonator.setExtras(settings.extras);
            resonator.setSeed(seed);
            resonator.configure(baseFreq, resType, decayTime, brightness, inharmonicity,
                                effContactPos, pickupPos, velocity,
                                pitchDropAmount, pitchDropDecay,
                                beatingBloom, materialBalance,
                                pitchBendFactor * noteDetuneRatio);

            // Setup pickup
            pickup.configure(pkType, pickupDrive, pickupTone);
        }

        // 0 to 1: bows harder, or adds vibrato to a struck string
        void setPressure(float p) noexcept
        {
            pressure = std::clamp(p, 0.0f, 1.0f);
            exciter.setPressureScale(1.0f + 0.9f * pressure);
        }

        // Kept for the next strokes of a roll too
        void setMorph(float amount) noexcept
        {
            settings.extras.morph = amount;
            resonator.setMorph(amount);
        }

        void setNoteSeed(uint32_t seed) noexcept { noteSeed = seed; }

        void setPitchBendFactor(float factor) noexcept
        {
            currentPitchBendFactor = std::clamp(factor, 0.25f, 4.0f);
            exciter.setPitchBendFactor(currentPitchBendFactor);
        }

        void setModWheel(float mw) noexcept
        {
            modWheelAmount = std::clamp(mw, 0.0f, 1.0f);
        }

        void noteOff(float releaseVelocity = 0.5f, float damperFactor = 0.35f, float damperAmount = 1.0f)
        {
            if (!active) return;
            releasing = true;
            heldByPedal = false;
            exciter.release();
            // For bowed instruments, lifting the bow does not drop heavy felt dampers;
            // let the string resonate naturally with soft finger/string damping
            const float effDamper = (exciter.getType() == ExciterType::Bow)
                ? std::max(0.85f, damperFactor)
                : damperFactor;
            // A key let go quickly drops its damper harder. 0.5 is neutral, and 0 is what keyboards
            // without release velocity send.
            const float speed = (releaseVelocity <= 0.0f || std::abs(releaseVelocity - 0.5f) < 0.02f) ? 0.5f : releaseVelocity;
            releaseDamper = effDamper * std::pow(2.0f, 0.5f - speed);
            resonator.setDamper(damperAmount, releaseDamper);
        }

        // The pedal moved while this released string was still ringing
        void setDamper(float amount)
        {
            if (active && releasing && std::abs(resonator.getDamperAmount() - amount) > 0.004f)
                resonator.setDamper(amount, releaseDamper);
        }

        inline float processSample(float sympatheticForce = 0.0f, float inputSample = 0.0f)
        {
            if (!active) return 0.0f;

            age++;
            noteAge++;

            // Every 16 samples (~0.36ms): compute organic pitch drift and singing vibrato
            if ((age & 0x0F) == 0)
            {
                // Advance LFO phases (5.0 Hz vibrato, 0.35 Hz drift)
                vibPhase += static_cast<float>(2.0 * 3.141592653589793 * 5.0 * 16.0 / fs);
                if (vibPhase >= 6.2831853f) vibPhase -= 6.2831853f;

                driftPhase += static_cast<float>(2.0 * 3.141592653589793 * 0.35 * 16.0 / fs);
                if (driftPhase >= 6.2831853f) driftPhase -= 6.2831853f;

                // Subtle baseline organic thermal drift (+/- 0.8 cents)
                const float baselineDrift = std::sin(driftPhase) * 0.00045f;

                // Expressive Mod Wheel vibrato (up to +/- 30 cents at full mod wheel)
                const float mwVibrato = std::sin(vibPhase) * (0.018f * std::min(1.0f, modWheelAmount + (exciter.getType() != ExciterType::Bow ? pressure : 0.0f)));

                const float totalRatio = currentPitchBendFactor * noteDetuneRatio * (1.0f + baselineDrift + mwVibrato);
                resonator.setRealtimePitchBendFactor(totalRatio);
                exciter.setPitchBendFactor(totalRatio);
            }

            // 1. Compute exciter contact force F_c
            float exciterForce = exciter.processSample(contactVelocityFeedback);
            if (settings.silentStrike)
                exciterForce = 0.0f;
            if (inputSample != 0.0f)
            {
                // Sound from outside shakes the string. A note at the string's own pitch would build up
                // for seconds, so the push gets weaker the harder the string swings.
                const float swing = resonator.getTotalEnergy() * 2.0f;
                exciterForce += 0.06f * std::tanh(inputSample) * velocity / (1.0f + swing * swing);
            }

            // 2. Drive modal resonator bank with exciter force and sympathetic bridge coupling
            const auto resOut = resonator.processSample(exciterForce, sympatheticForce);
            contactVelocityFeedback = resOut.contactVelocity;

            // 3. Transduce resonator pickup displacement through pickup model
            const float pickupSignal = pickup.processSample(resOut.pickupSignal + (settings.silentStrike ? 0.0f : KNOCK * exciter.processKnock()));

            // 4. Check for voice termination (smooth de-clicking fadeout to silence)
            if (releasing)
            {
                releaseCounter++;
                if (isDeclicking)
                {
                    declickSamplesLeft--;
                    fadeGain = 0.5f * (1.0f + std::cos(3.14159265f * static_cast<float>(64 - declickSamplesLeft) / 64.0f));
                    if (declickSamplesLeft <= 0)
                    {
                        active = false;
                        isDeclicking = false;
                        fadeGain = 1.0f;
                        joinOffset = lastOutput = 0.0f;
                        return 0.0f;
                    }
                }
                else if (releaseCounter > 200 && resonator.getTotalEnergy() < 0.00003f && !exciter.isActive())
                {
                    isDeclicking = true;
                    declickSamplesLeft = 64;
                }
            }

            float out = pickupSignal * fadeGain;
            if (joinOutput)
            {
                joinOutput = false;
                joinOffset = lastOutput - out;
            }
            out += joinOffset;
            joinOffset *= joinDecay;
            if (std::abs(joinOffset) < 1.0e-6f) joinOffset = 0.0f;
            lastOutput = out;
            return out;
        }

        bool isActive() const noexcept { return active; }
        bool isReleasing() const noexcept { return releasing; }
        bool isHeldByPedal() const noexcept { return heldByPedal; }
        void setHeldByPedal(bool held) noexcept { heldByPedal = held; }
        int getMidiNote() const noexcept { return midiNote; }
        uint64_t getAge() const noexcept { return noteAge; }
        int getChannel() const noexcept { return channel; }
        float getPlayedVelocity() const noexcept { return playedVelocity; }
        bool isSostenuto() const noexcept { return sostenuto; }
        void setSostenuto(bool on) noexcept { sostenuto = on; }
        const NoteSettings& getSettings() const noexcept { return settings; }
        float getEnergy() const noexcept { return resonator.getTotalEnergy(); }
        float getContactVelocity() const noexcept { return active ? contactVelocityFeedback : 0.0f; }

        const ExciterModel& getExciter() const noexcept { return exciter; }
        const ResonatorModel& getResonator() const noexcept { return resonator; }

    private:
        static constexpr float KNOCK = 0.30f;
        double fs = 44100.0;
        bool active = false;
        bool releasing = false;
        bool heldByPedal = false;
        bool isDeclicking = false;
        int declickSamplesLeft = 0;
        float fadeGain = 1.0f;
        int midiNote = -1;
        float velocity = 0.0f;
        uint64_t age = 0;
        uint32_t noteSeed = 0x1A2B3C4Du;
        int releaseCounter = 0;
        float contactVelocityFeedback = 0.0f;

        float currentPitchBendFactor = 1.0f;
        float noteDetuneRatio = 1.0f;
        float modWheelAmount = 0.0f;
        float vibPhase = 0.0f;
        float driftPhase = 0.0f;

        NoteSettings settings;
        int channel = 0;
        float frequency = 0.0f, pressure = 0.0f, playedVelocity = 0.0f, releaseDamper = 0.35f;
        uint64_t noteAge = 0; // since the key was pressed; age counts from the last stroke
        bool sostenuto = false;
        bool joinOutput = false;
        float joinOffset = 0.0f, lastOutput = 0.0f, joinDecay = 0.985f;

        ExciterModel exciter;
        ResonatorModel resonator;
        PickupModel pickup;
    };
}
