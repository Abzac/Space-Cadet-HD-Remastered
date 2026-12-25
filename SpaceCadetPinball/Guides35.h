#pragma once
#include "GuideProfile35.h"

// The two wireforms and the V on the printed field are part of the fixed
// cabinet plate. Work in its native 4x coordinates, before computing variants.
namespace guides35 {
using guideProfile35::curve;
using guideProfile35::bell;
inline Rgb lerpRGB(Rgb a, Rgb b, float t) {
    return {a.r+t*(b.r-a.r), a.g+t*(b.g-a.g), a.b+t*(b.b-a.b)};
}

// s measures distance along the rail. q is the signed distance from its
// axis, positive on the side facing the drain, for either side of the table.
template<class Paint>
inline void band(SDL_Surface* board, float x0,float y0,float x1,float y1, Paint paint) {
    const float len=hypotf(x1-x0,y1-y0);
    const float dx=(x1-x0)/len, dy=(y1-y0)/len, sign=dx>0 ? 1.f : -1.f;
    const int first=int(std::min(x0,x1))-26, last=int(std::max(x0,x1))+26;
    for(int y=int(y0)-22; y<int(y1)+26; ++y) {
        auto row=reinterpret_cast<Uint32*>(static_cast<Uint8*>(board->pixels)+y*board->pitch);
        const float v=y+.5f-y0;
        for(int x=first; x<=last; ++x) {
            const float u=x+.5f-x0;
            const float q=(-dy*u+dx*v)*sign;
            if(fabsf(q)>16.f) continue;
            const float s=u*dx+v*dy;
            const auto ink=paint(rgb(row[x]),s,q,len);
            row[x]=pixel(ink.r,ink.g,ink.b,row[x]>>24);
        }
    }
}

inline void wire(SDL_Surface* plate, bool left) {
    // Measured axes of the two straight rails in Maxis, registered to
    // the HD posts. The moving rubber is rendered separately above them.
    const auto& rail=left?guideProfile35::leftRail:guideProfile35::rightRail;
    band(plate,rail.x0,rail.y0,rail.x1,rail.y1,
    [left](Rgb paper,float s,float q,float length) {
        const float end=s-length;
        if(s< -9.f || end>22.f || q< -7.f || q>15.f) return paper;
        const float mount=curve((s+8.f)/7.f);

        // Terminate on the printed purple ray. The 7.4 plate has a second
        // small metallic tab here, partially hidden by the flipper at rest.
        const float tip=curve((end+3.f)/4.f)*curve((22.f-end)/3.f);
        if(tip>0.f) {
            const float edge=q-(left? .33f:.26f)*end+ .8f;
            const auto seam=lerpRGB({98,25,79},{13,23,43},curve(.5f+edge*.58f));
            paper=lerpRGB(paper,seam,tip*curve((q+6.f)/2.f)*curve((10.f-q)/2.f));
        }

        // Retire the bowed edge of the old rail under a soft, directional
        // contact shadow. Retain the grain, markings and nearby hardware.
        const float run=curve((s-7.f)/15.f)*(1.f-curve((end+1.f)/6.f));
        if(q>3.f) {
            const float reach=left?9.f:9.f+3.45f*bell((s-127.f)/65.f);
            const float oldEdge=curve((reach+1.f-q)*.56f)*curve((paper.g-32.f)*.021f);
            paper=lerpRGB(paper,{19,27,48},run*oldEdge);
        }
        if(q< -3.f && end<0.f) {
            const float neutral=curve((paper.r-78.f)/54.f)*curve((paper.g-76.f)/45.f)
                               *curve((42.f-fabsf(paper.b-paper.r))/22.f);
            const auto under=lerpRGB({12,18,33},{67,20,58},curve((end+20.f)/11.f));
            paper=lerpRGB(paper,under,neutral*run*curve((q+7.f)*.5f));
        }

        const float shadow=bell((q-5.3f)/4.3f)*curve((s-1.f)/10.f)*curve((6.f-end)/7.f);
        paper=lerpRGB(paper,{3,7,18},shadow*.61f);

        const float radial=hypotf(q,std::max(0.f,end));
        const float edge=guideProfile35::edge(radial);
        if(edge<=0.f) return paper;
        const auto steel=guideProfile35::steel(s,q,radial);
        return lerpRGB(paper,{steel.r,steel.g,steel.b},mount*edge);
    });
}

inline void ray(SDL_Surface* plate,bool left) {
    // The lines are broad, muted strokes of ink, crossing the pale cracks.
    // Keep the X switch on top of the left stroke and the violet star
    // on top of both tips. Fade into the existing print at the endpoints.
    band(plate,left?429.33f:1045.33f,left?996.f:964.f,
               left?610.67f:850.27f,left?1453.33f:1452.f,
    [left](Rgb paper,float s,float q,float length) {
        const float begin=left?0.f:-24.f;
        const float end=s-length;
        // The two flanks of the printed star each cut across the stroke at
        // an angle. A square fade here would leave a bright cyan sliver.
        const float flank=(left?21.5f:30.6f)-1.60f*q;
        const float spike=(left?36.f:44.f)+1.4f*(q+7.f);
        const float pen=curve((s-begin)/6.f)*curve((std::min(flank,spike)-end)/3.2f);
        if(pen<=0.f) return paper;
        float coverage=pen;
        if(left) coverage*=1.f-curve((s-46.f)*.16f)*curve((104.f-s)*.12f);
        const float offset=left?1.35f*s/length:-.95f;
        const float d=q-offset;
        const float radius=(left?6.75f:6.25f)+.6f*s/length;
        const float alpha=curve((radius+1.f-fabsf(d))*.53f);
        const float light=bell((d+1.75f)/4.3f)*(left?1.f:.74f);
        const float grain=(std::min(paper.g,91.f)-42.f)*.037f;
        const float roll=grain+1.4f*sinf(s*.019f)-5.f*s/length;
        const Rgb pigment={48.f+11.f*light+roll,53.f+12.f*light+roll,90.f+13.f*light+roll};
        const auto fringe=lerpRGB(paper,{19,24,49},.74f*curve((radius+2.35f-fabsf(d))*.55f));
        return lerpRGB(paper,lerpRGB(fringe,pigment,alpha),coverage);
    });
}

inline void install(SDL_Surface* plate) {
    if(!plate || plate->w!=1460 || plate->h!=1880) return;
    for(bool left : {true,false}) {
        wire(plate,left);
        ray(plate,left);
    }
}
}
