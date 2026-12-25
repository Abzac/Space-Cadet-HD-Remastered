#pragma once
// The XP texture is the reference for the red italic lettering.
// The original is about seven pixels tall. Draw each shared glyph from
// centre lines in the plane of the apron, prior to the five board palettes.
namespace letters42 {
struct Stroke {
    bool right;
    int x0;
    float slope;
    static constexpr int y0=1568, w=310,h=44;
    float coverage[w*h]{};
    explicit Stroke(bool r):right(r),x0(r?1159:64),slope(r?.089f:.367f) {}
    float X(float x,float y)const {return x+slope*(13.f-y)-x0;}
    float Y(float y)const {return y+(right?1575.45f:1576.45f)-y0;}
    void line(float ax,float ay,float bx,float by,float sw=3.78f) {
        const float u=X(ax,ay),v=Y(ay),ex=X(bx,by),ey=Y(by);
        const float dx=ex-u,dy=ey-v;
        const float inv=1.f/(dx*dx+dy*dy);
        const int xstart=std::max(0,int(std::min(u,ex))-5);
        const int xend=std::min(w,int(std::max(u,ex))+6);
        for(int y=std::max(0,int(std::min(v,ey))-5);y<std::min(h,int(std::max(v,ey))+6);++y)
            for(int x=xstart;x<xend;++x){
                const float a=x+.5f-u,b=y+.5f-v;
                const float t=Clamp((dx*a+dy*b)*inv,0.f,1.f);
                const float dist=hypotf(a-t*dx,b-t*dy);
                auto& z=coverage[y*w+x];
                z=std::max(z,Clamp(.5f+(.5f*sw-dist)/1.12f,0.f,1.f));
            }
    }
    void curve(float x1,float y1,float x2,float y2,float x3,float y3,float x4,float y4,float sw=3.78f) {
        float a=x1,b=y1;
        for(int i=1;i<=26;i++) {
            const float t=i/26.f,s=1.f-t;
            const auto cubic=[&](float p,float q,float r,float end) {
                return s*s*s*p+3*s*t*(s*q+t*r)+t*t*t*end;
            };
            const float x=cubic(x1,x2,x3,x4),y=cubic(y1,y2,y3,y4);
            line(a,b,x,y,sw);a=x;b=y;
        }
    }
    void C(float x,bool closed=false) {
        float a=closed?0.f:.555f,b=closed?6.283185f:6.283185f-a;
        float rx=closed?12.12f:11.83f;
        for(int i=0;i<88;++i) {
            float u=a+(b-a)*i/88.f,v=a+(b-a)*(i+1)/88.f;
            line(x+rx*cosf(u),13.f+13.38f*sinf(u),x+rx*cosf(v),13.f+13.38f*sinf(v),3.94f);
        }
    }
    void N(float x) {
        line(x,26,x,0);line(x,0,x+17.6f,26,3.98f);line(x+17.6f,26,x+17.6f,0);
    }
    void A(float x,float m) {
        line(x-m,26,x,0);line(x,0,x+m,26,3.94f);
        line(x-.684f*m,17.8f,x+.684f*m,17.8f,3.54f);
    }
    void M(float x,float m) {
        line(x-m,26,x-m+1.65f,0);line(x-m+1.65f,0,x,26);
        line(x,26,x+m-1.65f,0);line(x+m-1.65f,0,x+m,26);
    }
    void S(float x){
        curve(x+7.5f,4.0f,x+4.4f,-3.3f,x-7.25f,-1.3f,x-7.25f,6.1f,3.92f);
        curve(x-7.25f,6.1f,x-7.25f,13.8f,x+7.85f,11.3f,x+7.85f,19.5f,3.92f);
        curve(x+7.85f,19.5f,x+7.85f,27.7f,x-5.3f,29.2f,x-8.1f,21.6f,3.92f);
    }
    void compose(){
        if(right){
            M(1179.25f,11.95f);A(1207.6f,10.64f);
            line(1224,0,1241.8f,26,4.03f);line(1224,26,1241.8f,0,3.94f);
            line(1250,0,1250,26);S(1266.4f);
        }else{
            C(84.3f);line(102.3f,0,102.3f,26);N(110.8f);
            line(136.7f,0,136.7f,26);line(136.7f,0,150.6f,0,3.65f);
            line(136.7f,12.9f,149.1f,12.9f,3.54f);line(136.7f,26,150.6f,26,3.65f);
            M(169.6f,12.46f);A(198.7f,10.22f);
            line(211.0f,0,227.2f,0,3.65f);line(219.1f,0,219.1f,26);
            line(234.2f,26,234.2f,0);line(234.2f,0,241,0);
            curve(241,0,251.5f,0,251.5f,13.8f,241,13.8f);
            line(239,13.8f,234.2f,13.8f,3.58f);line(239,13.8f,241,13.8f);
            line(239,13.8f,248.9f,26,3.98f);C(266.7f,true);N(285.5f);
            line(311.4f,0,311.4f,26);C(329.9f);S(355.85f);
        }
    }
    void print(SDL_Surface* plate)const{
        const int last=right?121:w;
        const Rgb pigment=right?Rgb{166,23,26}:Rgb{189,31,34};
        for(int y=1;y<h-1;++y){
            auto row=decals35::row(plate,y+y0);
            for(int x=1;x<last;++x){
                const auto p=row[x+x0];const auto prior=rgb(p);
                const int ix=x+x0,iy=y+y0;
                if((!right && (ix>369||ix<68))||iy<1570||iy>1609)continue;
                // Outside the old red ink, keep the actual grain of the apron.
                const float k=Clamp((prior.r-prior.g-2.f)/15.f,0.f,1.f);
                const auto substrate=rgb(decals35::row(plate,1611+((y+ix*3)%11))[ix]);
                const auto back=decals35::mix(prior,substrate,k);
                const auto a=coverage+y*w+x;
                const float hit=.52f*a[0]+.098f*(a[-1]+a[1]+a[-w]+a[w])+
                                .022f*(a[-w-1]+a[-w+1]+a[w-1]+a[w+1]);
                if(k==0 && !hit)continue;
                const float texture=Clamp((back.r-17.f)*.54f,-4.f,6.f);
                auto c=decals35::mix(back,{pigment.r+texture,pigment.g+texture*.55f,pigment.b+texture*.46f},hit);
                row[ix]=pixel(c.r,c.g,c.b,p>>24);
            }
        }
    }
};
inline void install(SDL_Surface* plate) {
    if(!plate||plate->w!=1460||plate->h!=1880)return;
    for(bool right:{false,true}){
        Stroke face(right);face.compose();face.print(plate);
    }
}
}
