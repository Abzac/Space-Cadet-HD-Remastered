// Coordinates are texel edges on the 4x playfield, local to table 107.
// Only the paint and lamp faces change. Keep the DAT depths and switches.
namespace launchStudy
{
struct Point {
    float x,y;
    Point operator+(Point b) const { return {x+b.x,y+b.y}; }
    Point operator-(Point b) const { return {x-b.x,y-b.y}; }
    Point operator*(float v) const { return {x*v,y*v}; }
};
float dot(Point a,Point b){return a.x*b.x+a.y*b.y;}
float cross(Point a,Point b){return a.x*b.y-a.y*b.x;}
float length(Point a){return sqrtf(dot(a,a));}
float sat(float v){return Clamp(v,0.f,1.f);}
float ease(float x){x=sat(x);return x*x*(3-2*x);}
float bell(float x){return expf(-x*x);}
Rgb blend(Rgb a,Rgb b,float w){
    w=sat(w);
    return {a.r+w*(b.r-a.r),a.g+w*(b.g-a.g),a.b+w*(b.b-a.b)};
}
Rgb scale(Rgb a,float k){return {a.r*k,a.g*k,a.b*k};}
Rgb add(Rgb c,float s){return {c.r+s,c.g+s,c.b+s};}
uint32_t* row(SDL_Surface* s,int y) {
    return reinterpret_cast<uint32_t*>(static_cast<Uint8*>(s->pixels)+s->pitch*y);
}
float grain(int x,int y){
    unsigned n=unsigned(x)*0x9e3779b9u+unsigned(y)*0x85ebca6bu;
    n=(n^(n>>15))*0x7feb352du;
    return (n>>24)/127.5f-1.f;
}
// The lane follows continuous curves. Its painted lip turns around each
// opening where it meets a light, without changing the slide underneath.
struct Rail {
    Point a,b,c,d;
    float halfWidth;
    bool outer;
    Point at(float t) const {
        float s=1-t;
        return a*(s*s*s)+b*(3*s*s*t)+c*(3*s*t*t)+d*(t*t*t);
    }
    Point velocity(float t) const {
        float s=1-t;
        return (b-a)*(3*s*s)+(c-b)*(6*s*t)+(d-c)*(3*t*t);
    }
    float nearest(Point p) const {
        float t=sat(dot(p-a,d-a)/dot(d-a,d-a));
        for(int i=0;i<5;++i){
            const auto v=velocity(t);
            t=sat(t+dot(p-at(t),v)/dot(v,v));
        }
        return t;
    }
};
constexpr Rail bend={{923,119},{1037,162},{1155,232},{1196,395},2.14f,true};
constexpr Rail throat={{910,163},{1076,230},{1117,337},{1133.4f,421},2.19f,false};
constexpr Rail returns[]={
    {{1157,401.f},{1187,408.5f},{1199,405.9f},{1202.5f,423},2.25f,true},
    {{1202.5f,423},{1207.35f,461},{1211.4f,502},{1216.1f,545},2.30f,true},
    {{1132.7f,417},{1139,458},{1147,512},{1157.5f,569},2.43f,false},
    {{1207,762},{1249,762},{1258.5f,766},{1262.8f,791},2.53f,true},
    {{1262.8f,791},{1268,834},{1272,888},{1277.6f,938},2.75f,true},
    {{1181.55f,762},{1186.35f,826},{1198,909},{1205.4f,978},3.12f,false},
    {{1247,969},{1275,969},{1288.4f,979},{1292,1004},2.97f,true},
    {{1292,1004},{1315.4f,1164},{1341.2f,1360},{1364.7f,1525},3.12f,true},
    {{1206.5f,994},{1228,1168},{1252,1359},{1274,1520},2.87f,false}
};
// Sample the honey-coloured wood on the straight section of the same
// plate. Each cabinet variant supplies its own exposure and wood grain.
Rgb bed(SDL_Surface* plate,float u,float travel){
    const int y=Clamp(int(1037+travel*.90f),1037,1488);
    const int x=int(1212+.130f*(y-1037)+7+sat(u)*48);
    return rgb(row(plate,y)[x]);
}
void paintRail(SDL_Surface* plate,const Rail& rail,bool upper){
    const auto& a=rail.a;
    const auto& d=rail.d;
    const bool shaft=(&rail==returns+1 || &rail==returns+4);
    const int size=upper && rail.outer?77:shaft?30:10;
    for(int y=int(a.y)-size;y<=int(d.y)+size;++y){
        auto dst=row(plate,y);
        for(int x=int(a.x)-size;x<=int(d.x)+size;++x){
            Point p{x+.5f,y+.5f};
            float t=rail.nearest(p);
            auto v=rail.velocity(t);
            auto delta=p-rail.at(t);
            const float norm=1/length(v);
            float across=cross(v,delta)*norm*(rail.outer?1.f:-1.f); // inward
            float along=dot(v,delta)*norm;
            if(across < (shaft?-16.f:(&rail==returns+5?-12.5f:-7.5f)) || across>size || fabsf(along)>1.3f) continue;
            float reach=1.f;
            if(upper) reach=ease(t*11.f)*(rail.outer?ease((1-t)*32.f):1.f);
            else {
                if(d.y>1490) reach*=rail.outer?ease((d.y-y)/28.f):ease((1492.f-y)/44.f);
                if(d.y==978) reach*=ease((962.f-y)/12.f);
                if(a.x==1206.5f) reach*=ease((y-994)/25.f);
                if(&rail==returns+5) reach*=ease((y-768)/7.f);
            }
            if(reach<=0)continue;
            const auto base=rgb(dst[x]);
            const float fleck=grain(x,y);
            auto c=base;
            const float w=rail.halfWidth;
            if(shaft){
                // Carry the right-hand return continuously into the upper
                // edge of the glass, preserving its brushed inside surface.
                float coverage=ease(t*16.f);
                const float end=(&rail==returns+1?15.7f:18.f)+1.6f*(1.f-t);
                float s=sat((across-4)/end);
                Rgb wall=blend({161,128,105},{131,98,79},s);
                wall=add(wall,4*fleck+23*bell((s-.85f)/.14f)-32*bell((s-.95f)/.05f));
                auto uv=bed(plate,.96f,y-142.f);
                wall=blend(wall,scale(uv,.70f),ease((across-end-.35f)/2.3f));
                if(across>=0.f)c=blend(c,wall,coverage*ease((end+6.f-across)/5.5f));
                else c=blend(c,add({15,15,21},fleck*2),coverage);
            }
            if(upper && rail.outer){
                // Soft polished lip and the warm reflection on the side wall.
                // Treat the bright inner line as an offset of the same sweep.
                const float f=ease((t-.19f)/.8f);
                const float lip=25.8f-6.5f*f;
                const float u=sat((across-6)/(lip-6));
                const float rise=.105f+.70f*u*u+.175f*bell((u-.1f)/.16f)+.065f*bell((u-.7f)/.31f);
                const float highlight=bell((across-lip)/1.18f);
                auto metal=blend({83,75,72},{128,91,74},f);
                metal=blend(metal,blend({173,164,154},{156,133,117},f),rise);
                metal=add(metal,highlight*(37.f+11.f*cosf(14*t))+fleck*3.1f+7*sinf(36*t)+4*cosf(15*t)+4.f*bell((u-.38f)/.14f));
                metal=blend(metal,{70,48,38},ease((across-lip-.4f)/2.3f)*.65f);
                const float end=50.8f+13.8f*ease((t-.23f)/.66f);
                const float depth=across-lip;
                const float woodU=(end-across)/(end-lip);
                auto oak=bed(plate,woodU,416*t);
                const float underneath=.74f+.22f*ease((depth-2.f)/9.f);
                oak=scale(oak,underneath-.18f*bell((depth-3.1f)/1.7f));
                metal=blend(metal,oak,ease((depth-.45f)/2.5f));
                c=blend(c,metal,ease((end+1-across)/4.f));
                c=blend(c,{7,6,9},ease((6.95f-1.6f*f-across)/1.36f));
                c=blend(c,{16,16,24},ease((-across-2)/1.6f));
            }
            if(across<0){
                auto surround=blend({10,11,16},{20,20,28},sat((-across-w)/4));
                c=blend(c,add(surround,fleck*1.6f),ease((across+(&rail==returns+5?11.f:6.6f))/1.8f));
            }else if(!upper || !rail.outer){
                c=blend(c,rail.outer?Rgb{12,9,10}:Rgb{58,21,17},ease((w+2.55f-across)/1.65f));
            }
            // Thin glint on the inside of the lacquered bead.
            float rim=across-w;
            float silver=bell((rim-1.10f)/1.08f);
            float gain=(rail.outer?(upper?132.f:97.f):67.f);
            gain*=.96f+.09f*sinf(t*13.f)+.06f*cosf(t*42.f);
            c=add(c,silver*gain);
            float m=across/w;
            const float shade=.94f+.055f*cosf(3.2f*m)+.12f*bell((m+.48f)/.31f);
            Rgb red=scale(upper?Rgb{164,15,12}:Rgb{146,12,10},shade);
            if(&rail==returns) red=scale(red,1.f+.26f*ease((.63f-t)/.42f));
            red=add(red,fleck*3.f+12.f*bell((m-.69f)/.2f));
            if(!upper) red=scale(red,1.f+.17f*ease((y-450.f)/850.f));
            c=blend(c,red,ease((w+.86f-fabsf(across))/1.72f));
            c=blend(base,c,reach*ease(((shaft?16.f:(&rail==returns+5?12.f:7.35f))+across)/(shaft?2.3f:1.8f)));
            dst[x]=pixel(c.r,c.g,c.b);
        }
    }
}
// Maxis yellow faces fit in the original DAT sprite bounds. The centres of
// the upper faces bisect the rail intersections at the Maxis screen angle.
// The two short sides follow the tangents of the corresponding cubic curves.
struct Bridge {
    unsigned id;
    int x,y;
    Point a,b,c,d;
};
constexpr Bridge bridges[]={
    {195,972,156,{978.3f,197.6f},{1017.5f,161.6f},{1029.9f,168.9f},{990.5f,205.2f}},
    {194,1080,248,{1082.7f,285.5f},{1121.9f,253.4f},{1132.4f,266.7f},{1092.1f,299.7f}},
    {193,1128,376,{1133.5f,401.8f},{1187.8f,380},{1192.2f,396.1f},{1137,418.2f}},
    {175,1152,540,{1156.7f,569.2f},{1214.6f,544.6f},{1217.7f,563.1f},{1159.7f,587.7f}},
    {174,1176,724,{1182.2f,758.7f},{1242.9f,731.4f},{1246.1f,752.f},{1185.4f,779.3f}},
    {173,1204,932,{1211.4f,967.5f},{1274.8f,937.2f},{1278.1f,960.8f},{1214.4f,991.1f}}
};
// Retire the baked seats before laying the new trim. The replacement
// opening is smaller. Remove old highlight pixels outside the new glass.
constexpr Bridge previous[]={
    {195,972,156,{981.2f,193.7f},{1017.3f,162.8f},{1031.7f,171.2f},{995.8f,202.3f}},
    {194,1080,248,{1082.8f,282.4f},{1123.3f,251.5f},{1130.8f,266.5f},{1090.2f,297.7f}},
    {193,1128,376,{1133.3f,401.8f},{1189.2f,378.9f},{1192.8f,395.1f},{1136.7f,418.2f}},
    {175,1152,540,{1160.2f,564.7f},{1215.1f,541.4f},{1217.9f,559.8f},{1162.8f,583.4f}},
    {174,1176,724,{1181.6f,761.1f},{1242.9f,728.3f},{1246.1f,749.8f},{1184.4f,783}},
    {173,1204,932,{1210.5f,967.9f},{1274.3f,933.8f},{1277.7f,957.7f},{1213.5f,992.2f}}
};
struct Face {
    float x,y,u,v;
    Face(Point p,const Bridge& b){
        float top=cross(b.b-b.a,p-b.a)/length(b.b-b.a);
        float bottom=cross(b.d-b.c,p-b.c)/length(b.d-b.c);
        float left=cross(b.a-b.d,p-b.d)/length(b.a-b.d);
        float right=cross(b.c-b.b,p-b.b)/length(b.c-b.b);
        x=std::min(left,right); y=std::min(top,bottom);
        u=(left-right)/(left+right); v=(top-bottom)/(top+bottom);
    }
    float coverage() const {
        return ease((std::min(x,y)+.85f)/1.7f);
    }
    Rgb glass(bool on) const {
        const float dome=1.f-sat(v*v);
        float end=ease((1-std::abs(u))*8);
        float glint=bell((v+.60f)/.18f)*(.60f-.15f*u);
        float edge=ease((std::min(x,y)+.10f)/1.15f);
        float body=(.71f+.29f*dome-.14f*v)*(.89f+.11f*end);
        auto tint=on?Rgb{263,253,66}:Rgb{110,104,23};
        Rgb c=add(scale(tint,body),6.f+dome*6.f+glint*55.f);
        if(on) c=add(c,56.f*dome);
        return blend(on?Rgb{155,143,45}:Rgb{47,44,12},c,.35f+.65f*edge);
    }
};
void cleanSeat(SDL_Surface* plate,const Bridge& b){
    for(int y=b.y-8;y<=int(b.d.y)+11;++y){
        auto dst=row(plate,y);
        for(int x=b.x-12;x<=int(b.c.x)+16;++x){
            Point p{x+.5f,y+.5f}; Face q(p,b);
            const float edge=std::min(q.x+7.5f,q.y+2.5f);
            if(edge<-1.f)continue;
            if(b.id==173 && x<=1207 && y>=966)continue;
            const auto back=rgb(dst[x]);
            Rgb fill={16,15,20};
            if(q.x>0 && q.v<0 && b.id==173){
                const int y1=std::max(900,y-16);
                fill=rgb(row(plate,y1)[x-3]);
            }
            if(b.id==173 && q.v>0 && x>=1212 && x<1258){
                // The old seat extended below the glass. Expose the wood right
                // up to the new bevel before casting the existing shadow.
                const float taper=ease((1258.f-p.x)/6.f);
                fill=blend(fill,rgb(row(plate,y+14)[x+2]),taper);
            }
            if(b.id==174 && q.v<0.f) {
                auto prev=rgb(row(plate,y-20)[x-4]);
                fill=add(blend({25,15,20},prev,.56f),grain(x,y)*4.f);
            }
            if(q.x>0 && q.v>0 && b.id==174){
                fill=scale(bed(plate,(q.u+1)*.5f,100),.66f);
            }
            if(b.id==173 && q.u<-.94f && q.v<-.25f && y<966) {
                fill=rgb(row(plate,y-9)[x-1]);
            }
            if(b.id==174 && q.u<-.98f) fill=add({24,14,20},grain(x,y)*2.f);
            if(b.id==174 && q.u>.95f) fill=add({20,16,23},grain(x,y)*2.f);
            if(b.id==174 && q.v<-.83f && q.u>.58f) {
                fill=blend(fill,rgb(row(plate,y-12)[x-2]),.4f);
            }
            if(b.id==175 && q.v>=0.f && q.u>0.8f) fill=add({13,15,21},2*grain(x,y));
            auto c=blend(back,fill,ease(edge+1));
            dst[x]=pixel(c.r,c.g,c.b);
        }
    }
}
void bedAboveGalaxy(SDL_Surface* plate){
    for(int y=381;y<=584;++y){
        auto dst=row(plate,y);
        for(int x=1125;x<=1229;++x){
            Point p{x+.5f,y+.5f};
            Face upper(p,bridges[2]), lower(p,bridges[3]);
            float l=1133+.161f*(y-419);
            float width=43.0f+.026f*(y-419);
            float s=x+.5f-l;
            if(s<0 || s>width+3)continue;
            if(upper.v<0 || lower.v>0)continue;
            const float corner=437-9.f*s/width;
            float dark=.72f+.27f*ease((y-corner+8)/17);
            dark-=.10f*bell((y-corner)/1.35f);
            Rgb oak=scale(bed(plate,(s-4)/(width-4),float(y)-286.f),dark-.19f*bell((s-width+1)/2.5f));
            auto c=blend(rgb(dst[x]),oak,ease((width+2-s)/4.f));
            dst[x]=pixel(c.r,c.g,c.b);
        }
    }
}
// Signed distance to the middle of the lacquered strip, positive into the lane.
float insideRail(Point p,const Rail& rail){
    const float t=rail.nearest(p);
    auto v=rail.velocity(t);
    return cross(v,p-rail.at(t))*(rail.outer?1.f:-1.f)/length(v);
}
// Round the intersection of the side rail and the end of the opening. The
// extension across the slot is narrower than the trim along the lane.
void rimAtSlot(SDL_Surface* plate,const Bridge& b,const Rail& left,const Rail& right,
               float radius, float acrossWidth, float web=0.f){
    const bool lowerPair=b.id==173;
    const Point top=b.b-b.a, bottom=b.c-b.d;
    const float topLen=length(top),bottomLen=length(bottom);
    for(int y=b.y-22;y<=int(b.d.y)+18;++y){
        auto dst=row(plate,y);
        for(int x=b.x-24;x<=int(b.c.x)+25;++x){
            Point p{x+.5f,y+.5f};
            const float up=-cross(top,p-b.a)/topLen;
            const float down=cross(bottom,p-b.d)/bottomLen;
            const bool before=up>down;
            if(lowerPair && !before)continue;
            if((b.id==175 && !before) || (b.id==174 && before && up>0.f))continue;
            // Recess the next opening a little at the foot of the crosspiece.
            // Keep the bevel of the upper opening fixed.
            const float along=before?up:down-std::max(0.f,web-1.9f);
            const float r=before?radius:7.f;
            if(along>r+6.f)continue;
            const float u=insideRail(p,!before&&b.id==193?returns[2]:left),v=insideRail(p,right);
            const bool outside=v<u;
            // The right side under the third and fifth lenses already has a
            // separate arched return. Stop the top rail behind the lens.
            if(!before && b.id==193 && outside){
                if(down<.2f && v<6.f && v>-8.f){
                    const auto c=add({14,15,21},grain(x,y)*2.f);
                    dst[x]=pixel(c.r,c.g,c.b);
                }
                continue;
            }
            if(b.id==174 && (u>10.f || outside))continue;
            const float side=std::min(u,v);
            if(side < -7.5f)continue;
            const float ledge=lowerPair?1.45f*ease((1251.f-p.x)/28.f):0.f;
            const float setback=before?(b.id==175?1.1f:2.45f+ledge):-1.6f;
            const float cap=along-setback;
            const float dx=std::max(0.f,r-side),dy=std::max(0.f,r-cap);
            const float d=r-sqrtf(dx*dx+dy*dy);
            const float turn=dy*dy/(dx*dx+dy*dy+.0001f);
            const float sideWidth=outside?right.halfWidth:left.halfWidth;
            const float w=sideWidth+(acrossWidth-sideWidth)*turn;
            float join=ease((r+3.f-cap)/4.f)*ease((side+7.5f)/2.6f);
            if(lowerPair && !outside)
                join*=ease((968.6f-.09f*(p.x-1203.5f)-p.y)/1.25f);
            if(join<=0 || d>w+3.3f)continue;
            const float fleck=grain(x,y);
            Rgb base=rgb(dst[x]);
            auto c=blend(add({14,15,21},fleck*2),base,ease((d-w-1.0f)/2.3f));
            const float glint=(outside?112.f:69.f)*(1.f-.80f*turn);
            c=add(c,glint*bell((d-w-1.02f)/.99f));
            const float m=d/w;
            const float lacquer=.95f+.065f*cosf(3.2f*m)+.12f*bell((m+.48f)/.31f);
            const float endLight=(before?.88f:.75f);
            const float strength=1.f+(endLight-1.f)*turn;
            Rgb red=add(scale({167,15,12},strength*lacquer),fleck*3.f+10.f*bell((m-.69f)/.23f));
            c=blend(c,red,ease((w+.78f-fabsf(d))/1.56f));
            c=blend(base,c,join);
            dst[x]=pixel(c.r,c.g,c.b);
        }
    }
    if(web<=0)return;
    // Measure the exposed deck perpendicular to the glass, in HD texels.
    // The returns at lights 3 and 5 meet the underside partway across.
    // Merge into that raised surface before the red arc, leaving it intact.
    const float stop=b.id==193?36.f:b.id==174?39.f:bottomLen;
    for(int y=int(b.c.y)-4;y<=int(b.d.y)+8;++y){
        auto dst=row(plate,y);
        for(int x=int(b.d.x)-5;x<=int(b.c.x)+8;++x){
            Point q{x+.5f-b.d.x,y+.5f-b.d.y};
            const float down=cross(bottom,q)/bottomLen;
            if(down<0 || down>web+.75f)continue;
            const float s=dot(q,bottom)/bottomLen;
            const float end=stop<bottomLen?ease((stop-s)/5.f):ease((stop+3.f-s)/3.f);
            const float cover=ease((web+.75f-down)/1.5f)*ease((s+3.f)/3.f)*end;
            if(cover<=0)continue;
            auto deck=add({17,17,24},2.4f*grain(x,y)+5.f*bell((down-web+1.4f)/1.1f));
            const auto c=blend(rgb(dst[x]),deck,cover);
            dst[x]=pixel(c.r,c.g,c.b);
        }
    }
}

// The crosspiece belongs to the raised black deck. The metal strap ends
// over the vertical divider, leaving that deck exposed under the glass.
void lowerCrosspiece(SDL_Surface* plate,const Bridge& b){
    const Point bottom=b.c-b.d, end=b.a-b.d;
    for(int y=964;y<=1009;++y){
        auto dst=row(plate,y);
        for(int x=1199;x<=1259;++x){
            Point p{x+.5f,y+.5f};
            if(x<1203 && y<994)continue;
            const float side=cross(end,p-b.d)/length(end);
            const float down=cross(bottom,p-b.d)/length(bottom);
            const float offset=p.x-(1206.5f+.13f*(p.y-994.f));
            const float web=4.2f;
            const float dx=std::max(0.f,7.f-offset);
            const float dy=std::max(0.f,7.f+web-down);
            const float d=7.f-sqrtf(dx*dx+dy*dy);
            const float fleck=grain(x,y);
            const Rgb base=rgb(dst[x]);
            const float tipMask=ease((p.x-1203.f)/2.3f);
            const float under=ease((p.y-994.f)/2.f)*ease((p.x-1199.f)/2.5f);
            const float coverage=std::max(tipMask,under)*ease((1010.f-p.y)/4.f)
                                *ease((1259.f-p.x)/2.f);
            auto deck=add({16,16,23},2.4f*fleck+5.f*bell((d+1.5f)/1.8f));
            // Lower lip of the same panel, curving back into the left rail.
            if(offset<6.4f && down>web){
                const float bead=ease((3.45f-std::abs(offset))/1.5f)
                                *ease((d+3.1f)/3.2f);
                deck=blend(deck,add({154,12,10},4.f*fleck),bead);
                deck=add(deck,43.f*bell((offset-3.85f)/.96f)*bead);
            }
            const float open=ease((d+.65f)/1.3f)*ease((offset-2.4f)/2.4f);
            auto c=blend(deck,base,open);
            // Keep the bevel of the existing steel plate; the tip is
            // parallel to the glass end and does not cover the crosspiece.
            if(side<-5.f && y<998 && x>=1203){
                const float top=968.1f-.06f*(p.x-1203.5f);
                const float bottomY=994.3f-.30f*(p.x-1203.5f);
                const float sample=967.5f+26.2f*sat((p.y-top)/(bottomY-top));
                const int sy=int(sample);
                auto metal=blend(rgb(row(plate,sy)[1202]),rgb(row(plate,sy+1)[1202]),sample-sy);
                metal=add(metal,fleck*4.f+26.f*bell((side+7.05f)/.9f));
                const float tip=ease((-side-5.05f)/1.35f)*ease((p.y-top+.75f)/1.5f)
                               *ease((bottomY+.75f-p.y)/1.5f);
                c=blend(c,metal,tip);
            }
            c=blend(base,c,coverage);
            dst[x]=pixel(c.r,c.g,c.b);
        }
    }
}
void paintBridge(SDL_Surface* plate,const Bridge& b){
    for(int y=b.y-13;y<=int(b.d.y)+19;++y){
        auto dst=row(plate,y);
        for(int x=b.x-12;x<=int(b.c.x)+17;++x){
            Point p{x+.5f,y+.5f};
            Face coord(p,b);
            // Thin dark seat, a tight contact shadow and a softer shadow on the lane floor.
            const float edge=std::min(coord.y+.78f,coord.x+1.16f);
            const float contact=ease((edge+2.05f)/2.30f);
            Face shadow(p-Point{4.75f,8.75f},b);
            const float penumbra=ease((shadow.y+4.50f)/8.0f)*ease((shadow.x+3.0f)/6.0f);
            const float cast=penumbra*(.16f+.28f*ease((coord.x+1.0f)/8.f));
            const auto original=rgb(dst[x]);
            Rgb c=scale(original,(1.f-cast)*(1.f-.28f*contact));
            // The rails terminate on the transverse edge of the lens.
            if((b.id==175 || b.id==173) && coord.u>.90f && coord.v>=-1.10f) {
                float tangent=b.id==175?-.422f:-.476f;
                float down=p.y-b.b.y-tangent*(p.x-b.b.x);
                float extra=coord.u>1.f? -coord.x:0.f;
                const float aa=ease((down+1.65f)/1.6f)*ease((18.f-extra)/5.5f)*ease((b.c.y+3.f-p.y)/3.f);
                c=blend(c,add({14,15,20},2*grain(x,y)),aa);
            }
            if(b.id==175 && coord.u<-.87f && coord.v>=-1.10f){
                float down=p.y-b.a.y-.425f*(b.a.x-p.x);
                c=blend(c,{15,15,20},ease((down+1.f)/1.6f)*ease((9.f-down)/3.f)*ease((coord.x+6.f)/2.f));
            }
            c=blend(c,{23,21,21},ease((edge+.72f)/1.38f));
            c=blend(c,coord.glass(false),coord.coverage());
            dst[x]=pixel(c.r,c.g,c.b);
        }
    }
}
// Keep the triangle shape. Two outlying markers need the same clearance
// from the new bend as the middle one. The offsets fit the native bounds.
struct Marker { unsigned id; int x,y,w,h,dx,dy; Point a,b,c; };
constexpr Marker markers[]={
 {217,1148,260,40,36,4,-1,{31.9f,21.6f},{10.f,33.6f},{4.55f,6.27f}},
 {219,960,116,44,28,1,-3,{27.75f,26.32f},{8.04f,8.8f},{38.7f,15.37f}}
};
void markerPlate(SDL_Surface* plate,const Marker& m){
    uint32_t old[56][72];
    for(int y=-9;y<m.h+9;++y)for(int x=-9;x<m.w+9;++x)
        old[y+9][x+9]=row(plate,m.y+y)[m.x+x];
    auto dist=[&](Point p){
        auto edge=[&](Point a,Point b){return cross(b-a,p-a)/length(b-a);};
        return std::min({edge(m.a,m.b),edge(m.b,m.c),edge(m.c,m.a)});
    };
    for(int y=-4;y<m.h+4;++y)for(int x=-4;x<m.w+4;++x){
        Point p{x+.5f,y+.5f};
        auto q=p-Point{float(m.dx),float(m.dy)};
        const float reach=ease((std::max(dist(p),dist(q))+3.3f)/1.9f);
        if(!reach)continue;
        auto& dst=row(plate,m.y+y)[m.x+x];
        auto c=blend(rgb(dst),rgb(old[y+9-m.dy][x+9-m.dx]),reach);
        dst=pixel(c.r,c.g,c.b);
    }
}
void markerFace(Layer& l,const Marker& m){
    if(l.image->w!=m.w || l.image->h!=m.h)return;
    const auto alpha=l.coverage;
    for(int y=0;y<m.h;++y)for(int x=m.w-1;x>=0;--x){
        const int u=x-m.dx,v=y-m.dy;
        if(u>=0 && v<m.h){
            row(l.image,y)[x]=row(l.image,v)[u];
            l.coverage[y*m.w+x]=alpha[v*m.w+u];
        } else l.coverage[y*m.w+x]=0;
    }
}
void install(SDL_Surface* plate){
    if (!plate || S!=4 || plate->w!=365*S || plate->h!=470*S) return;
    for(const auto& m:markers) markerPlate(plate,m);
    for(const auto& b:previous) cleanSeat(plate,b);
    bedAboveGalaxy(plate);
    paintRail(plate,bend,true);
    paintRail(plate,throat,true);
    for(const auto& section:returns)paintRail(plate,section,false);
    rimAtSlot(plate,bridges[0],throat,bend,8.f,1.10f,3.4f);
    rimAtSlot(plate,bridges[1],throat,bend,10.f,1.25f,3.4f);
    rimAtSlot(plate,bridges[2],throat,bend,12.f,1.65f,3.4f);
    rimAtSlot(plate,bridges[3],returns[2],returns[1],6.5f,1.25f);
    rimAtSlot(plate,bridges[4],returns[5],returns[4],7.f,1.25f,3.f);
    lowerCrosspiece(plate,bridges[5]);
    rimAtSlot(plate,bridges[5],returns[5],returns[4],12.f,1.65f);
    for(const auto& b:bridges) paintBridge(plate,b);
}
void illuminate(Layer& l,unsigned id){
    if(!l.authored || !l.image || S!=4) return;
    for(const auto& m:markers)if(id==m.id)markerFace(l,m);
    for(const auto& b:bridges){
        if(b.id!=id) continue;
        for(int y=0;y<l.image->h;++y){
            auto dst=row(l.image,y);
            for(int x=0;x<l.image->w;++x){
                Face coord({x+b.x+.5f,y+b.y+.5f},b);
                l.coverage[y*l.image->w+x]=uint8_t(channel(255*coord.coverage()));
                auto c=coord.glass(true);
                dst[x]=pixel(c.r,c.g,c.b);
            }
        }
    }
}
}
