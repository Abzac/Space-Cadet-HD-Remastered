#pragma once
// HD texel edges, local to the 4x playfield. Called only for plate-owned
// samples: inserts, spinners and the front targets keep their sprite masks.
namespace inner76 {
using launchStudy::Point;
constexpr int x0=830, y0=95, width=470, height=1320;
uint8_t mask[height][width]{};
bool ready=false;

// Knots along the underside of the black lip in each of the five windows
// between and beside the four blue bands. The final window continues under
// the right spinner, so its lower edge is deliberately outside this pass.
constexpr Point upper[]={
    {891,210},{894,205},{904,198},{917,196},{930,197},{944,204},
    {962,214},{980,225},{994,234},{992,236},{981,244},{963,255},
    {954,257},{942,252},{922,236},{906,224},{895,216},{892,213}
};
constexpr Point second[]={
    {982,282},{986,276},{1001,266},{1017,259},{1024,259},{1031,265},
    {1046,283},{1056,296},{1055,299},{1047,304},{1023,312},{1006,314},
    {1000,310},{986,293},{982,287}
};
constexpr Point third[]={
    {1021,345},{1024,341},{1047,334},{1069,331},{1080,335},{1085,349},
    {1094,373},{1097,381},{1090,384},{1060,382},{1036,379},{1031,371}
};
constexpr Point fourth[]={
    {1033,423},{1035,415},{1041,411},{1058,411},{1082,414},{1102,422},
    {1105,429},{1105,448},{1101,469},{1097,475},{1082,474},
    {1054,467},{1033,458},{1027,452}
};
constexpr Point exitWindow[]={
    {946,564},{972,534},{990,508},{1001,496},{1011,494},{1034,496},
    {1061,503},{1086,518},{1086,530},{1070,568},{1067,590},{916,585}
};

// Quadratic arcs share a tangent halfway between successive control points.
// Only a narrow strip outside each opening needs to supersede the DAT mask.
template<int N>
void window(const Point (&knots)[N],int maxY=570) {
    constexpr int steps=5;
    Point edge[steps*N+1];
    float xmin=2000.f,xmax=0.f,ymin=2000.f,ymax=0.f;
    for(int k=0;k<N;k++){
        const Point b=knots[k],a=(knots[(k+N-1)%N]+b)*.5f,c=(b+knots[(k+1)%N])*.5f;
        xmin=std::min(xmin,b.x);xmax=std::max(xmax,b.x);
        ymin=std::min(ymin,b.y);ymax=std::max(ymax,b.y);
        for(int i=0;i<steps;i++){
            const float t=float(i)/steps,s=1.f-t;
            edge[k*steps+i]=a*(s*s)+b*(2*s*t)+c*(t*t);
        }
    }
    edge[steps*N]=edge[0];
    for(int y=int(ymin)-9;y<=std::min(maxY,int(ymax)+9);y++)
        for(int x=int(xmin)-9;x<=int(xmax)+9;x++){
            if(y>548 && x<1005) continue; // retain the lower target
            Point p{x+.5f,y+.5f};
            bool inside=false;
            float nearest=10000.f;
            for(int i=0;i<N*steps;i++){
                const auto a=edge[i],b=edge[i+1],v=b-a,w=p-a;
                if((a.y>p.y)!=(b.y>p.y) && w.x<v.x*w.y/v.y) inside=!inside;
                const float along=launchStudy::sat(launchStudy::dot(v,w)/std::max(.0001f,launchStudy::dot(v,v)));
                const auto r=w-v*along;
                nearest=std::min(nearest,launchStudy::dot(r,r));
            }
            if(!inside && nearest>64.f) continue;
            const float d=(inside?1.f:-1.f)*sqrtf(nearest);
            mask[y-y0][x-x0]=uint8_t(1+254.f*launchStudy::ease((d+.86f)/1.72f)+.5f);
        }
}

// Preserve the continuous shadow just inside the silver trim. A brightness
// threshold alone admits the glint between the two dark sides of the lip.
// Restrict the repair to the measured widths of the four affected bends.
void trim(const launchStudy::Rail& rail,int x1,int y1,int x2,int y2) {
    using namespace launchStudy;
    for(int y=y1;y<=y2;y++)for(int x=x1;x<=x2;x++){
        const Point p{x+.5f,y+.5f};
        const float t=rail.nearest(p);
        const auto v=rail.velocity(t);
        const float d=cross(v,p-rail.at(t))/length(v)*(rail.outer?1.f:-1.f);
        if(d>11.f || d< -6.f)continue;
        float lip;
        if(!rail.outer){
            lip=4.5f+1.65f*ease((t-.33f)/.12f)*ease((.8f-t)/.12f);
        }else if(&rail==&bend){
            lip=6.15f-2.1f*ease((t-.3f)/.45f);
        }else if(&rail==returns){
            lip=3.55f+1.85f*ease((t-.17f)/.09f)*ease((.88f-t)/.11f);
        }else if(&rail==returns+3){
            lip=6.6f+2.9f*ease(t/.35f)-5.25f*ease((t-.51f)/.49f);
        }else{
            lip=6.5f+2.5f*ease((t-.1f)/.4f)-4.5f*ease((t-.51f)/.49f);
        }
        const auto base=study38::aperture[(y-study38::y0)*study38::w+x-study38::x0];
        if(!base || d>lip+.86f)continue;
        const auto m=uint8_t(1+254.f*ease((d-lip+.86f)/1.72f)+.5f);
        mask[y-y0][x-x0]=std::min(base,m);
    }
}
void prepare(SDL_Surface* plate) {
    ready=plate && plate->w==1460 && plate->h==1880;
    if(!ready)return;
    SDL_memset(mask,0,sizeof(mask));
    window(upper);
    window(second);
    window(third);
    window(fourth);
    window(exitWindow);
    // The top strap joins the old red rail. Its dark underside follows
    // a shallow arc, not the horizontal top of the original depth block.
    for(int y=102;y<122;y++)for(int x=838;x<=908;x++){
        const float u=x+.5f-840.f;
        const float d=std::min(y+.5f-(105.7f+.17f*u+.0009f*u*u),
                               977.f-.61f*(y+.5f)-(x+.5f));
        mask[y-y0][x-x0]=uint8_t(1+254.f*launchStudy::ease((d+.86f)/1.72f)+.5f);
    }
    // The small dark island between strap and first window is solid.
    for(int y=177;y<=183;y++)for(int x=919;x<=926;x++)mask[y-y0][x-x0]=1;
    trim(launchStudy::bend,924,106,1125,250);
    trim(launchStudy::returns[0],1169,395,1200,418);
    trim(launchStudy::returns[3],1212,758,1262,789);
    trim(launchStudy::returns[6],1250,965,1292,1004);
    trim(launchStudy::returns[8],1220,1166,1265,1410);
}
float opacity(int px,int py) {
    if(!ready || unsigned(px-x0)>=width || unsigned(py-y0)>=height)return -1.f;
    const auto m=mask[py-y0][px-x0];
    return m?(255-m)*(1.f/254.f):-1.f;
}
} // namespace inner76
