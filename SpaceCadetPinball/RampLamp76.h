#pragma once
// The rectangular blue indicator sits behind the far edge of the ramp.
// In the original mask its bottom edge follows the low-resolution dither.
// Reuse the two glass finishes but share the same subpixel opening.
namespace rampLamp76 {
using violetRamp::soft;
using violetRamp::mix;
using violetRamp::row;
struct Edge {
    float top,side,lower,strap,aperture;
    Edge(float x,float y) {
        top=(y-520.2f+.207f*(x-282.f))*.979f;
        const float left=(x-282.8f-.239f*(y-521.f))*.973f;
        const float right=(329.05f+.310f*(y-510.f)-x)*.955f;
        side=std::min(left,right);
        float dx=337.f-x;
        lower=(529.6f+.0053f*dx*dx+.078f*dx-y)*.94f;
        // The small rounded corner of the retaining strap is in front.
        strap=std::max(536.4f-.46f*(x-292.f)-y, x-292.6f-.748f*(y-536.f));
        const float corner=std::min(0.f,side-1.6f);
        const float head=std::min(0.f,top-2.95f);
        const float inside=std::min({top-1.35f,side,1.6f-hypotf(corner,head),lower,strap});
        aperture=soft(.5f+inside/1.53f);
    }
};
void install(SDL_Surface* dst,Layer* lamp=nullptr) {
    if(!dst || S!=4 || (lamp?(dst->w!=60 || dst->h!=36 || !lamp->authored || lamp->coverage.size()!=2160 ||
            lamp->depth.size()!=2160):(dst->w!=1460 || dst->h!=1880)))return;
    const int ox=lamp?0:280,oy=lamp?0:508;
    if(!lamp){
        // Remove the short vertical spur in the cyan print above lite20,
        // preserving the brightness gradient along the upper curve.
        for(int y=464;y<=468;++y){
            auto line=row(dst,y);
            for(int x=305;x<=310;++x){
                const Rgb edge=mix(rgb(line[304]),rgb(line[311]),(x-304.f)/7.f);
                const Rgb c=mix(edge,rgb(line[x]),y==468?.21f:0.f);
                line[x]=pixel(c.r,c.g,c.b,line[x]>>24);
            }
        }
    }
    Uint32 src[36][60];
    for(int y=0;y<36;y++)std::copy_n(row(dst,oy+y)+ox,60,src[y]);
    for(int y=0;y<36;y++)for(int x=0;x<60;x++){
        auto& dstPixel=row(dst,oy+y)[ox+x];
        const Edge e(280.5f+x,508.5f+y);
        auto c=rgb(src[y][x]);
        if(lamp)lamp->coverage[y*60+x]=channel(255.f*e.aperture);
        if(e.side < -1.9f || e.top < -1.75f || e.lower < -1.4f || e.strap < -1.f)continue;
        // Interpolate the missing pieces from the interior of this same
        // face. Do not copy any old mask fringe or pull in the red rail.
        const float bottom=std::min(e.lower,e.strap);
        const float side=soft((1.7f-e.side)/1.9f);
        const float tail=soft((4.3f-bottom)/2.8f);
        const int ax=Clamp(x+(x<19?1:-1)*int(ceilf(std::max(0.f,3.f-e.side))),4,51);
        const int ay=Clamp(y-int(ceilf(std::max(0.f,6.6f-bottom))),1,(x<20?22:28));
        if(lamp){
            if(e.aperture<=0)continue;
            const int ty=std::max(ay,Clamp(int(15.7f-.207f*ax),3,18));
            c=mix(c,rgb(src[ty][ax]),std::max(side,tail));
        }else{
            // Continue the narrow metal top rail. Avoid drawing a second
            // lip inside the glass or altering the underlying silver strap.
            if(bottom<0.f && e.strap<e.lower)continue;
            const Rgb glass=mix(c,rgb(src[ay][ax]),tail);
            const float metal=77.f*expf(-e.top*e.top/0.61f)*soft((e.side+1.4f)/1.45f);
            const Rgb trim{9.f+metal,12.f+metal,24.f+.91f*metal};
            const float seam=soft((e.side+1.8f)/1.45f)*soft((e.top+1.7f)/1.15f)
                              *soft((e.lower+1.4f)/1.5f)*soft((e.strap+.1f)/.8f);
            c=mix(c,mix(trim,glass,e.aperture),seam);
        }
        dstPixel=pixel(c.r,c.g,c.b,dstPixel>>24);
    }
}
} // namespace rampLamp76
