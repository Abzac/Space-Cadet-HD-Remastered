#pragma once
// HD visibility of the shooter trough. The original 1x depth map contains
// steps up to four HD samples and holes where the old lamp seats were.
// Clip the projected ball and its contact shadow to the same curves used
// by the enamel. Neither collision geometry nor the DAT is modified.
namespace study38
{
    bool on=true;
    constexpr int x0=827, w=537, y0=90, h=1436;
    // 0 = native depth; 1 = opaque lip; 255 = exposed floor.
    uint8_t aperture[w*h]{};
    using launchStudy::Point;

    float opening(Point p, const launchStudy::Rail& left,const launchStudy::Rail& right,
                  int top,int bottom,float bridgeRadius,float web) {
        using namespace launchStudy;
        const float u=insideRail(p,left),v=insideRail(p,right);
        if(u< -9.f || v< -5.f)return -999.f;
        const float side=std::min(u,v);
        float d=std::min(u-left.halfWidth-1.64f,v-right.halfWidth-1.9f);
        if(top>=0){
            const auto& b=bridges[top];
            float edge=cross(b.c-b.d,p-b.d)/length(b.c-b.d);
            if(edge < -5.f)return -999.f;
            const float dx=std::max(0.f,7.f-side);
            const float dy=std::max(0.f,web+7.f-edge);
            d=std::min(d,7.f-hypotf(dx,dy));
        }
        if(bottom>=0){
            const auto& b=bridges[bottom];
            const float up=-cross(b.b-b.a,p-b.a)/length(b.b-b.a);
            if(up< -6.f)return -999.f;
            float lip=bottom==3?3.5f:5.25f;
            if(bottom==5)lip+=1.45f*ease((1251.f-p.x)/28.f);
            const float dx=std::max(0.f,bridgeRadius-side);
            const float dy=std::max(0.f,bridgeRadius+lip-up);
            d=std::min(d,bridgeRadius-hypotf(dx,dy));
        }
        return d;
    }
    // Derive the brushed reflection from the finished wall, not the
    // obsolete 107.bmp highlight. q is the signed offset from its crown.
    float coat(Point p, Rgb color, float clearance) {
        using namespace launchStudy;
        if(clearance<=1.5f || p.y>1512.f) return 0.f;
        const Rail& rail = p.y<400.f ? bend : p.y<650.f ? returns[1] :
                            p.y<960.f ? returns[4] : returns[7];
        const float t=rail.nearest(p);
        const auto v=rail.velocity(t);
        const float len=length(v);
        const Point inward{-v.y/len,v.x/len};
        const auto delta=p-rail.at(t);
        const float across=dot(delta,inward);
        const float lip=(&rail==&bend) ? 25.8f-6.5f*ease((t-.19f)/.8f)
                     : (&rail==returns+1 ? 15.7f : &rail==returns+4 ? 18.f : 23.5f);
        const float run=dot(delta,v)/len;
        const float along=ease((3.5f-fabsf(run))/3.5f);
        const float inner=6.0f;
        const float q=(across-inner)/(lip-inner);
        if(q<=0.f || q>=1.f || along<=0.f) return 0.f;
        // The tint of the steel gets warmer towards the bottom of the lane.
        // Keep the bevel's bright ridge and the darker wood unmirrored.
        const float silver=ease((72.f-(color.r-color.b))/22.f)*ease((color.b-51.f)/24.f);
        const float profile=ease(q*6.f)*ease((1.f-q)*5.f);
        // Brushed metal is warmer nearest the plunger. A diffuse lobe
        // should stay on its face, off the thin strip of orange varnish.
        const float metal=ease((1.35f*color.b-color.g)/11.f);
        const float strength=.255f*along*silver*metal*profile*ease((clearance-1.5f)/4.f);
        if(strength<.012f) return 0.f;
        const float slope=.26f+.63f*q;
        RailReflections::AddShooterSample(int(p.x),int(p.y),inward.x*slope,inward.y*slope,strength);
        return strength;
    }
    void prepare(SDL_Surface* plate)
    {
        using namespace launchStudy;
        if(!on || !plate || plate->w!=1460 || plate->h!=1880)return;
        SDL_memset(aperture,0,sizeof(aperture));
        const bool dump=SDL_getenv("SPACECADET_MECH_STUDY") && SDL_getenv("SPACECADET_VERIFY_DIR");
        std::vector<uint8_t> shiny;
        if(dump)shiny.resize(sizeof(aperture));
        for(int y=y0;y<y0+h;++y)for(int x=x0;x<x0+w;++x){
            Point p{x+.5f,y+.5f};
            float d=-999.f;
            if(y<425 && x<=1208 && p.x+.70f*p.y>=1023.f){
                // Stop at the existing steel strap. The other side of it
                // belongs to the upper return and retains its own depth.
                if(y<=213&&x<1043)d=opening(p,throat,bend,-1,0,8,0);
                if(y>=162&&y<=303&&x>=961)d=std::max(d,opening(p,throat,bend,0,1,10,3.8f));
                if(y>=257&&x>=1073)d=std::max(d,opening(p,throat,bend,1,2,12,3.4f));
            }
            if(y>=393&&y<578&&x>1100&&x<1235)
                d=std::max(d,opening(p,returns[2],returns[1],2,3,6,3.7f));
            // No aperture in the painted galaxy between the fourth and fifth bridges.
            if(y>=748&&y<978&&x>1160&&x<1290)
                d=opening(p,returns[5],returns[4],4,5,12,3.35f);
            if(y>=956&&x>1180){
                float a=opening(p,returns[8],returns[7],5,-1,7,4.35f);
                // The curved return below the last lamp bounds only this
                // opening. Extending it into the one above clips a wedge
                // out of the ball near the left end of the bridge.
                if(y<=1014)a=std::min(a,insideRail(p,returns[6])-4.4f);
                d=std::max(d,std::min(a,1524.6f-p.y+.035f*(p.x-1308.f)));
            }
            // At the top, the strap hides the entire ball where they
            // intersect. Its lower edge joins the inner red guide.
            if(x<943 && y>=106 && y<183){
                const float strap=p.x+.695f*p.y;
                const float pastStrap=strap-1018.6f;
                if(pastStrap<9.f && p.y<176.f && x>=877)
                    d=std::min(pastStrap,insideRail(p,throat)-3.5f);
            }
            // The brown finish ends before the strap. The dark blue
            // paint immediately below it is on the SAME playing surface.
            // Its only raised boundary is the diagonal red return rail.
            if(x<921 && y>=106 && y<184 && p.x+.61f*p.y<982.f &&
               p.y<186.f-.56f*(p.x-827.f)+7.f){
                const float corner=std::max(0.f,835.f-p.x);
                const float rail=(184.3f-.56f*(p.x-827.f)+.093f*corner*corner-p.y)*.87f;
                const float metal=(977.f-.61f*p.y-p.x)*.854f;
                const float f=p.x-840.f;
                const float clear=std::min({rail,metal,p.y-(105.7f+.17f*f+.0009f*f*f)});
                // Skip the wood pigment test even on the black outline.
                aperture[(y-y0)*w+x-x0]=uint8_t(1+254.f*ease((clear+.82f)/1.64f)+.5f);
                continue;
            }
            // Between lamps 4 and 5 the ball runs behind the galaxy print.
            // Close the tunnel here instead of depending on unregistered DAT
            // pixels in the gap between the two bridge footprints.
            if (d< -990.f && y>=544 && y<780 && x>=1140 && x<1260) {
                const auto& a=bridges[3];
                const auto& b=bridges[4];
                if (cross(a.b-a.a,p-a.a)>=0 && cross(b.c-b.d,p-b.d)<=0 &&
                    fabsf(p.x-(1180.f+.138f*(p.y-627.f)))<39.f)d=-1.f;
            }
            // The dark support runs across the entire slot even when
            // the lamp is dark and thus belongs to the static plate.
            if(d< -990.f){
                for(const auto& b:bridges){
                    if(fabsf(p.x-b.x-37.f)>50.f || fabsf(p.y-b.y-30.f)>43.f)continue;
                    Face face(p,b);
                    if(face.x>=-6.f && face.y>=-1.25f){d=-1.f;break;}
                }
            }
            // Fill the black backing on the inside of the hairpin, including
            // the exposed return alongside the first and last light.
            if(d< -990.f && x>=895 && x<=1100 && y>159 && y<314) {
                const float side=insideRail(p,throat);
                if(side<0 && side>=-32.f)d=-1.f;
            }
            if(d< -990.f && x>=1200 && x<=1214 && y>=966 && y<=991)d=-1.f;
            if(d< -990.f)continue;
            // Keep the bevels, including the arched metal on the right of
            // the openings under 3, 5 and 6. Only the wood and its shaded
            // underside are at floor height. Never expose a screw or print.
            if((x<1207&&y<430)||(y>=746&&y<=804)){
                if(y>=393&&y<=432)d=std::min(d,insideRail(p,returns[0])-3.55f);
                if(y>=746&&y<=804)d=std::min(d,insideRail(p,returns[3])-4.2f);

            }
            auto c=rgb(row(plate,y)[x]);
            // At the steel strap the throat enamel fades into the old ink.
            // Follow its actual warm edge for the final two pixels.
            if(x>=916 && x<954 && y>=156 && y<181 && d>-3.f && d<2.f) {
                const float f=ease((p.x-916.f)/5.f)*ease((954.f-p.x)/12.f);
                d+=f*2.35f*ease((c.g-.48f*c.r)/12.f);
            }
            // Inside the two straight runs the dark grain is at floor level.
            const bool straight=(y>=810 && y<=924 && x>1175) ||
                                (y>=1020 && y<=1522 && x>1202);
            if(!straight && d>=-.9f && d<8.f && (c.r>2.65f*c.g || c.r<31.f)) d=-1.f;
            const auto idx=(y-y0)*w+x-x0;
            aperture[idx]=uint8_t(1+254.f*ease((d+.82f)/1.64f)+.5f);
            const float shine=coat(p,c,d);
            if(dump)shiny[idx]=uint8_t(shine*255+.5f);
        }
        if(dump) {
            const auto dir=SDL_getenv("SPACECADET_VERIFY_DIR");
            if(auto file=SDL_RWFromFile((std::string(dir)+"/aperture.bin").c_str(),"wb")){
                SDL_RWwrite(file,aperture,sizeof aperture,1);
                SDL_RWwrite(file,shiny.data(),shiny.size(),1);
                SDL_RWclose(file);
            }
        }
    }
    float floorMask(float u,float v,uint16_t& distance,float planeDistance,const vector3& normal)
    {
        const int px=int(u*S)-plateX-x0,py=int(v*S)-plateY-y0;
        if(unsigned(px)>=w || unsigned(py)>=h)return 1.f;
        const auto m=aperture[py*w+px];
        if(!m)return 1.f;
        if(m==1)return 0.f;
        const auto eye=proj::ViewRay(u,v);
        const float divisor=eye.X*normal.X+eye.Y*normal.Y+eye.Z*normal.Z;
        if(fabsf(divisor)>1.e-5f)distance=proj::NormalizeDepth(planeDistance/divisor);
        return (m-1)*(1.f/254.f);
    }
}
