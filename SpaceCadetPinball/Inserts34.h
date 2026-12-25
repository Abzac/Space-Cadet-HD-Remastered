#pragma once
// Material study. Project onto the real seats once at load; no per-frame lens pass.
// All coordinates are 4x table texels. The same edge, depth and aperture are
// shared by the glass on the board and its illuminated DAT counterpart.
namespace inserts34 {
struct Seat {
    int id,rest,x,y,w,h;
    float rim;
    Rgb tint,lit;
    bool triangle;
    float p[6];
};
static constexpr Seat seats[]={
#include "InsertSeats34.inc"
};
inline float unit(float x){return Clamp(x,0.f,1.f);}
inline float ease(float x){x=unit(x);return x*x*(3.f-2.f*x);}
inline float sq(float x){return x*x;}
inline Rgb blend(Rgb a,Rgb b,float t){return {a.r+t*(b.r-a.r),a.g+t*(b.g-a.g),a.b+t*(b.b-a.b)};}
// The two approved texture sheets each contain the unlit and lit image.
// Map the same surface to both states, before relocating the rail markers.
struct Pane {
    const Seat& s;
    const decals35::Art& sheet;
    float ox{},oy{},xx{},xy{},yx{},yy{},biasX{},biasY{};
    Pane(const Seat& seat,const decals35::Art& art):s(seat),sheet(art) {
        const float* p=s.p;
        if(!s.triangle){
            ox=p[0];oy=p[1];
            // The original round sample subtends 40.6 of 44 table texels.
            const float dx=404.f/(p[2]*.923f),dy=404.f/(p[3]*.923f);
            const float c=s.id==229?.9804f:1.f, t=s.id==229?.1972f:0.f;
            xx=c*dx;xy=-t*dx;yx=t*dy;yy=c*dy;
            biasX=biasY=443.f;
            return;
        }
        // Face the highlight towards the light at upper left, even when
        // the insert points sideways. Preserve each lens's three corners.
        int a=0;
        for(int i=2;i<=4;i+=2)
            if(.78f*p[i]+p[i+1]<.78f*p[a]+p[a+1])a=i;
        int b=(a+2)%6,c=(a+4)%6;
        if(p[c]-p[c+1]>p[b]-p[b+1])std::swap(b,c);
        const float fx=p[b]-p[a],fy=p[b+1]-p[a+1];
        const float gx=p[c]-p[a],gy=p[c+1]-p[a+1];
        const float det=fx*gy-fy*gx;
        // Scale about the incenter to preserve a constant-width dark edge.
        const float A=hypotf(fx-gx,fy-gy),B=hypotf(gx,gy),C=hypotf(fx,fy);
        const float t=.116f/(A+B+C);
        ox=p[a]+t*(B*fx+C*gx);oy=p[a+1]+t*(B*fy+C*gy);
        const float k=1.f/(det*.884f);
        xx=(845.f*gy-422.f*fy)*k;xy=(-845.f*gx+422.f*fx)*k;
        yx=-758.f*fy*k;yy=758.f*fx*k;
        biasX=20.f;biasY=98.f;
    }
    static Rgb pigment(Rgb v,const Rgb& tint,bool on) {
        // Match the hue, saturation and exposure of the approved olive glass.
        // For coloured lamps separate the dye from the white softbox reflection.
        const float l=.213f*v.r+.715f*v.g+.072f*v.b;
        if(tint.r>.8f && tint.g>(on?.76f:.72f) && tint.b<.32f){
            const float cs=on?.996195f:.978148f,sn=on?.087156f:.207912f;
            const float k=on?.97f:.70f,ev=on?1.055f:.95f;
            const float r=l+cs*(v.r-l)+sn*(v.b-l);
            const float g=l+cs*(v.g-l)+sn*(.143f*v.r+.140f*v.g-.283f*v.b);
            const float b=l+cs*(v.b-l)+sn*(l-v.r);
            return {ev*(l+k*(r-l)),ev*(l+k*(g-l)),ev*(l+k*(b-l))};
        }
        // The renderer adds light from this texture again over the table.
        // Leave headroom for bloom at the centre of coloured lenses.
        const float white=on?.80f*v.b:9.f+.91f*v.b;
        const float body=std::max(0.f,(on?.44f*v.r+.56f*v.g:.91f*v.r)-v.b);
        const float boost=on?1.09f:1.f;
        return {white+body*boost*tint.r,white+body*boost*tint.g,white+body*boost*tint.b+(on?0.f:5.f)};
    }
    void sample(float x,float y,Rgb& dark,Rgb& light) const {
        const float u=xx*(x-ox)+xy*(y-oy)+biasX;
        const float v=yx*(x-ox)+yy*(y-oy)+biasY;
        auto get=[&](bool on) {
            const auto ink=on?Rgb{42,36,23}:Rgb{14,17,26};
            if(u<0 || u>=887 || v<0 || v>=887)return ink;
            auto p=sheet.at(u+(on?887:0),v);
            auto glass=pigment(rgb(p),on?s.lit:s.tint,on);
            return blend(ink,glass,(p>>24)/255.f);
        };
        dark=get(false);light=get(true);
        if(s.id==228){
            const float shade=.72f*ease(.5f+(16.8f+.3f*(x-16.f)+.009f*sq(x-16.f)-y)/6.4f);
            dark=blend(dark,{},shade);
        }
    }
};
struct Fill {int x,y; Rgb c; float opacity;};
struct Material {
    std::vector<Fill> rest;
    struct Fit {
        int frameX{},frameY{};  // origin displacement in table texels
        float dx{},dy{};       // remaining displacement inside the frame
    };
    Fit fitGlass(const Seat& s,SpriteArt& art) {
        int ix=0,iy=0;
        // The cleaned #138 seat aligns with the unshifted glass.
        switch(s.id){
        case 134: ix=1;iy=-1;break;
        case 149: ix=1;iy=-2;break;
        case 165: case 172: case 176: case 182: case 183: case 184: ix=1;break;
        case 230: case 231: break;
        default: return {};
        }
        auto& layer=art.frames[0];
        if(layer.depth.size()!=layer.coverage.size())return {};
        const auto mask=layer.coverage;
        const auto depth=layer.depth;
        const bool half=s.id==230 || s.id==231;
#ifdef SPACECADET_CLIP_AUDIT
        if(s.id==182 && SDL_getenv("SEAM_TRY3"))ix=3;
#endif
        // A native slot is four texels wide. Move it only if the substantial
        // part of the mask would otherwise cross the edge of its own sprite.
        const float dx=half?(s.id==230?.5f:-.5f):float(ix);
        const float dy=float(iy);
        for(int y=0;y<s.h;++y)for(int x=0;x<s.w;++x){
            if(mask[y*s.w+x]<=fringeAlpha)continue;
            if(x+ix>=s.w || x+ix<0)art.mountX=ix>0?1:-1;
            if(y+iy>=s.h || y+iy<0)art.mountY=iy>0?1:-1;
        }
        Fit fit{art.mountX*S,art.mountY*S,dx-art.mountX*S,dy-art.mountY*S};
        auto at=[&](const std::vector<uint8_t>& m,int x,int y)->int {
            return x>=0 && x<s.w && y>=0 && y<s.h ? m[y*s.w+x] : 0;
        };
        for(int y=0;y<s.h;++y)for(int x=0;x<s.w;++x){
            const int i=y*s.w+x;
            const int u=x-int(fit.dx),v=y-int(fit.dy);
            const int next=half?u+(dx>0?-1:1):u;
            const int a=at(mask,u,v),b=at(mask,next,v);
            layer.coverage[i]=uint8_t((a+b+1)/2);
            if(a||b)layer.depth[i]=depth[v*s.w+(a>=b?u:next)];
        }
        // The backing already includes a pale lip. Cover only the newly
        // exposed crescent, accounting for the glass painted over it later.
        for(int y=0;y<s.h;++y)for(int x=0;x<s.w;++x){
            const int old=mask[y*s.w+x];
            const int now=at(layer.coverage,x-fit.frameX,y-fit.frameY);
            if(old>now)rest.push_back({s.x+x,s.y+y,{14,17,26},float(old-now)/(255-now)});
        }
        return fit;
    }
    void installLights(const std::string& dir) {
        decals35::Art round(dir+"round-39.argb",1774,887),tri(dir+"tri-39.argb",1774,887);
        if(!round.texels || !tri.texels)return;
        for(const auto& s:seats) {
            SpriteArt* art=nullptr;
            for(auto& entry:assets)if(entry.second.group==unsigned(s.id)){art=&entry.second;break;}
            Layer* layer=art?&art->frames[0]:nullptr;
            if(!layer || !layer->authored || !layer->image || layer->image->w!=s.w || layer->image->h!=s.h ||
               layer->coverage.size()!=size_t(s.w*s.h))continue;
            // The violet apron masks two lenses with the adjacent posts.
            // Close isolated holes on the glass side only, on both states.
            if(s.id==214) {
                for(int y=21;y<=24;++y){
                    auto line=layer->coverage.data()+y*s.w;
                    if(y>=23)std::fill(line+20,line+23,255);
                    line[23]=255;
                    line[24]=y==21?220:255;
                }
            }
            if(s.id==215){
                layer->coverage[12*s.w+29]=255;
                for(int y=17;y<=21;++y){
                    auto line=layer->coverage.data()+y*s.w;
                    std::fill(line+25,line+29,255);
                }
            }
            const Fit fit=fitGlass(s,*art);
            Pane pane(s,s.triangle?tri:round);
            for(int y=0;y<s.h;++y){
                auto row=decals35::row(layer->image,y);
                for(int x=0;x<s.w;++x){
                    const float mask=layer->coverage[y*s.w+x]/255.f;
                    if(mask<=0.f)continue;
                    Rgb dark{},light{};
                    constexpr int ss=6;
                    for(int i=0;i<ss;++i)for(int j=0;j<ss;++j) {
                        Rgb off{},on{};
                        pane.sample(x-fit.dx+(i+.5f)/ss,y-fit.dy+(j+.5f)/ss,off,on);
                        dark.r+=off.r;dark.g+=off.g;dark.b+=off.b;
                        light.r+=on.r;light.g+=on.g;light.b+=on.b;
                    }
                    const float k=1.f/(ss*ss);
                    row[x]=pixel(light.r*k,light.g*k,light.b*k,row[x]>>24);
                    if(s.id==s.rest)
                        rest.push_back({s.x+fit.frameX+x,s.y+fit.frameY+y,{dark.r*k,dark.g*k,dark.b*k},mask});
                }
            }
        }
    }
    void installGlass(SDL_Surface* board)const {
        if(!board || board->w!=365*S || board->h!=470*S)return;
        // Remove the old printed fringe before laying down the fitted glass.
        // Apply identical weights to all lighting variants. Never move a socket
        // or sample across the adjacent red rail or cyan line.
        struct Touch { uint16_t x,y; uint8_t weight,tint; };
        static constexpr Touch ink[]={
#include "SocketInk76.inc"
#include "SocketInk761.inc"
        };
        static constexpr int color[][3]={{14,17,26},{18,35,59},{18,29,53}};
        for(const auto& p:ink){
            auto& dst=decals35::row(board,p.y)[p.x];
            const auto old=rgb(dst);
            const auto& to=color[p.tint];
            auto mix=[&](float v,int channel){return float((int(v)*(16-p.weight)+to[channel]*p.weight+8)>>4);};
            dst=pixel(mix(old.r,0),mix(old.g,1),mix(old.b,2),dst>>24);
        }
        // A few of the original sockets retain fragments of yellow glass
        // beyond the replacement gasket. Rejoin only the dark backing in
        // that sector. Keep the cyan lines and the neighbouring metal intact.
        auto seatEdge=[&](float x,float y,float a,float b,float nx,float ny,Rgb backing){
            for(int j=int(y)-16;j<=int(y)+16;++j){
                auto line=decals35::row(board,j);
                for(int i=int(x)-19;i<=int(x)+19;++i){
                    const float u=(i+.5f-x)/a,v=(j+.5f-y)/b;
                    const float d=(hypotf(u,v)-1.f)*b;
                    if(d<-.6f || d>4.5f)continue;
                    const auto prev=rgb(line[i]);
                    const float fade=ease((38.f-prev.b)/16.f)*ease((55.f-prev.g)/23.f)*
                        ease((nx*u+ny*v-.14f)*2.1f)*ease((4.5f-d)/1.8f)*ease((d+.6f)/.8f);
                    if(!fade)continue;
                    const auto edge=blend({10,13,22},backing,ease((d-.05f)/1.8f));
                    const auto c=blend(prev,edge,fade);
                    line[i]=pixel(c.r,c.g,c.b,line[i]>>24);
                }
            }
        };
        seatEdge(522.5f,349.5f,14.2f,11.f,1,0,{24,31,53});
        seatEdge(350.8f,189.f,13.8f,11.f,.75f,-.72f,{18,28,53});
        seatEdge(302.8f,487.f,11.4f,9.7f,-.96f,.55f,{23,32,55});
        // The large white annulus above the right ejector is printed on
        // the backing, outside lite7's own mask. Darken only the mounting.
        // Leave the glass and actual spill light to their existing layers.
        constexpr float cx=1089.5f,cy=827.5f;
        const auto fall=[](float d,float width){return expf(-sq(d/width));};
        for(int y=808;y<=847;++y) {
            auto row=reinterpret_cast<Uint32*>(static_cast<Uint8*>(board->pixels)+y*board->pitch);
            for(int x=1070;x<=1109;++x) {
                const float u=x+.5f-cx,v=y+.5f-cy;
                const float dx=u-.53f,dy=v-.44f;
                const float r=hypotf(dx,dy*1.032f);
                const float mask=ease(hypotf(u,v)-12.5f)*ease(19.1f-r);
                if(!mask)continue;
                const float angle=atan2f(dy,dx);
                const float glint=fall(angle-2.27f,.33f), bounce=fall(angle-.16f,.52f);
                const float steel=10.f+fall(r-14.9f,1.58f)*(48.f+106.f*glint+17.f*bounce)
                                 +26.f*fall(r-15.15f,.62f)*glint;
                const auto c=blend(rgb(row[x]),{steel,steel+3.f,steel+10.f},mask);
                row[x]=pixel(c.r,c.g,c.b,row[x]>>24);
            }
        }
        for(const auto& f:rest) {
            auto row=reinterpret_cast<Uint32*>(static_cast<Uint8*>(board->pixels)+board->pitch*f.y);
            const Rgb c=blend(rgb(row[f.x]),f.c,f.opacity);
            row[f.x]=pixel(c.r,c.g,c.b,row[f.x]>>24);
        }
    }
};
} // namespace inserts34
