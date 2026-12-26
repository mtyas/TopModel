#pragma once

#include "../PhysicalConstants.h"
#include "Wobble.h"
#include <cmath>
#include <vector>
#include <array>
#include <algorithm>

namespace ModelKeys
{
    class ChorusTremolo
    {
    public:
        using Mode = ModulationType;

        /** What goes beyond speed, depth and mix. */
        struct Motion
        {
            ModulationShape shape = ModulationShape::Sine;
            float chance = 0.0f;         // 0 to 1; for the tape delay, how unsteady the tape runs
            float flutterDepth = 0.5f;
            float flutterRate = 10.0f;   // Hz
            float delaySeconds = 0.0f;   // from the song's tempo; 0: the Time knob decides
        };

        static constexpr double longestDelay = 4.0;

        /** What the Time knob says when the delay is not synced. */
        static double delayAt(float knob) noexcept { return 0.040 + knob / 12.0 * 0.760; }

        /** Turns of the wow per second at a position of the Rate knob. */
        static float wowRateAt(float knob) noexcept { return 0.4f + 0.6f * knob; }

        ChorusTremolo() = default;

        void prepare(double sampleRate)
        {
            fs = sampleRate > 0.0 ? sampleRate : 44100.0;
            const size_t maxDelaySamples = static_cast<size_t>((longestDelay + 0.05) * fs) + 64;
            bufferL.assign(maxDelaySamples, 0.0f);
            bufferR.assign(maxDelaySamples, 0.0f);
            reset();
        }

        void reset()
        {
            std::fill(bufferL.begin(), bufferL.end(), 0.0f);
            std::fill(bufferR.begin(), bufferR.end(), 0.0f);
            writeIndex = 0;
            lfo.reset();
            flutter.reset(0x1B56C4E9u);
            lfoFastPhase = 0.0f;
            phaserStagesL = {};
            phaserStagesR = {};
            phaserFeedbackL = phaserFeedbackR = 0.0f;
            flangerFeedbackL = flangerFeedbackR = 0.0f;
            delayDampL = delayDampR = 0.0f;
            tapeDampL = tapeDampR = 0.0f;
            delayNow = 0.0;
        }

        void configure(Mode fxMode, float rateParam, float depthParamVal, float mixAmount, bool enabled = true) { configure(fxMode, rateParam, depthParamVal, mixAmount, Motion {}, enabled); }

        void configure(Mode fxMode, float rateParam, float depthParamVal, float mixAmount, const Motion& m, bool enabled = true)
        {
            isEnabled = enabled;
            mode = fxMode;
            rate = std::clamp(rateParam, 0.05f, 12.0f);
            depthParam = std::clamp(depthParamVal, 0.0f, 1.0f);
            mix = std::clamp(mixAmount, 0.0f, 1.0f);
            chance = std::clamp(m.chance, 0.0f, 1.0f);
            flutterDepth = std::clamp(m.flutterDepth, 0.0f, 1.0f);

            const auto turns = [this](float hz) { return static_cast<float>(2.0 * 3.141592653589793 * hz / fs); };
            const auto slew = [this](double seconds) { return static_cast<float>(1.0 - std::exp(-1.0 / (seconds * fs))); };
            // Ensemble fast LFO (~6.0 Hz)
            lfoFastInc = turns(rate * 4.5f + 1.0f);

            if (mode == Mode::Delay) // the tape's own unsteadiness
            {
                lfo.set(turns(0.7f), ModulationShape::Wander, chance, 1.0f);
                flutter.set(turns(7.0f), ModulationShape::Sine, chance, 1.0f);
            }
            else
            {
                // A step in a delay time is heard as a click; in a level or a filter it only needs its corners rounded
                const bool movesDelay = mode != Mode::Tremolo && mode != Mode::Phaser;
                lfo.set(turns(mode == Mode::WowFlutter ? wowRateAt(rate) : rate), m.shape, chance, slew(movesDelay ? 0.010 : 0.003));
                flutter.set(turns(std::clamp(m.flutterRate, 0.5f, 60.0f)), ModulationShape::Sine, chance, 1.0f);
            }

            delayTarget = std::clamp(m.delaySeconds > 0.0f ? static_cast<double>(m.delaySeconds) : delayAt(rate), 0.001, longestDelay) * fs;
            delayGlide = 1.0 - std::exp(-1.0 / (0.12 * fs));
            if (delayNow <= 0.0)
                delayNow = delayTarget;
        }

        // Backward compatibility overload
        void configure(int modeIdx, float rateParam, float depthParamVal, float mixAmount, bool enabled = true)
        {
            configure(static_cast<Mode>(std::clamp(modeIdx, 0, 6)), rateParam, depthParamVal, mixAmount, enabled);
        }

        void process(float& sampleL, float& sampleR)
        {
            if (!isEnabled || mix <= 0.001f)
                return;

            lfo.advance();
            flutter.advance();
            lfoFastPhase += lfoFastInc;
            if (lfoFastPhase >= 6.2831853f) lfoFastPhase -= 6.2831853f;

            switch (mode)
            {
                case Mode::Chorus:
                    processChorus(sampleL, sampleR);
                    break;

                case Mode::Tremolo:
                    processTremolo(sampleL, sampleR);
                    break;

                case Mode::Flanger:
                    processFlanger(sampleL, sampleR);
                    break;

                case Mode::Ensemble:
                    processEnsemble(sampleL, sampleR);
                    break;

                case Mode::Phaser:
                    processPhaser(sampleL, sampleR);
                    break;

                case Mode::WowFlutter:
                    processWowFlutter(sampleL, sampleR);
                    break;

                case Mode::Delay:
                    processDelay(sampleL, sampleR);
                    break;
            }
        }

    private:
        // 0. Chorus: Quadrature modulated stereo delay
        inline void processChorus(float& sampleL, float& sampleR)
        {
            if (bufferL.empty()) return;

            const size_t bufSize = bufferL.size();
            bufferL[writeIndex] = sampleL;
            bufferR[writeIndex] = sampleR;

            const float baseDelay = static_cast<float>(0.009 * fs);
            const float modDepth = static_cast<float>(0.0045 * fs) * depthParam;

            const float delayL = baseDelay + modDepth * lfo.at(0.0f, 0);
            const float delayR = baseDelay + modDepth * lfo.at(quarter, 1);

            const float wetL = readInterpolated(bufferL, writeIndex, delayL);
            const float wetR = readInterpolated(bufferR, writeIndex, delayR);

            writeIndex = (writeIndex + 1) % bufSize;

            sampleL = (1.0f - mix * 0.5f) * sampleL + (mix * 0.70f) * wetL;
            sampleR = (1.0f - mix * 0.5f) * sampleR + (mix * 0.70f) * wetR;
        }

        // 1. Tremolo: Vintage 180-degree optical auto-pan
        inline void processTremolo(float& sampleL, float& sampleR)
        {
            const float sinL = lfo.at(0.0f, 0);
            const float modL = 1.0f - depthParam * 0.5f * (1.0f + sinL);
            const float modR = 1.0f - depthParam * 0.5f * (1.0f - sinL);

            const float dryL = sampleL;
            const float dryR = sampleR;

            sampleL = (1.0f - mix) * dryL + mix * (dryL * modL);
            sampleR = (1.0f - mix) * dryR + mix * (dryR * modR);
        }

        // 2. Flanger: Short comb delay with bipolar feedback
        inline void processFlanger(float& sampleL, float& sampleR)
        {
            if (bufferL.empty()) return;

            const size_t bufSize = bufferL.size();
            const float feedbackCoeff = depthParam * 0.82f;

            bufferL[writeIndex] = sampleL + flangerFeedbackL * feedbackCoeff;
            bufferR[writeIndex] = sampleR + flangerFeedbackR * feedbackCoeff;

            // Flanger delay sweep: 0.8 ms to 4.2 ms
            const float baseDelay = static_cast<float>(0.0008 * fs);
            const float sweepWidth = static_cast<float>(0.0034 * fs);
            const float normLfoL = 0.5f * (1.0f + lfo.at(0.0f, 0));
            const float normLfoR = 0.5f * (1.0f + lfo.at(quarter, 1));

            const float delayL = baseDelay + sweepWidth * normLfoL;
            const float delayR = baseDelay + sweepWidth * normLfoR;

            const float wetL = readInterpolated(bufferL, writeIndex, delayL);
            const float wetR = readInterpolated(bufferR, writeIndex, delayR);

            flangerFeedbackL = std::clamp(wetL, -1.5f, 1.5f);
            flangerFeedbackR = std::clamp(wetR, -1.5f, 1.5f);

            writeIndex = (writeIndex + 1) % bufSize;

            sampleL = (1.0f - mix * 0.5f) * sampleL + (mix * 0.75f) * wetL;
            sampleR = (1.0f - mix * 0.5f) * sampleR + (mix * 0.75f) * wetR;
        }

        // 3. Ensemble: 3-phase dual-LFO BBD string ensemble (Solina/Juno)
        inline void processEnsemble(float& sampleL, float& sampleR)
        {
            if (bufferL.empty()) return;

            const size_t bufSize = bufferL.size();
            bufferL[writeIndex] = sampleL;
            bufferR[writeIndex] = sampleR;

            const float baseDelay = static_cast<float>(0.012 * fs);
            const float slowAmp = static_cast<float>(0.0030 * fs) * (0.4f + 0.6f * depthParam);
            const float fastAmp = static_cast<float>(0.0008 * fs) * (0.4f + 0.6f * depthParam);

            // Three phases separated by 120 degrees (2.094395 rad)
            constexpr float phi2 = 2.0943951f;
            constexpr float phi3 = 4.1887902f;

            const float d1 = baseDelay + slowAmp * lfo.at(0.0f, 0) + fastAmp * std::sin(lfoFastPhase);
            const float d2 = baseDelay + slowAmp * lfo.at(phi2, 1) + fastAmp * std::sin(lfoFastPhase + phi2);
            const float d3 = baseDelay + slowAmp * lfo.at(phi3, 2) + fastAmp * std::sin(lfoFastPhase + phi3);

            const float tap1L = readInterpolated(bufferL, writeIndex, d1);
            const float tap2L = readInterpolated(bufferL, writeIndex, d2);
            const float tap3L = readInterpolated(bufferL, writeIndex, d3);

            const float tap1R = readInterpolated(bufferR, writeIndex, d1);
            const float tap2R = readInterpolated(bufferR, writeIndex, d2);
            const float tap3R = readInterpolated(bufferR, writeIndex, d3);

            writeIndex = (writeIndex + 1) % bufSize;

            const float wetL = 0.40f * tap1L + 0.40f * tap2L + 0.20f * tap3L;
            const float wetR = 0.20f * tap1R + 0.40f * tap2R + 0.40f * tap3R;

            sampleL = (1.0f - mix * 0.5f) * sampleL + (mix * 0.85f) * wetL;
            sampleR = (1.0f - mix * 0.5f) * sampleR + (mix * 0.85f) * wetR;
        }

        // 4. Phaser: 6-stage allpass ladder with resonant sweep
        inline void processPhaser(float& sampleL, float& sampleR)
        {
            // Swept notch center frequency: 220 Hz to 3600 Hz
            const float lfoSin = 0.5f * (1.0f + lfo.at(0.0f, 0));
            const float lfoCos = 0.5f * (1.0f + lfo.at(quarter, 1));

            const float freqL = 220.0f + 3200.0f * (lfoSin * lfoSin);
            const float freqR = 220.0f + 3200.0f * (lfoCos * lfoCos);

            const float w0_L = static_cast<float>(3.141592653589793 * freqL / fs);
            const float w0_R = static_cast<float>(3.141592653589793 * freqR / fs);

            // First-order allpass coefficient: a = (tan(w0) - 1) / (tan(w0) + 1)
            const float tanL = std::tan(std::clamp(w0_L, 0.005f, 1.50f));
            const float tanR = std::tan(std::clamp(w0_R, 0.005f, 1.50f));
            const float aL = (tanL - 1.0f) / (tanL + 1.0f);
            const float aR = (tanR - 1.0f) / (tanR + 1.0f);

            // Fed back from the end of the chain, which is never louder than what went in. (It used to come from
            // inside the last stage, where it can be twice as loud: above 75% depth it grew without end.)
            const float feedbackCoeff = depthParam * 0.82f;

            // Process 6 stages for Left
            float xL = sampleL + phaserFeedbackL * feedbackCoeff;
            for (size_t i = 0; i < 6; ++i)
            {
                const float y = aL * xL + phaserStagesL[i];
                phaserStagesL[i] = xL - aL * y;
                xL = y;
            }

            // Process 6 stages for Right
            float xR = sampleR + phaserFeedbackR * feedbackCoeff;
            for (size_t i = 0; i < 6; ++i)
            {
                const float y = aR * xR + phaserStagesR[i];
                phaserStagesR[i] = xR - aR * y;
                xR = y;
            }

            phaserFeedbackL = xL;
            phaserFeedbackR = xR;

            // Blend out-of-phase output for deep moving notch cancellations
            sampleL = (1.0f - mix * 0.5f) * sampleL + (mix * 0.65f) * xL;
            sampleR = (1.0f - mix * 0.5f) * sampleR + (mix * 0.65f) * xR;
        }

        // 5. Wow & Flutter: Analog tape motor eccentricity and tape warmth
        inline void processWowFlutter(float& sampleL, float& sampleR)
        {
            if (bufferL.empty()) return;

            const size_t bufSize = bufferL.size();
            bufferL[writeIndex] = sampleL;
            bufferR[writeIndex] = sampleR;

            const float baseDelay = static_cast<float>(0.030 * fs);
            // Wow: slow capstan wobble (~0.6 Hz, +/- 2.5ms)
            const float wowL = lfo.at(0.0f, 0);
            const float wowR = lfo.at(0.45f, 1);
            // Flutter: fast belt/bearing flutter (~7.5 Hz, +/- 0.6ms)
            const float flutterL = flutter.at(0.0f, 0);
            const float flutterR = flutter.at(0.85f, 1);

            const float wowScale = 0.0028f * depthParam * static_cast<float>(fs), flutterScale = 0.0007f * flutterDepth * static_cast<float>(fs);
            const float delayL = baseDelay + wowL * wowScale + flutterL * flutterScale;
            const float delayR = baseDelay + wowR * wowScale + flutterR * flutterScale;

            float wetL = readInterpolated(bufferL, writeIndex, delayL);
            float wetR = readInterpolated(bufferR, writeIndex, delayR);

            writeIndex = (writeIndex + 1) % bufSize;

            // Gentle high-frequency tape head flux damping (~11 kHz)
            tapeDampL += 0.45f * (wetL - tapeDampL);
            tapeDampR += 0.45f * (wetR - tapeDampR);

            wetL = tapeDampL;
            wetR = tapeDampR;

            sampleL = (1.0f - mix) * sampleL + mix * wetL;
            sampleR = (1.0f - mix) * sampleR + mix * wetR;
        }

        // 6. Delay: Stereo ping-pong tape echo with analog damping
        inline void processDelay(float& sampleL, float& sampleR)
        {
            if (bufferL.empty()) return;

            const size_t bufSize = bufferL.size();

            // The tape changes speed when its time does, as the heads can't jump
            delayNow += delayGlide * (delayTarget - delayNow);
            const double unsteady = chance > 0.0f ? fs * chance * (0.0022 * lfo.at(0.0f, 0) + 0.00035 * flutter.at(0.0f, 0)) : 0.0;
            const double most = static_cast<double>(bufSize) - 4.0;
            const double delaySamplesL = std::clamp(delayNow + unsteady, 10.0, most);
            // Ping-pong stereo offset (Right channel at 3/4 dotted timing)
            const double delaySamplesR = std::clamp(delayNow * 0.75 + unsteady, 10.0, most);

            const float feedbackCoeff = depthParam * 0.78f;

            // Read echo taps
            float echoL = readInterpolated(bufferL, writeIndex, delaySamplesL);
            float echoR = readInterpolated(bufferR, writeIndex, delaySamplesR);

            // Analog tape damping in feedback loop (~3.5 kHz roll-off)
            delayDampL += 0.35f * (echoL - delayDampL);
            delayDampR += 0.35f * (echoR - delayDampR);

            // Cross-channel ping-pong feedback injection
            bufferL[writeIndex] = sampleL + delayDampR * feedbackCoeff;
            bufferR[writeIndex] = sampleR + delayDampL * feedbackCoeff;

            writeIndex = (writeIndex + 1) % bufSize;

            sampleL = (1.0f - mix * 0.5f) * sampleL + (mix * 0.85f) * echoL;
            sampleR = (1.0f - mix * 0.5f) * sampleR + (mix * 0.85f) * echoR;
        }

        inline float readInterpolated(const std::vector<float>& buf, size_t wIdx, double delaySamples) const
        {
            const auto whole = static_cast<size_t>(delaySamples);
            const auto frac = static_cast<float>(delaySamples - static_cast<double>(whole));
            const size_t newer = (wIdx + buf.size() - whole) % buf.size();
            const size_t older = newer == 0 ? buf.size() - 1 : newer - 1;
            return buf[newer] + frac * (buf[older] - buf[newer]);
        }

        static constexpr float quarter = 1.5707963f;
        double fs = 44100.0;
        bool isEnabled = true;
        Mode mode = Mode::Chorus;
        float rate = 1.2f;
        float depthParam = 0.5f;
        float mix = 0.5f;

        Wobble lfo, flutter;
        float chance = 0.0f, flutterDepth = 0.5f;
        float lfoFastPhase = 0.0f, lfoFastInc = 0.0f;
        double delayNow = 0.0, delayTarget = 1000.0, delayGlide = 0.001;

        size_t writeIndex = 0;
        std::vector<float> bufferL;
        std::vector<float> bufferR;

        // Phaser state
        std::array<float, 6> phaserStagesL { 0.0f };
        std::array<float, 6> phaserStagesR { 0.0f };
        float phaserFeedbackL = 0.0f, phaserFeedbackR = 0.0f;

        // Flanger state
        float flangerFeedbackL = 0.0f;
        float flangerFeedbackR = 0.0f;

        // Delay state
        float delayDampL = 0.0f;
        float delayDampR = 0.0f;

        // Tape damp
        float tapeDampL = 0.0f;
        float tapeDampR = 0.0f;
    };
}
