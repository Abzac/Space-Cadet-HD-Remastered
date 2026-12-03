#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace cabinetWear
{
inline uint32_t mix(uint32_t key)
{
    key ^= key >> 16;
    key *= 0x7feb352du;
    key ^= key >> 15;
    key *= 0x846ca68bu;
    return key ^ (key >> 16);
}

// Each socket has its own period and phase. A tired contact sags briefly,
// stays low long enough to read across the table, then recovers more slowly.
inline float sag(float seconds, uint32_t key)
{
    const float period = 2.45f + ((key >> 16) & 255) * (1.55f / 255);
    const float phase = seconds / period + (key & 65535) / 65536.f;
    const float u = phase - std::floor(phase);
    const auto smooth = [](float t) {
        t = std::max(0.f, std::min(t, 1.f));
        return t * t * (3.f - 2.f * t);
    };
    return smooth(u / .07f) * (1.f - smooth((u - .23f) / .16f));
}
}
