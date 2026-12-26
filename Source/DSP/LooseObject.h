#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace ModelKeys
{
    /** The part of a prepared string you hear as metal.
        A bolt lies loose on the string: a strong swing throws it up, it falls back, hits the string
        somewhere in its next swing and rings, never twice the same. As the string calms down it bounces
        lower and faster, and then lies still.
        A screw is held tight, but its thread grinds along the string whenever that moves fast: a sizzle
        that comes and goes. */
    class LooseObject
    {
    public:
        void reset() noexcept
        {
            for (auto& r : rings) r = {};
            height = speed = last = grip = gripTarget = air = 0.0f;
            started = false;
            counter = flight = 0;
        }

        void prepare(double sampleRate, float fundamental, bool isBolt, float size, uint32_t newSeed) noexcept
        {
            const auto fs = static_cast<float>(sampleRate);
            bolt = isBolt;
            seed = newSeed != 0 ? newSeed : 0x51ED270Bu;
            size = std::clamp(size, 0.0f, 1.0f);
            step = 6.2831853f * std::clamp(fundamental, 20.0f, 4000.0f) / fs;
            // Below this swing gravity keeps the bolt on the string. A heavy one is harder to throw.
            const float rest = 0.006f + 0.010f * size;
            gravity = rest * step * step;
            lowest = rest;
            longest = 0.5f * gravity * 0.050f * fs;
            airCoeff = 1.0f - std::exp(-6.2831853f * 3500.0f / fs);
            gripCoeff = 1.0f - std::exp(-1.0f / (0.004f * fs));
            gripTime = std::max(1, static_cast<int>(0.011f * fs));

            // The tones of the metal itself: lower for a big one, a little different for every note
            const std::array<float, 3> tones = bolt ? std::array<float, 3> { 2350.0f, 4120.0f, 6680.0f } : std::array<float, 3> { 5200.0f, 7450.0f, 9900.0f };
            const std::array<float, 3> times = bolt ? std::array<float, 3> { 0.020f, 0.013f, 0.008f } : std::array<float, 3> { 0.0035f, 0.0028f, 0.0022f };
            for (size_t i = 0; i < rings.size(); ++i)
            {
                const float hz = std::min(0.44f * fs, tones[i] * (1.35f - 0.6f * size) * (0.88f + 0.24f * random()));
                const float r = std::exp(-1.0f / (times[i] * fs));
                rings[i].c1 = 2.0f * r * std::cos(6.2831853f * hz / fs);
                rings[i].c2 = -r * r;
                rings[i].gain = std::sin(6.2831853f * hz / fs) * (i == 0 ? 1.0f : 0.7f);
            }
        }

        /** What the object adds to the sound; `push` is what it does to the string. */
        float process(float position, float size, float& push) noexcept
        {
            if (!started)
            {
                started = true;
                height = last = position;
            }
            const float moved = position - last;
            last = position;
            push = 0.0f;
            const float hit = bolt ? bounce(position, moved, size, push) : grind(moved, size);

            float out = 0.0f;
            for (auto& r : rings)
            {
                const float y = r.gain * hit + r.c1 * r.y1 + r.c2 * r.y2;
                r.y2 = r.y1;
                r.y1 = std::abs(y) < 1.0e-9f ? 0.0f : y;
                out += r.y1;
            }
            return out;
        }

    private:
        struct Ring { float c1 = 0.0f, c2 = 0.0f, gain = 0.0f, y1 = 0.0f, y2 = 0.0f; };

        float random() noexcept
        {
            seed ^= seed << 13;
            seed ^= seed >> 17;
            seed ^= seed << 5;
            return static_cast<float>(seed & 0xFFFFFF) / 16777216.0f;
        }

        float bounce(float position, float moved, float size, float& push) noexcept
        {
            speed -= gravity;
            height += speed;
            ++flight;
            if (height > position)
                return 0.0f;
            const bool landed = flight > 6; // else the string is only carrying it up
            flight = 0;
            height = position;
            const float impact = moved - speed;
            if (impact <= 0.0f)
                return 0.0f;
            // It lands on its edge, its head or its thread, and is never in the air for long
            speed = std::min(moved + impact * (0.25f + 0.5f * random()), longest * (0.4f + 0.6f * random()));
            // In units of the string's swing, whatever its pitch
            const float strength = std::min(impact / step, 1.5f);
            if (!landed || strength < lowest * 0.25f)
                return 0.0f;
            push = -0.12f * size * strength;
            return std::sqrt(strength) * (0.075f + 0.10f * size) * (0.6f + 0.8f * random()) * (random() < 0.5f ? -1.0f : 1.0f);
        }

        float grind(float moved, float size) noexcept
        {
            // How well the thread bites changes about ninety times a second
            if (--counter <= 0)
            {
                counter = gripTime / 2 + static_cast<int>(random() * static_cast<float>(gripTime));
                const float r = random();
                gripTarget = r * r * 1.9f;
            }
            grip += gripCoeff * (gripTarget - grip);
            const float slide = std::max(0.0f, std::abs(moved) / step - lowest * 0.4f);
            const float noise = 2.0f * random() - 1.0f;
            // single crackles between the hiss
            const float crackle = random() < 0.012f ? 5.0f * noise : 0.0f;
            const float raw = (noise + crackle) * grip * std::sqrt(slide) * slide / (slide + 0.01f) * (0.006f + 0.013f * size);
            air += airCoeff * (raw - air);
            return raw - 0.7f * air;
        }

        std::array<Ring, 3> rings;
        bool bolt = true, started = false;
        uint32_t seed = 0x51ED270Bu;
        float step = 0.03f, gravity = 0.0f, lowest = 0.01f, longest = 0.0f, height = 0.0f, speed = 0.0f, last = 0.0f;
        float grip = 0.0f, gripTarget = 0.0f, gripCoeff = 0.01f, air = 0.0f, airCoeff = 0.3f;
        int gripTime = 500, counter = 0, flight = 0;
    };
}
