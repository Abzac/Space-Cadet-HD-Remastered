#pragma once
// Only the visibility of the steel ball and its contact shadow is changed.
// Raised inserts and dynamic parts must keep their own per-frame silhouettes.
namespace cabinetClip76 {
using violetRamp::XY;
using violetRamp::soft;
struct Sample { uint8_t top{}, below{}, receive{}; }; // top/below: 0 native, 1..255 exposed..covered
constexpr int x0=165, y0=493, width=505, height=331;
Sample masks[height][width]{};
inline float lipReceiver(int x,int y) {
    if(unsigned(x-x0)>=width || unsigned(y-y0)>=height)return 0.f;
    return masks[y-y0][x-x0].receive/255.f;
}
std::vector<uint16_t> sockets;
bool ready{};
uint8_t mask(float opacity) { return uint8_t(1+254*violetRamp::unit(opacity)+.5f); }

// The opaque centre and the rounded end of the polished strap cross the track.
// The two edges are slightly bowed, and are not parallel in this projection.
float strap(float x,float y) {
    if(x<270 || x>328 || y<534 || y>593)return 0;
    const float h=y-565;
    const auto left=289.f+.751f*h-.0015f*h*h;
    const auto right=315.4f+.745f*h-.0026f*h*h;
    const auto base=590.5f-.409f*(x-309);
    const auto head=535.7f-.486f*(x-293);
    const float a=std::min((x-left)*.8f,(right-x)*.8f);
    const float b=std::min((base-y)*.92f,(y-head)*.90f);
    return soft(.5f+(3.f-hypotf(std::max(0.f,3-a),std::max(0.f,3-b)))/1.35f);
}

// Image of the underside around the opening. The turn's nearWall stops
// halfway down its return. The finished plate continues past that point.
constexpr XY lip[]={
    {515,795},{505,776},{500,754},{495,731},{488,705},{479,680},
    {465,656},{447,638},{427,623},{409,614},{388,609},{366,606.4f},
    {347,607.5f},{331,611.5f},{316,619},{306,627},{299,639},{297,649},
    {302,658},{312,665},{326,670.5f},{342,676},{354,682},{367,692},
    {377,705},{384,718},{389,736},{392,754},{393,772},{395,791},{396,825}
};
// Reproject the two walls from the same continuous curves used for the paint.
// The measured rise is expressed in world units. The curve across the bed
// is independent of the two rails and the path-specific overhang masks.
inline void formRampRelief() {
    using exitEdge76::Knot;
    using violetRamp::unit;
    if(surface761::edges.empty())return;
    const auto normal=proj::CameraDirection({0,0,1});
    const auto origin=proj::CameraPoint({0,0,0});
    const float ground=normal.X*origin.X+normal.Y*origin.Y+normal.Z*origin.Z;
    const auto& turn=violetRamp::geometry();
    const violetRamp::Curve inner(lip);
    constexpr Knot rise[]={{575,1.060f,0},{599,1.036f,-.003f},{622,.953f,-.0056f},
        {645,.785f,-.009f},{672,.527f,-.009f},{696,.341f,-.0066f},
        {720,.208f,-.005f},{744,.093f,-.0046f},{762,0,-.004f}};
    // Continue the same tangent around the returning apron. The marks on the
    // playing surface finish before this curve reaches the straight section.
    constexpr violetRamp::XY apron[]={{282,625},{282.6f,640},{289,656},{304,668},
        {322,675.6f},{342,682.7f},{361,692.7f},{375,706.3f},{383.6f,723},
        {387.7f,742},{388.2f,759},{386.4f,786},{381,828}};
    const violetRamp::Curve returning(apron);
    for(int y=520;y<790;y++)for(int x=226;x<648;x++){
        const auto p=violetRamp::Turn::pos(x,y);
        const auto& s=turn.sample[(y-violetRamp::y0)*violetRamp::nx+(x-violetRamp::x0)];
        const float u=x+.5f,v=y+.5f;
        const float returnMix=soft((v-638.f)/27.f)*soft((436.f-u)/34.f);
        const float fade=soft((u-232.f)/47.f)*std::max(soft((782.f-v)/36.f),soft((u-410.f)/48.f))*
            (1.f-returnMix*soft((v-697.f)/36.f)*soft((359.f-u)/25.f));
        if(fade==0.f)continue;
        const float mouth=2.504f*(309.24f-.30641f*(p.x-205)-p.y);
        const float far=2.504f*s.rim;
        if(mouth<-3.f || far<-11.f)continue;
        const float near=-inner.distance({u,v});
        if(near<-56.f)continue;
        auto& e=surface761::edges[y*surface761::W+x];
        if(!e.back)continue;
        const auto view=proj::ViewRay((x+plateX+.5f)/S,(y+plateY+.5f)/S);
        const float den=view.X*normal.X+view.Y*normal.Y+view.Z*normal.Z;
        const auto depth=[&](float h){return proj::NormalizeDepth((ground+h)/den);};
        const float offset=u-555.f;
        const float progress=v+offset*(.385f+.10f*soft((v-615.f)/55.f));
        const float station=std::min(v+.44f*offset,progress);
        const float floor=1.06f+soft((u-416.f)/75.f)*(exitEdge76::edge(station,rise)-1.06f);
        const float taper=soft(mouth/27.f);
        const float distance=returnMix>0 ? (1.f-returnMix)*2.504f*s.inside-returnMix*returning.distance({u,v}) : 2.504f*s.inside;
        const float outer=soft((4.f-2.504f*s.wall)/8.f)*unit((4.f-2.504f*s.wall)/std::max(5.f,far-2.504f*s.wall+1.f));
        const float face=soft((distance+31.f)/30.f);
        const float round=returnMix*soft((u-303.f)/70.f);
        const float wall=soft((2.8f+11.2f*round-distance)/(4.3f+11.7f*round));
        const float rail=std::max(outer,wall*(face+round*(soft((distance+12.f)/12.f)-face)));
        const float top=std::max((floor+.56f*rail*taper)*soft(mouth/5.f),1.69f*strap(u,v));
        float base=proj::DepthDistance(e.back)*den-ground;
        if(e.front!=e.back){
            int amount=0;
            base=0.f;
            for(auto j=e.first;amount<255;++j){
                const auto l=surface761::layers[j];
                base+=(proj::DepthDistance(l.z)*den-ground)*((l.cumulative-amount)/255.f);
                amount=l.cumulative;
            }
        }
        const float d=std::min(far,near);
        const float edgeFade=far<near ? soft((d+9.f)/6.f) : soft((d+56.f)/16.f);
        const float blend=fade*edgeFade*soft((mouth+3.f)/4.f);
        // Preserve the lower shelf and the red return behind the raised part.
        // At the silhouette keep the two depths separate, including subpixels.
        float rear=0.f;
        if(far<near){
            // Return channel above the strap and the red ledge behind the turn.
            const float left=279.8f+.31f*(v-529.f)-u;
            const float right=u-319.46f-.00272f*(v-450.f)*(v-450.f);
            const float bevel=soft((542.f-u)/7.f)*soft((594.f-v)/12.f);
            rear=.895f*soft(.5f+std::max(left,right)/3.f)*bevel;
        }else{
            const float left=(313.6f+.412f*(v-620.f)-u)*.927f;
            const float brace=(u-390.f-1.159f*(v-620.f))*.654f;
            const float post=15.f-hypotf(u-423.5f,v-630.5f);
            const float bracket=std::max(post,std::min({brace,655.f-v,(435.f+.35f*(652.f-v)-u)*.944f}));
            const float shoulder=soft(.5f+left/3.f)*soft((687.f-v)/15.f);
            const float bracketHeight=.90f*soft(.5f+bracket/4.f)*(.48f+.52f*soft((651.f-v)/16.f));
            rear=std::max(.90f*shoulder,bracketHeight);
        }
        const float h=base+(top-base)*blend;
        const auto above=depth(h),below=depth(base+(rear-base)*blend);
        const auto a=uint8_t(255.f*soft(.5f+(d-.7f)/2.3f)+.5f);
        if(!a)e={below,below,0};
        else if(a==255 || above>=below)e={above,above,0};
        else{
            e={above,below,uint32_t(surface761::layers.size())};
            surface761::layers.push_back({above,a});
            surface761::layers.push_back({below,255});
        }
    }
}
void prepare(gdrv_bitmap8* board) {
    ready=false;
    sockets.clear();
    if(!board || board->Width*S!=1460 || board->Height*S!=1880)return;
    const auto& turn=violetRamp::geometry();
    const violetRamp::Curve inner(lip);
    for(int j=0;j<height;j++)for(int i=0;i<width;i++){
        const int px=i+x0,py=j+y0;
        const float u=px+.5f,v=py+.5f;
        const auto p=violetRamp::Turn::pos(px,py);
        auto& m=masks[j][i];m={};
        const int dx=px-violetRamp::x0,dy=py-violetRamp::y0;
        const bool valid=unsigned(dx)<violetRamp::nx && unsigned(dy)<violetRamp::ny;
        if(!valid)continue;
        const auto& s=turn.sample[dy*violetRamp::nx+dx];
        const float contact=309.24f-.30641f*(p.x-205)-p.y;
        const float metal=strap(u,v);
        // From above, the far wall is behind the ball. Only the near lip
        // and the metal strap cover it. Keep a clean surface under the shadow.
        if(p.y<276.f || p.x>=183.f){
            const float edge=s.inside;
            if((edge>=-12.f || (p.x>172 && p.y>257)) && contact>=-4.f &&
               (s.rim>=-8.f || (p.x<98 && v>598 && u>194))){
                const float end=soft(.5f+contact*1.65f);
                // The silver cabinet side remains in front of the upper platform.
                const float side=soft(.5f+(213.5f-(v-640)*.16f-u)*.72f)*soft((v-603.f)/16.f);
                // The bright crown is drawn *inside* the channel (see VioletRampStudy).
                // Carry the foreground over the highlight, fading out at both ends.
                const float hd=edge*2.504f;
                const float keep=soft(contact/7.f)*(1.f-soft((123.f-p.x)/12.f)*soft((p.y-239.f)/11.f));
                const float crest=(1.68f+.28f*soft((u-390.f)/40.f))*keep;
                const float rim=std::min(crest-hd,-inner.distance({u,v}));
                m.top=mask(std::max({metal,soft(.5f+rim/1.65f)*end,side}));
                // The crown hides the ball, but still catches diffuse contact shade.
                const float receive=soft((hd+2.35f)/5.45f)*(1.f-soft((hd-2.8f)/1.8f));
                m.receive=uint8_t(255.f*receive*keep*(1.f-metal)+.5f);
            }
        }
        // Ground level cannot see through the deck. Replace the old Z only
        // in the deck and the narrow seam around its opening, not on posts.
        if(px<=523 && px>=218 && py<793){
            const float aperture=-inner.distance({u,v});
            const float far=s.rim*2.504f;
            float signedEdge=std::min({aperture,far,contact*2.5f});
            // Two raised parts project into the opening: the red rail
            // on its left and the screw support above the right-hand cup.
            if(v>585 && v<684 && u<460){
                const float left=(313.6f+.412f*(v-620.f)-u)*.927f;
                const float brace=std::min({(u-390.f-1.159f*(v-620.f))*.654f,
                    (435.f+.35f*(652.f-v)-u)*.944f,655.f-v});
                signedEdge=std::max({signedEdge,left,brace});
            }
            if(signedEdge>-12.f || metal>0.f || (u>=314 && u<450 && v>598 && v<674)){
                m.below=mask(std::max(metal,soft(.5f+signedEdge/1.65f)));
            }
        }
    }
    // A lens does not change its physical depth when its bulb lights up.
    // Reuse its fitted glass (coverage AND depth), never its bounding box.
    sockets.assign(1460*1664,65535);
    for(const auto& item:assets){
        const auto& art=item.second; const auto& l=art.frames[0];
        const auto id=art.group;
        const bool seat=std::any_of(std::begin(inserts34::seats),std::end(inserts34::seats),
            [id](const inserts34::Seat& a){return a.id==int(id) && a.id==a.rest;});
        const bool bar=(id>=255 && id<=258) || id==260;
        if((!seat && !bar) || !l.authored || !l.image || l.coverage.empty() || l.depth.empty())continue;
        const int x=(item.first->XPosition-board->XPosition+art.mountX)*S;
        const int y=(item.first->YPosition-board->YPosition+art.mountY)*S;
        for(int b=0;b<l.image->h;b++)for(int a=0;a<l.image->w;a++){
            const int k=b*l.image->w+a;
            if(l.coverage[k]>fringeAlpha && unsigned(x+a)<1460 && unsigned(y+b)<1664)
                sockets[(y+b)*1460+x+a]=l.depth[k];
        }
    }
    ready=true;
}
inline bool belowWire(int px,int py) {
    using namespace guideProfile35;
    if(py<1280 || py>1512 || (px>537 && px<930))return false;
    const auto& rail=px<600 ? leftRail : rightRail;
    const float dx=rail.x1-rail.x0,dy=rail.y1-rail.y0,len=hypotf(dx,dy);
    const float u=px+.5f-rail.x0,v=py+.5f-rail.y0;
    const float t=(u*dx+v*dy)/len;
    return t>8 && t<len+13 && fabsf(u*dy-v*dx)<11.5f*len;
}
// Registered by mountBumper for every colour and both stroke positions.
struct Cap {
    float x,y,rx,ry;
    float distance(float u,float v) const {
        return (1.f-hypotf((u-x)/rx,(v-y)/ry))*ry;
    }
};
Cap caps[429]{}, skirts[429]{};
// The lower seam is recessed under the ivory cap. Keep the high side of
// the old 4 px staircase by a fraction of a pixel, also at full stroke.
inline float bumperEdge(unsigned group,float u,float v) {
    const auto& c=caps[group];
    const float top=c.distance(u,v);
    if(v<=c.y)return top;
    const float lower=skirts[group].distance(u,v)+.75f;
    return std::max(top,std::min(lower,v-c.y));
}
Cap upperButton[2]{};
struct Track {
    float altitude;
    bool upper;
    // A small vertical bounce over the lower lane does not put the ball
    // on the ramp. The ramp mouth itself starts flush with the playfield.
    Track(float x,float y,float z) : altitude(z),upper(z>.06f || (x>512 && x<665 && y>712 && y<821 &&
        y>905.f-.305f*x && x<638.f+.48f*(y-712.f))) {}
    float visibility(int px,int py,uint16_t owner,uint16_t& depth,float ground,const vector3& normal,
                     float face,bool native) const {
        // Below the violet deck, the entire raised assembly is in front
        // of the ball. A small bounce on the lower lane is still below it.
        if(owner>=373 && owner<=429 && caps[owner-1].rx>0.f){
            if(owner>=406 && altitude<.5f)return 1.f;
            // Keep the same contour when the centre crosses the cap.
            // Only pixels owned by this frame can occlude the ball here.
            const float edge=bumperEdge(owner-1,px+.5f,py+.5f);
            // Respect the antialiased edge of the stem where the foreground
            // bracket or the physical width of the cylinder ends the arc.
            const float ink=footprint[(py+plateY)*pitch+px+plateX]/255.f;
            const float covered=std::min(ink,soft(.5f+edge/1.5f));
            if(covered>=1.f)return 1.f;
            const auto ray=proj::ViewRay((px+plateX+.5f)/S,(py+plateY+.5f)/S);
            const float den=ray.X*normal.X+ray.Y*normal.Y+ray.Z*normal.Z;
            if(fabsf(den)>1.e-5f)depth=proj::NormalizeDepth((ground+altitude)/den);
            return covered;
        }
        const bool board=owner==108;
        // The rollover under the ramp (#525) starts inside the shadow
        // of the casting. Use the same underside across both owners.
        if((board || owner==525) && !upper && px>=236 && px<=311 && py>=1186 && py<1293 &&
           (py<1236 || px<274) && (py<1274 || px>=242)){
            using exitEdge76::Knot;
            constexpr Knot underside[]={{244,1199.8f,0},{253,1199.8f,0},{260,1200.4f,.22f},
                {271,1201.5f,0},{282,1200.f,-.29f},{292,1197.f,-.4f},{304,1191.f,-.50f}};
            const float u=px+.5f,v=py+.5f;
            constexpr Knot rail[]={{1186,266.7f,-.11f},{1207,264.5f,-.106f},
                {1246,260.5f,-.104f},{1276,257.24f,-.126f},{1288,255.3f,-.22f},
                {1293,250.f,-2.1f}};
            const float guide=exitEdge76::edge(v,rail);
            constexpr Knot post[]={{1186,303.65f,-.09f},{1200,302.54f,-.092f},
                {1226,299.95f,-.08f},{1231,300.1f,.12f},{1235,303.5f,1.9f},{1238,314.f,3.8f}};
            const float left=guide-u;
            const float right=u-exitEdge76::edge(v,post);
            const float d=std::max({exitEdge76::edge(u,underside)-v,left,right});
            const auto view=proj::ViewRay((px+plateX+.5f)/S,(py+plateY+.5f)/S);
            const float den=view.X*normal.X+view.Y*normal.Y+view.Z*normal.Z;
            if(fabsf(den)>1.e-5f)depth=proj::NormalizeDepth(ground/den);
            return soft(.5f+d/1.65f);
        }
        // Isolate the left button's native depth from its HD outline.
        if(!upper && (owner==443 || owner==444) && upperButton[owner-443].rx>0.f){
            const auto& p=upperButton[owner-443];
            const float dy=py+.5f-p.y, dx=px+.5f-p.x+.035f*dy;
            const float d=p.rx*(1.f-hypotf(dx/p.rx,dy/p.ry));
            const auto view=proj::ViewRay((px+plateX+.5f)/S,(py+plateY+.5f)/S);
            const float den=view.X*normal.X+view.Y*normal.Y+view.Z*normal.Z;
            if(fabsf(den)>1.e-5f)depth=proj::NormalizeDepth(ground/den);
            return soft(.5f+d/1.35f);
        }
        if(!board && !(owner>=116 && owner<=261))return 0;
        if(board && unsigned(px)<1460 && unsigned(py)<1664){
            auto socket=sockets[py*1460+px];
            if(socket!=65535) {depth=socket;native=false;}
        }
        float opacity=-1.f,floor=0.f;
        if(unsigned(py-y0)<height && unsigned(px-x0)<width){
            const auto m=masks[py-y0][px-x0];
            const auto a=upper ? m.top : m.below;
            if(a) {opacity=(a-1)/254.f;floor=altitude;}
        }
        // Keep the exit lamp and the arrow behind the same curved return lip.
        if(!upper && py>=1015 && py<=1175 && px>=193 && px<=253){
            const float dy=py-1075.f;
            const float edge=py<1122 ? (237.0f-.00285f*dy*dy-.000040f*std::max(0.f,-dy*dy*dy)) : exitLip(py);
            if(fabsf(px-edge)<14.f)opacity=soft(.5f+(px+.5f-edge)/1.6f);
        }
        if(board && altitude>.85f && py>=791 && py<980 && px<421){
            // The silver fasteners belong to the same face as their brackets.
            // Keep the bevel in front and the cast shadow behind the sphere.
            const float u=px+.5f,v=py+.5f;
            if(u>=159 && u<219 && v<933){
                const float side=184.6f-.149f*(v-824);
                const float upperEar=std::min({(v-804.f-.604f*(u-187.f))*.86f,209.6f-u,841.f-v});
                const float lowerEar=std::min({(v-886.f-.702f*(u-174.f))*.82f,
                                  (927.f-.681f*(u-166.f)-v)*.84f,192.f-u});
                opacity=soft(.5f+std::max({side-u,upperEar,lowerEar,9.3f-hypotf(u-198.9f,v-819.f),
                                                9.6f-hypotf(u-183.55f,v-902.f)})/1.5f);
                floor=altitude;
            }
        }
        if(altitude>.85f && py>=744 && py<830 && px>=294 && px<335){
            // The dark slot under the red gate is a recess. Clip only to
            // the rounded metal guide and its end caps.
            const float dx=px+.5f-312.6f,dy=py+.5f-754.2f;
            const float t=violetRamp::unit((dy*40.f-dx*4.8f)/(40*40+4.8f*4.8f));
            opacity=soft(.5f+(8.8f-hypotf(dx+4.8f*t,dy-40.f*t))/1.65f);
            floor=altitude;
        }
        if(board && !upper && px>=210 && px<245 && py>=1263 && py<1300){
            using exitEdge76::Knot;
            constexpr Knot toe[]={{1263,216.38f,-.12f},{1266,216.2f,.05f},
               {1272,217.91f,.6f},{1277,222.4f,1.14f},{1280,225.9f,1.33f},{1297,249.1f,1.37f}};
            opacity=soft(.5f+.69f*(px+.5f-exitEdge76::edge(py+.5f,toe))/1.55f);
        }
        if(board && belowWire(px,py))opacity=0;
        if(board && px>=830 && px<1300 && py>=95 && py<1415)opacity=inner76::opacity(px,py);
        if(altitude<.06f){
            const auto exit=exitEdge76::opacity(px,py);
            if(exit>=0.f)opacity=exit;
            const auto ret=returnEdge76::opacity(px,py);
            if(ret>=0.f)opacity=ret;
            // Return channel below the magenta triangle. Follow the top
            // arch and the inside wall up to the round screw head.
            if(px>=1113 && px<1192 && py>=862 && py<997){
                const float u=px+.5f,v=py+.5f;
                const float head=v-873.9f+.041f*(u-1123.f);
                const float left=u-1120.f-.105f*(v-877.f)-.052f*std::max(0.f,v-941.f);
                const float right=1178.25f+.099f*(v-876.f)-u;
                const float a=std::min(left,right);
                const float strap=(986.7f-.465f*(u-1150.f)+.0016f*(u-1150.f)*(u-1150.f)-v)*.9f;
                const float opening=std::min({a,head,strap,5.3f-hypotf(std::max(0.f,5.3f-a),
                         std::max(0.f,5.3f-head)),hypotf(u-1112.8f,v-898.3f)-9.8f});
                if(u>1116.f+.097f*(v-888.f))opacity=soft(.5f-opening/1.6f);
            }
            // Inside of the left target bank and the rail below the spinner.
            if(px>=392 && px<479 && py>=481 && py<543){
                const float d=py+.5f-(499.3f+.416f*(px-396.f));
                if(d>-10.f && d<4.2f)opacity=soft(.5f+d/1.55f);
            }
            // Below the left spinner the old Z cuts through the steel in
            // four-texel steps. Seat the ball on the floor between the lips.
            // Dynamic spinner pixels have already returned above.
            if(!upper && py>=444 && py<=577 && px>=260 && px<524){
                const float u=px+.5f;
                if(py>=455 && py<=529 && px<=292){
                    const float t=py-451.f;
                    const float edge=268.f+.00195f*t*t;
                    opacity=soft(.5f+(edge-u)/1.6f);
                    floor=0.f;
                }
                if(py<=528 && px>=318 && px<345){
                    const float t=py-450.f;
                    const float edge=319.46f+.00272f*t*t;
                    opacity=soft(.5f+(u-edge)/1.6f);
                    floor=0.f;
                }
                // The outside feather of the violet ramp must not open a
                // slit through the solid black deck behind the red rail.
                if(py>=519 && px>=(py<=528 ? 345 : 338) && u<448.f+2.10f*(py-524))
                    opacity=1.f;
            }
            if(px>=1011 && px<1074 && py>=605 && py<716){
                const float v=py+.5f;
                const float wall=1025.f+.513f*soft((698.f-v)/15.f)*std::min(12.f,698.f-v)
                               +.493f*std::max(0.f,686.f-v);
                const float edge=wall-14.4f*soft((660.f-v)/55.f);
                const float d=px+.5f-edge;
                if(d>-13.f && d<12.f)opacity=soft(.5f+d/1.55f);
            }
        }
        const auto hd=surface761::profile(px,py,altitude,upper);
        if(hd>=0.f){opacity=hd;floor=altitude;}
        if(opacity<0.f){
            if(!board || !native)return 0.f;
            // A reprojected floor can quantize to the original depth.
            // The authored aperture must still outrank the native samples.
            if(study38::on && unsigned(px-study38::x0)<study38::w && unsigned(py-study38::y0)<study38::h &&
                study38::aperture[(py-study38::y0)*study38::w+px-study38::x0])return 0.f;
            return surface761::coverage(px,py,face,depth);
        }
        if(opacity>=1.f)return 1.f;
        const auto ray=proj::ViewRay((px+plateX+.5f)/S,(py+plateY+.5f)/S);
        const float den=ray.X*normal.X+ray.Y*normal.Y+ray.Z*normal.Z;
        if(fabsf(den)>1.e-5f)depth=proj::NormalizeDepth((ground+floor)/den);
        return opacity;
    }
};
}
