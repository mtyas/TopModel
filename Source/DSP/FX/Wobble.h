#pragma once

#include "../PhysicalConstants.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace ModelKeys
{
    /** The slow movement behind the modulation effects: a shape, and how much chance goes into it.
        With chance, every turn is a little faster or slower and wider or narrower than the last, and strays from its shape. */
    class Wobble
    {
    public:
        void reset(uint32_t newSeed = 0x3C6EF372u) noexcept
        {
            seed = newSeed;
            phase = 0.0f;
            pace = 1.0f;
            size = nextSize = 1.0f;
            for (auto& p : places) p = random();
            slewed = {};
        }

        void set(float radiansPerSample, ModulationShape newShape, float chanceAmount, float slewCoefficient) noexcept
        {
            increment = radiansPerSample;
            shape = newShape;
            chance = std::clamp(chanceAmount, 0.0f, 1.0f);
            slew = slewCoefficient;
        }

        void advance() noexcept
        {
            phase += chance > 0.0f ? increment * pace : increment;
            if (phase < 6.2831853f)
                return;
            phase -= 6.2831853f;
            for (size_t i = 0; i + 2 < places.size(); ++i)
                places[i] = places[i + 2];
            places[places.size() - 2] = random();
            places[places.size() - 1] = random();
            pace = std::exp(0.75f * chance * random());
            size = nextSize;
            nextSize = 1.0f - chance * 0.35f * (1.0f + random());
        }

        /** From -1 to 1. `ahead` is a part of a turn in radians, up to 4.2, for the other side or another voice.
            Each `reader` keeps its own soft edges. */
        float at(float ahead, size_t reader) noexcept
        {
            const float angle = phase + ahead;
            float v = 0.0f;
            if (shape == ModulationShape::Sine)
                v = std::sin(angle);
            else
            {
                const float turn = angle * 0.15915494f, part = turn - std::floor(turn);
                switch (shape)
                {
                    case ModulationShape::Triangle: v = part < 0.25f ? 4.0f * part : (part < 0.75f ? 2.0f - 4.0f * part : 4.0f * part - 4.0f); break;
                    case ModulationShape::Ramp:     v = 2.0f * part - 1.0f; break;
                    case ModulationShape::Pulse:    v = part < 0.5f ? 1.0f : -1.0f; break;
                    case ModulationShape::Wander:   v = wander(angle); break;
                    case ModulationShape::Steps:    v = places[std::min(places.size() - 1, static_cast<size_t>(angle * 0.31830989f))]; break;
                    case ModulationShape::Sine:     break;
                }
            }
            if (chance > 0.0f)
            {
                const float width = size + (nextSize - size) * phase * 0.15915494f;
                v = v * width * (1.0f - 0.45f * chance) + 0.45f * chance * wander(angle);
            }
            if (shape != ModulationShape::Ramp && shape != ModulationShape::Pulse && shape != ModulationShape::Steps)
                return v;
            auto& y = slewed[std::min(reader, slewed.size() - 1)];
            y += slew * (v - y);
            return y;
        }

    private:
        float random() noexcept // -1 to 1
        {
            seed ^= seed << 13;
            seed ^= seed >> 17;
            seed ^= seed << 5;
            return static_cast<float>(seed & 0xFFFFFF) / 8388608.0f - 1.0f;
        }

        // Two new places in every turn, joined by a curve without corners
        float wander(float angle) const noexcept
        {
            const float where = angle * 0.31830989f;
            const auto i = std::min(places.size() - 2, static_cast<size_t>(where));
            const float t = std::clamp(where - static_cast<float>(i), 0.0f, 1.0f);
            return places[i] + (places[i + 1] - places[i]) * t * t * (3.0f - 2.0f * t);
        }

        uint32_t seed = 0x3C6EF372u;
        ModulationShape shape = ModulationShape::Sine;
        float phase = 0.0f, increment = 0.0f, chance = 0.0f, pace = 1.0f, size = 1.0f, nextSize = 1.0f, slew = 1.0f;
        std::array<float, 6> places {};
        std::array<float, 4> slewed {};
    };
}
