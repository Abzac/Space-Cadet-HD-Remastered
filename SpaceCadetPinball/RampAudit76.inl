        GameMenu::SetLanguage("en");
        freshBall();step(360);
        auto table=pb::MainTable;
        auto ball=table->BallList.front();
        SDL_SetWindowSize(winmain::MainWindow,2400,1664);
        for(auto it:table->ComponentList) if(auto lamp=dynamic_cast<TLight*>(it))
            lamp->Message(MessageCode::TLightResetAndTurnOff,0);
        auto snap=[&](const std::string& tag,const SDL_Rect* roi=nullptr){
            render::update();
            auto frame=capture(prefix+tag+".bmp",drawUi,false,false,nullptr,false,0.f,roi);
            check(tag.c_str(),frame.saved && frame.width==2400 && frame.height==1664);
        };
        capture("",drawUi,false);
        auto info=[&](int i){
            float rr;auto c=proj::BallImage(ball->Position,ball->Radius,rr);
            fprintf(report,"F %d %.5f %.5f %.5f %.4f %.4f %.4f %d %d %.5f\n",i,c.X*4,c.Y*4,rr*4,ball->Position.X,ball->Position.Y,ball->Position.Z,ball->CollisionFlag,ball->CollisionMask,ball->Speed);
        };
        ball->ActiveFlag=1;
        TRamp* ramp=nullptr;
        for(auto it:table->ComponentList) if(auto r=dynamic_cast<TRamp*>(it))if(r->RampPlaneCount==18)ramp=r;
        if(!ramp)return false;
        if(mode[0]=='b'){
            // Deliberately time a multiball encounter, one ball on each
            // side of the left slingshot. Let the real wall fire the light.
            auto flash=table->find_component("lite84");
            auto arm=[](TBall* b,float x,float y,float vx,float vy,float speed){
                b->ActiveFlag=1;b->CollisionFlag=0;b->CollisionMask=1;
                b->EdgeCollisionCount=0;b->CollisionComp=nullptr;b->CollisionDisabledFlag=false;
                b->AwaitingPlungerStrike=b->PendingPlungerLanding=false;
                b->Position=b->PrevPosition={x,y,b->Radius};
                b->Speed=speed;b->Direction={vx,vy,0};b->AngularVelocity={};b->Repaint();
            };
            auto other=table->AddBall({4.69809f,9.18832f});
            if(!other)return false;
            arm(ball,2.973f,8.361f,.922f,.387f,15.f);
            arm(other,4.69809f,9.18832f,-.99995176f,.0098225f,4.6f);
            bool seen=false;
            for(int n=0;n<6;n++){
                step(1);
                float r;auto p=proj::BallImage(other->Position,other->Radius,r);
                fprintf(report,"%d %.5f %.5f %.6f %d\n",n,p.X*4,p.Y*4,other->Position.Z,!!flash->RenderSprite->Bmp);
                if(flash->RenderSprite->Bmp && n==1){
                    seen=true;
                    snap("flash");
                    flash->Message(MessageCode::TLightResetAndTurnOff,0);
                    snap("unlit");
                }
            }
            check("two-ball",seen);
        }
        if(mode[0]=='c'){
            FILE* in=fopenu((prefix+"approach23.txt").c_str(),"rb");
            if(!in)return false;
            int n,id,ok=0;
            float x,y,z,dx,dy,tx,ty;
            ball->EdgeCollisionCount=0;
            ball->CollisionMask=1;ball->CollisionFlag=0;
            while(fscanf(in,"%d%d%f%f%f%f%f%f%f",&n,&id,&x,&y,&z,&dx,&dy,&tx,&ty)==9){
                ray_type ray{};
                ray.MinDistance=.002f;ray.MaxDistance=.12f;ray.CollisionMask=1;
                ball->Position={x,y,z};ball->Direction={dx,dy,0.f};
                ray.Origin=ball->Position;ray.Direction=ball->Direction;
                TEdgeSegment* e=nullptr;
                float d=TTableLayer::edge_manager->FindCollisionDistance(&ray,ball,&e);
                int hit=e?e->CollisionComponent->GroupIndex:-1;
                const float err=hypotf(x+d*dx-tx,y+d*dy-ty);
                fprintf(report,"%d expected %d actual %d range %.6f error %.6f\n",n,id,hit,d,err);
                if(hit==id && err<.001f) ++ok;
            }
            fclose(in);
            fprintf(report,"%d validated\n",ok);
            check("contacts",ok==23);
        }
        if(mode[0]=='f'){
            // Real launches. Optional: enter an advanced mission via its own controller.
            FILE* path=fopenu((prefix+"travel.txt").c_str(),"wb");
            if(!path) return false;
            TLight* indicators[3]{};
            for(auto e:table->ComponentList)if(auto l=dynamic_cast<TLight*>(e)){
                int j=l->GroupIndex==180?0:l->GroupIndex==237?1:l->GroupIndex==244?2:-1;
                if(j>=0) indicators[j]=l;
            }
            int launches=0,steps=0;
            const int count=SDL_getenv("SEAM_N")?atoi(SDL_getenv("SEAM_N")):200;
            bool fullTable=SDL_getenv("SEAM_FULL")!=nullptr;
            struct PoseCheck { int n,phase;float x,y;};
            std::vector<PoseCheck> spots;
            if(auto todo=fopenu((prefix+"spots.txt").c_str(),"rb")){
                PoseCheck s;
                while(fscanf(todo,"%d%d%f%f",&s.n,&s.phase,&s.x,&s.y)==4)spots.push_back(s);
                fclose(todo);
            }
            for(int n=0;n<count;++n){
                std::srand(72650+n);
                table->Message(MessageCode::Reset,0);
                pb::replay_level(false);
                inputChecks::key(SDLK_SPACE,true);
                inputChecks::key(SDLK_SPACE,false);
                step(490);
                table->Plunger->SetAnalogPull(.58f+.42f*((n*37)%101)/100.f);
                step(24);
                table->Plunger->ReleaseAnalog();
                if(!ball->ActiveFlag || ball->AwaitingPlungerStrike) continue;
                ++launches;
                int timer=0;
                for(int t=0;t<3100;++t){
                    step(1);++steps;
                    if(t==55 && SDL_getenv("SEAM_MISSION")){
                        table->find_component("lite198")->MessageField=(n&1)?15:29;
                        control::MissionControl(MessageCode::ControlMissionComplete,nullptr);
                    }
                    if(!ball->ActiveFlag || ball->AwaitingPlungerStrike)break;
                    if(timer && --timer==0){
                        table->Message(MessageCode::LeftFlipperInputReleased,pb::time_now);
                        table->Message(MessageCode::RightFlipperInputReleased,pb::time_now);
                    }
                    float rr;
                    auto center=proj::BallImage(ball->Position,ball->Radius,rr);
                    if(!timer && center.Y*4>1440+(n%13)*7 && center.X*4>360 && center.X*4<1100 && n%5){
                        timer=20;
                        table->Message(center.X*4<732?MessageCode::LeftFlipperInputPressed:MessageCode::RightFlipperInputPressed,pb::time_now);
                    }
                    if(ball->CollisionComp)continue;
                    for(int j=1;j<=4;++j){
                        const auto pt=ball->Sample(.25f*j).position;
                        auto c=proj::BallImage(pt,ball->Radius,rr);
                        const float x=c.X*4,y=c.Y*4;
                        if(fullTable){
                            for(int l=0;l<int(spots.size());++l){
                                const auto& spot=spots[l];
                                if(n!=spot.n || 4*t+j!=spot.phase)continue;
                                fprintf(report,"spot %d t %d x %.4f y %.4f diff %.4f\n",l,4*t+j,x,y,hypotf(x-spot.x,y-spot.y));
                                const SDL_Rect roi{Clamp(int(x/4)-18,0,329),Clamp(int(y/4)-16,0,384),36,32};
                                ball->DrawPose(ball->Sample(.25f*j));render::update();
                                uint32_t hash{};
                                check("live",visualChecks::capture(prefix+std::to_string(l)+"b.bmp",roi,hash));
                                if(l>=27 && l<=32){
                                    RailReflections::SetDiagnosticBypass(true);
                                    laneProbe38=1;
                                    check("plain",visualChecks::capture(prefix+std::to_string(l)+"plain.bmp",roi,hash));
                                    laneProbe38=2;
                                    check("empty",visualChecks::capture(prefix+std::to_string(l)+"empty.bmp",roi,hash));
                                    RailReflections::SetDiagnosticBypass(false);
                                    laneProbe38=0;
                                }
                                ball->Repaint();
                            }
                            if(!(j&1))fprintf(path,"%d %d %.5f %.5f %.5f %.4f %d\n",n,4*t+j,x,y,pt.Z,4*rr*1.05f,ball->CollisionMask);
                            continue;
                        }
                        if(!((x>980 && x<1100 && y>545 && y<685) || (x>260 && x<405 && y>315 && y<445) ||
                             (x>285 && x<480 && y>1160 && y<1410) || (x>325 && x<490 && y>765 && y<995)))continue;
                        int lamps=0;
                        for(int h=0;h<3;++h)if(indicators[h] && indicators[h]->RenderSprite && indicators[h]->RenderSprite->Bmp)lamps|=(1<<h);
                        fprintf(path,"%d %d %.5f %.5f %.5f %d %d\n",n,4*t+j,x,y,pt.Z,lamps,ball->CollisionMask);
                    }
                }
                if(n%32==0){fprintf(report,"%d starts, %d ticks\n",launches,steps);fflush(report);}
            }
            fclose(path);
            fprintf(report,"%d launches %d ticks. Valid indicator pointers %d %d %d\n",launches,steps,!!indicators[0],!!indicators[1],!!indicators[2]);
            check("launch",launches==count);
        }
        if(mode[0]=='p'){
            laneProbe38=2;
            snap("floor");
            auditDepth76(report,prefix,ball->Radius);
            for(auto e:{ramp->Line1,ramp->Line2,ramp->Line3}){
                const auto l=static_cast<TLine*>(e);
                fprintf(report,"Line %.5f %.5f %.5f %.5f\n",l->X0,l->Y0,l->X1,l->Y1);
            }
            for(int i=0;i<ramp->RampPlaneCount;i++){
                auto t=ramp->RampPlane[i];
                auto z=t.BallCollisionOffset;
                fprintf(report,"Plane %d ",i);
                for(auto v:{t.V1,t.V2,t.V3}){
                    float rr{},h=z.X*v.X+z.Y*v.Y+z.Z+ball->Radius;
                    auto c=proj::BallImage({v.X,v.Y,h},ball->Radius,rr);
                    fprintf(report,"(%.2f %.2f %.2f = %.0f %.0f) ",v.X,v.Y,h,c.X*4,c.Y*4);
                }
                fprintf(report,"\n");
            }
        }
        if(mode[0]=='m'){
            laneProbe38=2;
            for(auto it:table->ComponentList) if(auto lamp=dynamic_cast<TLight*>(it))
                lamp->Message(MessageCode::TLightResetAndTurnOn,0);
            snap("lit");
            auditDepth76(report,prefix,ball->Radius);
        }
        if(mode[0]=='t'){
            int k=0;
            for(float loc:{.24f,.38f,.54f,.69f,.78f})for(float dx:{.22f,.48f,.78f,1.05f}){
                const float speed=19.f;
                const float px=1.55610f+loc*(3.29638f-1.5561f),py=.59187f+loc*(1.23247f-.59187f);
                fprintf(report,"Start %d %.3f %.3f\n",k,loc,dx);
                ball->ActiveFlag=1;ball->CollisionFlag=0;ball->CollisionMask=1;
                ball->EdgeCollisionCount=0;ball->CollisionComp=nullptr;ball->CollisionDisabledFlag=false;
                ball->Position={px-dx*.12f,py+.12f,ball->Radius};
                ball->Speed=speed;ball->Direction={dx/sqrtf(1+dx*dx),-1.f/sqrtf(1+dx*dx),0};
                ball->AngularVelocity={};ball->Repaint();
                for(int i=0;i<94;i++){
                    step(1);info(i);
                    if(!ball->ActiveFlag || ball->CollisionComp || (ball->CollisionMask==1 && i>6))break;
                }
                k++;
            }
        }
        if(mode[0]=='s'){
            auto input=fopenu((prefix+"poses.txt").c_str(),"rb");
            auto data=fopenu((prefix+"masks.bin").c_str(),"wb");
            if(!input||!data)return false;
            int light=0;int currentBat=0;
            int n=0,phase,lit,scale,save;
            float x,y,z;
            render::update();
            while(fscanf(input,"%f%f%f%d%d%d%d",&x,&y,&z,&phase,&lit,&scale,&save)==7){
                if(lit!=light || currentBat!=phase){
                    if(lit!=light)for(auto it:table->ComponentList) if(auto lamp=dynamic_cast<TLight*>(it))
                        lamp->Message(lit ? MessageCode::TLightResetAndTurnOn : MessageCode::TLightResetAndTurnOff,0);
                    light=lit;
                    table->FlipperL->SpriteSet(phase);
                    table->FlipperR->SpriteSet(phase);
                    for(auto it:table->ComponentList)if(auto b=dynamic_cast<TBumper*>(it))
                        if(b->ListBitmap && b->ListBitmap->size()==8 && b->RenderSprite) b->SpriteSet(phase);
                    currentBat=phase;render::update();
                }
                options::Options.BallSize.V=scale;
                if(!auditBall76(ball,data,x,y,z,true)){check("projection",false);break;}
                if(save){
                    auditBall76(ball,data,x,y,z,false);
                    const SDL_Rect roi{Clamp(int(x/4)-18,0,329),Clamp(int(y/4)-16,0,384),36,32};
                    for(bool old:{true,false}){
                        useOldRamp76=old;
                        uint32_t hash{};
                        if(!visualChecks::capture(prefix+std::to_string(n)+(old?"a.bmp":"b.bmp"),roi,hash,nullptr,0.f,0.f))check("frame",false);
                    }
                }
                n++;
            }
            fprintf(report,"Samples %d\n",n);
            check("sweep",n>0&&!ferror(data));
            fclose(data);fclose(input);
        }
        return fclose(report)==0 && passed;
