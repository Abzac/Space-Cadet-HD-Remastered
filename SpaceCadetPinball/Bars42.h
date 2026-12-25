#pragma once

// Run once at load, after the launcher face pass for lit
// sprites and after the rail, crosspieces and contact shadows on each plate.
namespace bars42 {
using launchStudy::Bridge;
using launchStudy::Face;
using launchStudy::Point;

// Inner arc, from insert_seats.py BAND in the same 4x table coordinate
// system as the six launcher faces. Keep the existing metal lip in place.
constexpr Bridge inner[]={
    {142,952,232,{960.8f,265.6f},{1002.8f,236.7f},{1015.2f,247.3f},{973.2f,276.4f}},
    {141,1000,300,{1008.7f,323.2f},{1066.5f,302.8f},{1073.5f,316.5f},{1015.4f,337.1f}},
    {140,1028,384,{1034.7f,387.5f},{1101.5f,392.5f},{1102.5f,407.5f},{1035.3f,402.5f}},
    {139,1012,460,{1027.f,463.2f},{1089.9f,485.6f},{1084.1f,500.4f},{1021.f,477.8f}}
};

inline Rgb glass(const Face& q,bool blue,bool lit) {
    using namespace launchStudy;
    // Both families retain the original unrounded, projected ends.
    // Only the inner arc has an inset 1.16-texel metal bezel.
    const float u=Clamp(q.u*(blue?1.04f:1.f),-1.f,1.f);
    const float v=Clamp(q.v*(blue?1.16f:1.f),-1.f,1.f);
    const float edge=std::min(q.x,q.y)-(blue?1.16f:0.f);
    const float body=ease((edge+.25f)/1.45f);
    const float cap=ease((1.f-fabsf(u))*6.5f);
    const float arc=sqrtf(sat(1.f-v*v));
    // Soft reflection at top left and a narrow, coloured return near the
    // lower lip. They follow the surface as the track turns.
    const float band=v+.62f-.055f*u*u;
    const float highlight=cap*(36.f*bell((u+.49f)/.39f)*bell(band/.15f)
                               +16.f*bell((u+.24f)/.75f)*bell(band/.28f));
    const float returnLight=cap*bell((v-.78f)/.155f)*(.64f+.31f*u);
    if(lit){
        // Keep a coloured perimeter and reserve headroom for in-game bloom.
        const float broad=arc*(.65f+.35f*cap)*(.99f-.21f*u*u);
        const float core=bell(v/.64f)*bell(u/.86f);
        Rgb c=blue ? Rgb{30.f+53.f*broad+49.f*core,51.f+79.f*broad+56.f*core,143.f+110.f*broad}
                   : Rgb{151.f+101.f*broad,96.f+124.f*broad+27.f*core,9.f+24.f*broad+104.f*core};
        c=add(c,highlight*.34f+returnLight*11.f);
        return scale(c,.69f+.31f*body);
    }
    const float fill=(.39f+.61f*arc-.10f*v)*(.96f-.14f*u)*(.70f+.30f*cap);
    Rgb c=scale(blue?Rgb{31,26,103}:Rgb{94,96,22},fill);
    c=add(c,8.f+highlight);
    const Rgb bounce=blue?Rgb{12,14,43}:Rgb{40,36,3};
    c={c.r+bounce.r*returnLight,c.g+bounce.g*returnLight,c.b+bounce.b*returnLight};
    return blend(blue?Rgb{16,14,34}:Rgb{34,34,12},c,.42f+.58f*body);
}

inline void paint(SDL_Surface* dst,const Bridge& b,bool blue,bool lit){
    using namespace launchStudy;
    const int x0=lit?0:b.x,y0=lit?0:b.y;
    const int w=std::min(dst->w-x0,int(ceilf(std::max(b.b.x,b.c.x)))-b.x+3);
    const int h=std::min(dst->h-y0,int(ceilf(std::max(b.c.y,b.d.y)))-b.y+3);
    for(int y=0;y<h;++y){
        auto out=row(dst,y0+y)+x0;
        for(int x=0;x<w;++x){
            Point p{b.x+x+.5f,b.y+y+.5f};
            const Face face(p,b);
            const float weight=blue?ease((std::min(face.x,face.y)-.78f)/.80f):face.coverage();
            if(weight<=0.f)continue;
            Rgb sum{};
            constexpr int samples=4;
            for(int j=0;j<samples;++j)for(int i=0;i<samples;++i){
                Point offset{(i+.5f)/samples-.5f,(j+.5f)/samples-.5f};
                auto c=glass(Face(p+offset,b),blue,lit);
                sum.r+=c.r;sum.g+=c.g;sum.b+=c.b;
            }
            auto c=scale(sum,1.f/(samples*samples));
            const auto prior=rgb(out[x]);
            if(blue)c=blend(prior,c,weight);
            else if(!lit){
                // The board already contains the old premultiplied face.
                // Replace that contribution without touching the background.
                const auto old=face.glass(false);
                c={prior.r+weight*(c.r-old.r),prior.g+weight*(c.g-old.g),prior.b+weight*(c.b-old.b)};
            }
            out[x]=pixel(c.r,c.g,c.b,out[x]>>24);
        }
    }
}

inline void install(Layer& l,unsigned id){
    if(!l.authored || !l.image || S!=4)return;
    for(const auto& b:launchStudy::bridges)if(id==b.id)paint(l.image,b,false,true);
    for(const auto& b:inner)if(id==b.id)paint(l.image,b,true,true);
}
inline void board(SDL_Surface* plate){
    if(!plate || S!=4 || plate->w!=1460 || plate->h!=1880)return;
    for(const auto& b:launchStudy::bridges)paint(plate,b,false,false);
    for(const auto& b:inner)paint(plate,b,true,false);
}
} // namespace bars42
