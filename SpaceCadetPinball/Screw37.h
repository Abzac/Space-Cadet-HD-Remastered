#pragma once

namespace screw37 {
// The outer sweep repaints a strip of dark enamel beyond the red line.
// Save this plate's own screw before the sweep takes off its left edge.
inline void install(SDL_Surface* board) {
    if (!board || S!=4 || board->w!=1460 || board->h!=1880) return;
    using decals35::row;
    uint32_t head[19][23];
    for (int j=0;j<19;++j)
        std::copy_n(row(board,308+j)+1168,23,head[j]);
    launchStudy::install(board);

    // Two texels right and one up clear the new stripe without resampling
    // the slot or changing the perspective of the original oval.
    const auto radius=[](float u,float v){ return u*u+1.5f*v*v; };
    for (int y=307;y<=325;++y) for (int x=1168;x<=1191;++x) {
        const float u=x-1180.5f, v=y-315.5f;
        const bool inside=x>=1170 && radius(u,v)<=116.f;
        if (!inside && radius(u+2,v-1)>116.f) continue;
        auto& dst=row(board,y)[x];
        const auto base=rgb(dst);
        if (x<1176 && base.r>base.g+18) continue; // protect the antialiased rail edge
        auto c=rgb(row(board,304)[x]);
        if (inside) {
            c=rgb(head[y-307][x-1170]);
            // The old red lip bled into the shadow on the lower left.
            if (u < -4 && v >= -2) c.r=std::min(c.r,c.g+9.f);
        }
        dst=pixel(c.r,c.g,c.b,dst>>24);
    }
}
}
