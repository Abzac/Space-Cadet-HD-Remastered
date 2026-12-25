#pragma once

// Work on the two 4x atlases once at load. Their pivots, native DAT
// rectangles, depth, switch phase and collision segments stay fixed.
namespace spinner35 {
inline void installBoard(SDL_Surface* board)
{
    if (!board || board->w!=1460 || board->h!=1880) return;
    // A diagonal ink spur under the right axle is baked into the plate.
    // Continue the blue-violet print up to the black edge of the cyan stripe.
    // The long rhomboid cast shadow falls much further left and is untouched.
    for (int y=37; y<=49; ++y)
    {
        auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(board->pixels)
                                                +(512+y)*board->pitch)+972;
        const float rowWeight = std::min(1.f,std::min((y-36)/4.f,(50-y)/3.f));
        for (int x=85; x<=91; ++x)
        {
            const float edge = std::min(1.f,std::min((x-84)/2.f,(92-x)/1.8f));
            const float f = edge*rowWeight;
            const auto ink = rgb(row[x]), base = rgb(row[x-7]);
            row[x] = pixel(ink.r+(base.r-ink.r)*f,ink.g+(base.g-ink.g)*f,
                           ink.b+(base.b-ink.b)*f,row[x]>>24);
        }
    }
}

inline void install(std::vector<uint32_t>& atlas, unsigned carrier, int w, int h)
{
    const bool right = carrier == 492;
    if ((!right && carrier != 484) || w != (right ? 100 : 84) ||
        h != (right ? 84 : 60) || atlas.size() != size_t(32*w*h)) return;

    // Axis and blade coordinates from the HD art tool, in atlas texels.
    const float a = right ? .891f : 1.f, b = right ? .454f : .012f;
    const float norm = hypotf(a,b);
    const float ax = a/norm, ay = b/norm;
    for (int phase=0; phase<32; ++phase)
    {
        const float angle = (4-phase)*.19634954085f;
        const float shear = .205f*cosf(angle)*sinf(angle);
        auto* frame = atlas.data()+phase*w*h;
        for (int y=0; y<h; ++y)
        {
            auto* row = frame+y*w;
            // Read only from higher x in this row, so no extra atlas is needed.
            for (int x=0; x<w; ++x)
            {
                const float dx = x+.5f-(right ? 54.2f : 36.68f);
                const float dy = y+.5f-(right ? 35.4f : 27.8f);
                const float u = dx*ax+dy*ay, v = dy*ax-dx*ay;
                const float distance = fabsf(v);
                if (!right)
                {
                    // Version B from the clearance study. Move the left paddle
                    // four pixels and skip two plain columns at its centre.
                    if (x<=5) continue;
                    // The dark inner lip ends at column 58. Hide the entire
                    // old bearing, including its fringe beyond the red line.
                    if (x>=59) { row[x]=0; continue; }
                    const float outside = fabsf(u+4.f-shear*v)-23.2f;
                    if (distance>4.2f || outside<.92f)
                    {
                        row[x] = distance<5.2f && outside>1.3f ? 0u : row[x+(x<33 ? 3 : 5)];
                        continue;
                    }
                    if (u<=-29.44f+.7f) continue;
                }
                else
                {
                    // Keep the paddle and cast shadow. Both old end caps had
                    // off-centre highlights. Round the ends of the same rod
                    // in its own coordinates, just inside the two sockets.
                    if (distance>4.4f || fabsf(u-shear*v)<24.85f) continue;
                }
                const float end = right ? std::max(0.f,std::max(-42.2f-u,u-47.8f)) : 0.f;
                const float radial = hypotf(v,end);
                const float alpha = Clamp(2.40f-radial,0.f,1.f);
                const float r = radial/1.94f;
                float tone = 76.f+97.f*sqrtf(std::max(0.f,1.f-r*r))-(right ? 5.f : 21.f)*v;
                if (!right && x==58) tone*=.48f; // Recess under the black lip.
                row[x] = pixel(tone+7.f,tone+10.f,tone+12.f,channel(255.f*alpha));
            }
        }
    }
}
}
