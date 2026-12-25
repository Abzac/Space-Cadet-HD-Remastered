#pragma once
// Cross with the existing metallic rim and projected mission arrows.
namespace arrows42 {
using inserts34::unit;
using inserts34::ease;
using inserts34::blend;
using inserts34::sq;

// lite77. Work in the slightly foreshortened seat of the original HD cross.
// The mounting lip stays cool in both states. The softer broad highlight
// belongs to the coloured glass, inside the dark gasket.
inline void cross(SDL_Surface* dst, int ox, int oy, bool lit)
{
    constexpr int n = 4;
    for (int y=0;y<56;++y) for (int x=0;x<60;++x)
    {
        auto& p = decals35::row(dst,oy+y)[ox+x];
        const auto old = rgb(p);
        Rgb total{};
        float inset=0.f;
        for (int j=0;j<n;++j) for (int i=0;i<n;++i)
        {
            const float u=(x+(i+.5f)/n-30.f)/30.f;
            const float v=(y+(j+.5f)/n-30.f)/26.f;
            const float a=fabsf(u+v)*.70710678f, b=fabsf(v-u)*.70710678f;
            const float dx=std::max(a,b)-.895f, dy=std::min(a,b)-.235f;
            const float d=26.f*(.095f-hypotf(std::max(dx,0.f),std::max(dy,0.f))
                               -std::min(std::max(dx,dy),0.f));
            inset+=d;
            const float lip=(49.f-15.f*u-20.f*v)*expf(-sq((d-.77f)/.66f));
            Rgb metal{10.f+lip,14.f+lip,24.f+.98f*lip};
            const float h=.62f*ease((d-1.6f)/6.f)+.38f*unit(1.f-u*u-v*v);
            const float glare=expf(-sq((u+.42f)/.27f)-sq((v+.5f)/.115f))
                             +.45f*expf(-sq((u-.39f)/.22f)-sq((v+.5f)/.09f))
                             +.24f*expf(-sq((v-.43f)/.23f)-sq(u/.55f));
            Rgb glass=lit ? blend({142,17,21},{253,93,69},h)
                          : blend({9,14,46},{31,46,117},h);
            glass=blend(glass,{243,246,255},glare*(lit?.19f:.33f));
            auto c=blend(metal,glass,ease((d-1.9f)/1.1f));
            if (!lit) c=blend(old,c,ease((d+.65f)/.95f));
            total.r+=c.r; total.g+=c.g; total.b+=c.b;
        }
        Rgb face{total.r/(n*n),total.g/(n*n),total.b/(n*n)};
        // Trial 41's metal is already in both original images. Join
        // the new glass at the dark inner gasket, inside the silver.
        const float edge=inset/(n*n);
        if (edge<=1.84f) continue;
        if (edge<2.35f) face=blend(old,face,ease((edge-1.84f)/.51f));
        p=pixel(face.r,face.g,face.b,p>>24);
    }
}

inline void board(SDL_Surface* plate)
{
    if (plate && plate->w==1460 && plate->h==1880)
        cross(plate,432,1036,false);
}

// lite300 through lite322 project onto the playfield. Recover the local
// intensity from the XP colour difference against the same unlit area.
// Only the illumination varies. Keep the HD silhouette, including cutouts.
inline void install(Layer& l, unsigned id, SDL_Surface* plate)
{
    if (!l.authored || !l.image || S!=4) return;
    if (id==179 && l.image->w==60 && l.image->h==56)
        cross(l.image,0,0,true);
    if (id<232 || id>254) return;
    const gdrv_bitmap8 *stamp=nullptr, *base=nullptr;
    for (const auto& entry:assets)
    {
        if (entry.second.group==107) base=entry.first;
        if (&entry.second.frames[0]==&l) stamp=entry.first;
    }
    if (!plate || !stamp || !base || !stamp->BmpBufPtr1 || !base->BmpBufPtr1) return;
    const int w=stamp->Width, h=stamp->Height;
    const int ox=stamp->XPosition-base->XPosition, oy=stamp->YPosition-base->YPosition;
    if (w*S!=l.image->w || h*S!=l.image->h || ox<0 || oy<0 ||
        ox+w>base->Width || oy+h>base->Height || (ox+w)*S>plate->w || (oy+h)*S>plate->h) return;
    std::vector<float> intensity(w*h);
    float peak=.2f;
    for (int y=0;y<h;++y) for (int x=0;x<w;++x)
    {
        const auto on=rgb(stamp->BmpBufPtr1[y*stamp->Stride+x].Color);
        const auto off=rgb(base->BmpBufPtr1[(oy+y)*base->Stride+ox+x].Color);
        auto light=[](float a,float b){return unit((a-b)/std::max(52.f,255.f-b));};
        const float k=(light(on.r,off.r)+light(on.g,off.g)+light(on.b,off.b))/3.f;
        intensity[y*w+x]=k;
        peak=std::max(peak,k);
    }
    // Broad white stamps wash themselves out in the additive pass. Measure
    // the projected source area once, and reserve room for that same bloom.
    float area=0, energy=0;
    for(size_t n=0;n<l.coverage.size();++n){
        const float a=l.coverage[n]/(255.f*S*S);
        const auto x=(n%(w*S))/S, y=n/(w*S*S);
        area+=a; energy+=a*intensity[y*w+x];
    }
    const float reserve=Clamp(.48f*(area-29.f)+49.f*(energy/(std::max(area,1.f)*peak)-.63f),0.f,25.f);
    for (int y=0;y<h*S;++y) for (int x=0;x<w*S;++x)
    {
        if (!l.coverage.empty() && !l.coverage[y*w*S+x]) continue;
        auto& p=decals35::row(l.image,y)[x];
        const auto old=rgb(p);
        const float u=(x+.5f)/S-.5f, v=(y+.5f)/S-.5f;
        const int ax=int(floorf(u)), ay=int(floorf(v));
        float weight=0, brightness=0;
        Rgb tint{};
        for (int j=ay-1;j<=ay+2;++j) for (int i=ax-1;i<=ax+2;++i)
        {
            if (i<0 || i>=w || j<0 || j>=h) continue;
            const float f=expf(-1.48f*(sq(i-u)+sq(j-v)));
            const float k=f*intensity[j*w+i];
            const auto c=rgb(stamp->BmpBufPtr1[j*stamp->Stride+i].Color);
            const float m=(c.r+c.g+c.b)/3.f;
            tint.r+=k*(c.r-m); tint.g+=k*(c.g-m); tint.b+=k*(c.b-m);
            brightness+=k;
            weight+=f;
        }
        // Leave headroom for bakeLamp's additive bloom on the bright spine.
        const float heat=unit(brightness/(weight*peak*.9f));
        const float bevel=unit((std::max(old.r,std::max(old.g,old.b))-164.f)/82.f);
        const float y0=95.f+52.f*bevel+73.f*heat-reserve;
        const float t=.17f/std::max(.06f,brightness);
        // The red flame should shine through the feathered edge. Do not
        // stamp an opaque grey shadow over the brighter ink beneath it.
        const auto under=rgb(decals35::row(plate,oy*S+y)[ox*S+x]);
        const auto light=[](float level,float ink){return std::max(level,ink-35.f);};
        p=pixel(light(y0-9.f+t*tint.r,under.r),light(y0+t*tint.g,under.g),
                light(y0+14.f+t*tint.b,under.b),p>>24);
    }
}
} // namespace arrows42
