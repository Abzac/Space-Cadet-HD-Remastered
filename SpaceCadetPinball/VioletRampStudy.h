// Local 7.6 experiment. Construct the whole turn in the coordinate system
// of the 583 x 751 reference. The mesh is projected at load time only.
// No changes to the collision surfaces, Z test, lights or ball positions.
namespace violetRamp
{
struct XY {
    float x,y;
    XY operator+(XY b)const{return {x+b.x,y+b.y};}
    XY operator-(XY b)const{return {x-b.x,y-b.y};}
    XY operator*(float t)const{return {x*t,y*t};}
};
float dot(XY a,XY b){return a.x*b.x+a.y*b.y;}
float norm(XY a){return sqrtf(dot(a,a));}
float unit(float t){return Clamp(t,0.f,1.f);}
float soft(float t){t=unit(t);return t*t*(3-2*t);}
float spot(float t){return expf(-t*t);}
Rgb mix(Rgb a,Rgb b,float t){return {a.r+t*(b.r-a.r),a.g+t*(b.g-a.g),a.b+t*(b.b-a.b)};}
Rgb tint(Rgb a,float t){return {a.r*t,a.g*t,a.b*t};}
Uint32* row(SDL_Surface* p,int y){
    return reinterpret_cast<Uint32*>(static_cast<Uint8*>(p->pixels)+y*p->pitch);
}

// Cross-checks on CADET table 212. The outer wall is visible from inside,
// the near wall hides part of the track. Interpolate beneath the silver clamp.
static constexpr XY ridge[] = {
    {252.f,295.f},{252.4f,289.f},{250.f,282.f},{245.f,275.f},
    {235.f,261.f},{225.f,247.f},{214.f,235.f},{203.f,227.f},
    {191.f,221.f},{178.f,216.5f},{163.f,213.f},{147.f,211.f},
    {131.f,211.9f},{118.f,215.f},{106.f,220.3f},{96.f,228.f},
    {88.f,236.f},{82.f,248.f},{79.f,260.f},{77.f,274.f}
};
static constexpr XY foot[] = {
    {251.1f,295.1f},{244.f,284.f},{237.f,274.f},{229.f,262.f},
    {220.f,250.f},{209.f,240.f},{196.f,233.f},{182.f,226.9f},
    {167.f,223.4f},{151.f,221.3f},{136.f,221.5f},{124.f,224.4f},
    {113.f,229.9f},{104.f,235.2f},{96.f,242.6f},{89.5f,252.f},
    {86.f,264.f},{84.f,275.f}
};
static constexpr XY edge[] = {
    {204.3f,309.45f},{203.f,300.f},{202.f,290.f},{200.f,282.f},
    {197.f,274.f},{193.f,266.f},{188.f,258.f},{181.f,249.f},
    {171.f,241.4f},{159.f,235.6f},{146.f,232.2f},{133.f,233.1f},
    {122.f,237.8f},{115.f,245.f},{112.7f,254.f},{116.5f,263.3f},
    {126.f,269.f},{137.f,273.3f}
};
static constexpr XY nearWall[] = {
    {204.3f,309.45f},{199.2f,306.2f},{196.f,290.f},{191.7f,276.f},
    {186.f,266.f},{178.f,256.5f},{166.f,249.f},{152.f,244.4f},
    {139.f,243.5f},{128.f,246.5f},{120.f,252.f},{116.f,259.3f},
    {118.f,266.7f},{127.f,275.6f},{139.f,282.f}
};
static constexpr XY axis[] = {
    {225.1f,298.2f},{220.35f,286.7f},{212.25f,269.7f},{200.75f,253.4f},
    {187.65f,241.7f},{171.82f,232.9f},{154.2f,227.7f},{138.f,226.8f},
    {121.1f,231.7f},{109.4f,240.4f},{102.4f,251.1f},{101.8f,267.4f}
};

struct Curve {
    std::vector<XY> pts;
    std::vector<float> length;
    template<size_t N> explicit Curve(const XY (&nodes)[N]) {
        pts.push_back(nodes[0]);length.push_back(0);
        for(size_t i=0;i+1<N;i++){
            const XY a=nodes[i?i-1:0], b=nodes[i], c=nodes[i+1], d=nodes[i+2<N?i+2:N-1];
            for(int j=1;j<=8;j++){
                const float t=j/8.f;
                const auto p=b+((c-a)+((a*2-b*5+c*4-d)+(b*3-a-c*3+d)*t)*t)*(.5f*t);
                length.push_back(length.back()+norm(p-pts.back()));
                pts.push_back(p);
            }
        }
    }
    XY at(float s) const {
        for(size_t i=1;i<pts.size();i++) if(s<=length[i])
            return pts[i-1]+(pts[i]-pts[i-1])*unit((s-length[i-1])/(length[i]-length[i-1]));
        return pts.back();
    }
    // Positive on the infield side. End tangents extend through the cut.
    float distance(XY p)const{
        float best=1.e7f,side=1;
        for(size_t i=1;i<pts.size();i++){
            const XY v=pts[i]-pts[i-1],r=p-pts[i-1];
            float t=dot(r,v)/dot(v,v);
            if(t<0)t=(i==1?std::max(-10.f,t):0.f);
            if(t>1)t=1;
            const XY delta=r-v*t;
            const float m=dot(delta,delta);
            if(m<best){best=m;side=r.x*v.y-r.y*v.x;}
        }
        return side<0?-sqrtf(best):sqrtf(best);
    }
};

// Side angles and midpoints fitted together in the projected image.
// The fitting error includes the clear distance from the facing edge of
// each arm to its neighbour at five stations, measured perpendicular to it.
// The first seven marks are constrained to the same turn as the reference.
// At the strap and beyond, keep the already tested path around the lamp.
struct Stroke { XY center; float left,right,width; };
static constexpr Stroke fitted[]={
    {{220.95f,287.702f},59.38f,-9.56f,6.1f},
    {{212.817f,270.744f},62.13f,-9.62f,6.1f},
    {{201.294f,255.517f},73.69f,-3.43f,6.f},
    {{186.819f,242.822f},88.87f,6.68f,5.9f},
    {{171.062f,233.761f},97.25f,22.88f,5.8f},
    {{154.937f,228.142f},62.19f,46.06f,5.8f},
    {{136.f,227.f},61.f,55.f,5.7f},
};
struct Mark {
    XY mid,inward,outward;
    float halfWidth;
    static XY normal(float degrees){
        const float angle=degrees*.01745329252f;
        return {-sinf(angle),-cosf(angle)};
    }
    Mark(const Curve& path,int i) {
        if(i<int(IM_ARRAYSIZE(fitted))) {
            const auto& ink=fitted[i];
            mid=ink.center;
            inward=normal(ink.left);
            outward=normal(ink.right);
            halfWidth=.5f*ink.width;
        } else {
            static constexpr float left[]={118,163,207},right[]={98,117,147};
            mid=path.at(10.9f+i*(20.12f-.122f*i));
            inward=normal(left[i-7]);
            outward=normal(right[i-7]);
            halfWidth=3.49f-.062f*i;
        }
    }
    float coverage(XY p)const{
        const XY v=p-mid;
        if(dot(v,v)>42*42)return 0;
        const float a=dot(v,inward),b=dot(v,outward);
        const float join=std::max(0.f,2.f-fabsf(a-b));
        const float d=std::max(a,b)+.125f*join*join;
        return soft(.5f+(halfWidth-fabsf(d))/2.7f);
    }
};
struct Surface { float rim,wall,inside,outside,ink; };
constexpr int x0=192,y0=520,nx=468,ny=274;
struct Turn {
    std::vector<Surface> sample;
    Turn() : sample(nx*ny) {
        const Curve farTop(ridge),farToe(foot),closeTop(edge),closeToe(nearWall),route(axis);
        std::vector<Mark> repeat;
        for(int i=0;i<10;i++)repeat.emplace_back(route,i);
        for(int j=0;j<ny;j++) for(int i=0;i<nx;i++){
            const XY p=pos(i+x0,j+y0);
            auto& out=sample[j*nx+i];
            out={farTop.distance(p),farToe.distance(p),-closeTop.distance(p),-closeToe.distance(p),0};
            for(auto& m:repeat)
                if (fabsf(m.mid.x-p.x)<(m.mid.x<165?18.f:36.f) && fabsf(m.mid.y-p.y)<(m.mid.x<165?15.f:24.f))
                    out.ink=std::max(out.ink,m.coverage(p));
        }
    }
    static XY pos(int x,int y){return {(x+.5f)*583/1460,(y+.5f)*751/1880};}
};

// Paint each plate from the same surface coordinates. Only the fine wear,
// lighting variation and dye come from the undistorted unprinted stock.
inline const Turn& geometry() { static const Turn turn; return turn; }
void form(SDL_Surface* plate) {
    if(!plate || S!=4 || plate->w!=365*S || plate->h!=470*S)return;
    const auto& turn=geometry();
    const bool bare=SDL_getenv("SPACECADET_VIOLET_STUDY") && SDL_getenv("SPACECADET_BARE_RAMP");
    std::vector<Rgb> stock(nx*ny);
    for(int j=0;j<ny;j++) for(int i=0;i<nx;i++) stock[j*nx+i]=rgb(row(plate,y0+j)[x0+i]);
    for(int j=0;j<ny;j++) for(int i=0;i<nx;i++){
        const int px=x0+i,py=y0+j,index=j*nx+i;
        const auto p=Turn::pos(px,py);
        const float x=p.x,y=p.y;
        const auto s=turn.sample[index];
        const float contact=309.24f-.30641f*(x-205)-y;
        const float incline=y-(300.f-.10652f*(x-205));
        const Rgb src=stock[index];
        const float violet=soft((std::min(src.b,src.r)-src.g-3)/12.f);
        // Keep the strap, red lens, nearby playfield, screw and rollover slots.
        const float clamp=soft((fabsf(x-112.4f-.69f*(y-215))-4.9f)/1.35f);
        const float clear=(x<135 && y<236.5f)?clamp:1.f;
        const float lens=soft((norm({(x-102.25f)/7.47f,(y-259.3f)/6.03f})-1.02f)/.14f);
        const float top=soft((s.rim+.15f)/1.3f);
        const float end=soft((x-114)/10.f);
        const float exit=soft((271.f-y)/3.f);
        const float region=std::max(end,exit)*soft((x-81)/6.f)*clear*lens*soft((272.f-y+2.2f*std::max(0.f,x-148.f))/3.f);
        if(!region || (x<171 && y>=261.5f && x>117) || (x<197 && y>292))continue;
        Rgb result=src;
        if(x>193 && y>280) {
            // The dark contact on the table is separate from the declining floor.
            const float allowed=soft((x-201)/4)*soft((254-x)/4)*soft((contact+7)/3);
            const float oldPurple=soft((src.r-src.g-5)/10.f)*soft((src.b-src.g-6)/11.f);
            const float mask=allowed*soft((y-292)/8);
            // Recover the field under the old curved silhouette. Continue
            // the blue printed trace and cast one contact shadow across it.
            const float vacancy=soft((216.f-x)/2.f)*soft((x-202.f)/3.f)*soft((313.f-y)/1.4f);
            const float fleck=(src.g-32.f)*.07f;
            const float ty=307.3f+(x-212.f)*.31f;
            const Rgb paint=mix({28+fleck,38+fleck,62+fleck},{59,112,137},soft((1.f-fabsf(y-ty))/.78f)*soft((x-207)/6));
            const Rgb board=mix(src,paint,std::max(oldPurple,vacancy)*mask);
            result=mix(result,tint(board,1-.75f*spot(contact/2.1f)*mask),soft(.5f-contact*1.6f));
        }
        const float local=std::max(violet,soft((x-195)/7)*soft((y-281)/8));
        const float cover=region*top*soft((s.outside+.15f)/1.35f)*soft(.5f+contact*1.65f)*local;
        if(cover>0) {
            // Separate varnish grain from broad illumination, never sample a
            // different object for relief. Substitute the local average at edges.
            float mean=0;
            for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++){
                const auto c=stock[Clamp(j+4*dy,0,ny-1)*nx+Clamp(i+4*dx,0,nx-1)];
                mean+=Clamp(c.g,32.f,103.f)/9;
            }
            const float grain=Clamp(src.g-mean,-9.f,11.f)*violet;
            const float reflection=1.f-.46f*soft((y-272)/15);
            const float scatter=Clamp(mean-61.f,-23.f,32.f);
            const float broad=spot((x-107)/29)*soft((y-223)/32);
            const float shade=soft((y-246)/41)*soft((207.f+.405f*(y-278)-x)/6.7f);
            const float bend=soft((incline+1.2f)/3.2f)*soft((x-198)/6);
            const float cross=unit(s.inside/std::max(.01f,s.inside+s.wall));
            const float cast=soft((4.8f-s.inside)/5.5f);
            const float glow=spot((cross-.68f)/.39f);
            const float floorG=64+(.68f*scatter+.9f*grain)*reflection+23*broad+8*glow-9*cast;
            Rgb body={floorG+45,floorG,floorG+59};
            const float ink=(bare?0.f:s.ink)*(77+6*broad-7*glow)*soft((s.wall+.6f)/1.8f)*soft((s.inside+.4f)/1.4f);
            body={body.r+.95f*ink,body.g+ink,body.b+1.05f*ink};
            // Darken the actual material under the lip, including the print.
            body=tint(body,1-.36f*shade);
            const float toe=soft((9.f-contact)/9);
            body=mix(body,{37+.48f*grain,29+.46f*grain,60+.62f*grain},bend*(.67f+.29f*toe));
            // Reflection, falloff and thin return glint on both rolled edges.
            const float wallG=34+.65f*scatter+.73f*grain+11*spot((s.rim-2)/2.3f)+10*spot((x-135)/15);
            Rgb far={wallG+37,wallG,wallG+45};
            far=tint(far,1-.33f*spot(s.wall/.53f));
            const float nearG=32+.63f*scatter+.76f*grain+9*spot((s.inside+1.7f)/2.5f);
            Rgb front={nearG+36,nearG,nearG+43};
            front=tint(front,(1-.35f*shade)*(1-.4f*bend));
            body=mix(far,body,soft(.5f+s.wall/1.26f));
            body=mix(front,body,soft(.5f+s.inside/1.f));
            const float glint=(136*spot((s.inside-.16f)/.41f)+29*spot(s.inside/1.3f)
                              +79*spot((s.rim-.95f)/.4f))*(1-.48f*shade)*(1-bend)*soft(contact/7);
            body={body.r+glint,body.g+.9f*glint,body.b+.88f*glint};
            const float blendOut=soft((123-x)/12.f)*soft((y-239)/14.f);
            body=mix(body,mix(src,{src.r+ink*.94f,src.g+ink,src.b+ink},.98f),blendOut);
            result=mix(result,body,cover);
        }
        auto& dst=row(plate,py)[px];
        dst=pixel(result.r,result.g,result.b,dst>>24);
    }
}
} // namespace violetRamp
