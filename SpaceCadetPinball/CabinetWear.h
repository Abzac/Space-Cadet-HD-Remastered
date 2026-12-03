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

struct Event
{
    uint32_t slot, seed;
    float loss;
};

inline float pulse(float age, float onset, float hold, float recovery)
{
    const float t=age-onset;
    if (t<=0 || t>=hold+recovery) return 0.f;
    return std::min(1.f,std::min(t/.008f,(hold+recovery-t)/recovery));
}

inline float contactLoss(float age, uint32_t seed)
{
    if (age<=0.f || age>.23f) return 0.f;
    const float jitter=((seed>>24)&15)*.001f;
    if ((seed&3)==0) {
        // A shallow, uneven voltage dip. The lens remains visibly lit.
        return .20f*pulse(age,0,.057f,.020f)
                   +.12f*pulse(age,.060f,.061f,.013f)
                   +.23f*pulse(age,.121f+jitter,.043f,.022f);
    }
    const float second=seed&4 ? .39f*pulse(age,.112f+jitter,.052f,.015f) : 0.f;
    return .58f*pulse(age,0,.054f+jitter,.019f)+second;
}

struct DisplayEvent
{
    uint32_t seed;
    float age, counterLoss;
    // Covers the last possible rebound of a text contact.
    bool active() const { return age >= 0.f && age < .82f; }
};

inline DisplayEvent display(float seconds)
{
    constexpr float spacing=7.f;
    const uint32_t slot=uint32_t(seconds/spacing);
    const uint32_t seed=mix(slot^0x543aa51bu);
    const float start=.9f+((seed>>8)&255)*((spacing-2.7f)/255);
    const float age=seed%7==0 ? -1.f : seconds-float(slot)*spacing-start;
    return {seed,age,contactLoss(age,seed)};
}

// Each physical diode has its own contact chatter within a common burst.
// Absolute time keeps its pulses stable across frame rates and window sizes.
inline float textContactLoss(float age, uint32_t seed)
{
    float onset = (seed & 127) * .001f;
    const int taps = 3 + int((seed >> 7) & 1);
    for (int i=0; i<taps; ++i) {
        if (age <= onset) break;
        seed = mix(seed + 0x9e3779b9u);
        const float hold = .044f + (seed & 31)*.001f;
        const float recovery = .012f + ((seed >> 5) & 7)*.001f;
        const float depth = .36f + ((seed >> 8) & 31)*.007f;
        if (age < onset + hold + recovery)
            return depth*pulse(age,onset,hold,recovery);
        onset += hold + recovery + .039f + ((seed >> 16) & 63)*.001f;
    }
    return 0.f;
}

inline Event field(float seconds)
{
    constexpr float period=5.5f;
    const uint32_t slot=uint32_t(seconds/period);
    const uint32_t seed=mix(slot^0x296bad51u);
    return {slot,seed,slot ? contactLoss(seconds-slot*period,seed) : 0.f};
}

// The numeric counters keep their original three physical contact locations
// and timing. In the other slots only the text panels participate.
struct Site { int x,y; };
inline Site counterSite(uint32_t seed)
{
    constexpr Site sites[]={{-1,-1},{-1,-1},{-1,-1},{561,202},{561,155},{409,208}};
    return sites[(seed>>12)%6];
}
}
