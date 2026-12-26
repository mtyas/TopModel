#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ModelKeys
{
    /** Three springs in a tank. A coil carries its low notes faster than its high ones, up to a limit near 4 kHz where
        they hardly arrive at all: every echo is drawn out into a "boing", and again on every trip back and forth.
        That band is worked out at a fifth of the sample rate. Above the limit a faint, quick splash remains.
        After "Parametric Spring Reverberation Effect" by Valimaki, Parker and Abel (2010), simplified. */
    class SpringTank
    {
    public:
        void prepare(double sampleRate)
        {
            fs = sampleRate;
            factor = std::max(1, static_cast<int>(std::lround(fs / 9200.0)));
            const double slow = fs / factor;
            for (size_t i = 0; i < springs.size(); ++i)
            {
                auto& s = springs[i];
                constexpr std::array<double, 3> roundTrip { 0.0331, 0.0407, 0.0372 };
                constexpr std::array<float, 3> stiffness { 0.66f, 0.62f, 0.69f };
                s.length = roundTrip[i] * slow;
                s.coil = stiffness[i];
                s.line.assign(static_cast<size_t>(s.length + 0.004 * slow) + 8, 0.0f);
                s.splash.assign(static_cast<size_t>(roundTrip[i] * 0.41 * fs) + 8, 0.0f);
            }
            for (auto* f : { &into[0], &into[1], &outL[0], &outL[1], &outR[0], &outR[1] })
                f->lowpass(std::min(3900.0, 0.40 * slow), fs, f == &into[0] || f == &outL[0] || f == &outR[0] ? 0.541 : 1.307);
            rumble = static_cast<float>(1.0 - std::exp(-6.283185307 * 110.0 / fs));
            splashSplit = static_cast<float>(1.0 - std::exp(-6.283185307 * 3800.0 / fs));
            set(size, damp);
            reset();
        }

        void reset()
        {
            for (auto& s : springs)
            {
                std::fill(s.line.begin(), s.line.end(), 0.0f);
                std::fill(s.splash.begin(), s.splash.end(), 0.0f);
                s.stages = {};
                s.write = s.splashWrite = 0;
                s.loss = s.back = s.splashLoss = 0.0f;
            }
            for (auto* f : { &into[0], &into[1], &outL[0], &outL[1], &outR[0], &outR[1] })
                f->z1 = f->z2 = 0.0f;
            low = highL = highR = 0.0f;
            count = 0;
            swing = 0.0f;
        }

        /** Size: how long the springs keep going. Damp: how much felt sits at their ends. */
        void set(float newSize, float newDamp) noexcept
        {
            size = newSize;
            damp = newDamp;
            const double slow = fs / factor, seconds = 0.7 + 3.6 * size * size;
            for (size_t i = 0; i < springs.size(); ++i)
                springs[i].feedback = -static_cast<float>(std::pow(10.0, -3.0 * (springs[i].length / slow + 0.012) / seconds));
            lossCoeff = static_cast<float>(1.0 - std::exp(-6.283185307 * (4200.0 - 3100.0 * damp) / slow));
            splashFeedback = 0.55f - 0.35f * damp;
        }

        void process(float input, float& left, float& right) noexcept
        {
            low += rumble * (input - low);
            const float in = input - low;

            float band = into[0].process(in);
            band = into[1].process(band);
            float slowL = 0.0f, slowR = 0.0f;
            if (count == 0)
            {
                // A tank is never quite still
                swing += static_cast<float>(6.283185307 * 0.83 * factor / fs);
                if (swing > 6.2831853f) swing -= 6.2831853f;
                for (size_t i = 0; i < springs.size(); ++i)
                {
                    const float y = run(springs[i], band, static_cast<float>(i) * 2.1f);
                    slowL += y * sideL[i];
                    slowR += y * sideR[i];
                }
                slowL *= static_cast<float>(factor);
                slowR *= static_cast<float>(factor);
            }
            if (++count >= factor) count = 0;
            float l = outL[1].process(outL[0].process(slowL)), r = outR[1].process(outR[0].process(slowR));

            float bright = 0.0f, brightR = 0.0f;
            for (size_t i = 0; i < springs.size(); ++i)
            {
                auto& s = springs[i];
                const float y = s.splash[s.splashWrite];
                s.splashLoss += 0.6f * (y - s.splashLoss);
                s.splash[s.splashWrite] = in + splashFeedback * s.splashLoss * (i == 1 ? -1.0f : 1.0f);
                if (++s.splashWrite >= s.splash.size()) s.splashWrite = 0;
                bright += y * sideL[i];
                brightR += y * sideR[i];
            }
            highL += splashSplit * (bright - highL);
            highR += splashSplit * (brightR - highR);
            const float shine = 0.10f * (1.0f - 0.7f * damp);
            left = l + shine * (bright - highL);
            right = r + shine * (brightR - highR);
        }

    private:
        static constexpr int numStages = 110;
        static constexpr std::array<float, 3> sideL { 0.62f, 0.22f, -0.46f }, sideR { 0.22f, 0.62f, 0.46f };

        struct Filter
        {
            float b0 = 0.0f, b1 = 0.0f, a1 = 0.0f, a2 = 0.0f, z1 = 0.0f, z2 = 0.0f;
            void lowpass(double hz, double rate, double q)
            {
                const double w = 6.283185307179586 * hz / rate, c = std::cos(w), alpha = std::sin(w) / (2.0 * q), a0 = 1.0 + alpha;
                b0 = static_cast<float>((1.0 - c) * 0.5 / a0);
                b1 = static_cast<float>((1.0 - c) / a0);
                a1 = static_cast<float>(-2.0 * c / a0);
                a2 = static_cast<float>((1.0 - alpha) / a0);
            }
            float process(float x) noexcept
            {
                const float y = b0 * x + z1;
                z1 = b1 * x - a1 * y + z2;
                z2 = b0 * x - a2 * y;
                return y;
            }
        };

        struct Spring
        {
            std::vector<float> line, splash;
            std::array<float, numStages> stages {};
            size_t write = 0, splashWrite = 0;
            double length = 400.0;
            float coil = 0.6f, feedback = -0.7f, loss = 0.0f, back = 0.0f, splashLoss = 0.0f;
        };

        float run(Spring& s, float in, float turn) noexcept
        {
            float x = in + s.back;
            for (auto& z : s.stages) // late for the high notes, early for the low ones
            {
                const float y = s.coil * x + z;
                z = x - s.coil * y;
                x = y;
            }
            s.line[s.write] = x;
            const double delay = s.length + 0.0006 * fs / factor * std::sin(swing + turn);
            const auto whole = static_cast<size_t>(delay);
            const auto frac = static_cast<float>(delay - static_cast<double>(whole));
            const size_t n = s.line.size(), newer = (s.write + n - whole) % n, older = newer == 0 ? n - 1 : newer - 1;
            const float y = s.line[newer] + frac * (s.line[older] - s.line[newer]);
            if (++s.write >= n) s.write = 0;
            s.loss += lossCoeff * (y - s.loss);
            s.back = s.feedback * s.loss;
            return y;
        }

        double fs = 44100.0;
        int factor = 4, count = 0;
        float size = 0.5f, damp = 0.3f, lossCoeff = 0.5f, splashFeedback = 0.4f;
        float rumble = 0.01f, splashSplit = 0.4f, low = 0.0f, highL = 0.0f, highR = 0.0f, swing = 0.0f;
        std::array<Spring, 3> springs;
        std::array<Filter, 2> into, outL, outR;
    };
}
