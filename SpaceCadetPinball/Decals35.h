#pragma once

// Trial 40. Place high resolution artwork on the existing HD layers once,
// before the five board palettes are differenced. Keep the DAT depth, anchors,
// animation states, scores and hit shapes unchanged.
namespace decals35 {
struct Art {
    const int w,h;
    uint32_t* texels{};
    Art(const std::string& path, int width,int height): w(width),h(height) {
        size_t n{};
        auto p=SDL_LoadFile(path.c_str(),&n);
        if(n==size_t(w)*h*4) texels=static_cast<uint32_t*>(p);
        else SDL_free(p);
    }
    Art(const Art&)=delete;
    ~Art(){ SDL_free(texels); }
    uint32_t at(float x,float y)const {
        return x<0 || y<0 || x>=w || y>=h ? 0u : texels[int(y)*w+int(x)];
    }
};
inline uint32_t* row(SDL_Surface* s,int y) {
    return reinterpret_cast<uint32_t*>(static_cast<Uint8*>(s->pixels)+y*s->pitch);
}
inline float unit(float x){return Clamp(x,0.f,1.f);}
inline Rgb mix(Rgb a,Rgb b,float t) {
    return {a.r+t*(b.r-a.r),a.g+t*(b.g-a.g),a.b+t*(b.b-a.b)};
}
struct Set {
    Art plate, button, jet;
    explicit Set(const std::string& dir):
        plate(dir+"plate35.argb",2172,724),button(dir+"target35.argb",1254,1254),
        jet(dir+"delta39.argb",1402,1122){}
    void number(SDL_Surface* s) const {
        if(!plate.texels || s->w!=812 || s->h!=1576)return;
        // Work in enamel coordinates. Reprint all four digits with the same
        // spread, tint and perspective, preserving the four screws and rim.
        for(int y=451;y<526;++y)for(int x=282;x<348;++x){
            auto& dst=row(s,y)[x];
            const float k=y-.68f*(x-286), X=x+.105f*(k-460);
            const float mask=unit(std::min(std::min(k-457.6f,482.f-k),std::min(X-288.f,341.3f-X))*1.6f);
            if(!mask)continue;
            const auto o=rgb(dst);
            const float u=(X-289.9f)/49.0f,v=(k-460.f-.8f*u)/19.35f;
            float a=0,ink=0;
            constexpr int samples=8;
            for(int j=0;j<samples;++j)for(int i=0;i<samples;++i) {
                const float dx=((i+.5f)/samples-.5f)*1.28f,dy=((j+.5f)/samples-.5f)*1.28f;
                const float dk=dy-.68f*dx;
                const float q=(u+(dx+.105f*dk)/49.f)*4.f;
                const int m=Clamp(int(q),0,3);
                constexpr float l[]={156,628,1111,1623},r[]={609,1085,1567,2008};
                const float f=(q-m-.064f)/.872f;
                if(f<-.02f || f>1.02f)continue;
                auto p=plate.at(l[m]+f*(r[m]-l[m]),94+571*(v+dk/19.35f));
                const float alpha=float(p>>24)/(255*samples*samples);
                a+=alpha; ink+=alpha*rgb(p).r;
            }
            const float g=5.f*u+.45f*(k-470)+float((x*41+y*29)%7)*.4f;
            auto base=mix(o,{235+g,220+g,211+g},unit((o.r-o.g-18.f)/23.f+.19f));
            const Rgb c=mix(o,mix(base,{a>.01f?58.f+.64f*ink/a:174.f,16,12},a),mask);
            dst=pixel(c.r,c.g,c.b,dst>>24);
        }
    }
    // The shallow seat and domed nickel centre use the same local axes as
    // the red plastic, including the oblique views and the two hit states.
    static Rgb centre(Rgb plastic, float u, float v) {
        // Project the cap in the same local coordinates as the red face.
        // Old half-coverage was .225. Widen only the metal, keeping the
        // narrow recessed bevel so the outer red ring remains prominent.
        constexpr float radius=.38f;
        const float r2=u*u+v*v;
        if(r2>=(radius+.098f)*(radius+.098f))return plastic;
        const float r=sqrtf(r2);
        const float x=u/radius,y=v/radius;
        const float light=-.49f*x-.87f*y;
        const float seat=unit((radius+.098f-r)/.057f);
        const auto recess=mix({205,61,55},{57,9,16},unit(.66f+.48f*light));
        const auto edge=mix(plastic,recess,.86f*seat);
        const float amount=unit(.5f+(radius-r)/.046f);
        if(amount<=0.f)return edge;
        const float z=sqrtf(unit(1.f-x*x-y*y));
        const float glint=expf(-6.f*((x+.32f)*(x+.32f)+(y+.42f)*(y+.42f)));
        const float bounce=unit((y-.38f)*1.8f);
        const float value=76.f+89.f*z+39.f*light+56.f*glint+48.f*bounce;
        const Rgb silver={value+10.f*bounce,value+4.f-12.f*bounce,value+12.f-20.f*bounce};
        return mix(edge,silver,amount);
    }
    void install(Layer& l,unsigned id) const {
        auto s=l.image;
        if(!s)return;
        if(id==2){number(s);return;}
        if(!button.texels || id<442 || id>467 || l.coverage.size()!=size_t(s->w)*s->h)return;
        // Project a single domed button into each pair of native rest/hit
        // rectangles. Bound the true support of the sheared ellipse, leaving
        // a clear subpixel rim even on the most oblique heads.
        const int n=(id-442)/2;
        constexpr float tilts[]={-.035f,.09f,.173f,.035f,.035f,.035f,.068f,.093f,.224f,.213f,.151f,-.004f,.277f};
        const float k=tilts[n], w=float(s->w), h=float(s->h);
        const float ry=(h-2.f)*.5f-(id==459?1.4f:0.f),cy=h*.5f+(id==459?1.4f:0.f),cx=w*.5f-(id==459?1.55f:0.f);
        const float rx=sqrtf(std::max(1.f,(cx-.92f)*(cx-.92f)-k*k*ry*ry));
        constexpr int sub=6;
        for(int y=0;y<s->h;++y)for(int x=0;x<s->w;++x){
            float a=0; Rgb c{};
            for(int sy=0;sy<sub;++sy)for(int sx=0;sx<sub;++sx){
                const float X=x+(sx+.5f)/sub,Y=y+(sy+.5f)/sub;
                // Lower left switch is behind the black and red apron.
                if(n==8 && Y>.90f*X+9.4f)continue;
                const float u=(X-cx-k*(Y-cy))/rx,v=(Y-cy)/ry;
                const float r2=u*u+v*v;
                if(r2>=1)continue;
                const float scale=598.f*(1-.45f*expf(-r2*13.f));
                const auto p=button.at(620+u*scale,632+v*scale);
                auto b=rgb(p);
                b=mix({59,16,22},{23+.9f*b.r,27+.8f*b.g,29+.87f*b.b},(p>>24)/255.f);
                b=centre(b,u,v);
                c.r+=b.r;c.g+=b.g;c.b+=b.b;++a;
            }
            l.coverage[y*s->w+x]=uint8_t(channel(255.f*a/(sub*sub)));
            if(a)row(s,y)[x]=pixel(c.r/a,c.g/a,c.b/a);
        }
    }
    // Three small printed fragments. Their painted centres and cyan keylines
    // are separate from the lamp sprites immediately to the left.
    void fragments(SDL_Surface* s) const {
        struct Pt{float x,y;};
        constexpr Pt shapes[][3]={
            {{726.7f,625.7f},{754.f,621.6f},{729.8f,637.4f}},
            {{726.3f,662.5f},{762.f,684.3f},{721.1f,677.4f}},
            {{682.5f,715.5f},{702.3f,713.1f},{710.1f,736.8f}}
        };
        for(auto& q:shapes){
            const int x0=int(std::min({q[0].x,q[1].x,q[2].x})),x1=int(std::max({q[0].x,q[1].x,q[2].x}));
            const int y0=int(std::min({q[0].y,q[1].y,q[2].y})),y1=int(std::max({q[0].y,q[1].y,q[2].y}));
            for(int y=y0-4;y<=y1+4;++y)for(int x=x0-4;x<=x1+4;++x) {
                float d=100.f;
                for(int i=0;i<3;i++){
                    const auto p=q[i],b=q[(i+1)%3];
                    const float u=b.x-p.x,v=b.y-p.y;
                    d=std::min(d,(u*(y-p.y)-v*(x-p.x))/hypotf(u,v));
                }
                if(d < -3.4f) continue;
                auto& dst=row(s,y)[x];
                const auto c=rgb(dst);
                const float f=float((x*109+y*47+x*y)%33-16)*.49f;
                const Rgb blue={121+f,207+f,235+f},navy={8,15,28};
                auto ink=mix(navy,blue,unit(d+.42f));
                ink=mix(ink,navy,unit(d-2.36f));
                ink=mix(ink,{169+f,61+f,44+f},unit((d-3.13f)*.9f));
                const auto out=mix(c,ink,unit((d+3.4f)*.56f));
                dst=pixel(out.r,out.g,out.b,dst>>24);
            }
        }
    }
    void ship(SDL_Surface* s) const {
        if(!s || !jet.texels || s->w!=1460 || s->h!=1880)return;
        fragments(s);
        // Original printed footprint. Do not lift the green beams or the
        // adjacent blue branches off the playfield when replacing the ink.
        static constexpr float edge[][2]={{481,475.4f},{514,464},{532,445.6f},{556,450},{594,437.2f},
            {579,497},{583,508},{582,516},{577,523},{571,526},{558,526},{547,520},{542,509}};
        for(int y=432;y<=532;++y)for(int x=472;x<=599;++x){
            auto& dst=row(s,y)[x];
            auto c=rgb(dst);
            float d=100.f;
            bool inside=false;
            for(int i=0,j=12;i<13;j=i++){
                const float x0=edge[j][0],y0=edge[j][1],vx=edge[i][0]-x0,vy=edge[i][1]-y0;
                const float q=unit(((x-x0)*vx+(y-y0)*vy)/(vx*vx+vy*vy));
                d=std::min(d,hypotf(x-x0-vx*q,y-y0-vy*q));
                if((y0>y)!=(edge[i][1]>y) && x<x0+(y-y0)*vx/vy)inside=!inside;
            }
            const float t=unit((3.85f+(inside?d:-d))*.85f);
            if(t && !(c.g>c.b+25 && c.g>c.r+24)){
                float g=float((x*53+y*17+x*y)%17-8)*.31f;
                c=mix(c,{26+g,34+g,59+g},t);
            }
            // The light traces on the plate end behind the cockpit rim.
            // Sample along the right beam to carry its tip to the new outline.
            if(x>=573 && x<=590 && y>=507 && y<=524){
                const float u=x-584.5f-(y-520)*.558f;
                const float k=unit(4.5f-fabsf(u))*unit((525-y)/2.f);
                const float at=584.5f+(536-520)*.558f+u;
                const auto src=row(s,536);
                const int ix=int(at);
                auto trace=mix(rgb(src[ix]),rgb(src[ix+1]),at-ix);
                c=mix(c,trace,k*unit((y-507)*.5f));
            }
            Rgb sum{}; float a=0;
            constexpr int sub=5;
            for(int j=0;j<sub;++j)for(int i=0;i<sub;++i) {
                const float X=x+((i+.5f)/sub-.5f)*1.35f,Y=y+((j+.5f)/sub-.5f)*1.35f;
                const auto p=jet.at(12.04011f*X+.069231f*Y-5800.17747f,-.176099f*X+12.257692f*Y-5241.70027f);
                const float l=(p>>24)/(255.f*sub*sub);
                auto b=rgb(p);
                // Keep the new decal's own ink colours in all five palettes.
                sum.r+=b.r*l;sum.g+=b.g*l;sum.b+=b.b*l;a+=l;
            }
            if(a<.999f && t>0 && c.g<c.b+25.f){
                const float u=12.04011f*x+.069231f*y-5800.17747f,v=-.176099f*x+12.257692f*y-5241.70027f;
                float key=0;
                for(int i=-1;i<=1;++i)for(int j=-1;j<=1;++j)
                    key+=(jet.at(u+i*14.f,v+j*14.f)>>24)/255.f;
                c=mix(c,{7,11,22},unit(key*.39f));
            }
            if(t || a>.002f || (x>=573 && x<=590 && y>=507 && y<=524))dst=pixel(c.r*(1-a)+sum.r,c.g*(1-a)+sum.g,c.b*(1-a)+sum.b,dst>>24);
        }
    }
};
}
