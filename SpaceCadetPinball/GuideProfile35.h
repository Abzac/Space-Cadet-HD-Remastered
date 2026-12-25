#pragma once

// A common surface for the baked plate, the moving ball's occlusion mask
// and the reflection pass. Positions and bevel widths are HD texels.
namespace guideProfile35 {
struct Rail { float x0,y0,x1,y1; };
constexpr Rail leftRail{240.1f,1285.6f,517.6f,1498.0f};
constexpr Rail rightRail{1143.9f,1346.2f,946.1f,1498.0f};
constexpr float radius=4.62f;
constexpr float fringe=.72f;
inline float curve(float t) {
    t = std::max(0.f, std::min(1.f,t));
    return t*t*(3.f-2.f*t);
}
inline float bell(float t) { return expf(-t*t); }
inline float edge(float r) { return curve((radius+fringe-r)/(2.f*fringe)); }

// One cylindrical rail with a warm return reflection on its lower face.
// Modulate only the sheen along the length, never the outline.
struct Face { float r,g,b; };
inline Face steel(float s, float q, float radial) {
    const float shine=bell((q+1.38f)/1.42f);
    const float reflection=bell((q-1.6f)/1.12f);
    const float variation=1.f+.044f*sinf(.043f*s)+.019f*sinf(.152f*s+.8f);
    const float lighting=(108.f+80.f*bell((q+.28f)/3.12f)+74.f*shine+36.f*reflection)*variation;
    const float bevel=curve((radius+.03f-radial)*.65f);
    const float metal=lighting*(.37f+.63f*bevel)*(.75f+.25f*curve((s+6.f)/8.f));
    const float warmth=(1.f-shine)*(.64f+.36f*curve(q*.5f+.5f));
    return {metal+7.f*warmth,metal-6.f*warmth,metal-16.f*warmth-4.f};
}
}
