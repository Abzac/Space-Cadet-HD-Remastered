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

// One intermittent connection per circuit. Jitter the event inside each time
// slot and occasionally skip one. Never consume the simulation's random stream.
inline Event event(float seconds, uint32_t circuit, float spacing)
{
    const uint32_t slot=uint32_t(seconds/spacing);
    const uint32_t seed=mix(slot^circuit);
    const float start=.9f+((seed>>8)&255)*((spacing-2.7f)/255);
    const float age=seconds-float(slot)*spacing-start;
    return {slot,seed,seed%7==0 ? 0.f : contactLoss(age,seed)};
}

inline Event field(float seconds)
{
    constexpr float period=5.5f;
    const uint32_t slot=uint32_t(seconds/period);
    const uint32_t seed=mix(slot^0x296bad51u);
    return {slot,seed,slot ? contactLoss(seconds-slot*period,seed) : 0.f};
}
inline Event display(float seconds) { return event(seconds,0x543aa51bu,7.f); }

// Six physical emitters on the Windows backglass, in native table coordinates.
// An unlit site simply misses the event, even if a neighbouring glyph is lit.
struct Site { int x,y; };
inline Site displaySite(uint32_t seed)
{
    constexpr Site sites[]={{407,248},{433,312},{425,336},{561,202},{561,155},{409,208}};
    return sites[(seed>>12)%6];
}
}
