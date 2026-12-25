// HDLIGHT3 contains four 8-bit planes in table coordinates.
// Lower and upper ball shadows, surface shadows, then incoming lane light.
namespace playfieldLighting {
constexpr int shadowPercent = 80;
constexpr int W=1460,H=1664,N=W*H;
constexpr int X=1120,Y=332,SW=212,SH=1192;
std::vector<uint8_t> data;
SDL_Texture *floorTex=nullptr,*sunTex=nullptr;
uint32_t fan[112*64];
bool fanChanged=false;
bool enabled(){return data.size()==4*N;}
constexpr float intensity(){return shadowPercent*.01f;}
uint32_t poolPixel(float gain){return pixel(45*gain,33*gain,16*gain);}
#include "MouthTrim.inl"
void release(){
    if(trim)SDL_DestroyTexture(trim);
    trim=nullptr;
    if(floorTex)SDL_DestroyTexture(floorTex);
    if(sunTex)SDL_DestroyTexture(sunTex);
    floorTex=sunTex=nullptr;
    data.clear();fanChanged=false;
}
void load(const std::string& path){
    SDL_RWops* f=SDL_RWFromFile((path+"playfield-light.bin").c_str(),"rb");
    if(!f)return;
    data.resize(4*N);char name[8];
    const bool ok=SDL_RWsize(f)==4*N+8&&SDL_RWread(f,name,1,8)==8&&memcmp(name,"HDLIGHT3",8)==0
        &&SDL_RWread(f,data.data(),1,4*N)==4*N;
    SDL_RWclose(f);
    if(!ok){release();return;}
    floorTex=SDL_CreateTexture(winmain::Renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STATIC,W,H);
    sunTex=SDL_CreateTexture(winmain::Renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,SW,SH);
    if(!floorTex||!sunTex){release();return;}
    std::vector<uint32_t> px(N);
    for(int i=0;i<N;++i)px[i]=uint32_t(data[2*N+i])<<24;
    if(SDL_UpdateTexture(floorTex,nullptr,px.data(),4*W)){release();return;}
    SDL_SetTextureBlendMode(floorTex,SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(floorTex,SDL_ScaleModeLinear);
    for(int y=0;y<SH;++y)for(int x=0;x<SW;++x)px[SW*y+x]=poolPixel(data[3*N+(Y+y)*W+x+X]*(.76f/255.f));
    if(SDL_UpdateTexture(sunTex,nullptr,px.data(),4*SW)){release();return;}
    SDL_SetTextureBlendMode(sunTex,SDL_BLENDMODE_ADD);
    SDL_SetTextureScaleMode(sunTex,SDL_ScaleModeLinear);
    buildMouth();
}
float bilinear(int plane,float x,float y){
    if(x<0||y<0||x>=W-1||y>=H-1)return 0;
    int ix=int(x),iy=int(y);float u=x-ix,v=y-iy;
    auto p=data.data()+plane*N+iy*W+ix;
    return ((1-v)*((1-u)*p[0]+u*p[1])+v*((1-u)*p[W]+u*p[W+1]))*(1.f/255.f);
}
// A finite source at the left lip. Only the local added irradiance is blocked,
// leaving the plate, lens paint and emitted light alone.
void surface(const SurfacePlacement& place,const std::vector<render_sprite*>& balls){
    if(!enabled())return;
    if(trim){
        auto patch=place.rect(float(mx)/S,float(my)/S,float(mw)/S,float(mh)/S);
        SDL_RenderCopyF(winmain::Renderer,trim,nullptr,&patch);
    }
    SDL_SetTextureAlphaMod(floorTex,Uint8(shadowPercent*255/100));
    auto all=place.rect(0,0,float(W)/S,float(H)/S);
    SDL_RenderCopyF(winmain::Renderer,floorTex,nullptr,&all);
    struct Blocker{float x,y,r;};
    std::vector<Blocker> blockers;
    for(const auto b:balls){
        if(!b->Bmp||b->DirtyRect.Width<=0)continue;
        auto it=ballPoses.find(b);if(it==ballPoses.end())continue;
        const auto& p=it->second;
        Blocker v{p.center.X*S,p.center.Y*S,p.radius*S*HdRenderer::BallScale()};
        if(v.x>1180&&v.x<1286&&v.y>896&&v.y<1076&&v.r>1.f)blockers.push_back(v);
    }
    if(!blockers.empty()||fanChanged){
        const SDL_Rect region{1202-X,928-Y,64,112};
        for(int j=0;j<112;++j)for(int i=0;i<64;++i){
            int x=i+1202,y=j+928;
            float gain=data[3*N+y*W+x]*(.76f/255.f);
            if(gain>0)for(auto b:blockers){
                const float dx=x+.5f-b.x,dy=y+.5f-b.y;
                float r=b.r;
                const float sx=(dx-.72f*r)/1.10f,sy=(dy-.12f*r)/.94f;
                const float blocked=smooth((r+3.f-sqrtf(sx*sx+sy*sy))/6.f)*smooth((dx+1.5f)/5.f);
                gain*=1.f-blocked;
            }
            fan[64*j+i]=poolPixel(gain);
        }
        if (SDL_UpdateTexture(sunTex,&region,fan,64*4) == 0)
            fanChanged=!blockers.empty();
    }
    auto area=place.rect(float(X)/S,float(Y)/S,float(SW)/S,float(SH)/S);
    SDL_RenderCopyF(winmain::Renderer,sunTex,nullptr,&area);
}
// Query current moving sprites, never the pose present at atlas capture.
float moving(float x,float y){
    const bool bat=y>=1360&&y<1664&&x>432&&x<1028;
    const bool flag=(x>249&&x<346&&y>397&&y<484)||(x>964&&x<1096&&y>491&&y<607);
    if(!bat&&!flag)return 0;
    int xx=int(x)-(bat?4:6),yy=int(y)-(bat?7:11);
    auto at=[&](int a,int b)->float{
        auto id=surfaceOwner[(yy+b)*pitch+xx+a];
        return (bat?isFlipperFrame(id):(id>=485&&id<=500))?1.f:0.f;
    };
    float n=3*at(0,0)+at(3,0)+at(-3,0)+at(0,3)+at(0,-3)+at(2,2)+at(-2,-2)+at(-2,2)+at(2,-2);
    return n*((bat?.39f:.68f)/11.f);
}
void illuminate(Rgb& c,int x,int y,bool high,const vector3& n,const vector3& ray){
    if(!enabled()||x<0||y<0||x>=W||y>=H)return;
    const auto normal=proj::WorldDirection(n);
    const float u=x+3.45f*normal.Z,v=y+6.1f*normal.Z;
    const float map=std::max(bilinear(high?1:0,u,v),moving(u,v));
    const float sun=x>1112?bilinear(3,x+(1+normal.Z)*1.5f,y+(1+normal.Z)*2.f):0.f;
    if(map<=0&&sun<=0)return;
    const auto r=proj::WorldDirection(ray);
    const float shade=intensity()*map*(.70f+.29f*smooth((r.Z+.36f)/1.20f));
    float bounce=0;
    if(sun>0){
        const float h=saturate(-.68f*r.X-.09f*r.Y+.72f*r.Z);
        bounce=.43f*sun*(.033f+.057f*saturate(.5f-.5f*normal.X)+.39f*h*h*h*h*h)*(1-.88f*shade);
    }
    c.r=c.r*(1-shade)+bounce;
    c.g=c.g*(1-shade)+bounce*.72f;
    c.b=c.b*(1-shade)+bounce*.48f;
}
}
