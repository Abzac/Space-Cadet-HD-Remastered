void auditDepth76(FILE* report, const std::string& path, float radius)
{
    const int h=int(ballOccluders.size())/pitch;
    fprintf(report,"Plate %d %d %d %d pitch %d h %d R %.5f\n",plateX,plateY,plateWidth,plateHeight,pitch,h,radius);
    auto file=fopenu((path+"depth.bin").c_str(),"wb");
    if(!file)return;
    const auto normal=proj::CameraDirection({0,0,1});
    const float ground=dot(normal,proj::CameraPoint({0,0,0}));
    auto relief=fopenu((path+"relief.bin").c_str(),"wb");
    // height in units of ball radius, renderer owner and depth modifiers
    for(int y=0;y<h;y++)for(int x=0;x<pitch;x++){
        auto item=ballOccluders[y*pitch+x];
        float u=(x+.5f)/S,v=(y+.5f)/S;
        auto ray=proj::ViewRay(u,v);
        auto elevation=[&](uint16_t z)->int16_t{
            if(z==65535)return -32768;
            float a=(proj::DepthDistance(z)*dot(normal,ray)-ground)/radius;
            return int16_t(Clamp(a*1024.f,-32000.f,32000.f));
        };
        auto z=item.depth;
        const float guide=item.owner==108?RailReflections::ReturnCoverage(x,y):0;
        const float lane=item.owner==108&&x-plateX>750?1.f-study38::floorMask(u,v,z,ground,normal):0.f;
        int16_t data[]={elevation(item.depth),int16_t(surfaceOwner[y*pitch+x]),elevation(z),int16_t(255*std::max(lane,guide))};
        fwrite(data,sizeof(data),1,file);
        if(relief && x<1460){
            int16_t display=data[0];
            // Report the reconstructed plate under flush lamps in both states.
            // A lamp's light receiver is not a cut-out in the casting. Use the
            // actual ball test below to see path-dependent foreground masks.
            const auto socket=cabinetClip76::ready?cabinetClip76::sockets[y*1460+x]:65535;
            if(cabinetClip76::ready && (item.owner==108 ||
               (item.owner>=116 && item.owner<=261 && socket!=65535))){
                if(const auto e=surface761::edge(x,y)){
                    if(e->front==e->back)display=elevation(e->back);
                    else{
                        int sum=0,amount=0;
                        for(auto j=e->first;amount<255;++j){
                            const auto l=surface761::layers[j];
                            sum+=int(elevation(l.z))*(l.cumulative-amount);
                            amount=l.cumulative;
                        }
                        display=int16_t(sum/255);
                    }
                }
            }
            if(item.owner>=356 && item.owner<=525 && footprint[y*pitch+x]<255){
                const int amount=footprint[y*pitch+x];
                const auto e=surface761::edge(x,y);
                const int background=e?std::max(0,int(elevation(e->back))):0;
                display=int16_t((amount*display+(255-amount)*background)/255);
            }
            fwrite(&display,sizeof display,1,relief);
        }
    }
    if(relief)fclose(relief);
    fclose(file);
    file=fopenu((path+"occlusion.bin").c_str(),"wb");
    if(!file)return;
    auto route=fopenu((path+"route.bin").c_str(),"wb");
    for(int y=0;y<h;y++)for(int x=0;x<1460;x++){
        const auto item=ballOccluders[y*pitch+x];
        const float u=(x+.5f)/S,v=(y+.5f)/S;
        const auto ray=proj::ViewRay(u,v);
        const float den=dot(ray,normal);
        uint8_t sample[8]{};
        for(int level=0;level<4;level++){
            float altitude=level==1?1.06f:0.f;
            const float front=(ground+altitude+radius)/den-radius;
            auto hidden=[&](uint16_t depth){return depth!=65535 && proj::DepthDistance(depth)<=front;};
            sample[2*level]=hidden(item.depth)?255:0;
            auto z=item.depth;
            float a=item.owner==108?RailReflections::ReturnCoverage(x,y):0;
            if(study38::on && item.owner==108 && inner76::opacity(x,y)<0.f)
                a=std::max(a,1.f-study38::floorMask(u,v,z,ground,normal));
            cabinetClip76::Track track(x+.5f,y+.5f,altitude);
            if(level>=2)track.upper=level==3;
            if(cabinetClip76::ready)a=std::max(a,track.visibility(x,y,item.owner,z,ground,normal,front,z==item.depth));
            sample[2*level+1]=isFlipperFrame(item.owner)?footprint[y*pitch+x]:hidden(z)?255:channel(a*255);
        }
        fwrite(sample,1,4,file);
        const uint8_t pair[]={sample[5],sample[7]};
        if(route)fwrite(pair,1,2,route);
    }
    if(route)fclose(route);
    fclose(file);
}
// Re-project HD test coordinates through the actual camera, at a requested
// world height. The engine's real shader supplies both sides of the comparison.
bool auditBall76(TBall* ball, FILE* f, float x,float y,float z,bool sample)
{
    auto p=proj::ReverseXForm({int(x/4),int(y/4)});
    p.Z=z;
    float r;
    for(int k=0;k<4;k++){
        auto pix=proj::BallImage(p,ball->Radius,r);
        auto a=proj::BallImage({p.X+.1f,p.Y,z},ball->Radius,r);
        auto b=proj::BallImage({p.X,p.Y+.1f,z},ball->Radius,r);
        const float dy=(y/4-pix.Y)/(b.Y-pix.Y);
        p.X+=.1f*(x/4-pix.X-(b.X-pix.X)*dy)/(a.X-pix.X);p.Y+=.1f*dy;
    }
    const auto pt=proj::BallImage(p,ball->Radius,r);
    if(fabsf(pt.X*4-x)>.01f || fabsf(pt.Y*4-y)>.01f)return false;
    ball->Position=p;ball->CollisionFlag=0;ball->Repaint();
    if(!sample){render::update();return true;}
    const float metadata[]={pt.X*4,pt.Y*4,r*4*HdRenderer::BallScale(),z};
    fwrite(metadata,sizeof(metadata),1,f);
    laneProbe38=3;
    for(bool old:{true,false}){
        useOldRamp76=old;
        memset(testPixels76,0,sizeof testPixels76);
        drawBall(*ball->RenderSprite,0,*render::background_zmap,365,{0,0,4,4,2400,1664});
        fwrite(testPixels76,sizeof testPixels76,1,f);
    }
    laneProbe38=0;
    return true;
}
