#include "pch.h"
#include "CabinetLocale.h"
#include "proj.h"
#include "VerifyGame.h"
#include "CabinetHaptics.h"
#include "TSound.h"
#include "CabinetWear.h"
#include "VerifyTrace.h"
#include "PlungerTrace61.h"
#include "PlungerChecks.h"
#include "FairChecks.h"
#include "RuleChecks.h"
#include "InputChecks.h"
#include "GameMenu.h"
#include "FlightGuideText.h"
#include "FlightGuide.h"
#include "HdrOutput.h"
#include "Sound.h"
#include "fullscrn.h"
#include "midi.h"
#include "render.h"
#include "winmain.h"
#include "VisualChecks.h"
#include "CabinetArtChecks.h"
#include "InsertChecks4.h"
#include "FieldArtChecks5.h"
#include "DetectorChecks6.h"
#include "MetalChecks4.h"
#include "EffectsChecks4.h"
#include "DomeVeinChecks632.h"
#include "StarStripChecks63.h"
#include "StarStripHdrChecks632.h"
#include "BallSpinChecks70.h"
#include "SilhouetteChecks701.h"
#include "PhysicsStepChecks70.h"
#include "AudioChecks70.h"
#include "SurfaceAudioChecks.h"
#include "PlanetChecks61.h"
#include "MatrixChecks61.h"
#include "SpringChecks61.h"
#include "ResumeChecks61.h"
#include "ResumeBallChecks62.h"
#include "MatrixLayoutChecks62.h"
#include "SpinnerRestChecks62.h"
#include "PausedArtChecks63.h"
#include "TTextBox.h"
#include "TLightRollover.h"
#include "HdRenderer.h"
extern int laneProbe38;
#ifdef SPACECADET_CLIP_AUDIT
#include "TRamp.h"
#include "TTableLayer.h"
#include "TLine.h"
extern void auditDepth76(FILE* report, const std::string& path, float radius);
extern bool useOldRamp76;
extern bool auditBall76(TBall*, FILE*, float x, float y, float z, bool);
#endif
#include "score.h"
#include "MaximizeChecks631.h"
#include "CabinetScreenshots.h"
#include "TSoloTarget.h"
int phaseForMechanicsReview=-1;

namespace
{
    void step(int frames)
    {
        for (int i = 0; i < frames; ++i)
            pb::frame(1000.0f / 120);
    }

    void freshBall()
    {
        pb::replay_level(false);
        if (pb::MainTable->LightShowTimer)
            pb::replay_level(false);
        step(180);
    }

    struct Snapshot
    {
        uint32_t boardHash = 2166136261u;
        uint32_t centerHash = 2166136261u;
        uint32_t textHash = 2166136261u;
        int countdownLensPixels = 0;
        int litPixels = 0;
        int hintPixels = 0;
        bool hintsAligned = false;
        float displayGreenOverBlue[5]{};
        int width = 0, height = 0;
        bool saved = false;
    };

    Snapshot capture(const std::string& fileName, void (*drawUi)(), bool probeHdr, bool diagnosticHdr = false,
                     const ImVec2* mousePosition = nullptr, bool mouseDown = false, float cabinetTime = -1.f,
                     const SDL_Rect* saveArea = nullptr, Ui tooltip = Ui::Count)
    {
        SDL_PumpEvents();
        // Keep the independent wear clock fixed in layout/geometry comparisons.
        // The cabinet study supplies explicit presentation times for its sequence.
        winmain::CabinetWearTime=std::max(cabinetTime,0.f);
        fullscrn::window_size_changed();
        ImGui_ImplSDL2_NewFrame();
        ImGui_Render_NewFrame();
        if (mousePosition)
        {
            ImGui::GetIO().AddMousePosEvent(mousePosition->x,mousePosition->y);
            ImGui::GetIO().AddMouseButtonEvent(0,mouseDown);
        }
        ImGui::NewFrame();
        drawUi();
        if (tooltip!=Ui::Count) cabinetLocale::tooltip(tooltip);
        auto renderer = winmain::Renderer;
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        render::PresentVScreen(cabinetTime<0.f ? pb::time_now : cabinetTime);
        ImGui::Render();
        ImGui_Render_RenderDrawData(ImGui::GetDrawData());

        Snapshot result;
        if (SDL_GetRendererOutputSize(renderer, &result.width, &result.height) < 0)
            return result;
        auto surface = SDL_CreateRGBSurfaceWithFormat(0, result.width, result.height, 32, SDL_PIXELFORMAT_ARGB8888);
        if (!surface) return result;
        if (SDL_RenderReadPixels(renderer, nullptr, surface->format->format, surface->pixels, surface->pitch) == 0)
        {
            if (saveArea && !fileName.empty()) {
                auto crop = SDL_CreateRGBSurfaceWithFormat(0,saveArea->w,saveArea->h,32,surface->format->format);
                result.saved = crop && SDL_BlitSurface(surface,saveArea,crop,nullptr)==0 && SDL_SaveBMP(crop,fileName.c_str())==0;
                SDL_FreeSurface(crop);
            } else result.saved = fileName.empty() || SDL_SaveBMP(surface, fileName.c_str()) == 0;
            auto info=pb::InfoTextBox, mission=pb::MissTextBox;
            auto score=pb::MainTable->CurScoreStruct;
            auto ballCount=pb::MainTable->ScoreBallcount, player=pb::MainTable->ScorePlayerNumber1;
            const SDL_Rect bounds{0,0,surface->w,surface->h};
            const auto& bezel=pb::BackglassRect;
            const auto outer=fullscrn::GetScreenRectFromPinballRect(bezel);
            const int below=bezel.y+bezel.h+1;
            const SDL_Rect apertures[]={{score->OffsetX,score->OffsetY,score->Width,score->Height},
                {info->OffsetX,info->OffsetY,info->Width,info->Height},
                {mission->OffsetX,mission->OffsetY,mission->Width,mission->Height},
                {ballCount->OffsetX,ballCount->OffsetY,ballCount->Width,ballCount->Height},
                {player->OffsetX,player->OffsetY,player->Width,player->Height},
                {bezel.x-12,below,bezel.w+24,render::vscreen->Height-below}};
            for (int i=0;i<6;++i)
            {
                auto box=fullscrn::GetScreenRectFromPinballRect(apertures[i]);
                if (!SDL_IntersectRect(&bounds,&box,&box)) continue;
                unsigned green=0,blue=0;
                int firstInk=box.x+box.w,lastInk=-1;
                for (int y=box.y;y<box.y+box.h;++y)
                {
                    auto row=reinterpret_cast<const Uint32*>(static_cast<const Uint8*>(surface->pixels)+y*surface->pitch);
                    for (int x=box.x;x<box.x+box.w;++x)
                    {
                        const Uint32 rgb=row[x];
                        if (i==1 || i==2) result.textHash=(result.textHash^rgb)*16777619u;
                        const int r=(rgb>>16)&255,g=(rgb>>8)&255,b=rgb&255;
                        if (i==5) {
                            if (r>28 && g>28 && b>28) {
                                ++result.hintPixels;
                                firstInk=std::min(firstInk,x);
                                lastInk=std::max(lastInk,x);
                            }
                        }
                        // Include the cyan cores as well as violet edges. A G/B
                        // cutoff biases exactly the ratio being measured.
                        else if (b>40 && b>r) { green+=g; blue+=b; }
                    }
                }
                if (i<5 && blue) result.displayGreenOverBlue[i]=float(green)/blue;
                if (i==5) {
                    const int tolerance=std::max(3,int(std::ceil(4.f*outer.w/bezel.w)));
                    result.hintsAligned=firstInk>=outer.x && firstInk<=outer.x+tolerance &&
                        lastInk<outer.x+outer.w && lastInk>=outer.x+outer.w-1-tolerance;
                }
            }
            // Ignore window chrome and scoreboard text in comparisons.
            for (int y = surface->h / 8; y < surface->h * 7 / 8; y += 2)
            {
                const auto row = reinterpret_cast<const uint32_t*>(
                    static_cast<const Uint8*>(surface->pixels) + y * surface->pitch);
                for (int x = surface->w / 8; x < surface->w / 2; x += 2)
                {
                    const uint32_t color = row[x] & 0x00ffffffu;
                    result.boardHash = (result.boardHash ^ color) * 16777619u;
                    if (color != 0) ++result.litPixels;
                }
            }
            if (winmain::ResumeStage() >= 0)
            {
                for (int y = surface->h * 38 / 100; y < surface->h * 62 / 100; y += 2)
                {
                    const auto row = reinterpret_cast<const Uint32*>(static_cast<const Uint8*>(surface->pixels) + y * surface->pitch);
                    for (int x = surface->w / 8; x < surface->w * 7 / 8; x += 2)
                    {
                        // Opaque cores of the LED lenses in the centered overlay.
                        const bool core = (row[x] & 0xffffffu) == 0xd0ccffu;
                        result.centerHash = (result.centerHash ^ static_cast<unsigned>(core)) * 16777619u;
                        result.countdownLensPixels += core;
                    }
                }
            }
        }
        SDL_FreeSurface(surface);
        if (!probeHdr || !HdrOutput::Present(winmain::MainWindow, renderer, true, true, diagnosticHdr))
            SDL_RenderPresent(renderer);
        return result;
    }
}

bool VerifyGame(const std::string& directory, bool mixOpened, void (*drawUi)())
{
    const auto prefix = directory + PathSeparator;
    const char* scoreTest = SDL_getenv("SPACECADET_SCORE_TEST");
    FILE* report = fopenu((prefix + (scoreTest ? std::string("profile-")+scoreTest+".txt" : "report.txt")).c_str(), "wb");
    if (!report) return false;
    bool passed = true;
    auto check = [&](const char* name, bool ok) {
        fprintf(report, "%s  %s\n", ok ? "PASS" : "FAIL", name);
        fflush(report);
        passed &= ok;
    };
    fprintf(report, "Space Cadet runtime verification. Mode: %s\n", pb::FairMode ? "meditative" : "classic");
    const auto audioDriver=SDL_GetCurrentAudioDriver();
    fprintf(report,"SDL audio driver: %s\n",audioDriver ? audioDriver : "none");
    inputChecks::windowEvent(SDL_WINDOWEVENT_FOCUS_GAINED);
    inputChecks::finishResumeCountdown();
#ifdef SPACECADET_CLIP_AUDIT
    if(const char* mode=SDL_getenv("SPACECADET_RAMP_AUDIT")){
#include "RampAudit76.inl"
    }
#endif
    if (const char* mode=SDL_getenv("SPACECADET_MECH_STUDY"))
    {
        const bool tipCheck=mode[0]=='p';
        const bool brightLane=mode[0]=='b';
        const bool sweeping=mode[0]=='s'||brightLane;
        const bool laneTest=mode[0]=='l'||sweeping;
        GameMenu::SetLanguage("en");
        freshBall();
        auto table=pb::MainTable;
        SDL_SetWindowSize(winmain::MainWindow,2400,1664);
        capture("",drawUi,false);
        auto snap=[&](const std::string& tag,const SDL_Rect* roi=nullptr){
            render::update();
            auto frame=capture(prefix+tag+".bmp",drawUi,false,false,nullptr,false,0.f,roi);
            check(tag.c_str(),frame.saved && frame.width==2400 && frame.height==1664);
        };
        if(tipCheck) {
            step(360);
            for(auto it:table->ComponentList) if(auto lamp=dynamic_cast<TLight*>(it))
                lamp->Message(MessageCode::TLightResetAndTurnOff,0);
            const SDL_Rect seat{1200,1438,220,226};
            for(int p=0;p<=112;++p) {
                table->Plunger->SetAnalogPull(p/112.f);
                snap("seat-"+std::to_string(p),&seat);
                if(p%16==0){
                    laneProbe38=2;
                    snap("bare-"+std::to_string(p),&seat);
                    laneProbe38=0;
                }
            }
            return fclose(report)==0 && passed;
        }
        if (laneTest) {
            step(360);
            if (const char* sc=SDL_getenv("SPACECADET_LANE_SIZE"))
                options::Options.BallSize.V=Clamp(atoi(sc),100,110);
            auto ball=table->BallList.front();
            for(auto it:table->ComponentList) if(auto lamp=dynamic_cast<TLight*>(it))
                lamp->Message(MessageCode::TLightResetAndTurnOff,0);
            const auto key=options::Options.Key[static_cast<int>(GameBindings::Plunger)].Inputs[0];
            if(sweeping){
                const int scale=options::Options.BallSize.V;
                bool passedLane=false;
                inputChecks::key(key.Value,true);step(150);inputChecks::key(key.Value,false);
                int n=0;
                for(int t=0;t<400;++t){
                    step(1);
                    float radius{};
                    const auto c=proj::BallImage(ball->Position,ball->Radius,radius);
                    if (c.Y>376 || c.X<175) continue;
                    if(c.Y<130)passedLane=true;
                    if(c.Y<38 && c.X<250) break;
                    const int u=Clamp(int(c.X*4)-50,0,2300),v=Clamp(int(c.Y*4)-50,0,1564);
                    const SDL_Rect spot{u,v,100,100};
                    const std::string tag="sweep-"+std::to_string(n++);
                    fprintf(report,"Test %d %d %d %.4f %.4f %.4f %d\n",n-1,u,v,c.X*4-u,c.Y*4-v,radius*4*HdRenderer::BallScale(),scale);
                    if(brightLane)for(auto it:table->ComponentList) if(auto lamp=dynamic_cast<TLight*>(it)){
                        const int id=lamp->GroupIndex;
                        if((id>=173 && id<=175)||(id>=193 && id<=195))
                            lamp->Message(MessageCode::TLightResetAndTurnOn,0);
                    }
                    // Subdivide actual collision-aware motion, with no chords
                    // between ticks. Include the approach from the plunger.
                    for(int sub=0;sub<48;++sub) {
                        auto pose=ball->Sample(sub/48.f);
                        float rr{};
                        const auto point=proj::BallImage(pose.position,ball->Radius,rr);
                        fprintf(report,"Sub %d %d %.5f %.5f %.5f\n",n-1,sub,point.X*4,point.Y*4,rr*4*HdRenderer::BallScale());
                    }
                    snap(tag,&spot);
                    if(scale==105 && !brightLane){
                        RailReflections::SetDiagnosticBypass(true);
                        snap(tag+"-matte",&spot);
                        laneProbe38=1;
                        snap(tag+"-pure",&spot);
                        laneProbe38=0;
                        RailReflections::SetDiagnosticBypass(false);
                    }
                    laneProbe38=2;snap(tag+"-empty",&spot);laneProbe38=0;
                    if(n>=96)break;
                }
                check("travel measured",passedLane && n>20);
                return fclose(report)==0 && passed;
            }
            const SDL_Rect lane{1136,910,316,754};
            auto lanePose=[&](int i) {
                float radius{};
                auto c=proj::BallImage(ball->Position,ball->Radius,radius);
                fprintf(report,"At %d %.3f %.3f %.3f %.3f %.4f\n",i,c.X*4-1136,c.Y*4-910,radius*4*HdRenderer::BallScale(),ball->Position.X,ball->Position.Y);
                const std::string tag="lane-"+std::to_string(i);
                snap(tag,&lane);
                fprintf(report,"Samples %d\n",RailReflections::LastSampleCount());
                RailReflections::SetDiagnosticBypass(true);
                snap(tag+"-no-reflection",&lane);
                laneProbe38=1;
                snap(tag+"-no-shadow",&lane);
                laneProbe38=2;
                snap(tag+"-empty",&lane);
                laneProbe38=0;
                RailReflections::SetDiagnosticBypass(false);
            };
            lanePose(0);
            inputChecks::key(key.Value,true);
            step(150);
            lanePose(1);
            inputChecks::key(key.Value,false);
            int i=2;
            for(int t=0;t<500 && i<10;t++) {
                step(1);
                float r{};
                const auto c=proj::BallImage(ball->Position,ball->Radius,r);
                if(c.Y<=372.f-16.f*(i-2))lanePose(i++);
            }
            check("launch reaches sixth bridge",i==10);
            return fclose(report)==0 && passed;
        }
        for(int p=0;p<4;++p) {
            for(auto item:table->ComponentList) {
                if(auto lamp=dynamic_cast<TLight*>(item)){
                    lamp->Message(MessageCode::TLightResetAndTurnOff,0);
                    if(p && (lamp->GroupIndex==116 || lamp->GroupIndex==119 || lamp->GroupIndex==122)) {
                        lamp->Message(MessageCode::TLightSetOnStateBmpIndex,float(p-1));
                        lamp->Message(MessageCode::TLightResetAndTurnOn,0);
                    }
                }
                if(dynamic_cast<TSoloTarget*>(item)){
                    item->SpriteSet(p==1?1:0);
                    if(p<2 && item->RenderSprite) {
                        auto &s=*item->RenderSprite; auto r=s.BmpRect;
                        fprintf(report,"Target %d %s %d %d %d %d %d\n",item->GroupIndex,item->GroupName,p,r.XPosition,r.YPosition,r.Width,r.Height);
                    }
                }
            }
            if(p)table->Plunger->SetAnalogPull(p==2?.5f:1.f);
            table->FlipperL->SpriteSet(p==1?7:p==2?4:0);
            table->FlipperR->SpriteSet(p==1?7:p==2?4:0);
            snap("seat-"+std::to_string(p));
            if(mode[0]=='q' && p==1)break;
        }
        if(mode[0]=='f'){
            SDL_Rect left{186,316,234,232},right{864,404,279,248};
            for(int p=0;p<32;++p){
                phaseForMechanicsReview=p;
                for(auto it:table->ComponentList)if(it->RenderSprite && it->RenderSprite->Spinner)it->RenderSprite->DirtyFlag=true;
                snap("left-"+std::to_string(p),&left);
                snap("right-"+std::to_string(p),&right);
            }
            phaseForMechanicsReview=-1;
            SDL_Rect bottom{160,1190,1232,474};
            for(int p=0;p<8;++p){
                table->FlipperL->SpriteSet(p);
                table->FlipperR->SpriteSet(p);
                table->Plunger->SetAnalogPull(p/7.f);
                snap("bottom-"+std::to_string(p),&bottom);
            }
        }
        return fclose(report)==0 && passed;
    }
    if (const char* materials=SDL_getenv("SPACECADET_MOUNTS_STUDY"))
    {
        GameMenu::SetLanguage("en");
        freshBall();
        auto table=pb::MainTable;
        SDL_SetWindowSize(winmain::MainWindow,2400,1664);
        capture("",drawUi,false);
        const auto axis=proj::ImagePoint({0,0,1});
        const float focal=proj::ImagePoint({1,0,1}).X-axis.X;
        const auto tilt=proj::CameraDirection({0,1,0});
        fprintf(report,"Camera %.6f %.6f %.6f %.6f %.6f\n",axis.X,axis.Y,focal,tilt.Y,tilt.Z);
        const bool quick=materials[0]=='q';
        // Isolate normal lamp states for pixel comparisons. No artwork
        // overrides here: the renderer uses the same materials as in play.
        const bool details=strcmp(materials,"details")==0;
        const int expectedDetails[]={0,1,10,23};
        for(int phase=0;phase<=(details?3:8);++phase)
        {
            if(quick && phase>1 && phase!=8) continue;
            const int frame=details?0:phase%8;
            const bool lit=details?phase!=0:phase==8;
            int mounts=0, emitters=0;
            for(auto item:table->ComponentList)
            {
                if(auto lamp=dynamic_cast<TLight*>(item)){
                    lamp->Message(MessageCode::TLightResetAndTurnOff,0);
                    if(!lit || !lamp->RenderSprite) continue;
                    const int id=lamp->GroupIndex;
                    if(details) {
                        const bool bar=(id>=139 && id<=142)||(id>=173 && id<=175)||(id>=193 && id<=195);
                        if(phase==1 ? id!=179 : phase==2 ? !bar : (id<232 || id>254)) continue;
                    }
                    lamp->Message(MessageCode::TLightResetAndTurnOn,0);
                    auto &s=*lamp->RenderSprite;
                    if(!s.Bmp) continue;
                    auto r=s.BmpRect;
                    // This report has a separate X offset column only.
                    r.YPosition+=s.HdMountY;
                    fprintf(report,"Lamp %d %s %d %d %d %d %d\n",id,lamp->GroupName?lamp->GroupName:"-",r.XPosition,r.YPosition,r.Width,r.Height,s.HdMountX);
                    if(details){++emitters;continue;}
                    if(!((id>=115 && id<=138) || (id>=143 && id<=172) || (id>=176 && id<=178) || (id>=182 && id<=192) || (id>=196 && id<=231))) {
                        lamp->Message(MessageCode::TLightResetAndTurnOff,0);
                        continue;
                    }
                    if (id==116 || id==122)lamp->Message(MessageCode::TLightSetOnStateBmpIndex,id==116?1.f:2.f);
                    ++emitters;
                }else if(auto b=dynamic_cast<TBumper*>(item)){
                    if(!b->ListBitmap || b->ListBitmap->size()!=8 || !b->RenderSprite) continue;
                    b->SpriteSet(frame);
                    b->RenderSprite->Emissive=bool(frame%2);
                    if(!b->RenderSprite->Bmp) continue;
                    const auto& r=b->RenderSprite->BmpRect;
                    fprintf(report,"Mount %d %s %d %d %d %d %d\n",b->GroupIndex,b->GroupName,frame,r.XPosition,r.YPosition,r.Width,r.Height);
                    ++mounts;
                }
            }
            render::update();
            auto label=std::string("table-")+std::to_string(phase);
            auto shot=capture(prefix+label+".bmp",drawUi,false);
            const int expected=details?expectedDetails[phase]:(lit?97:0);
            check(label.c_str(),mounts==7 && emitters==expected && shot.saved && shot.width==2400 && shot.height==1664);
        }
        return fclose(report)==0 && passed;
    }
    if (SDL_getenv("SPACECADET_VIOLET_STUDY"))
    {
        GameMenu::SetLanguage("ru");
        freshBall();
        const char* lights[]={"lite198","literoll179","literoll180","literoll181","literoll182","literoll183","literoll184","lite17","lite169","lite170","lite171"};
        for(int state=0;state<4;++state)
        {
            for(int i=0;i<IM_ARRAYSIZE(lights);++i)
            {
                auto lamp=dynamic_cast<TLight*>(pb::MainTable->find_component(lights[i]));
                if (!lamp) { check(lights[i],false); continue; }
                const bool on = state==1 || (state==2 && i>0) || (state==3 && !i);
                lamp->Message(on ? MessageCode::TLightResetAndTurnOn : MessageCode::TLightResetAndTurnOff,0);
                if(state==1 && lamp->RenderSprite->Bmp) {
                    const auto& r=lamp->RenderSprite->BmpRect;
                    fprintf(report,"%s %d,%d %dx%d\n",lights[i],r.XPosition,r.YPosition,r.Width,r.Height);
                }
            }
            render::update();
            for(int width : {2400,1200})
            {
                SDL_SetWindowSize(winmain::MainWindow,width,width*416/600);
                capture("",drawUi,false);
                auto label=std::to_string(width)+"-"+std::to_string(state);
                auto shot=capture(prefix+label+".bmp",drawUi,false);
                check(label.c_str(),shot.saved && shot.width==width && shot.height==width*416/600);
            }
        }
        return fclose(report)==0 && passed;
    }
    if (SDL_getenv("SPACECADET_WARP_STUDY"))
    {
        GameMenu::SetLanguage("ru");
        freshBall();
        auto roll=dynamic_cast<TLightRollover*>(pb::MainTable->find_component("a_roll9"));
        check("Space Warp rollover exists",roll && roll->RenderSprite);
        if(!passed) { fclose(report); return false; }
        auto frame=[&](int state){
            render::update();
            for(int width : {2400,1200})
            {
                SDL_SetWindowSize(winmain::MainWindow,width,width*416/600);
                capture("",drawUi,false);
                auto label=std::to_string(width)+"-"+std::to_string(state);
                auto shot=capture(prefix+label+".bmp",drawUi,false);
                fprintf(report,"%s: %d x %d\n",label.c_str(),shot.width,shot.height);
                check("Capture",shot.saved && shot.width==width && shot.height==width*416/600);
            }
        };
        auto ball=pb::MainTable->BallList[0];
        vector2 pos{ball->Position.X,ball->Position.Y};
        check("Resting sensor",!roll->RenderSprite->Bmp);
        frame(0);
        // Exercise the real rollover and timer with the ball left in the shooter lane.
        roll->Collision(ball,&pos,nullptr,0,nullptr);
        check("Rollover triggers the emissive frame",roll->RenderSprite->Bmp && roll->RenderSprite->Emissive);
        frame(1);
        const auto& r=roll->RenderSprite->BmpRect;
        fprintf(report,"Space Warp group %d at %d,%d size %dx%d duration %.3f\n",roll->GroupIndex,r.XPosition,r.YPosition,r.Width,r.Height,roll->FloatArr);
        roll->Collision(ball,&pos,nullptr,0,nullptr);
        step(int(ceilf(120.f*roll->FloatArr))+18);
        check("Rollover resets",!roll->RenderSprite->Bmp && !roll->Timer);
        frame(2);
        return fclose(report)==0 && passed;
    }
    if (SDL_getenv("SPACECADET_RAIL_STUDY"))
    {
        GameMenu::SetLanguage("ru");
        freshBall();
        const char* lights[]={"lite133","lite132","lite131","lite69","lite68","lite67"};
        for(int width : {2400,1200})
        {
            SDL_SetWindowSize(winmain::MainWindow,width,width*416/600);
            capture("",drawUi,false);
            for(int state=0;state<=(width==1200?1:8);++state)
            {
                for(int i=0;i<6;++i)
                {
                    auto lamp=static_cast<TLight*>(pb::MainTable->find_component(lights[i]));
                    lamp->Message((state==1 || state==i+2)?MessageCode::TLightResetAndTurnOn:MessageCode::TLightResetAndTurnOff,0);
                }
                if(state==8)
                    for(auto key:{"lite185","lite186","lite187"})
                        static_cast<TLight*>(pb::MainTable->find_component(key))->Message(MessageCode::TLightResetAndTurnOn,0);
                render::update();
                auto label=std::to_string(width)+"-"+std::to_string(state);
                auto shot=capture(prefix+label+".bmp",drawUi,false);
                fprintf(report,"%s: %d x %d\n",label.c_str(),shot.width,shot.height);
                check("Capture",shot.saved);
            }
        }
        return fclose(report)==0 && passed;
    }
    if (SDL_GetHintBoolean("SPACECADET_VERIFY_GUIDE",SDL_FALSE))
    {
        auto table=pb::MainTable;
        winmain::SetWindowSize(1200);
        GameMenu::SetLanguage("ru");
        auto frame=[&](){ capture("",drawUi,false); };
        auto key=[&](SDL_Keycode k) {
            inputChecks::key(k,true); frame();
            inputChecks::key(k,false); frame();
        };
        auto focus=[&](const char* id) {
            auto w=ImGui::FindWindowByName("##FlightMenu");
            for(int i=0;i<16 && w && ImGui::GetCurrentContext()->NavId!=w->GetID(id);++i) key(SDLK_DOWN);
            return w && ImGui::GetCurrentContext()->NavId==w->GetID(id);
        };
        auto photo=[&](const char *name) {
            frame(); frame();
            auto shot=capture(prefix+name+".bmp",drawUi,false);
            auto w=ImGui::FindWindowByName("##FlightMenu");
            check(name,shot.saved && w && w->ScrollMax.x<=1.f);
        };
        check("XP default with HD resources",!pb::MaxisRules && !pb::FullTiltMode && render::HdAssetCount>0);
        frame(); capture(prefix+"xp-field.bmp",drawUi,false);
        auto selected=[](const char* title) {
            auto& nav=*ImGui::GetCurrentContext();
            return nav.NavWindow && nav.NavId==nav.NavWindow->GetID(title);
        };
        GameMenu::Help(); photo("keys");
        check("Controls start on Close",selected(cabinetLocale::label(Ui::GuideClose)));
        GameMenu::Help(); frame(); frame();
        GameMenu::Toggle();
        photo("home");
        check("Home has the same rule picker as Settings",focus("##tableRules"));
        key(SDLK_SPACE);frame();key(SDLK_DOWN);photo("home-rules");key(SDLK_SPACE);frame();
        photo("home-pending");
        check("Home stages Maxis without restarting XP",options::Options.MaxisRules.V==1 && pb::RulesChanged() &&
              GameMenu::IsOpen() && !pb::MaxisRules && !table->MultiballFlag);
        key(SDLK_SPACE);frame();key(SDLK_UP);key(SDLK_SPACE);frame();
        check("Selecting XP again restores Resume",options::Options.MaxisRules.V==0 && !pb::RulesChanged() && GameMenu::IsOpen());
        check("Home has direct guide access",focus(cabinetLocale::label(Ui::GuideTab)));
        key(SDLK_SPACE); photo("guide");
        check("Field guide starts on Next",GameMenu::IsHelpOpen() && selected(cabinetLocale::label(Ui::GuideNext)));
        key(SDLK_SPACE); photo("scoring");
        check("Next keeps focus",GameMenu::GuideTopic()==1 && selected(cabinetLocale::label(Ui::GuideNext)));
        key(SDLK_SPACE); photo("plunger");
        key(SDLK_LEFT); key(SDLK_SPACE); frame();
        check("Back pages within the guide",GameMenu::GuideTopic()==1 && GameMenu::IsHelpOpen());
        const ImVec2 close{1100,768};
        for(bool held : {false,true,false}) capture("",drawUi,false,false,&close,held);
        frame();frame();
        check("Close returns to menu",GameMenu::IsOpen() && !GameMenu::IsHelpOpen());
        check("Home has direct mission access",focus(cabinetLocale::label(Ui::FlightTab)));
        key(SDLK_SPACE); photo("missions");
        check("Mission list starts on Next",GameMenu::IsHelpOpen() && selected(cabinetLocale::label(Ui::GuideNext)));
        for(int i=0;i<8;i++) key(SDLK_SPACE);
        photo("alien");
        check("Mission paging reaches Alien Menace",GameMenu::GuideTopic()==10);
        GameMenu::Toggle();
        GameMenu::Settings(); frame(); frame();
        check("Settings has rule picker",focus("##tableRules"));
        key(SDLK_SPACE); frame(); key(SDLK_DOWN); key(SDLK_SPACE);
        photo("settings");
        check("Maxis pending, same XP game",options::Options.MaxisRules.V && !pb::MaxisRules && !table->MultiballFlag);
        GameMenu::Toggle(); frame(); frame(); key(SDLK_SPACE);
        check("Play starts a new Maxis game",pb::MaxisRules && !GameMenu::IsOpen() && table->MultiballFlag);
        if(GameMenu::IsOpen()) return fclose(report)==0 && false;
        GameMenu::SetLanguage("en");
        frame(); capture(prefix+"maxis-field.bmp",drawUi,false);
        GameMenu::Toggle(); frame(); frame(); focus(cabinetLocale::label(Ui::FlightTab));
        key(SDLK_SPACE); photo("maxis");
        auto click=[&](float x,float y) {
            const ImVec2 pos{x,y};
            for(bool held : {false,true,false}) capture("",drawUi,false,false,&pos,held);
            frame(); frame();
        };
        click(835,202);
        check("Browsing XP does not switch the game",pb::MaxisRules && options::Options.MaxisRules.V==1 && GameMenu::IsHelpOpen());
        click(1080,202);
        for(int i=0;i<8;i++) key(SDLK_SPACE);
        photo("maelstrom-guide");
        check("Last mission is reachable",GameMenu::GuideTopic()==18);
        for(int i=0;i<8;i++) key(SDLK_SPACE);
        frame();
        click(800,765);
        check("Back on the reader selects the previous mission",GameMenu::IsHelpOpen() && GameMenu::GuideTopic()==9);
        click(956,765);
        check("Next on the reader restores Alien Menace",GameMenu::GuideTopic()==10);
        click(860,263); photo("switch");
        check("Trying XP requires confirmation without changing the table",pb::MaxisRules && options::Options.MaxisRules.V && !GameMenu::IsHelpOpen());
        GameMenu::Toggle(); frame(); frame();
        check("Cancelling returns to the same mission",GameMenu::IsHelpOpen() && GameMenu::GuideTopic()==10 && pb::MaxisRules);
        winmain::SetWindowSize(600); photo("small");
        winmain::SetWindowSize(1200); frame(); frame();
        click(860,263); key(SDLK_DOWN);key(SDLK_SPACE);frame();
        check("Confirm switches from Maxis to XP",!GameMenu::IsOpen() && !pb::MaxisRules && !table->MultiballFlag);
        if(GameMenu::IsOpen()) return fclose(report)==0 && false;
        GameMenu::Toggle(); frame(); frame(); focus(cabinetLocale::label(Ui::FlightTab));
        key(SDLK_SPACE); frame();frame();
        {
            UsingSdlHint background(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
            inputChecks::VirtualPad pad(0x054c,0x0ce6,"Guide navigation");
            if(pad.joystick) {
                frame(); frame();
                pad.button(SDL_CONTROLLER_BUTTON_A,true); frame();frame();
                pad.button(SDL_CONTROLLER_BUTTON_A,false); frame();frame();
            }
            check("Pad confirm on Next advances to Rescue Mission",pad.joystick && GameMenu::GuideTopic()==11);
            auto move=[&](int direction) {
                pad.axis(SDL_CONTROLLER_AXIS_LEFTY,Sint16(direction*30000));frame();frame();
                pad.axis(SDL_CONTROLLER_AXIS_LEFTY,0);frame();frame();
            };
            if(pad.joystick) {
                move(-1);
                check("Up from footer focuses the current article",selected("Rescue Mission"));
                move(1);
                check("Left stick opens the following article",GameMenu::GuideTopic()==12);
            }
        }
        click(860,263); key(SDLK_DOWN); key(SDLK_SPACE);frame();
        check("Confirm switches from XP to Maxis",!GameMenu::IsOpen() && pb::MaxisRules && table->MultiballFlag);
        if(GameMenu::IsOpen()) return fclose(report)==0 && false;
        if (SDL_GetHintBoolean("SPACECADET_VERIFY_FRAMES",SDL_FALSE))
        {
            GameMenu::SetLanguage("ru");
            GameMenu::Toggle();
            for(int i=0;i<55;++i)
            {
                GameMenu::Help(i<31?1:2,i<31?i:std::min(i-31,16),std::max(0,i-47));
                const auto shot=std::string("marker")+(i<10?"0":"")+std::to_string(i);
                photo(shot.c_str());
                GameMenu::Help();
            }
            GameMenu::Toggle();
            GameMenu::SetLanguage("en");
        }
        GameMenu::Toggle(); GameMenu::Settings();frame();frame();
        check("Rule picker on Full Tilt",focus("##tableRules"));
        key(SDLK_SPACE);frame();key(SDLK_DOWN);photo("manual-picker");key(SDLK_SPACE);frame();
        check("Manual pending in settings",options::Options.MaxisRules.V==2 && !pb::ManualRules);
        GameMenu::Toggle();frame();frame();
        check("Manual selection shared with Home",focus("##tableRules") && pb::RulesChanged());
        key(SDLK_SPACE);frame();key(SDLK_UP);key(SDLK_SPACE);frame();
        check("Original Maxis restores Resume",options::Options.MaxisRules.V==1 && !pb::RulesChanged());
        key(SDLK_SPACE);frame();key(SDLK_DOWN);key(SDLK_SPACE);frame();
        check("Manual staged from Home",options::Options.MaxisRules.V==2 && pb::RulesChanged() && !pb::ManualRules);
        key(SDLK_UP);frame();key(SDLK_SPACE);frame();
        check("Manual mode starts from menu",pb::ManualRules && pb::MaxisRules && !GameMenu::IsOpen());
        if (SDL_GetHintBoolean("SPACECADET_VERIFY_CAPS",SDL_FALSE))
        {
            winmain::SetWindowSize(1800);
            for(int phase=0;phase<8;++phase)
            {
                for(int i=1;i<=7;++i) {
                    const auto name="a_bump"+std::to_string(i);
                    auto bumper=dynamic_cast<TBumper*>(table->find_component(name.c_str()));
                    if(!bumper || !bumper->ListBitmap || bumper->ListBitmap->size()!=8) {
                        check("Missing bumper state",false);
                        continue;
                    }
                    bumper->SpriteSet(phase);
                    bumper->RenderSprite->Emissive=bool(phase%2);
                }
                render::update();
                check("Seven bumper sprites",capture(prefix+"caps"+std::to_string(phase)+".bmp",drawUi,false).saved);
            }
            winmain::SetWindowSize(1200);
        }
        auto advance=[](int ticks){ while(ticks--){pb::time_ticks+=10; timer::check();} };
        auto fresh=[&](int ft) {
            options::Options.MaxisRules=ft;
            table->Message(MessageCode::Reset,0);
            winmain::new_game();
            pb::replay_level(false);
            advance(112);
        };
        auto component=[&](const char* name){return table->find_component(name);};
        auto light=[&](const char* name){return static_cast<TLight*>(component(name));};
        auto active=[&](){int n=0; for(auto ball:table->BallList) if(ball->ActiveFlag) ++n;return n;};
        auto hit=[&](TCollisionComponent* actor, TEdgeSegment* edge){
            vector2 p{(actor->AABB.XMin+actor->AABB.XMax)*.5f,(actor->AABB.YMin+actor->AABB.YMax)*.5f},d{0,-1};
            auto ball=table->BallList[0];
            ball->Direction={0,1,0};ball->Speed=20;
            actor->Collision(ball,&p,&d,0,edge);
        };
        auto touch=[&](const char* name){auto obj=static_cast<TCollisionComponent*>(component(name));hit(obj,obj->EdgeList.front());};
        auto queued=[&](Msg id) {
            for(auto m=pb::InfoTextBox->CurrentMessage;m;m=m->NextMessage)
                if(m->Content.key==id) return true;
            return false;
        };
        for(bool ft:{false,true})
        {
            fresh(ft);
            touch("a_kout2");advance(400);
            pb::InfoTextBox->Clear();
            table->JackpotScore=800000;
            touch("a_kout2");
            check("One blue bar selects the correct jackpot and display message",
                table->JackpotScore==(ft?1600000:20000) && queued(ft?Msg::ControlJackpotDoubled:Msg::STRING115));
            fprintf(report,"Rules %s\n",ft?"Full Tilt!":"XP");
            fresh(ft);
            check("One opening ball, correct jackpot",active()==1 && table->JackpotScore==(ft?500000:20000));
            auto chute=static_cast<TOneway*>(component("s_onewy10"));
            hit(chute,chute->Line);touch("a_roll184");touch("a_targ13");
            auto ramp=static_cast<TRamp*>(component("ramp"));
            int score=table->CurScore;
            hit(ramp,ramp->Line1);
            check("Launch Training acceptance",table->CurScore-score==(ft?100000:10000));
            hit(ramp,ramp->Line1);hit(ramp,ramp->Line1);
            score=table->CurScore;
            hit(ramp,ramp->Line1);
            check("Launch Training completion",table->CurScore-score==(ft?1005000:505000));
            check("Mission replay light follows rules",bool(light("lite199")->light_on())==ft);
            bool announced=false;
            for(auto m=pb::MissTextBox->CurrentMessage;m;m=m->NextMessage)
                if(m->Content.key==Msg::MaxisJackpot) announced=true;
            check("Maxis announces the payout on the matrix",announced==ft);
            for(int id:{12,20})
            {
                fresh(ft);
                light("lite198")->MessageField=id;
                control::MissionControl(MessageCode::ControlMissionComplete,nullptr);
                const int needed=id==12?3:8;
                check("Mission count initialized",light("lite56")->MessageField==needed);
                for(int i=1;i<needed;i++)control::MissionControl(MessageCode::ControlCollision,component("a_bump4"));
                check("Still in progress at one remaining",light("lite56")->MessageField==1);
                control::MissionControl(MessageCode::ControlCollision,component("a_bump4"));
                check(id==12?"Satellite completed after three hits":"Alien Menace completed after eight hits",light("lite198")->MessageField==1);
            }
            fresh(ft);
            auto lane=static_cast<TRollover*>(component("a_roll1"));
            for(int i=0;i<2;++i){hit(lane,lane->EdgeList.front());hit(lane,lane->EdgeList.back());advance(14);}
            check("Repeat lane follows selected rules",bool(light("lite10")->light_on())==ft);
            table->JackpotScore=900000;
            check("Mission award with raised jackpot",control::SpecialAddScore(1000000,true)==(ft?1900000:1000000) && table->JackpotScore==(ft?500000:900000));
        }
        // Exercise the mission event handlers independently of shot physics.
        // Set the prerequisites normally supplied by the lane and target banks.
        for(int mode=0;mode<3;++mode)
        {
            for(int id=2;id<=18;++id)
            {
                fresh(mode);
                auto state=light("lite198");
                state->MessageField=id;
                control::MissionControl(MessageCode::ControlMissionComplete,nullptr);
                const auto before=table->CurScore;
                auto send=[&](const char* name,int hits=1){
                    for(int i=0;i<hits;++i) control::MissionControl(MessageCode::ControlCollision,component(name));
                };
                auto upgrade=[&](const char* name){
                    auto bumper=static_cast<TBumper*>(component(name));
                    bumper->BmpIndex=1;
                    control::MissionControl(MessageCode::TBumperSetBmpIndex,bumper);
                };
                switch(id)
                {
                case 2:send("a_bump2",8);break;
                case 3:send("ramp",3);break;
                case 4:send("a_roll2",3);break;
                case 5:send("a_targ1",9);break;
                case 6:light("lite107")->MessageField=7;send("a_targ19");send("a_kout2");break;
                case 7:upgrade("a_bump5");send("a_kout3");break;
                case 8:light("lite104")->MessageField=7;send("a_targ16");send("v_sink1");break;
                case 9:send("a_targ3",7);send("a_targ14",8);break;
                case 10:upgrade("a_bump1");send("a_bump3",mode==2?12:8);break;
                case 11:light("lite20")->Message(MessageCode::TLightResetAndTurnOn,0);send("a_kout2");break;
                case 12:send("a_bump4",mode==2?5:3);break;
                case 13:send("a_roll1",5);send("a_roll110",5);send("a_roll8",5);break;
                case 14:send("a_roll4",3);break;
                case 15:send("a_flag1",75);send("a_roll9");break;
                case 16:send("v_sink3");send("v_sink1");send("v_sink2");break;
                case 17:send("v_rebo1",25);send("ramp");break;
                case 18:
                    send("a_targ2",3);send("a_targ10",3);send("a_roll1",5);
                    send("a_roll184");send("ramp");send("a_flag1");send("v_sink1");send("a_kout2");break;
                }
                const int base=mode==2 && id==7?1500000:flightGuide::missions[id-2].award;
                const int expected=base+((mode==2 || (mode==1 && id!=17))?500000:0);
                fprintf(report,"  rules %d, mission %d, next %d, payout %d / %d, replay %d\n",mode,id,
                    state->MessageField,table->CurScore-before,expected,int(light("lite199")->light_on()));
                check(flightGuide::missions[id-2].name,state->MessageField==1 && table->CurScore-before==expected &&
                    bool(light("lite199")->light_on())==(mode>0 && id!=17));
            }
        }
        fresh(false);
        high_score::highscore_table[0]={{'X',0},31415};
        fresh(true);
        check("Maxis board is independent", high_score::highscore_table[0].Score==-999);
        high_score::highscore_table[0]={{'M',0},27182};
        fresh(false);
        check("XP score preserved", high_score::highscore_table[0].Score==31415);
        fresh(true);
        check("Maxis score preserved", high_score::highscore_table[0].Score==27182);
        fresh(2);
        check("Manual scores are independent",pb::MaxisRules && pb::ManualRules && high_score::highscore_table[0].Score==-999);
        for(int id:{12,20})
        {
            fresh(2);
            light("lite198")->MessageField=id;
            control::MissionControl(MessageCode::ControlMissionComplete,nullptr);
            const int needed=id==12?5:12;
            check("Manual counts",light("lite56")->MessageField==needed);
            for(int i=1;i<needed;i++)control::MissionControl(MessageCode::ControlCollision,component("a_bump4"));
            check("Manual mission remains live",light("lite56")->MessageField==1);
            GameMenu::Toggle(); photo(id==12?"satellite":"alien-live");
            if(id==20)
            {
                winmain::SetWindowSize(600); photo("small-live");
                winmain::SetWindowSize(1200);
                GameMenu::Help(2,8);photo("manual");GameMenu::Help();
            }
            GameMenu::Toggle();
            control::MissionControl(MessageCode::ControlCollision,component("a_bump4"));
            check("Manual mission resolves with a replay",light("lite198")->MessageField==1 && light("lite199")->light_on());
        }
        fresh(1);
        touch("a_kout2");advance(400);
        table->JackpotScore=6500000;
        touch("a_kout2");
        check("Maxis jackpot ceiling",table->JackpotScore==10000000);
        for(int id:{6,8,11,26})
        {
            fresh(1);
            pb::MissTextBox->Clear();
            light("lite198")->MessageField=id;
            control::MissionControl(MessageCode::ControlMissionComplete,nullptr);
            check("Initial Maxis objective is present on the matrix",pb::MissTextBox->CurrentMessage!=nullptr);
            if(id==26){GameMenu::SetLanguage("ru");GameMenu::Toggle();photo("maelstrom-live");
                winmain::SetWindowSize(600);photo("small-current");
                winmain::SetWindowSize(1200);GameMenu::Toggle();GameMenu::SetLanguage("en");}
        }
        options::Options.Players=2;fresh(true);
        table->JackpotScore=800000;
        table->Message(MessageCode::SwitchToNextPlayer,0);
        check("Second player starts at 500000",table->CurrentPlayer==1 && table->JackpotScore==500000);
        table->Message(MessageCode::SwitchToNextPlayer,0);
        check("First player keeps own jackpot",table->CurrentPlayer==0 && table->JackpotScore==800000);
        options::Options.Players=1;fresh(false);
        for(int i=1;i<=3;i++)
        {
            touch("a_targ22");
            auto sink=control::WormholeSinkArray[0].get();
            const auto prior=table->CurScore;
            hit(sink,sink->EdgeList.front());
            check("XP match awards 5000 and never locks",table->CurScore-prior==5000 && table->BallLockedCounter==0 && table->MultiballCount==1);
            advance(420);
        }
        fresh(true);
        for(int i=1;i<=3;i++)
        {
            touch("a_targ22");
            auto sink=control::WormholeSinkArray[0].get();
            const auto prior=table->CurScore;
            pb::InfoTextBox->Clear();
            hit(sink,sink->EdgeList.front());
            check("Maxis match awards 10000 and shows its event",table->CurScore-prior==10000 && queued(i==3?Msg::STRING117:Msg::STRING102));
            if(i==3) {
                check("Three Meteor Storm lights flash",light("lite38")->FlasherOnFlag && light("lite39")->FlasherOnFlag && light("lite40")->FlasherOnFlag);
            }
            advance(420);
            fprintf(report,"Lock %d, held %d, active %d, counter %d\n",i,table->BallLockedCounter,active(),table->MultiballCount);
            check("Wormhole lock and timed release",table->BallLockedCounter==i%3 && active()==(i<3?1:3) && active()==table->MultiballCount);
        }
        for(int i=0;i<20;i++) pb::frame(5.f);
        auto sprites=[&](){
            int n=0;
            for(auto ball:table->BallList)
                if(ball->ActiveFlag && ball->RenderSprite && ball->RenderSprite->Bmp) ++n;
            return n;
        };
        auto multiFrame=[&](const std::string& tag) {
            capture(prefix+tag+".bmp",drawUi,false);
            int visible=0;
            fprintf(report,"%s",tag.c_str());
            for(auto ball:table->BallList) if(ball->ActiveFlag && ball->RenderSprite) {
                const auto p=proj::xform_to_2d(ball->Position);
                fprintf(report," (%d,%d)%s",p.X,p.Y,ball->RenderSprite->HdBallVisible?"":" hidden");
                if(ball->RenderSprite->HdBallVisible) ++visible;
            }
            fprintf(report,"\n");
            return visible;
        };
        int drawn=0;
        for(int i=0;i<7;i++) {
            step(9);
            drawn=std::max(drawn,multiFrame("multiball"+std::to_string(i)));
        }
        check("HD renderer draws three simultaneous balls",drawn==3);
        check("All three balls have active sprites",sprites()==3);
        check("Three balls advance in the simulator",active()==3);
        light("lite200")->Message(MessageCode::TLightResetAndTurnOff,0);
        light("lite199")->Message(MessageCode::TLightResetAndTurnOn,0);
        for(int i=2;i>=1;i--)
        {
            if (int(table->BallList.size())>i)
                table->Drain->Collision(table->BallList[i],nullptr,nullptr,0,nullptr);
            advance(100);
            check("Drain keeps the other balls in play",active()==i && table->MultiballCount==i && table->BallCount==3);
            check("Replay remains lit until last ball",light("lite199")->light_on());
        }
        for(auto ball:table->BallList)
            if(ball->ActiveFlag) { table->Drain->Collision(ball,nullptr,nullptr,0,nullptr); break; }
        check("Replay saves last drain once",!light("lite199")->light_on() && table->BallCount==3 && light("lite200")->light_on());
        fresh(true);
        light("lite198")->MessageField=31;
        control::MissionControl(MessageCode::ControlMissionComplete,nullptr);
        touch("a_kout2");advance(900);
        fprintf(report,"Maelstrom active %d, counter %d\n",active(),table->MultiballCount);
        check("Maelstrom releases three and returns Hyperspace ball",active()==4 && table->MultiballCount==4 && !table->BallList[0]->CollisionComp);
        drawn=0;
        for(int i=0;i<9 && active()==4;i++) {
            step(9);
            drawn=std::max(drawn,multiFrame("maelstrom"+std::to_string(i)));
        }
        check("HD renderer draws four simultaneous balls",drawn==4);
        fresh(false);
        light("lite198")->MessageField=31;
        control::MissionControl(MessageCode::ControlMissionComplete,nullptr);
        touch("a_kout2");advance(900);
        check("XP Maelstrom stays single-ball",active()==1 && table->MultiballCount==1);
        fresh(false);
        check("Return to XP restores a single ball",active()==1 && !table->MultiballFlag && !pb::MaxisRules);
        check("All original XP table tests after switching back", verifyTableRules(report));
        return fclose(report)==0 && passed;
    }
    if (SDL_GetHintBoolean("SPACECADET_VERIFY_BALL_PREVIEW",SDL_FALSE))
    {
        auto& size = options::Options.BallSize;
        check("HD ball defaults to 105%", size.V == 105);
        size = SDL_GetHintBoolean("SPACECADET_VERIFY_LARGE_BALL",SDL_FALSE) ? 110 :
               SDL_GetHintBoolean("SPACECADET_VERIFY_NORMAL_BALL",SDL_FALSE) ? 100 : 105;
        const auto scale = HdRenderer::BallScale();
        inputChecks::tap(SDLK_5);
        check("5 leaves the selected ball size unchanged", scale == size.V/100.f && HdRenderer::BallScale() == scale);
    }
    check("cold start enters a live game and its native lamp show with the entire table visible",
          !GameMenu::IsOpen() && !winmain::single_step && pb::game_mode==GameModes::InGame && pb::MainTable->LightShowTimer);
    if (SDL_GetHintBoolean("SPACECADET_VERIFY_INTERPOLATION",SDL_FALSE))
    {
        auto table=pb::MainTable;
        check("HD graphics active even for old profiles",render::EnhancedGraphics && options::Options.EnhancedArt);
        for (bool underside : {false,true})
        for (auto bat : {table->FlipperL,table->FlipperR})
        {
            table->Message(MessageCode::Reset,0);
            for (auto b : table->BallList) b->Disable();
            auto edge=bat->FlipperEdge;
            edge->set_control_points(edge->CurrentAngle);
            const bool sideA=(edge->A1.Y+edge->A2.Y>edge->B1.Y+edge->B2.Y)==underside;
            const auto a=sideA?edge->A1:edge->B1, b=sideA?edge->A2:edge->B2;
            vector2 normal{a.Y-b.Y,b.X-a.X};
            maths::normalize_2d(normal);
            if ((normal.Y>0.f)!=underside) { normal.X*=-1; normal.Y*=-1; }
            const float dt=1000.f/120.f;
            const float speed=std::min(pb::BallMaxSpeed*.8f,26.f);
            const float gap=speed*dt*.0005f;
            auto ball=table->AddBall({(a.X+b.X)*.5f+normal.X*gap,(a.Y+b.Y)*.5f+normal.Y*gap});
            if (!ball) { fclose(report); return false; }
            ball->Direction={-normal.X,-normal.Y,0};
            ball->Speed=speed;
            pb::frame(dt);
            auto distance=[&](const vector3& p){return (p.X-a.X)*normal.X+(p.Y-a.Y)*normal.Y;};
            const auto end=ball->Position;
            float closest=gap, impact=0.f;
            for (int i=0;i<=1000;++i)
            {
                const float d=distance(ball->Sample(i/1000.f).position);
                if (d<closest) { closest=d; impact=i/1000.f; }
            }
            const auto side=std::string(bat==table->FlipperL?"left":"right")+(underside?"-back":"");
            fprintf(report,"%s: start %.6f impact %.6f at %.3f end %.6f\n",side.c_str(),
                distance(ball->Sample(0.f).position),closest,impact,distance(end));
            check("ball reaches the real flipper and rebounds without crossing its collision plane",
                closest>=-.00001f && closest<.002f && impact>.3f && impact<.7f && distance(end)>.002f);
            const auto center=proj::xform_to_2d(end);
            SDL_Rect crop{center.X-30,center.Y-21,60,42};
            const int tick=pb::time_ticks;
            uint32_t hash{};
            bool ok=true;
            int index=0;
            for (float alpha : {0.f,impact*.5f,impact,(1.f+impact)*.5f,1.f})
            {
                render::Interpolate(alpha);
                ok &= visualChecks::capture(prefix+side+std::to_string(index++)+".bmp",crop,hash);
                ok &= ball->RenderSprite->HdBallVisible && distance(ball->VisualPosition)>=-.00001f && pb::time_ticks==tick &&
                    ball->Position.X==end.X && ball->Position.Y==end.Y && ball->Position.Z==end.Z;
            }
            check("five visible samples leave physics and game time untouched",ok);
            ball->Disable();
            render::update();
            check("background captured",visualChecks::capture(prefix+side+"-base.bmp",crop,hash));
        }
        return fclose(report)==0 && passed;
    }
    if (SDL_GetHintBoolean("SPACECADET_VERIFY_BALL_CONTACT",SDL_FALSE))
    {
        auto table=pb::MainTable;
        table->Message(MessageCode::Reset,0);
        const bool right=SDL_GetHintBoolean("SPACECADET_VERIFY_RIGHT_RETURN",SDL_FALSE);
        (right ? table->FlipperR : table->FlipperL)->Message(MessageCode::TFlipperExtend,pb::time_now);
        for (int i=0;i<30;++i) pb::frame(1000.f/120.f);
        auto ball=table->AddBall({0,0});
        if (!ball) { fclose(report); return false; }
        uint32_t hash{};
        bool ok=visualChecks::capture(prefix+"ramp.bmp",{36,116,130,86},hash);
        const auto g=proj::ReverseXForm({right ? 239 : 128,359});
        ball->Position={g.X,g.Y,ball->Radius};
        ball->Direction={right ? -.6f : .6f,-.8f,0};
        ball->CollisionMask=1;
        ball->Speed=2.f;
        const SDL_Rect region{right ? 209 : 110,350,48,44};
        const int steps[]={8,18,42,150,240};
        for (int i=0;i<5;++i)
        {
            for (int t=0;t<steps[i];++t)
            {
                pb::frame(1000.f/120.f);
                render::Interpolate(.5f);
            }
            ball->Repaint();
            render::update();
            render::Interpolate(.5f);
            float radius;
            const auto center=proj::BallImage(ball->Position,ball->Radius,radius);
            fprintf(report,"Contact %d: %.2f %.2f radius %.3f\n",i,center.X,center.Y,radius);
            if (i>=3) ok &= ball->ActiveFlag && fabsf(center.Y-368.f)<1.f &&
                fabsf(center.X-(right ? 233.f : 133.f))<1.f;
            const auto name=prefix+"contact-"+std::to_string(i);
            ok &= visualChecks::capture(name+".bmp",region,hash);
            RailReflections::SetDiagnosticBypass(true);
            ok &= visualChecks::capture(name+"-no-rail.bmp",region,hash);
            RailReflections::SetDiagnosticBypass(false);
        }
        ball->Disable();
        render::update();
        ok &= visualChecks::capture(prefix+"blank.bmp",region,hash);
        // Inspect only the bright ridge and red rubber in the contact area.
        // Reflections on the sides of the wire are expected to change.
        auto base=SDL_LoadBMP((prefix+"blank.bmp").c_str());
        auto lit=SDL_LoadBMP((prefix+"contact-4.bmp").c_str());
        int checked=0, changed=0;
        if (base && lit && base->w==lit->w && base->h==lit->h &&
            base->format->format==lit->format->format && base->format->BytesPerPixel==4 &&
            base->w>130 && base->h>122)
        {
            for (int y=58;y<=122;++y)
            {
                const auto a=reinterpret_cast<const Uint32*>(static_cast<Uint8*>(base->pixels)+y*base->pitch);
                const auto b=reinterpret_cast<const Uint32*>(static_cast<Uint8*>(lit->pixels)+y*lit->pitch);
                for (int x=60;x<=130;++x)
                {
                    Uint8 r,g,blue;
                    SDL_GetRGB(a[x],base->format,&r,&g,&blue);
                    if (r>185 && ((g>185 && blue>185) || (g<75 && blue<75)))
                    {
                        ++checked;
                        if (a[x]!=b[x]) ++changed;
                    }
                }
            }
        }
        SDL_FreeSurface(base);
        SDL_FreeSurface(lit);
        fprintf(report,"Raised bat and return ridge: %d / %d protected pixels changed.\n",changed,checked);
        ok &= checked>500 && !changed;
        check("ball settles against raised flipper after rolling down the return wire",ok);
        return fclose(report)==0 && passed;
    }
    if (SDL_GetHintBoolean("SPACECADET_VERIFY_FEEDBACK",SDL_FALSE))
    {
        {
            UsingSdlHint background(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
            inputChecks::VirtualPad pad(0x054c,0x0ce6,"Virtual event-feedback pad");
            if (!pad.controller) { check("event feedback fixture",false); fclose(report); return false; }
            check("new profiles default to 50 percent with space effect vibration enabled",
                  options::Options.RumbleStrength.V==50 && options::Options.EventVibration);
            auto trace = [&]() {
                const auto start = SDL_GetTicks64();
                std::vector<std::pair<Uint16,Uint16>> frames;
                for (int ms=0; ms<6000; ms+=32) {
                    CabinetHaptics::Update(start+ms);
                    frames.emplace_back(pad.low,pad.high);
                }
                return frames;
            };
            auto hasDynamics = [](const std::vector<std::pair<Uint16,Uint16>>& frames) {
                unsigned changes = 0, peak = 0, taps = 0, run = 0, longest = 0;
                for (size_t i=1;i<frames.size();++i) {
                    if (frames[i]!=frames[i-1]) ++changes;
                    if (frames[i].first || frames[i].second) {
                        if (!run++) ++taps;
                        longest=std::max(longest,run);
                    } else run=0;
                    peak=std::max<unsigned>(peak,std::max(frames[i].first,frames[i].second));
                }
                return changes>=4 && taps>=2 && longest<=4 && peak>=6500 && peak<=20972 &&
                       frames.back().first==0 && frames.back().second==0;
            };
            using MotorTrace = std::vector<std::pair<Uint16,Uint16>>;
            auto matchesWave = [](const MotorTrace& output, const CabinetHaptics::Envelope& wav,
                                  size_t first, float gain, size_t maxOffset) {
                // Initial window/device setup may finish a few frames into the cold-start cue.
                for (size_t offset=0; offset<=maxOffset; ++offset) {
                    if (wav.size()<=first+offset || wav.size()>=output.size()) return false;
                    size_t matches=0, active=0;
                    for (size_t i=first; i+offset<wav.size(); ++i) {
                        auto f=wav[i+offset];
                        const int low=int(f.low*gain*32767.5f), high=int(f.high*gain*32767.5f);
                        if (std::abs(int(output[i].first)-low)<=1 && std::abs(int(output[i].second)-high)<=1) ++matches;
                        if (output[i].first || output[i].second) ++active;
                    }
                    const size_t count=wav.size()-offset-first;
                    if (matches+1>=count && active>count/2 && output.back()==MotorTrace::value_type{}) return true;
                }
                return false;
            };
            const auto introWave=CabinetHaptics::FromWave(pb::make_path_name("SOUND1.WAV").c_str());
            const auto drainWave=CabinetHaptics::FromWave(pb::make_path_name("SOUND27.WAV").c_str());
            auto opening=trace();
            check("cold start follows the full five-second original opening on both motors",
                  introWave.size()==157 && matchesWave(opening,introWave,0,1.f,12));
            auto table=pb::MainTable;
            freshBall();
            winmain::new_game();
            check("starting another game replays the full uncut opening from its first frame",
                  table->LightShowTimer && matchesWave(trace(),introWave,0,1.f,1));
            freshBall();
            winmain::new_game();
            pad.button(SDL_CONTROLLER_BUTTON_A,true);
            pad.button(SDL_CONTROLLER_BUTTON_A,false);
            bool openingAudible=false;
            for (int channel=0;channel<Mix_AllocateChannels(-1);++channel) {
                if (Mix_Playing(channel) && Mix_GetChunk(channel)==loader::sound_clip(table->SoundIndex1))
                    openingAudible=true;
            }
            check("Cross during the opening feeds the ball and keeps both motors following the audible intro",
                  !table->LightShowTimer && openingAudible && matchesWave(trace(),introWave,8,1.f,1));

            options::StopRumble();
            options::Options.ContactAudio=false;
            options::Options.EventVibration=false;
            Sound::Enable(false);
            auto served=table->BallList.front();
            const auto prior=pad.pulses;
            bool falling=false, early=false, landed=false;
            for (int frame=0;frame<540 && !landed;++frame) {
                step(1);
                if (served->ActiveFlag && served->PendingPlungerLanding) falling=true;
                landed=falling && served->ActiveFlag && !served->PendingPlungerLanding && served->AwaitingPlungerStrike;
                if (!landed && pad.pulses!=prior) early=true;
            }
            const auto landingLow=pad.low, landingHigh=pad.high;
            const bool oneTap=pad.pulses==prior+1;
            // Reset the output limiter so it cannot hide spurious repeats while the ball settles.
            options::StopRumble();
            step(300);
            fprintf(report,"Shelf contact at 50 percent: %u/%u, repeat count %d.\n",
                    landingLow,landingHigh,pad.pulses-prior-1);
            check("first serve taps once on shelf contact, with no airborne or settling pulses and all audio off",
                  falling && landed && !early && oneTap && pad.pulses==prior+1 &&
                  landingHigh>20000 && landingHigh<32767 && landingLow>14000 && landingLow<landingHigh);
            options::Options.ContactAudio=true;
            options::Options.EventVibration=true;
            freshBall();
            options::StopRumble();
            auto mission=dynamic_cast<TSound*>(table->find_component("soundwave9"));
            if (!mission) { check("mission cue fixture",false); fclose(report); return false; }
            mission->Play(nullptr,"verify mission cue");
            auto bonus=trace();
            check("an original scoring cue drives both motors with audio muted",hasDynamics(bonus) &&
                  std::any_of(bonus.begin(),bonus.end(),[](std::pair<Uint16,Uint16> f){return f.first && f.second && f.first!=f.second;}));
            options::StopRumble();
            for (const char* saveLight : {"lite199","lite200"})
                table->find_component(saveLight)->Message(MessageCode::TLightResetAndTurnOff,0);
            const int balls=table->BallCount;
            table->Drain->Collision(table->BallList.front(),nullptr,nullptr,0,nullptr);
            const bool drop=pad.low>30000 && pad.high<11000;
            mission->Play(nullptr,"ordinary cue over the drain");
            auto loss=trace();
            check("before game over, the drop takes priority and the rest of SOUND27 follows the WAV in sync",
                  drop && balls>1 && table->BallCount==balls-1 && drainWave.size()==57 &&
                  loss[4]==loss[0] && matchesWave(loss,drainWave,8,.86f,1));
            freshBall();
            options::StopRumble();
            // A second cue during an audible attack must neither truncate the first tap
            // nor stretch it. Its next separated note still lands on the original beat.
            const CabinetHaptics::Envelope first{{.9f,.2f},{.9f,.2f},{.6f,.1f}};
            const CabinetHaptics::Envelope next{{.1f,1.f},{.1f,1.f},{.1f,.6f},{},{},{},{},{.1f,.9f}};
            CabinetHaptics::Play(first,CabinetHaptics::Role::Event);
            CabinetHaptics::Update(SDL_GetTicks64());
            CabinetHaptics::Play(next,CabinetHaptics::Role::Event);
            const auto time=SDL_GetTicks64();
            CabinetHaptics::Update(time+32);
            const bool firstIntact=pad.low>pad.high && pad.low>10000;
            CabinetHaptics::Update(time+107);
            const bool gap=!pad.low && !pad.high;
            CabinetHaptics::Update(time+225);
            check("overlapping cues finish one tap, leave a gap, and preserve the later note on time",
                  firstIntact && gap && pad.high>13000 && pad.low<2250);
            options::StopRumble();
            mission->Play(nullptr,"verify simultaneous contact");
            options::Rumble(options::Pulse::Tilt,1);
            const auto heavy=pad.low, light=pad.high;
            CabinetHaptics::Update(SDL_GetTicks64()+32);
            check("a physical tilt takes priority over a simultaneous space cue",heavy>=32766 && pad.low==heavy && pad.high==light);
            options::StopRumble();
            int pulses=pad.pulses;
            loader::play_sound(table->FlipperL->HardHitSoundId,table->FlipperL,"verify physical sample");
            trace();
            check("mechanical sound has no duplicate synthesized vibration",pulses==pad.pulses);
            options::Options.EventVibration=false;
            mission->Play(nullptr,"verify disabled space cue");
            trace();
            check("space effect vibration can be switched off independently",pulses==pad.pulses);
            options::Options.EventVibration=true;
            options::Options.RumbleStrength=0;
            mission->Play(nullptr,"verify silent pad");
            trace();
            check("the master slider also silences space cues",pulses==pad.pulses);
            options::Options.RumbleStrength=50;
            pb::mode_change(GameModes::GameOver); // The last drain changes mode before the fanfare fires.
            table->Message(MessageCode::GameOver,0.f);
            auto ending=trace();
            unsigned changed=0, peak=0;
            for (size_t i=1;i<ending.size();++i) {
                changed+=ending[i]!=ending[i-1];
                peak=std::max<unsigned>(peak,std::max(ending[i].first,ending[i].second));
            }
            fprintf(report,"Fanfare: table samples %d/%d, end changes %u, peak %u, unique %d/%d.\n",
                    table->SoundIndex1,table->SoundIndex2,changed,peak,ending!=opening,ending!=bonus);
            check("actual game-over fanfare has its own changing rhythm and a silent tail",
                  hasDynamics(ending) && ending!=opening && ending!=bonus);
            options::StopRumble();
            Sound::Enable(true);
        }
        freshBall();
        auto table = pb::MainTable;
        auto spring = table->Plunger;
        auto ball = table->BallList.front();
        inputChecks::key(SDLK_DOWN,true);
        const bool drew = spring->PullbackStartedFlag;
        step(12);
        inputChecks::key(SDLK_SPACE,true);
        inputChecks::key(SDLK_DOWN,false);
        const bool stillDrawing = spring->PullbackStartedFlag;
        inputChecks::key(SDLK_SPACE,false);
        check("Down draws; Space overlaps without firing until the last release",
              drew && stillDrawing && !spring->PullbackStartedFlag && spring->Threshold == 0);
        const auto up = options::MapGameInput({InputTypes::Keyboard,SDLK_UP});
        check("Up keeps its original table nudge",up == std::vector<GameBindings>{GameBindings::BottomTableBump});

        UsingSdlHint background(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
        inputChecks::VirtualPad pad(0x054c,0x0ce6,"Virtual feedback pad");
        auto bumper = dynamic_cast<TBumper*>(table->find_component("a_bump1"));
        auto secondBumper = dynamic_cast<TBumper*>(table->find_component("a_bump2"));
        auto sling = dynamic_cast<TWall*>(table->find_component("v_rebo1"));
        if (!pad.controller || !bumper || !secondBumper || !sling) {
            check("feedback fixtures loaded",false); fclose(report); return false;
        }
        options::Options.RumbleStrength=0;
        inputChecks::VirtualPad xbox(0x045e,0x02ea,"Virtual Xbox feedback pad");
        auto tapPad=[](inputChecks::VirtualPad& p, SDL_GameControllerButton button) {
            p.button(button,true); p.button(button,false);
        };
        auto menuFrame=[&]() { capture("",drawUi,false); };
        if (!xbox.controller) { check("Xbox fixture",false); fclose(report); return false; }
        for (auto p:{&xbox,&pad}) {
            pb::mode_change(GameModes::GameOver);
            table->CurScore=777;
            tapPad(*p,SDL_CONTROLLER_BUTTON_A);
            check(p==&pad ? "Cross starts a new game after Game Over" : "Xbox A starts a new game after Game Over",
                  pb::game_mode==GameModes::InGame && table->CurScore==0 && !GameMenu::IsOpen());
            const auto prompt=CabinetText(Msg::STRING125).Render();
            check("new-game display names the active controller button",
                  prompt.find(p==&pad ? "×" : "A")==0);
            freshBall();
        }
        high_score::erase_records(pb::FairMode);
        table->PlayerScores[0].ScoreStruct->Score=812345;
        table->Message(MessageCode::GameOver,0.f);
        pad.button(SDL_CONTROLLER_BUTTON_A,true);
        menuFrame(); menuFrame();
        pad.button(SDL_CONTROLLER_BUTTON_A,false);
        menuFrame(); menuFrame();
        check("confirm during the final drain preserves the pending record",
              pb::game_mode==GameModes::GameOver && high_score::pending() && GameMenu::IsOpen());
        auto confirmInMenu=[&]() {
            pad.button(SDL_CONTROLLER_BUTTON_A,true); menuFrame();
            pad.button(SDL_CONTROLLER_BUTTON_A,false); menuFrame(); menuFrame();
        };
        confirmInMenu();
        check("Cross accepts the record name without a keyboard",!high_score::pending() && GameMenu::IsOpen());
        confirmInMenu();
        check("Cross plays again from the post-game scores",!GameMenu::IsOpen() && pb::game_mode==GameModes::InGame);
        freshBall();
        tapPad(pad,SDL_CONTROLLER_BUTTON_START);
        menuFrame(); menuFrame();
        auto panel=ImGui::FindWindowByName("##FlightMenu");
        const auto settingsId=panel->GetID(cabinetLocale::label(Ui::Settings));
        if (!pb::FullTiltMode)
        {
            pad.axis(SDL_CONTROLLER_AXIS_LEFTY,28500); menuFrame(); menuFrame();
            pad.axis(SDL_CONTROLLER_AXIS_LEFTY,0); menuFrame();
            check("left stick Down focuses table rules",ImGui::GetCurrentContext()->NavId==panel->GetID("##tableRules"));
        }
        pad.axis(SDL_CONTROLLER_AXIS_LEFTY,28500);
        menuFrame(); menuFrame();
        pad.axis(SDL_CONTROLLER_AXIS_LEFTY,0);
        menuFrame();
        check("left stick Down focuses Settings without nudging the paused table",
              ImGui::GetCurrentContext()->NavId==settingsId && !nudge::nudged_up && winmain::single_step);
        pad.button(SDL_CONTROLLER_BUTTON_A,true); menuFrame();
        pad.button(SDL_CONTROLLER_BUTTON_A,false); menuFrame(); menuFrame();
        const auto languageId=panel->GetID("##language");
        check("Cross opens the focused Settings page",ImGui::GetCurrentContext()->NavId==languageId);
        pad.axis(SDL_CONTROLLER_AXIS_LEFTY,27000); menuFrame(); menuFrame();
        pad.axis(SDL_CONTROLLER_AXIS_LEFTY,0); menuFrame();
        const auto secondItem=ImGui::GetCurrentContext()->NavId;
        pad.axis(SDL_CONTROLLER_AXIS_LEFTY,-27000); menuFrame(); menuFrame();
        pad.axis(SDL_CONTROLLER_AXIS_LEFTY,0); menuFrame();
        check("stick moves down and back up between settings",secondItem!=languageId &&
              ImGui::GetCurrentContext()->NavId==languageId);
        if (GameMenu::IsOpen()) tapPad(pad,SDL_CONTROLLER_BUTTON_B);
        if (GameMenu::IsOpen()) tapPad(pad,SDL_CONTROLLER_BUTTON_B);
        inputChecks::finishResumeCountdown();
        menuFrame();
        freshBall();
        options::Options.RumbleStrength=50;
        for (auto button : {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER}) {
            options::StopRumble();
            const auto prior=pad.pulses;
            pad.button(button,true);
            const auto clickLow=pad.low;
            check("each shoulder clicks immediately on a free flipper stroke at 50 percent",
                  pad.pulses==prior+1 && pad.high==32767 && pad.low<20000);
            auto bat=(button==SDL_CONTROLLER_BUTTON_LEFTSHOULDER ? table->FlipperL : table->FlipperR);
            bat->Message(MessageCode::TFlipperExtend,0.f);
            check("holding the raised control does not retrigger its click",pad.pulses==prior+1);
            auto edge=bat->FlipperEdge;
            edge->NextBallPosition=edge->T1;
            edge->CollisionDirection=edge->LineA.PerpendicularC;
            ball->Direction={-edge->CollisionDirection.X,-edge->CollisionDirection.Y,0};
            ball->Speed=22.f;
            edge->EdgeCollision(ball,0);
            check("a real ball contact on the moving rubber overrides the click with a heavier knock",
                  pad.pulses==prior+2 && pad.low>clickLow && pad.low>pad.high);
            pad.button(button,false);
            freshBall();
        }
        options::Options.EventVibration=false;
        for (int lane=0; lane<2; ++lane) {
            freshBall();
            auto kick=static_cast<TKickback*>(table->find_component(lane ? "a_kick2" : "a_kick1"));
            for (auto active:table->BallList) active->Disable();
            ball=table->AddBall({lane ? -5.85f : 7.f,7.f});
            ball->Direction={0,1,0};
            ball->Speed=8;
            table->MultiballCount=1;
            bool fired=false;
            for (int frame=0; frame<420 && ball->ActiveFlag && !fired; ++frame) {
                const bool armed=kick->KickActiveFlag!=0;
                step(1);
                if (armed && !kick->KickActiveFlag) fired=pad.high==32767 && pad.low>27000 && pad.low<28000;
            }
            check(lane ? "second outlane spring kicks on ejection" : "first outlane spring kicks on ejection",fired);
        }
        freshBall();
        for (const char* saveLight : {"lite199","lite200"})
            table->find_component(saveLight)->Message(MessageCode::TLightResetAndTurnOff,0);
        ball=table->BallList.front();
        auto drain=static_cast<TDrain*>(table->find_component("drain"));
        const int remaining=table->BallCount;
        drain->Collision(ball,nullptr,nullptr,0,nullptr);
        check("losing a ball before game over gives a separate heavy drop even with space vibration off",
              table->BallCount==remaining-1 && table->BallCount>0 && pad.low>30000 && pad.high<11000);
        options::Options.EventVibration=true;
        freshBall();
        ball=table->BallList.front();
        options::StopRumble();
        const int earlier=pad.pulses;
        auto hit=[&](TCollisionComponent* part, float speed) {
            vector2 point{3,5}, normal{1,0};
            ball->Speed=speed;
            ball->Direction={-1,0,0};
            ball->AngularVelocity={};
            part->Collision(ball,&point,&normal,0,nullptr);
        };
        hit(bumper,18.f);
        fprintf(report, "Virtual motor capability %d, amount %d, mode %d, live %d, pulse %d (%u/%u).\n",
                SDL_GameControllerHasRumble(pad.controller), options::Options.RumbleStrength.V,
                int(pb::game_mode), winmain::CanAdvanceGame(), pad.pulses, pad.low, pad.high);
        check("bumper hit reaches the virtual motors",pad.pulses==earlier+1 && pad.high>pad.low);
        const auto hardPulse=pad.high;
        options::StopRumble();
        hit(secondBumper,9.f);
        check("softer contact scales the bumper pulse",pad.pulses==earlier+2 && pad.high<hardPulse && pad.high>0);
        options::StopRumble();
        hit(sling,18.f);
        check("slingshot has a distinct low-frequency kick",pad.pulses==earlier+3 && pad.low>pad.high);
        options::StopRumble();
        hit(bumper,.05f);
        check("feather contact stays quiet",pad.pulses==earlier+3);
        spring->SetAnalogPull(.65f);
        spring->ReleaseAnalog();
        check("manual plunger release gives one small click",pad.pulses==earlier+4 && pad.high>pad.low && pad.high<hardPulse);
        options::StopRumble();
        options::Options.RumbleStrength=0;
        hit(bumper,24);
        check("zero vibration silences the motors",pad.pulses==earlier+4);

        options::Options.RumbleStrength=100;
        options::Options.ContactAudio=false;
        Sound::Enable(false);
        auto railPart=dynamic_cast<TWall*>(table->find_component(329));
        if (!railPart) { check("rail fixture",false); fclose(report); return false; }
        hit(railPart,16.f);
        check("ordinary rail transmits feedback with sound and extra impacts off",pad.high>pad.low && pad.low>35000);
        const auto beforeNudge=pad.pulses;
        tapPad(pad,SDL_CONTROLLER_BUTTON_DPAD_UP);
        check("an accepted nudge overrides an ordinary rail contact",pad.pulses==beforeNudge+1 && pad.low>57000 && pad.low>pad.high);
        options::StopRumble();
        freshBall();
        options::StopRumble();
        step(420);
        const bool seated = ball->ActiveFlag && ball->AwaitingPlungerStrike && !ball->PendingPlungerLanding;
        pad.axis(SDL_CONTROLLER_AXIS_RIGHTY,32767);
        const float charge = spring->Boost;
        pad.axis(SDL_CONTROLLER_AXIS_RIGHTY,0);
        step(5);
        fprintf(report,"Launch: seated %d, charge %.2f, speed %.2f, motors %u/%u.\n",
                seated,charge,ball->Speed,pad.low,pad.high);
        check("a fully charged right-stick launch hits the ball and drives the low motor at full power",
              ball->Speed>10 && pad.low==65535 && pad.high>55000);
        table->tilt(pb::time_now);
        check("actual tilt overrides launch with a distinct warning",table->TiltLockFlag && pad.low==65535 && pad.high<51000);
        options::StopRumble();
        freshBall();
        options::Options.SoundStereo=true;
        options::Options.ContactAudio=true;
        Sound::SetReverb(true);
        Sound::Enable(true);
        auto nativeSpring=loader::sound_clip(spring->SoundIndexP2);
        auto flip=loader::sound_clip(table->FlipperL->HardHitSoundId);
        auto rail=SurfaceAudio::RailSound();
        if (!mixOpened || !nativeSpring || !flip || !rail) {
            check("audition sounds available",false); fclose(report); return false;
        }
        const int voices=int(Sound::Channels.size());
        for (int i=0;i<voices;++i) Mix_PlayChannel(i, flip, -1);
        GameMenu::Settings();
        inputChecks::tap(SDLK_DOWN);
        check("menu Down leaves spring at rest",!spring->PullbackStartedFlag);
        const auto clock=pb::time_ticks;
        const auto position=ball->Position;
        const auto now=SDL_GetTicks64();
        Sound::StartPreview();
        check("audition starts left flipper; all occupied table voices stay paused",
              Mix_AllocateChannels(-1)==voices+1 && Mix_Paused(-1)==voices &&
              Mix_Playing(voices) && !Mix_Paused(voices) && Mix_GetChunk(voices)==flip);
        Sound::UpdatePreview(now+550);
        check("second beat uses actual rail contact",Mix_GetChunk(voices)==rail);
        Sound::UpdatePreview(now+1100);
        check("third beat uses actual spring release",Mix_GetChunk(voices)==nativeSpring);
        Sound::UpdatePreview(now+2200);
        check("preview ends on pause, releasing only its own voice",
              Mix_AllocateChannels(-1)==voices && Mix_Paused(-1)==voices && winmain::single_step &&
              pb::time_ticks==clock && ball->Position.X==position.X && ball->Position.Y==position.Y);
        options::Options.ContactAudio=false;
        Sound::StartPreview();
        Sound::UpdatePreview(SDL_GetTicks64()+550);
        check("disabling impacts leaves the rail beat empty",Mix_GetChunk(voices)!=rail);
        inputChecks::windowEvent(SDL_WINDOWEVENT_FOCUS_LOST);
        check("focus loss cancels audition",Mix_AllocateChannels(-1)==voices && Mix_Paused(-1)==voices);
        return fclose(report)==0 && passed;
    }
    if (SDL_GetHintBoolean("SPACECADET_VERIFY_SURFACE_AUDIO",SDL_FALSE))
    {
        const bool personal=SDL_GetHintBoolean("SPACECADET_VERIFY_PERSONAL_AUDIO",SDL_FALSE)!=0;
        fprintf(report,"Loaded options: impacts %d, stereo %d, reverb %d, music volume %d.\n",
                options::Options.ContactAudio.V,options::Options.SoundStereo.V,options::Options.RoomAudio.V,options::Options.MusicVolume.V);
        if (!personal) check("clean cabinet audio defaults",options::Options.ContactAudio.V && !options::Options.SoundStereo.V && !options::Options.RoomAudio.V);
        // The isolated verification copy can exercise stereo even when the player chose mono.
        options::Options.SoundStereo=true;
        freshBall();
        check("M and S are independent on Latin and Cyrillic layouts",surfaceChecks::shortcuts());
        midi::music_stop();
        Mix_HaltChannel(-1);
        Sound::Enable(true);
        Sound::SetVolume(MIX_MAX_VOLUME);
        int hz{}, channels{}; Uint16 format{};
        if (!mixOpened || !Mix_QuerySpec(&hz,&format,&channels) || format!=AUDIO_F32SYS || channels!=2) {
            check("stereo mixer opened",false); fclose(report); return false;
        }
        if (const char* demo=SDL_getenv("SPACECADET_RECORD_IMPACTS")) {
            const std::string mode(demo);
            check("recorded game impacts",surfaceChecks::listen(prefix+"impacts.f32",hz,mode!="dry",mode=="stereo"));
            return fclose(report)==0 && passed;
        }
        check("one quiet right-side click on each feed or weak-shot return",surfaceChecks::plungerLanding(report));
        check("mechanical and cosmic sample routing",surfaceChecks::routes(report));
        check("surface timbre, unchanged rebound and dynamic bumper impacts",surfaceChecks::impacts(report));
        check("live room tail, centered cosmic return and dry bypass",surfaceChecks::room(report,hz));
        if (!personal) check("held, resting, falling and returning manual shots",checkManualPlunger(report));
        return fclose(report)==0 && passed;
    }
    if (SDL_GetHintBoolean("SPACECADET_VERIFY_LAMP_COUNT",SDL_FALSE))
    {
        freshBall();
        std::vector<TLight*> lamps;
        for (auto part:pb::MainTable->ComponentList)
            if (auto lamp=dynamic_cast<TLight*>(part)) {
                lamp->Message(MessageCode::TLightResetAndTurnOff,0); lamps.push_back(lamp);
            }
        winmain::CabinetWearTime=0;
        int visible=0;
        for (auto lamp:lamps) {
            lamp->Message(MessageCode::TLightTurnOn,0);
            lamp->LastBitmapChange=pb::time_now-1.f;
            render::update();
            HdRenderer::PreviewLampContacts();
            render::PresentVScreen(0.f);
            const bool seen=std::any_of(render::EmissiveRegions.begin(),render::EmissiveRegions.end(),
                [](const EmissiveRegion& r){return r.emissionLoss>0;});
            if (seen) ++visible;
            else fprintf(report,"No visible contact on base frame: %d %s\n",lamp->GroupIndex,lamp->GroupName?lamp->GroupName:"");
            lamp->Message(MessageCode::TLightResetAndTurnOff,0);
        }
        fprintf(report,"Individually tested %zu light objects; %d emitted a visible wear pulse on the resting table.\n",lamps.size(),visible);
        check("lamp inventory and optically visible contact pulses",lamps.size()==140 && visible>0 && visible<=138);
        return fclose(report)==0 && passed;
    }
    if (SDL_GetHintBoolean("SPACECADET_VERIFY_CONTACT_KEY",SDL_FALSE))
    {
        freshBall();
        auto left=dynamic_cast<TLight*>(pb::MainTable->find_component("lite196"));
        auto right=dynamic_cast<TLight*>(pb::MainTable->find_component("lite195"));
        if (!left || !right) { fclose(report); return false; }
        for (auto part:pb::MainTable->ComponentList)
            if (auto lamp=dynamic_cast<TLight*>(part)) lamp->Message(MessageCode::TLightResetAndTurnOff,0);
        left->Message(MessageCode::TLightTurnOn,0);
        right->Message(MessageCode::TLightTurnOn,0);
        step(100);
        render::update();
        pb::InfoTextBox->Clear(); pb::InfoTextBox->Display(Msg::STRING101,-1);
        pb::MissTextBox->Clear(); pb::MissTextBox->Display(Msg::STRING102,-1);
        uint32_t textHash=0;
        auto count=[&](float t) {
            textHash=capture("",drawUi,true,false,nullptr,false,t).textHash;
            return std::count_if(render::EmissiveRegions.begin(),render::EmissiveRegions.end(),
                [](const EmissiveRegion& r){return r.emissionLoss>0;});
        };
        check("no manual contact before keypress",count(.3f)==0);
        const auto steadyText=textHash;
        inputChecks::tap(SDLK_4);
        const auto first=count(.32f);
        check("top-row 4 previews both steady lenses on its first frame",first==2);
        check("visible gap between the two pulses",count(.41f)==0);
        left->Message(MessageCode::TLightFlasherStart,0);
        render::update();
        check("a lens claimed by the native flasher drops out of the second pulse",count(.45f)==1);
        check("preview ends after one burst",count(.59f)==0);
        bool matrixMoved=false;
        for (int i=0;i<20;++i) {
            count(.60f+.02f*i);
            matrixMoved |= textHash!=steadyText;
        }
        check("4 starts the ordinary asynchronous text-contact series",matrixMoved);
        count(1.17f);
        check("all previewed text contacts recover",textHash==steadyText);
        inputChecks::tap(SDLK_4);
        check("a second press restarts only the eligible contact",count(1.20f)==1);
        options::Options.CabinetWearAmount=0;
        inputChecks::tap(SDLK_4);
        check("disabled cabinet wear stays off",count(1.24f)==0 && textHash==steadyText);
        fprintf(report,"Simultaneous eligible inserts at the first keypress: %d. HDR: %s.\n",
            int(first),HdrOutput::Active()?"active":"off");
        return fclose(report)==0 && passed;
    }
    if (const char* expected=SDL_getenv("SPACECADET_VERIFY_SAVED_LANGUAGE"))
    {
        check("saved language loaded before first frame",options::Options.Language.V==expected &&
            !strcmp(translations::GetCurrentLanguage()->ShortName,expected));
        auto font=ImGui::GetIO().Fonts->Fonts[0];
        check("font atlas covers the saved language",font->FindGlyphNoFallback(0x9ad4)!=nullptr);
        return fclose(report)==0 && passed;
    }
    if (SDL_GetHintBoolean("SPACECADET_VERIFY_LANGUAGES", SDL_FALSE))
    {
        freshBall();
        check("fresh profile defaults to English",options::Options.Language.V=="en");
        winmain::SetWindowSize(600);
        auto info=pb::InfoTextBox, mission=pb::MissTextBox;
        info->Clear(); info->Display(Msg::STRING101,-1);
        mission->Clear(); mission->Display(Msg::STRING102,-1);
        const bool gallery=SDL_GetHintBoolean("SPACECADET_LANGUAGE_PROOFS",SDL_FALSE)!=0;
        for (const auto& choice : cabinetLocale::choices)
        {
            GameMenu::SetLanguage(choice.code);
            bool ok=options::Options.Language.V==choice.code && translations::GetCurrentLanguage()->Language==choice.language;
            ok &= info->CurrentMessage && !strcmp(info->CurrentMessage->Text,translations::GetTranslation(Msg::STRING101));
            const std::string path=prefix+choice.code+"-";
            capture("",drawUi,false);
            const auto field=capture(gallery?path+"table.bmp":"",drawUi,false);
            ok &= field.saved && field.hintsAligned && field.displayGreenOverBlue[1]>0 && field.displayGreenOverBlue[2]>0;
            for (int width : {900,1200}) {
                winmain::SetWindowSize(width);
                capture("",drawUi,false);
                ok &= capture("",drawUi,false).hintsAligned;
            }
            winmain::SetWindowSize(600);
            capture("",drawUi,false);
            for (int i=0;i<int(Msg::Max);++i)
            {
                const char* p=translations::GetTranslation(static_cast<Msg>(i));
                while (*p)
                {
                    unsigned c;
                    p+=ImTextCharFromUtf8(&c,p,nullptr);
                    if (c<32) continue;
                    ok &= cabinetLocale::bitmap(c)!=nullptr;
                    for (auto font : ImGui::GetIO().Fonts->Fonts) ok &= font->FindGlyphNoFallback((ImWchar)c)!=nullptr;
                }
            }
            const auto panel=[&](const char* name) {
                capture("",drawUi,false);
                capture("",drawUi,false); // the vertical scrollbar takes its width on the following layout
                const auto shot=capture(gallery ? path+name+".bmp" : "",drawUi,false);
                const auto window=ImGui::FindWindowByName("##FlightMenu");
                const bool fits=window && window->ScrollMax.x<=1.f && (strcmp(name,"help") || window->Scroll.y<=1.f) &&
                    window->ContentSize.x<=window->InnerRect.GetWidth()-2*window->WindowPadding.x+2;
                if (!fits && window) fprintf(report,"  %s content %.1f / %.1f\n",name,window->ContentSize.x,window->InnerRect.GetWidth()-2*window->WindowPadding.x);
                return shot.saved && fits;
            };
            int specimens=0;
            const auto layout=[&](const CabinetText& message) {
                ++specimens;
                const auto text=message.Render();
                for (auto box : {info,mission})
                    if (text.find('%')!=std::string::npos || !CabinetDisplay::CheckMessageLayout(text.c_str(),box->Width,box->Height)) {
                        fprintf(report,"  matrix layout %d: %s (%dx%d)\n",int(message.key),text.c_str(),box->Width,box->Height);
                        return false;
                    }
                return true;
            };
            for (int i=0;i<int(Msg::Max);++i) {
                const auto id=static_cast<Msg>(i);
                if (!((id>=Msg::STRING101 && id<=Msg::STRING136) || (id>=Msg::STRING145 && id<=Msg::STRING201) ||
                      (id>=Msg::STRING205 && id<=Msg::STRING256) || (id>=Msg::STRING272 && id<=Msg::STRING277) ||
                      (id>=Msg::STRING280 && id<=Msg::STRING288) || id==Msg::ControlJackpotDoubled || id==Msg::MaxisJackpot)) continue;
                ok &= cabinetLocale::hasTranslation(id);
                const auto pattern=translations::GetTranslation(id);
                if (id!=Msg::STRING123 && strstr(pattern,"%s")) {
                    const bool missions=id==Msg::STRING180 || id==Msg::STRING207;
                    for (int j=int(missions ? Msg::STRING161 : Msg::STRING185);j<=int(missions ? Msg::STRING177 : Msg::STRING193);++j)
                        ok &= layout(CabinetText(id,static_cast<Msg>(j)));
                } else if (strstr(pattern,"%d") || strstr(pattern,"%ld")) {
                    for (int number : {1,75,2147483647}) ok &= layout(CabinetText(id,number));
                } else ok &= layout(CabinetText(id));
            }
            fprintf(report,"  %d expanded messages in both apertures\n",specimens);
            for (int i=0;i<int(Ui::Count);++i) {
                ok &= cabinetLocale::hasTranslation(static_cast<Ui>(i));
                auto p=cabinetLocale::label(static_cast<Ui>(i));
                while (*p) {
                    unsigned c;
                    p+=ImTextCharFromUtf8(&c,p,nullptr);
                    if (c<32) continue;
                    for (auto font : ImGui::GetIO().Fonts->Fonts) ok &= font->FindGlyphNoFallback((ImWchar)c)!=nullptr;
                }
            }
            auto readable=[&](const std::string& value){
                if(value.empty() || value.find_first_of("{%}")!=std::string::npos) return false;
                for(auto p=value.c_str();*p;) {
                    unsigned c;
                    p+=ImTextCharFromUtf8(&c,p,nullptr);
                    if(c>=32) for(auto font:ImGui::GetIO().Fonts->Fonts)
                        if(!font->FindGlyphNoFallback((ImWchar)c)) {
                            fprintf(report,"  missing guide glyph %04x\\n",c);return false;
                        }
                }
                return true;
            };
            for(int mode=0;mode<3;++mode) {
                for(int i=0;i<31;++i) ok &= readable(guideText::title(i)) && readable(guideText::help(i,mode>0,mode==2));
                for(int i=2;i<=18;++i) {
                    const auto note=guideText::note(i,mode>0,mode==2);
                    ok &= readable(guideText::mission(i,mode>0,mode==2)) && (note.empty() || readable(note));
                }
                for(int i=0;i<8;++i) ok &= readable(guideText::stage(i));
            }
            GameMenu::Toggle(); ok &= panel("home");
            GameMenu::Help(1,21); ok &= panel("guide"); GameMenu::Help();
            GameMenu::Help(2,16,2); ok &= panel("missions"); GameMenu::Help();
            GameMenu::Settings(); ok &= panel("settings");
            GameMenu::Controls(); ok &= panel("controls");
            GameMenu::Scores(); ok &= panel("scores");
            GameMenu::Help(); ok &= panel("help");
            GameMenu::Help();
            ok &= GameMenu::ScoreShoulder(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,true) && GameMenu::ViewingMeditativeScores();
            ok &= panel("scores-meditative");
            GameMenu::ConfirmClearScores(); ok &= panel("clear");
            GameMenu::Toggle();
            GameMenu::QuitConfirmation(); ok &= panel("quit");
            GameMenu::Toggle();
            high_score_entry record{};
            record.Entry.Score=10000;
            high_score::show_and_set_high_score_dialog(record);
            ok &= panel("record");
            GameMenu::Toggle();
            for (auto tip : {Ui::PullStrength,Ui::NudgeHelp,Ui::FairHelp}) {
                for (int frame=0;frame<3;++frame)
                    capture("",drawUi,false,false,nullptr,false,-1.f,nullptr,tip);
                const auto tooltip=ImGui::FindWindowByName("##Tooltip_00");
                ok &= tooltip && tooltip->Active && tooltip->Rect().Min.x>=0 && tooltip->Rect().Min.y>=0 &&
                    tooltip->Rect().Max.x<=ImGui::GetIO().DisplaySize.x && tooltip->Rect().Max.y<=ImGui::GetIO().DisplaySize.y;
            }
            GameMenu::Toggle(); GameMenu::Toggle();
            if (!field.hintsAligned) fprintf(report,"  footer outside alignment tolerance, width %d\n",field.width);
            check(choice.code,ok);
        }
        GameMenu::SetLanguage("en");
        GameMenu::Settings();
        capture("",drawUi,false);
        auto settings=ImGui::FindWindowByName("##FlightMenu");
        ImGui::ActivateItem(settings->GetID("##language"));
        capture("",drawUi,false);
        capture(gallery ? prefix+"language-list.bmp" : "",drawUi,false);
        auto popup=ImGui::FindWindowByName("##Combo_00");
        check("settings opens the language picker",popup && popup->Active);
        if (popup && popup->Active) {
            check("first language starts at the normal popup inset",popup->WindowPadding.y==ImGui::GetStyle().WindowPadding.y &&
                  popup->WindowPadding.y<ImGui::GetFontSize());
            inputChecks::key(SDLK_DOWN,true); capture("",drawUi,false);
            inputChecks::key(SDLK_DOWN,false); capture("",drawUi,false);
            inputChecks::key(SDLK_RETURN,true); capture("",drawUi,false);
            inputChecks::key(SDLK_RETURN,false); capture("",drawUi,false);
            check("keyboard selects the next language",options::Options.Language.V=="cs");
        }
        GameMenu::SetLanguage("ru");
        winmain::SetWindowSize(1200);
        capture("",drawUi,false);
        ImGui::ActivateItem(settings->GetID("##language"));
        capture("",drawUi,false);
        capture("",drawUi,false);
        popup=ImGui::FindWindowByName("##Combo_00");
        check("Russian settings opens the language picker",popup && popup->Active);
        if (popup && popup->Active) {
            ImGui::SetScrollY(popup,0);
            capture("",drawUi,false);
            const ImVec2 row(popup->DC.CursorStartPos.x+18,popup->DC.CursorStartPos.y+6);
            const auto inset=popup->DC.CursorStartPos.y-popup->InnerRect.Min.y;
            fprintf(report,"  first language inset %.1f px, menu panel inset %.1f px\n",inset,settings->WindowPadding.y);
            check("large language picker keeps a compact top inset",inset>=0 && inset<=ImGui::GetStyle().WindowPadding.y+1);
            capture(gallery ? prefix+"language-list-ru.bmp" : "",drawUi,false,false,&row);
            capture("",drawUi,false,false,&row,true);
            capture("",drawUi,false,false,&row,false);
            check("mouse selects English from the first row",options::Options.Language.V=="en" &&
                info->CurrentMessage && !strcmp(info->CurrentMessage->Text,translations::GetTranslation(Msg::STRING101)));
        }
        options::Options.Music.V=true; // Expose the instrument selector in this isolated test profile.
        capture("",drawUi,false);
        for (const char* key : {"##tableRules","##size","##frameRate","##ballSize","##cabinetPaint","##musicBank"}) {
            const auto id=settings->GetID(key);
            ImGui::SetScrollY(settings,strcmp(key,"##musicBank")==0 ? settings->ScrollMax.y : 0.f);
            capture("",drawUi,false);
            ImGui::ActivateItem(id);
            capture("",drawUi,false);
            capture("",drawUi,false);
            popup=ImGui::FindWindowByName("##Combo_00");
            const bool opened=popup && popup->Active && popup->PopupId==ImHashStr("##ComboPopup",0,id);
            check(key,opened && popup->DC.CursorStartPos.y+popup->Scroll.y-popup->InnerRect.Min.y<=ImGui::GetStyle().WindowPadding.y+1);
            if (opened) ImGui::ClosePopupToLevel(0,true);
            capture("",drawUi,false);
        }
        GameMenu::SetLanguage("zh_TW");
        return fclose(report)==0 && passed;
    }
    if (SDL_GetHintBoolean("SPACECADET_VERIFY_INSERT_OPTICS", SDL_FALSE))
    {
        freshBall();
        check("both violet sockets and foreground hardware",insertChecks4::run(report,prefix));
        if (SDL_GetHintBoolean("SPACECADET_VERIFY_INSERT_HDR",SDL_FALSE))
            check("FP16 glass, paint and raised rail",insertChecks4::runHdr(report,true));
        return fclose(report)==0 && passed;
    }
    if (SDL_GetHintBoolean("SPACECADET_VERIFY_GALLERY", SDL_FALSE))
    {
        check("English release gallery from single-player rounds and their scores", cabinetScreenshots::take(report,
            [&](const std::string& name) { return capture(name.empty() ? "" : prefix+name+".bmp", drawUi, false).saved; }));
        return fclose(report)==0 && passed;
    }
    if (SDL_GetHintBoolean("SPACECADET_EXPORT_MATRIX", SDL_FALSE))
    {
        check("cabinet glyphs and HD lens samples", CabinetDisplay::ExportFontSamples(prefix+"matrix.txt"));
        if (SDL_GetHintBoolean("SPACECADET_TYPE_PROOFS", SDL_FALSE))
            check("small and enlarged cabinet typography proofs",
                matrixLayoutChecks62::captureFontProofs(prefix, [&](const std::string& path) {
                    return capture(path, drawUi, false).saved;
                }));
        fprintf(report, "Panel dimensions: %d %d %d %d\n", pb::InfoTextBox->Width, pb::InfoTextBox->Height,
                pb::MissTextBox->Width, pb::MissTextBox->Height);
        return fclose(report)==0 && passed;
    }
    if (SDL_GetHintBoolean("SPACECADET_VERIFY_CABINET_STUDY", SDL_FALSE))
    {
        freshBall();
        check("fresh study selects low saturation", options::Options.CabinetPaint.V==2);
        const auto verifyPaints = [&](const char* output) {
            std::vector<unsigned> hashes;
            for (int i : {0,1,2,1}) {
                inputChecks::tap(static_cast<SDL_Keycode>(SDLK_1+i));
                const auto shot=capture(prefix+output+"-paint-"+std::to_string(i+1)+".bmp",
                    drawUi,true,false,nullptr,false,.85f);
                passed &= options::Options.CabinetPaint.V==2-i && shot.saved;
                hashes.push_back(shot.boardHash);
            }
            check("top-row 1/2/3 select distinct plates and return to the same paint",
                hashes[0]!=hashes[1] && hashes[1]!=hashes[2] && hashes[0]!=hashes[2] && hashes[1]==hashes[3]);
            options::Options.CabinetPaint=2;
        };
        capture("",drawUi,true);
        verifyPaints(HdrOutput::Active()?"hdr":"sdr");
        SDL_Delay(1150); // Keep the keyboard confirmation out of the comparison footage.
        score::set(pb::MainTable->CurScoreStruct, 120102);
        score::update(pb::MainTable->CurScoreStruct);
        for (const char* locale : {"ru","en"}) {
            GameMenu::SetLanguage(locale);
            pb::InfoTextBox->Clear();
            pb::InfoTextBox->Display(Msg::STRING127,-1.f);
            pb::MissTextBox->Clear();
            pb::MissTextBox->Display(Msg::STRING112,-1.f);
            for (int i=0;i<40;++i) {
                const auto shot=capture(prefix+locale+"-"+std::to_string(i)+".bmp",drawUi,i==39,false,
                    nullptr,false,i*.1f);
                passed &= shot.saved;
            }
            if (HdrOutput::Active())
                check("cabinet study message and counter optics in HDR", matrixChecks61::compare(report));
        }
        if (SDL_GetHintBoolean("SPACECADET_VERIFY_CONTACTS",SDL_FALSE)) {
            step(120);
            const auto wornCount=[]() {
                return std::count_if(render::EmissiveRegions.begin(),render::EmissiveRegions.end(),
                    [](const EmissiveRegion& r) { return r.emissionLoss>0; });
            };
            const bool film=SDL_GetHintBoolean("SPACECADET_RECORD_CONTACTS",SDL_FALSE);
            for (int fps : {30,60}) {
                int activeFrames=0;
                bool correct=true;
                for (int frame=0;frame<13*fps;++frame) {
                    const float t=float(frame)/fps;
                    const auto signal=cabinetWear::field(t);
                    if (!signal.loss && !(film && fps==30) && frame%fps) continue;
                    const auto file=film && fps==30 ? prefix+"contact-"+std::to_string(frame)+".bmp" : "";
                    correct &= capture(file,drawUi,false,false,nullptr,false,t).saved;
                    const int count=int(wornCount());
                    correct &= signal.loss ? count==1 : count==0;
                    if (count) ++activeFrames;
                }
                fprintf(report,"%d fps: %d frames with one affected insert in 13 seconds.\n",fps,activeFrames);
                check("contact reaches exactly one steady lamp and the table is quiet between events",
                    correct && activeFrames>=5 && activeFrames<fps/2);
            }
            const int amount=options::Options.CabinetWearAmount.V;
            for (const char* lang : {"ru","en"}) {
                GameMenu::SetLanguage(lang);
                pb::InfoTextBox->Clear(); pb::InfoTextBox->Display(Msg::STRING127,-1.f);
                pb::MissTextBox->Clear(); pb::MissTextBox->Display(Msg::STRING112,-1.f);
                bool seen[6]{};
                for (int f=0;f<120*60;++f) {
                    const float t=f/60.f;
                    const auto signal=cabinetWear::display(t);
                    const auto index=(signal.seed>>12)%6;
                    if (seen[index] || signal.counterLoss<.3f) continue;
                    seen[index]=true;
                    for (int strength : {0,amount}) {
                        options::Options.CabinetWearAmount=strength;
                        const auto file=prefix+lang+"-site-"+std::to_string(index)+(strength?"-lit.bmp":"-ref.bmp");
                        passed &= capture(file,drawUi,false,false,nullptr,false,t).saved;
                    }
                }
                // Compare actual pixels at a text burst, with the counters
                // quiet. Keep the table and caption frozen for each pair.
                float burst=0.f;
                for (int f=0;f<120*60;++f) {
                    const auto e=cabinetWear::display(f/60.f);
                    if (e.counterLoss>.5f && cabinetWear::counterSite(e.seed).x<0) {
                        burst=f/60.f-e.age;
                        break;
                    }
                }
                passed &= burst>0.f;
                pb::InfoTextBox->Clear();
                for (const auto message : {Msg::STRING136,Msg::STRING151,Msg::STRING205}) {
                    pb::MissTextBox->Clear();
                    pb::MissTextBox->Display(message,-1.f);
                    const auto stem=prefix+lang+"-density-"+std::to_string(int(message));
                    for (int strength : {0,amount}) {
                        options::Options.CabinetWearAmount=strength;
                        passed &= capture(stem+(strength?"-lit.bmp":"-ref.bmp"),drawUi,false,false,nullptr,false,burst+.12f).saved;
                    }
                    passed &= capture(stem+"-quiet.bmp",drawUi,false,false,nullptr,false,burst+.85f).saved;
                    if (SDL_GetHintBoolean("SPACECADET_RECORD_MATRIX",SDL_FALSE)) {
                        auto box=pb::MissTextBox;
                        const auto crop=fullscrn::GetScreenRectFromPinballRect({box->OffsetX,box->OffsetY,box->Width,box->Height});
                        for (int i=0;i<53;++i)
                            passed &= capture(stem+"-frame-"+std::to_string(i)+".bmp",drawUi,false,false,nullptr,false,
                                              burst+(i-1)/60.f,&crop).saved;
                    }
                }
            }
            for (auto part:pb::MainTable->ComponentList)
                if (auto light=dynamic_cast<TLight*>(part))
                    light->Message(MessageCode::TLightFlasherStart,0);
            float edge=0.f;
            while (edge<13.f && cabinetWear::field(edge).loss<=.35f) edge+=1.f/120.f;
            capture("",drawUi,false,false,nullptr,false,edge);
            check("native flashers take priority even at a strong contact dip",
                cabinetWear::field(edge).loss>.35f && wornCount()==0);
            freshBall();
        }
        if (SDL_GetHintBoolean("SPACECADET_VERIFY_WEAR_PLAY",SDL_FALSE)) {
            freshBall();
            step(360);
            const auto plunger=options::Options.Key[~GameBindings::Plunger].Inputs[0];
            pb::InputDown(plunger);
            step(160);
            pb::InputUp(plunger);
            bool deployed=false;
            const int amount=options::Options.CabinetWearAmount.V;
            for (int i=0;i<120;++i) {
                step(5); // 120 Hz physics and a 24 fps reel at normal speed.
                deployed |= control::HasDeployedBall();
                for (int strength : {0,amount}) {
                    options::Options.CabinetWearAmount=strength;
                    passed &= capture(prefix+(strength?"play-":"clean-")+std::to_string(i)+".bmp",
                        drawUi,false,false,nullptr,false,i/24.f).saved;
                }
            }
            check("wear comparison captured during a deployed ball", deployed);
        }
        if (HdrOutput::Active()) {
            for (bool hdr : {true,false,true}) {
                options::Options.AutoHDR=hdr;
                capture(prefix+(hdr?"hdr-":"sdr-")+(hdr && !HdrOutput::Active()?"restored":"plate")+".bmp",
                    drawUi,hdr,false,nullptr,false,1.f);
                check("output mode follows HDR option",HdrOutput::Active()==hdr);
                verifyPaints(hdr?"hdr":"sdr");
            }
        }
        return fclose(report)==0 && passed;
    }
    if (SDL_GetHintBoolean("SPACECADET_VERIFY_EDGES",SDL_FALSE))
    {
        check("HD silhouette coverage at different window sizes",silhouetteChecks701::run(report,prefix));
        return fclose(report)==0 && passed;
    }
    if (SDL_GetHintBoolean("SPACECADET_VERIFY_AUDIO",SDL_FALSE))
    {
        check("sound output and simultaneous voices",audioChecks70::run(report,prefix,mixOpened));
        return fclose(report)==0 && passed;
    }
    if (SDL_GetHintBoolean("SPACECADET_VERIFY_MUSIC",SDL_FALSE))
    {
        check("packaged instrument banks are available", mixOpened && midi::HasInstrumentChoice());
        const bool galaxy = midi::BankAvailable(midi::GalaxyBank);
        check("fresh profile enables music at 50 and table sounds at 128",
              midi::SelectedBank() == (galaxy ? midi::GalaxyBank : 1) && options::Options.Music && options::Options.Sounds &&
              options::Options.MusicVolume.V == 50 && options::Options.SoundVolume.V == 128 && Mix_VolumeMusic(-1) == 50);
        check("opening waits for the first ball", !Mix_PlayingMusic());
        if (SDL_GetHintBoolean("SPACECADET_VERIFY_SKIP_OPENING",SDL_FALSE))
        {
            Sound::Enable(false);
            inputChecks::tap(SDLK_SPACE);
        }
        bool premature = false;
        auto table = pb::MainTable;
        for (int i=0; i<1800 && !table->MultiballCount; ++i)
        {
            step(1);
            premature |= !table->MultiballCount && Mix_PlayingMusic();
        }
        check("first ball reached the plunger before music", table->MultiballCount && !premature);
        const auto deadline = SDL_GetTicks64() + 6000;
        while (!Mix_PlayingMusic() && SDL_GetTicks64() < deadline)
        {
            const bool cue = Sound::IsVoicePlaying(table->Plunger->feedVoice);
            step(1);
            premature |= cue && Sound::IsVoicePlaying(table->Plunger->feedVoice) && Mix_PlayingMusic();
            SDL_Delay(8);
        }
        check("music starts automatically once the feed cue finishes", Mix_PlayingMusic() && !premature);
        Mix_SetMusicPosition(12.);
        pb::replay_level(false);
        pb::replay_level(false);
        const auto restartPosition = Mix_GetMusicPosition(nullptr);
        check("new game and intro skip keep the current phrase", restartPosition >= 11.9 && restartPosition < 13.);
        if (galaxy)
        {
            const auto duration = Mix_MusicDuration(nullptr);
            check("Galaxy Main MP3 is the selected loop", midi::SelectedBank() == midi::GalaxyBank &&
                  Mix_PlayingMusic() && Mix_GetMusicType(nullptr) == MUS_MP3 && duration > 58.4 && duration < 58.6);
            const bool sought = Mix_SetMusicPosition(duration - .25) == 0;
            SDL_Delay(700);
            const double after = Mix_GetMusicPosition(nullptr);
            fprintf(report, "Galaxy MP3 duration %.4f, position after loop %.4f.\n", duration, after);
            check("Galaxy MP3 loops through the end", sought && Mix_PlayingMusic() && after >= 0 && after < 2);
            Mix_SetMusicPosition(23.);
            midi::music_stop();
            check("Galaxy music pauses", !Mix_PlayingMusic());
            midi::music_play();
            check("Galaxy music resumes at its own position", Mix_PlayingMusic() &&
                  Mix_GetMusicPosition(nullptr) >= 22.8 && Mix_GetMusicPosition(nullptr) < 24.);
            midi::SelectBank(1);
            check("switch from Galaxy starts the original arrangement at zero", Mix_GetMusicPosition(nullptr) >= 0 && Mix_GetMusicPosition(nullptr) < 1.);
        }
        const auto oggDuration = Mix_MusicDuration(nullptr);
        const bool ogg = Mix_PlayingMusic() && Mix_GetMusicType(nullptr) == MUS_OGG;
        const bool nearEnd = ogg && oggDuration > 58.0 && oggDuration < 59.0 && Mix_SetMusicPosition(oggDuration - .2) == 0;
        SDL_Delay(650);
        const auto loopPosition = Mix_GetMusicPosition(nullptr);
        fprintf(report, "GeneralUser loop duration %.4f s, playback position after crossing loop %.4f s.\n", oggDuration, loopPosition);
        check("Vorbis theme plays and loops at its musical boundary", nearEnd && Mix_PlayingMusic() && loopPosition >= 0 && loopPosition < 2.);
        for (int bank = 2; bank < midi::GalaxyBank; ++bank)
        {
            check("packaged sound bank is selectable", midi::BankAvailable(bank));
            Mix_SetMusicPosition(12.0);
            midi::SelectBank(bank);
            const double position = Mix_GetMusicPosition(nullptr);
            check("live switch retains track, volume and loop position", midi::SelectedBank() == bank &&
                  Mix_GetMusicType(nullptr) == MUS_OGG && Mix_PlayingMusic() && position >= 11.8 &&
                  position < 13 && Mix_VolumeMusic(-1) == 50 && Mix_MusicDuration(nullptr) > 58.0);
        }
        Mix_SetMusicPosition(23.0);
        midi::music_stop();
        midi::SelectBank(2);
        check("changing banks while paused stays silent", !Mix_PlayingMusic());
        midi::music_play();
        check("resuming with a different recording keeps the phrase position",
              midi::SelectedBank() == 2 && Mix_GetMusicPosition(nullptr) >= 22.8 &&
              Mix_GetMusicPosition(nullptr) < 24.0);
        midi::SelectBank(0);
        check("original MIDI is playable on the same logical track", Mix_PlayingMusic() && Mix_GetMusicType(nullptr) == MUS_MID && midi::get_active_track() == MidiTracks::Track1);
        midi::music_stop();
        midi::SelectBank(1);
        midi::music_play();
        check("pause and resume retain selected bank", Mix_PlayingMusic() && Mix_GetMusicType(nullptr) == MUS_OGG);
        if (galaxy)
        {
            Mix_SetMusicPosition(16.);
            midi::SelectBank(midi::GalaxyBank);
            check("Galaxy starts at zero on live switch", Mix_GetMusicType(nullptr) == MUS_MP3 && Mix_PlayingMusic() &&
                  Mix_GetMusicPosition(nullptr) >= 0 && Mix_GetMusicPosition(nullptr) < 1.);
            Mix_SetMusicPosition(15.);
            midi::music_stop();
            midi::SelectBank(1);
            midi::music_play();
            check("paused change to another arrangement resets position", Mix_GetMusicType(nullptr) == MUS_OGG &&
                  Mix_PlayingMusic() && Mix_GetMusicPosition(nullptr) >= 0 && Mix_GetMusicPosition(nullptr) < 1.);
            midi::SelectBank(midi::GalaxyBank);
        }
        midi::music_stop();
        return fclose(report)==0 && passed;
    }
    if (SDL_GetHintBoolean("SPACECADET_VERIFY_PHYSICS",SDL_FALSE))
    {
        check("collision times and mirrored flippers",physicsStepChecks70::run(report));
        return fclose(report)==0 && passed;
    }
    if (SDL_GetHintBoolean("SPACECADET_VERIFY_SPIN",SDL_FALSE))
    {
        check("solid sphere spin, contact friction and moving steel grain",ballSpinChecks70::run(report,prefix));
        return fclose(report)==0 && passed;
    }
    if (SDL_GetHintBoolean("SPACECADET_VERIFY_DOME_HDR",SDL_FALSE) ||
        SDL_GetHintBoolean("SPACECADET_VERIFY_DOME_SDR",SDL_FALSE))
    {
        const bool hdr=SDL_GetHintBoolean("SPACECADET_VERIFY_DOME_HDR",SDL_FALSE);
        check("central glass vein readback",hdr ? domeVeinChecks632::hdr(report) :
              domeVeinChecks632::run(report,prefix));
        if (hdr) check("alternating star strip peaks", starStripHdrChecks632::run(report));
        return fclose(report)==0 && passed;
    }
    if (SDL_GetHintBoolean("SPACECADET_VERIFY_LAUNCH",SDL_FALSE))
    {
        auto csv=fopenu((prefix+"launch.csv").c_str(),"wb");
        bool ok=csv && writePlungerTrace61(csv);
        if (csv) ok &= fclose(csv)==0;
        check("nine repeatable digital and analog plunger trajectories",ok);
        return fclose(report)==0 && passed;
    }
    if (scoreTest)
    {
        GameMenu::SetLanguage("ru");
        winmain::SetWindowSize(1200);
        if (strcmp(scoreTest,"inspect")==0)
        {
            for (bool mode : {false,true})
            {
                high_score_struct rows[5];
                high_score::view(mode,rows);
                fprintf(report,"%s saved scores:",mode ? "Meditative":"Classic");
                for (const auto& row : rows) if (row.Score>0) fprintf(report," %d",row.Score);
                fprintf(report,"\n");
            }
        }
        else if (strcmp(scoreTest,"settings-write")==0)
        {
            const int refresh=fullscrn::GetRefreshRate();
            fprintf(report,"Active monitor %d Hz, Auto %d FPS, %d updates/s\n",refresh,winmain::TargetFps,winmain::TargetUps);
            check("new profiles follow the display",options::Options.AutoFrameRate.V &&
                  winmain::TargetFps==(refresh<30 ? 60 : std::min(refresh,240)));
            for (int hz : {0,-1,1,30,60,75,90,120,144,165,240,360,480,600})
            {
                winmain::SetDisplayRate(hz);
                const int target=hz<30?60:std::min(hz,240);
                check("Auto resolves the display rate, with fallback and cap",
                      winmain::TargetFps==target && winmain::TargetUps==120);
            }
            winmain::UpdateFrameRate();
            check("a new profile enables the resume countdown by default", options::Options.ResumeCountdown.V);
            check("new profiles use the available default at volume 50",
                  midi::SelectedBank() == (midi::BankAvailable(midi::GalaxyBank) ? midi::GalaxyBank : 1) &&
                  options::Options.Music && options::Options.MusicVolume.V == 50);
            inputChecks::tap(SDLK_F3);
            inputChecks::tap(SDLK_ESCAPE);
            auto menuFrame = [&]() { capture("",drawUi,false); };
            auto menuKey = [&](SDL_Keycode key) {
                inputChecks::key(key,true); menuFrame();
                inputChecks::key(key,false); menuFrame();
            };
            menuFrame(); menuFrame();
            if (!pb::FullTiltMode) menuKey(SDLK_DOWN);
            menuKey(SDLK_DOWN);
            menuKey(SDLK_SPACE);
            menuFrame();
            auto settingsPanel = ImGui::FindWindowByName("##FlightMenu");
            const auto timerId = settingsPanel->GetID("Таймер после паузы");
            for (int i=0;i<12 && ImGui::GetCurrentContext()->NavId!=timerId;++i) menuKey(SDLK_DOWN);
            const bool focusedTimer = ImGui::GetCurrentContext()->NavId==timerId;
            if (focusedTimer) menuKey(SDLK_SPACE);
            check("Russian settings checkbox disables the countdown through keyboard navigation",
                  focusedTimer && !options::Options.ResumeCountdown.V && options::GetSetting("Resume countdown","")=="0");
            capture(prefix+"settings-ru.bmp",drawUi,false);
            GameMenu::SetLanguage("en");
            capture(prefix+"settings-en.bmp",drawUi,false);
            GameMenu::SetLanguage("ru");
            menuFrame();
            const auto rateId=settingsPanel->GetID("##frameRate");
            for (int i=0;i<12 && ImGui::GetCurrentContext()->NavId!=rateId;++i) menuKey(SDLK_DOWN);
            check("keyboard reaches frame rate",ImGui::GetCurrentContext()->NavId==rateId);
            menuKey(SDLK_SPACE); menuFrame();
            capture(prefix+"fps-ru.bmp",drawUi,false);
            menuKey(SDLK_DOWN); menuKey(SDLK_SPACE);
            check("30 FPS keeps 120 updates",!options::Options.AutoFrameRate.V &&
                  winmain::TargetFps==30 && winmain::TargetUps==120);
            menuKey(SDLK_SPACE); menuFrame(); menuKey(SDLK_UP); menuKey(SDLK_SPACE);
            check("Auto re-reads this monitor",options::Options.AutoFrameRate.V &&
                  winmain::TargetFps==(refresh<30 ? 60 : std::min(refresh,240)));
            menuKey(SDLK_SPACE); menuFrame(); menuKey(SDLK_DOWN); menuKey(SDLK_DOWN); menuKey(SDLK_SPACE);
            winmain::SetDisplayRate(240);
            check("manual 60 FPS survives a display change",!options::Options.AutoFrameRate.V &&
                  winmain::TargetFps==60 && winmain::TargetUps==120);
            winmain::UpdateFrameRate();
            if (midi::HasInstrumentChoice())
            {
                auto focusDown = [&](const char* label) {
                    const auto target = settingsPanel->GetID(label);
                    for (int i=0; i<25 && ImGui::GetCurrentContext()->NavId!=target; ++i) menuKey(SDLK_DOWN);
                    return ImGui::GetCurrentContext()->NavId==target;
                };
                if (focusDown("Сглаживание контуров")) menuKey(SDLK_SPACE);
                check("keyboard toggles smooth HD edges off", !options::Options.SmoothSilhouettes);
                if (focusDown("##ballSize"))
                {
                    menuKey(SDLK_SPACE); menuFrame();
                    capture(prefix+"ball-size-ru.bmp",drawUi,false);
                    menuKey(SDLK_DOWN); menuKey(SDLK_SPACE);
                }
                check("keyboard selects a 110% ball in settings",options::Options.BallSize.V==110);
                if (focusDown("Музыка") && !options::Options.Music) menuKey(SDLK_SPACE);
                if (focusDown("##musicBank"))
                {
                    capture(prefix+"galaxy-settings.bmp",drawUi,false);
                    menuKey(SDLK_SPACE); menuFrame();
                    capture(prefix+"galaxy-choices.bmp",drawUi,false);
                    for (int i = midi::SelectedBank(); i > 0; --i) menuKey(SDLK_UP);
                    menuKey(SDLK_SPACE);
                }
                check("instrument bank can be changed in the Russian settings with the keyboard",
                      options::Options.Music && options::Options.MusicBank.V == 0);
            }
            inputChecks::tap(SDLK_ESCAPE); inputChecks::tap(SDLK_ESCAPE);
            check("Space navigates the settings menu above an F3 pause without resuming the table",
                  !GameMenu::IsOpen() && winmain::single_step && !winmain::ResumePending());
            inputChecks::tap(SDLK_SPACE);
            check("the next Space resumes the F3 pause immediately with the timer off",winmain::CanAdvanceGame());
            inputChecks::finishResumeCountdown();
        }
        else if (strcmp(scoreTest,"settings-read")==0)
        {
            check("a fresh process restores explicit 60 FPS", !options::Options.AutoFrameRate.V &&
                  winmain::TargetFps==60 && winmain::TargetUps==120);
            check("a fresh process restores the disabled countdown preference", !options::Options.ResumeCountdown.V);
            if (midi::HasInstrumentChoice())
                check("a fresh process restores the HD edge preference", !options::Options.SmoothSilhouettes);
            if (midi::HasInstrumentChoice())
                check("a fresh process restores the ball size", options::Options.BallSize.V==110);
            if (midi::HasInstrumentChoice())
                check("a fresh process restores the user's original MIDI selection", options::Options.MusicBank.V == 0);
        }
        else if (strcmp(scoreTest,"write")==0)
        {
            // Keep this isolated two-process fixture repeatable on a reused QA directory.
            high_score::erase_records(false);
            high_score::erase_records(true);
            freshBall();
            pb::MainTable->AddScore(246850);
            pb::end_game();
            auto pending = high_score::pending();
            check("completed classic run committed before opening the name editor", pending && high_score::highscore_table[0].Score==246850);
            capture("",drawUi,false); capture("",drawUi,false);
            ImGui::GetIO().AddInputCharactersUTF8("Орион");
            capture(prefix+"record.bmp",drawUi,false);
            inputChecks::key(SDLK_RETURN,true);
            capture("",drawUi,false);
            inputChecks::key(SDLK_RETURN,false);
            capture("",drawUi,false);
            check("pilot name submitted with Enter in the actual record panel", !high_score::pending() &&
                  strcmp(high_score::highscore_table[0].Name,"Орион")==0);
            if (GameMenu::IsOpen()) {GameMenu::Toggle(); if (GameMenu::IsOpen()) GameMenu::Toggle();}
            const auto window = winmain::MainWindow;
            const auto renderer = winmain::Renderer;
            options::Options.FairRules = true;
            winmain::new_game();
            check("new mode starts in the same window and renderer", pb::FairMode && winmain::MainWindow==window && winmain::Renderer==renderer);
            freshBall();
            pb::MainTable->AddScore(813700);
            pb::MainTable->Message(MessageCode::GameOver,0);
            const bool awaitingGameOver = pb::MainTable->EndGameTimeoutTimer != 0;
            SDL_Event closeGame{SDL_QUIT};
            winmain::event_handler(&closeGame);
            check("closing during the native game-over delay commits the meditative result with a default name", awaitingGameOver && high_score::pending() &&
                  high_score::highscore_table[0].Score==813700);
        }
        else
        {

            high_score_struct classic[5], meditative[5];
            high_score::view(false,classic); high_score::view(true,meditative);
            check("fresh process reloads the classic score and UTF-8 name",classic[0].Score==246850 && !strcmp(classic[0].Name,"Орион"));
            check("fresh process reloads the other score even if the last name prompt was closed with the game",
                  meditative[0].Score==813700 && *meditative[0].Name);
            GameMenu::Scores();
            capture("",drawUi,false); capture(prefix+"scores-classic.bmp",drawUi,false);
            const auto panel = ImGui::FindWindowByName("##FlightMenu");
            const auto nav = ImGui::WindowRectRelToAbs(panel,panel->NavRectRel[ImGuiNavLayer_Main]);
            const auto firstTab = nav.GetCenter();
            const auto secondTab = ImVec2(firstTab.x+nav.GetWidth()+ImGui::GetStyle().ItemSpacing.x, firstTab.y);
            fprintf(report,"Tab centers %.1f / %.1f at y %.1f; navigation rectangle %.1f x %.1f.\n",
                    firstTab.x,secondTab.x,firstTab.y,nav.GetWidth(),nav.GetHeight());
            capture("",drawUi,false,false,&secondTab,false);
            capture("",drawUi,false,false,&secondTab,true);
            capture("",drawUi,false,false,&secondTab,false);
            const bool clickedMed = GameMenu::ViewingMeditativeScores();
            capture("",drawUi,false,false,&firstTab,false);
            capture("",drawUi,false,false,&firstTab,true);
            capture("",drawUi,false,false,&firstTab,false);
            check("mouse clicks select both visible tabs without changing game rules", clickedMed && !GameMenu::ViewingMeditativeScores() && !pb::FairMode);
            UsingSdlHint background(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
            inputChecks::VirtualPad dualsense(0x054c,0x0ce6,"Virtual DualSense");
            inputChecks::VirtualPad xbox(0x045e,0x02ea,"Virtual Xbox One");
            bool tabsWork = dualsense.joystick && xbox.joystick;
            if (tabsWork)
            {
                dualsense.button(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,true);
                dualsense.button(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,false);
                tabsWork = GameMenu::ViewingMeditativeScores() && !pb::FairMode;
                capture("",drawUi,false); capture(prefix+"scores-meditative.bmp",drawUi,false);
                xbox.button(SDL_CONTROLLER_BUTTON_LEFTSHOULDER,true);
                xbox.button(SDL_CONTROLLER_BUTTON_LEFTSHOULDER,false);
                tabsWork &= !GameMenu::ViewingMeditativeScores() && !pb::FairMode;
            }
            check("DualSense R1 and Xbox LB switch tabs without changing the game rules", tabsWork);
        }
        return fclose(report)==0 && passed;
    }
    check("new profiles enable table sounds and music, preferring Galaxy when available",
          options::Options.Sounds.DefaultValue && options::Options.Music.DefaultValue && options::Options.MusicBank.DefaultValue == midi::GalaxyBank);
    auto trace = fopenu((prefix + "trace.csv").c_str(), "wb");
    if (trace)
    {
        writeGameTrace(trace);
        const bool good = (ferror(trace) == 0);
        check("input / trajectory / score / lamp trace written", fclose(trace) == 0 && good);
    }
    else check("create trace.csv", false);

    pb::MainTable->Message(MessageCode::Reset,0);
    pb::replay_level(false);
    winmain::SetWindowSize(1200);
    step(20);
    auto intro = capture(prefix+"startup.bmp",drawUi,false);
    step(36);
    auto nextIntro = capture("",drawUi,false);
    check("native intro animates field pixels without an input event or menu", intro.saved && nextIntro.saved &&
          intro.boardHash!=nextIntro.boardHash && !GameMenu::IsOpen());
    check("shortcut legend visible below the instrument bezel before launch", intro.hintPixels>25);
    check("pink and violet printed outlines alternate across their full width", starStripChecks63::run(report,prefix));
    const auto introLanguage=options::Options.Language.V;
    inputChecks::tap(SDLK_F1);
    const bool gameHelp=GameMenu::IsHelpOpen() && winmain::single_step;
    GameMenu::SetLanguage("ru");
    capture("",drawUi,false); capture(prefix+"help-ru.bmp",drawUi,false);
    winmain::SetWindowSize(600);
    capture("",drawUi,false); capture(prefix+"help-ru-small.bmp",drawUi,false);
    GameMenu::SetLanguage("en");
    capture("",drawUi,false); capture(prefix+"help-en-small.bmp",drawUi,false);
    winmain::SetWindowSize(1200);
    GameMenu::SetLanguage(introLanguage.c_str());
    inputChecks::tap(SDLK_ESCAPE);
    check("Escape from F1 help resumes the prelaunch show immediately", gameHelp && !GameMenu::IsOpen() &&
          !winmain::ResumePending() && winmain::CanAdvanceGame());
    inputChecks::tap(SDLK_F3); inputChecks::tap(SDLK_F1); inputChecks::tap(SDLK_F1);
    check("closing F1 help restores a pre-existing F3 pause",winmain::single_step && !GameMenu::IsOpen());
    inputChecks::tap(SDLK_F3);
    inputChecks::finishResumeCountdown();
    capture("",drawUi,false);
    pb::mode_change(GameModes::GameOver);
    inputChecks::tap(SDLK_SPACE);
    check("Space starts a game from game over",pb::game_mode==GameModes::InGame);

    SDL_RendererInfo rendererInfo{};
    SDL_GetRendererInfo(winmain::Renderer, &rendererInfo);
    fprintf(report, "Renderer: %s; DAT: %s.\n", rendererInfo.name ? rendererInfo.name : "?", pb::DatFileName.c_str());
    if (mixOpened)
    {
        midi::music_play();
        const bool started = midi::play_track(MidiTracks::Track1, true);
        check("selected Space Cadet theme accepted for playback and mixer reports playing",
              started && Mix_PlayingMusic() && midi::get_active_track() == MidiTracks::Track1);
        auto wave = Sound::LoadWaveFile(pb::make_path_name("SOUND1.WAV"));
        int channel = wave ? Mix_PlayChannel(-1, wave, 0) : -1;
        if (channel < 0 && wave)
        {
            Mix_HaltChannel(0);
            channel = Mix_PlayChannel(0, wave, 0);
        }
        check("original SOUND1.WAV decoded and playing on a real mixer channel",
              wave && wave->alen > 0 && channel >= 0 && Mix_Playing(channel));
        if (channel >= 0) Mix_HaltChannel(channel);
        Sound::FreeSound(wave);
    }
    else fprintf(report, "SKIP  audio device unavailable or disabled; playback unverified\n");
    freshBall();
    auto ball = pb::MainTable->BallList.front();
    // The new ball initially rolls and bounces down the shooter lane. An early
    // release can miss the ball during the stock 25 ms plunger strike window.
    step(360);
    check("a fed ball gets the launch light rhythm",starStripChecks63::deployment(report,prefix,true));
    check("cabinet displays and left-aligned shortcut legend in English and Russian across window sizes",
          matrixChecks61::awaiting(report,prefix,[&](const std::string& f,bool hdr){return capture(f,drawUi,hdr);}));
    const auto startY = ball->Position.Y;
    GameMenu::SetLanguage("en");
    capture(prefix+"awaiting-en.bmp",drawUi,false);
    GameMenu::SetLanguage("ru");
    capture(prefix+"awaiting-ru.bmp",drawUi,false);
    GameMenu::SetLanguage(introLanguage.c_str());
    const auto launchKey = options::Options.Key[static_cast<int>(GameBindings::Plunger)].Inputs[0];
    inputChecks::key(launchKey.Value,true);
    step(150);
    inputChecks::key(launchKey.Value,false);
    // Wait for the stock launcher to put the ball in the visible main playfield.
    bool travelled = false;
    bool struck = false;
    for (int i = 0; i < 1500; ++i)
    {
        step(1);
        if (!struck && ball->ActiveFlag && ball->Speed > 18.f)
        {
            struck = true;
            check("launch cue is off on the first fast tick after the plunger strikes",
                  starStripChecks63::deployment(report,prefix,false,"strike"));
        }
        const auto& rect = ball->RenderSprite->BmpRect;
        if (ball->ActiveFlag && ball->RenderSprite->Bmp && pb::MainTable->CurScore > 0 &&
            rect.XPosition > 55 && rect.XPosition < 265 && rect.YPosition > 100 &&
            rect.YPosition < 350 && std::abs(ball->Position.Y - startY) > ball->Radius * 3)
        {
            travelled = true;
            break;
        }
    }
    check("stock plunger launched the ball into the main playfield", travelled);
    check("launch impulse was observed",struck);
    check("deployment lights retire when the ball clears the launch lane",starStripChecks63::deployment(report,prefix,false));
    auto afterLaunch=capture("",drawUi,false);
    check("shortcut legend remains on the bezel strip during play", travelled && afterLaunch.hintPixels>25 &&
          afterLaunch.hintPixels==intro.hintPixels);
    fullscrn::set_screen_mode(0);
    winmain::SetWindowSize(600);
    int w1 = 0, h1 = 0;
    SDL_GetWindowSize(winmain::MainWindow, &w1, &h1);
    winmain::SetWindowSize(1200);
    int w2 = 0, h2 = 0;
    SDL_GetWindowSize(winmain::MainWindow, &w2, &h2);
    fprintf(report, "600 and 1200 window presets produced %d x %d and %d x %d client pixels.\n", w1, h1, w2, h2);
    check("two distinct resizable windowed presets", w2 > w1 && h2 > h1 &&
          (SDL_GetWindowFlags(winmain::MainWindow) & SDL_WINDOW_FULLSCREEN) == 0);
    auto originalGraphics = render::EnhancedGraphics;
    render::EnhancedGraphics = false;
    capture("", drawUi, false); // first ImGui frame establishes the menu height
    auto classic = capture(prefix + "classic.bmp", drawUi, false);
    render::EnhancedGraphics = true;
    auto hd = capture(prefix + "hd.bmp", drawUi, false);
    fprintf(report, "Same-state captures %d x %d, board hashes %08x / %08x. HD textures: %d, luminous regions: %zu.\n",
            hd.width, hd.height, classic.boardHash, hd.boardHash, render::HdAssetCount, render::EmissiveRegions.size());
    check("original-size scene and HD capture both draw a nonempty field",
          classic.saved && hd.saved && classic.width == hd.width && classic.height == hd.height &&
          classic.litPixels > 1500 && hd.litPixels > 1500);
    check("318 original DAT texture groups loaded and classic/HD field pixels differ",
          render::HdAssetCount == 318 && classic.boardHash != hd.boardHash);
    const auto priorPos = ball->Position;
    step(16);
    auto moving = capture(prefix + "hd-motion.bmp", drawUi, true);
    const bool moved = priorPos.X != ball->Position.X || priorPos.Y != ball->Position.Y;
    check("subsequent HD frame follows the moving ball and changes field pixels",
          moving.saved && moved && moving.boardHash != hd.boardHash);
    check("live lights registered for emissive rendering", !render::EmissiveRegions.empty());
    const bool nativeHdr = HdrOutput::Active();
    if (nativeHdr)
    {
        float peak = HdrOutput::LastPeak();
        fprintf(report, "DXGI HDR active. Measured FP16 peak %.3f scRGB (%.1f nits).\n", peak, peak * 80);
        check("measured HDR highlights above SDR diffuse white", peak > 2.0f);
        check("in-play message and score matrices share HDR diode optics",matrixChecks61::compare(report));
        const char* labels[]={"info","mission","score","ball","player"};
        for (unsigned i=0;i<5;++i)
        {
            auto m=HdrOutput::LastMatrix(i);
            fprintf(report,"Matrix %s: brightest %.1f, darkest %.3f nits (Rec.709 luminance in output FP16).\n",
                    labels[i],m.brightest,m.darkest);
        }
    }
    else
    {
        fprintf(report, "SKIP  Physical HDR presentation: %s. Screenshots are SDR.\n", HdrOutput::Status());
        if (rendererInfo.name && !strcmp(rendererInfo.name, "direct3d11"))
        {
            capture("", drawUi, true, true);
            fprintf(report, "Diagnostic FP16 swapchain on SDR output: %s; peak %.3f scRGB (%.1f nits encoded).\n",
                    HdrOutput::Status(), HdrOutput::LastPeak(), HdrOutput::LastPeak() * 80);
            check("diagnostic D3D11 FP16 backbuffer readback exceeds diffuse white",
                  HdrOutput::Active() && HdrOutput::LastPeak() > 2.0f);
        }
    }
    HdrOutput::Close();
    const std::string initialLanguage=options::Options.Language.V;
    GameMenu::SetLanguage("en");
    auto english=capture(prefix+"game-en.bmp",drawUi,false);
    const auto& ratios=english.displayGreenOverBlue;
    fprintf(report,"Blue cabinet palette, integrated green/blue: score %.3f, status %.3f, mission %.3f, ball %.3f, player %.3f.\n",
            ratios[0],ratios[1],ratios[2],ratios[3],ratios[4]);
    check("score keeps the reference cyan and violet palette",std::abs(ratios[0]-.57f)<.055f);
    const char* panels[]={"score","status","mission","ball","player"};
    for (int i : {1,2,3,4})
        check((std::string(panels[i])+" LEDs match the blue numeric display").c_str(),
              ratios[i]>.40f && std::abs(ratios[i]-ratios[0])<.055f);
    GameMenu::SetLanguage("ru");
    auto russian=capture(prefix+"game-ru.bmp",drawUi,false);
    check("Russian and English captures at the same simulation tick",
          english.saved && russian.saved && english.boardHash==russian.boardHash);
    GameMenu::SetLanguage(initialLanguage.c_str());
    inputChecks::tap(SDLK_ESCAPE);
    check("Escape opens menu and pauses simulation", GameMenu::IsOpen() && winmain::single_step);
    capture("", drawUi, false);
    auto menu = capture(prefix + "menu.bmp", drawUi, false);
    check("cabinet menu rendered over game", menu.saved && menu.boardHash != moving.boardHash);
    for (const auto confirm : {SDLK_RETURN, SDLK_KP_ENTER, SDLK_SPACE})
    {
        // From Resume, navigate past the rule picker, Settings and Controls.
        capture("",drawUi,false);
        capture("",drawUi,false);
        for (int i=0;i<(pb::FullTiltMode?3:4);++i)
        {
            inputChecks::key(SDLK_DOWN,true);
            capture("",drawUi,false);
            inputChecks::key(SDLK_DOWN,false);
            capture("",drawUi,false);
        }
        inputChecks::key(confirm,true);
        capture("",drawUi,false);
        inputChecks::key(confirm,false);
        capture("",drawUi,false);
        const bool scoresOpen=GameMenu::ScoreShoulder(SDL_CONTROLLER_BUTTON_LEFTSHOULDER,false);
        const std::string description=std::string(SDL_GetKeyName(confirm))+" opens the score page after arrow navigation";
        check(description.c_str(),scoresOpen);
        if (scoresOpen) inputChecks::tap(SDLK_ESCAPE);
    }
    GameMenu::Controls();
    capture("", drawUi, false);
    auto controls = capture(prefix + "controls.bmp", drawUi, false);
    check("controls page reached and rendered", controls.saved && GameMenu::IsOpen());
    inputChecks::tap(SDLK_ESCAPE);
    check("Escape returns from controls to home", GameMenu::IsOpen() && winmain::single_step);
    inputChecks::tap(SDLK_ESCAPE);
    check("Escape from home starts the return countdown", !GameMenu::IsOpen() && winmain::ResumeStage()==3 && !winmain::CanAdvanceGame());
    inputChecks::finishResumeCountdown();
    capture("", drawUi, false); // update ImGui capture flags after dismissing menu
    inputChecks::tap(SDLK_F3);
    const bool paused = winmain::single_step;
    inputChecks::tap(SDLK_F3);
    check("F3 pauses and starts the return countdown", paused && winmain::ResumeStage()==3 && !winmain::CanAdvanceGame());
    inputChecks::finishResumeCountdown();
    // Hidden SDL windows accept fullscreen flags but keep their windowed
    // framebuffer. Physical placement requires -showtest on a real desktop.
    const bool shown = (SDL_GetWindowFlags(winmain::MainWindow) & SDL_WINDOW_SHOWN)!=0;
    inputChecks::tap(SDLK_F4);
    const bool fullscreen = (SDL_GetWindowFlags(winmain::MainWindow) & SDL_WINDOW_FULLSCREEN) != 0;
    const auto fullscreenLanguage=options::Options.Language.V;
    for (const char* locale : {"ru","en"}) {
        GameMenu::SetLanguage(locale);
        const auto shot=capture(prefix+"shortcuts-fullscreen-"+locale+".bmp",drawUi,false);
        check((std::string("fullscreen shortcut legend fits the metal bezel in ")+locale).c_str(),
              fullscreen && shot.saved && shot.hintsAligned);
    }
    GameMenu::SetLanguage(fullscreenLanguage.c_str());
    if (nativeHdr && shown)
    {
        auto full = capture("", drawUi, true);
        SDL_DisplayMode desktop{};
        check("fullscreen framebuffer matches the active display",
              SDL_GetDesktopDisplayMode(SDL_GetWindowDisplayIndex(winmain::MainWindow),&desktop)==0 &&
              full.width==desktop.w && full.height==desktop.h);
        fprintf(report, "HDR fullscreen %d x %d, peak %.1f encoded nits.\n", full.width,full.height,HdrOutput::LastPeak()*80);
        check("native fullscreen HDR", fullscreen && HdrOutput::Active() && HdrOutput::LastPeak()>2.0f);
        check("fullscreen cabinet letters and digits share HDR diode optics",matrixChecks61::compare(report));
    }
    else if (nativeHdr)
        fprintf(report,"SKIP  Physical fullscreen HDR requires -verify -showtest.\n");
    inputChecks::tap(SDLK_F4);
    check("F4 toggles fullscreen and returns to windowed", fullscreen &&
          (SDL_GetWindowFlags(winmain::MainWindow) & SDL_WINDOW_FULLSCREEN) == 0);
    check("first frames after changing size fill the canvas at the original aspect ratio",
          maximizeChecks631::checkFrameSize(report,prefix));
#ifdef _WIN32
    if (shown && strcmp(SDL_GetCurrentVideoDriver(),"windows")==0)
        check("Windows maximize fills the monitor and F4 restores the previous window",maximizeChecks631::run(report));
    else if (!shown)
        fprintf(report,"SKIP  Native Windows maximize requires -verify -showtest.\n");
#endif
    auto doubleClick=[&](bool poster) {
        fullscrn::window_size_changed();
        auto r=render::DestinationRect;
        SDL_Event event{};
        event.type=SDL_MOUSEBUTTONDOWN; event.button.button=SDL_BUTTON_LEFT; event.button.clicks=2;
        event.button.x=int((r.x+r.w*(poster?.84f:.28f))/ImGui::GetIO().DisplayFramebufferScale.x);
        event.button.y=int((r.y+r.h*.2f)/ImGui::GetIO().DisplayFramebufferScale.y);
        winmain::event_handler(&event);
        event.type=SDL_MOUSEBUTTONUP;
        winmain::event_handler(&event);
    };
    doubleClick(false);
    const bool playfieldWindowed=!options::Options.FullScreen;
    doubleClick(true);
    const bool posterFullscreen=SDL_GetWindowFlags(winmain::MainWindow)&SDL_WINDOW_FULLSCREEN;
    doubleClick(true);
    check("backglass double-click toggles fullscreen and playfield double-click stays available for flippers",
          playfieldWindowed && posterFullscreen && !options::Options.FullScreen);
    winmain::SetWindowSize(0);
    int initialWidth, initialHeight;
    SDL_GetWindowSize(winmain::MainWindow, &initialWidth, &initialHeight);
    auto sizes = winmain::WindowSizes();
    winmain::SetWindowSize(sizes.front());
    auto next = std::next(sizes.begin());
    bool cycleWorks = true;
    for (; next != sizes.end(); ++next)
    {
        inputChecks::tap(SDLK_F7);
        int width, height;
        SDL_GetWindowSize(winmain::MainWindow, &width, &height);
        fprintf(report, "F7 preset %d x %d\n", width, height);
        cycleWorks &= width == *next && !(SDL_GetWindowFlags(winmain::MainWindow) & SDL_WINDOW_FULLSCREEN);
    }
    inputChecks::tap(SDLK_F7);
    const bool cycleFullscreen = SDL_GetWindowFlags(winmain::MainWindow) & SDL_WINDOW_FULLSCREEN;
    inputChecks::tap(SDLK_F7);
    int returnedWidth, returnedHeight;
    SDL_GetWindowSize(winmain::MainWindow, &returnedWidth, &returnedHeight);
    fprintf(report, "Adaptive preset %d x %d, returned %d x %d\n",
            initialWidth, initialHeight, returnedWidth, returnedHeight);
    check("F7 passes through larger half-step presets and fullscreen then returns to the adaptive size",
          cycleWorks && cycleFullscreen && !(SDL_GetWindowFlags(winmain::MainWindow) & SDL_WINDOW_FULLSCREEN) &&
          returnedWidth == initialWidth && returnedHeight == initialHeight);
    if (nativeHdr)
    {
        auto windowed = capture("", drawUi, true);
        fprintf(report, "HDR restored window %d x %d, peak %.1f encoded nits.\n", windowed.width,windowed.height,HdrOutput::LastPeak()*80);
        check("native windowed HDR after fullscreen", HdrOutput::Active() && HdrOutput::LastPeak()>2.0f);
        auto m=HdrOutput::LastMatrix(1);
        fprintf(report,"Windowed mission panel at adaptive size: LEDs %.1f nits, unlit %.3f nits.\n",m.brightest,m.darkest);
        check("mission matrix retains emissive headroom at the default window size",m.brightest>160.f && m.darkest<2.f);
        HdrOutput::Present(winmain::MainWindow,winmain::Renderer,false);
        check("in-game HDR switch releases scRGB output", !HdrOutput::Active());
        capture("", drawUi, true);
        check("re-enabling HDR restores emissive headroom", HdrOutput::Active() && HdrOutput::LastPeak()>2.0f);
        HdrOutput::Close();
    }
    freshBall();
    check("keyboard, mouse and standardized game controller input", inputChecks::run(report));
    freshBall();
    render::EnhancedGraphics = true;
    check("native sling collision, three live discharges, timer extinction and lit star bumper",
          visualChecks::run(report, prefix));
    check("independent nebulae, electrical discharge and field pulses",effectsChecks4::run(report,prefix));
    check("local light travels inside the breathing dome",domeVeinChecks632::run(report,prefix));
    check("slow surface rotation on the poster globe and isolated star flares",planetChecks61::run(report,prefix));
    freshBall();
    check("raised guides occlude live and unlit field inserts",insertChecks4::run(report,prefix));
    if (nativeHdr)
    {
        check("FP16 lens emission is occluded at the raised left return bracket",insertChecks4::runHdr(report));
        check("FP16 violet outlane insert sits clear of the red guide",insertChecks4::runHdr(report,true));
        check("FP16 light travels along the dye in the central glass",domeVeinChecks632::hdr(report));
    }
    else
        fprintf(report,"SKIP  FP16 insert occlusion requires active Windows HDR.\n");
    freshBall();
    check("palette and HD views of all direction arrows and the red ramp insert",fieldArtChecks5::run(report,prefix));
    freshBall();
    check("all eleven native lane detectors and their registered artwork",detectorChecks6::run(report,prefix));
    freshBall();
    check("plunger travel, three drop-target banks and two spinner axles", cabinetArtChecks::run(report,prefix));
    freshBall();
    check("HD spring interpolation through native controls and eight original poses",springChecks61::run(report,prefix));
    freshBall();
    render::EnhancedGraphics = true;
    check("five additional metal receivers and surrounding print",metalChecks4::run(report,prefix));
    render::EnhancedGraphics = originalGraphics;
    check("table scoring, lamps, wormholes and missions", verifyTableRules(report));
    pb::MainTable->Message(MessageCode::Reset, 0);
    pb::replay_level(false);
    check("mode-specific physics, outlanes and tilt", verifyFairMechanics(report));
    auto info=pb::InfoTextBox, mission=pb::MissTextBox;
    info->Clear(); mission->Clear();
    info->Display(CabinetText(Msg::STRING111,1234567),8.f);
    info->Display(CabinetText(Msg::STRING195,7654321),3.f);
    mission->Display(CabinetText(Msg::STRING207,Msg::STRING161),-1.f);
    auto first=info->CurrentMessage;
    auto queued=first->NextMessage;
    auto objective=mission->CurrentMessage;
    const int timer=info->Timer, end=first->EndTicks, score=pb::MainTable->CurScore, tick=pb::time_ticks;
    GameMenu::SetLanguage("ru");
    const std::string russianInfo=first->Text,russianTask=objective->Text,russianNext=queued->Text;
    GameMenu::SetLanguage("en");
    check("switching language preserves running timers, objectives, points and queued numeric arguments",
          first==info->CurrentMessage && first->NextMessage==queued && timer==info->Timer && end==first->EndTicks &&
          tick==pb::time_ticks && score==pb::MainTable->CurScore && russianInfo!=first->Text &&
          russianTask!=objective->Text && russianNext!=queued->Text && strstr(first->Text,"1234567") && strstr(queued->Text,"7654321"));
    GameMenu::SetLanguage("ru");
    check("switching back restores both messages and the waiting queue",russianInfo==first->Text &&
          russianTask==objective->Text && russianNext==queued->Text && options::GetSetting("Language","")=="ru");
    if (nativeHdr)
    {
        if (shown) fullscrn::set_screen_mode(1);
        capture("",drawUi,true);
        bool readable=true;
        for (unsigned i=0;i<2;++i)
        {
            auto matrix=HdrOutput::LastMatrix(i);
            fprintf(report,"%s HDR %s panel: LEDs %.1f nits, unlit %.3f nits (Rec.709 Y).\n",
                    shown?"Fullscreen":"Windowed",i?"mission":"information",matrix.brightest,matrix.darkest);
            readable &= matrix.brightest>160.f && matrix.darkest<2.f;
        }
        check("both independent dynamic matrix panels exceed 160 nit reference white and keep black between LEDs",readable);
        if (shown) fullscrn::set_screen_mode(0);
    }
    fullscrn::set_screen_mode(1);
    const auto originalMode = pb::FairMode;
    auto gameWindow = winmain::MainWindow;
    auto gameRenderer = winmain::Renderer;
    const Uint32 windowID = SDL_GetWindowID(gameWindow);
    bool stableScreen = true;
    for (bool mode : {originalMode, !originalMode, originalMode})
    {
        options::Options.FairRules = mode;
        inputChecks::tap(SDLK_F2);
        capture("", drawUi, nativeHdr);
        stableScreen &= pb::FairMode==mode && pb::game_mode==GameModes::InGame && !GameMenu::IsOpen() &&
                        winmain::MainWindow==gameWindow && winmain::Renderer==gameRenderer &&
                        SDL_GetWindowID(gameWindow)==windowID && (SDL_GetWindowFlags(gameWindow)&SDL_WINDOW_FULLSCREEN) &&
                        (!nativeHdr || HdrOutput::Active());
    }
    check("F2 and both rule changes keep the original fullscreen window, renderer and HDR output",stableScreen);
    fullscrn::set_screen_mode(0);
    pb::MainTable->Message(MessageCode::Reset,0);
    winmain::new_game();
    int introFrames = 0;
    while (introFrames < 1800 && (pb::MainTable->LightShowTimer || !pb::MainTable->BallList.front()->ActiveFlag))
    {
        step(1);
        ++introFrames;
    }
    check("intro completes and feeds the first playable ball automatically", introFrames>0 && introFrames<1800 &&
          !GameMenu::IsOpen() && !winmain::single_step && pb::MainTable->BallCount==pb::MainTable->MaxBallCount);
    inputChecks::windowEvent(SDL_WINDOWEVENT_FOCUS_LOST);
    const bool frozenBeforeLaunch = !winmain::CanAdvanceGame();
    inputChecks::windowEvent(SDL_WINDOWEVENT_FOCUS_GAINED);
    check("refocusing before deployment resumes immediately", frozenBeforeLaunch &&
          winmain::CanAdvanceGame() && !winmain::ResumePending());
    // The just-fed ball has to roll to the spring. An immediate analog
    // release arms the stock mechanism but its strike window expires empty.
    auto spring = pb::MainTable->Plunger;
    const bool pulled = spring->SetAnalogPull(.4f);
    spring->ReleaseAnalog();
    step(5);
    inputChecks::tap(SDLK_F3);
    inputChecks::tap(SDLK_SPACE);
    check("a missed plunger stroke permits immediate F3/Space resume", pulled &&
          spring->Threshold > 1e8f && !control::HasDeployedBall() &&
          winmain::CanAdvanceGame() && !winmain::ResumePending());
    step(480); // Allow the fed ball to settle against the spring, as in the independent launch tests.
    for (int attempt=0; attempt<12 && !control::HasDeployedBall(); ++attempt)
    {
        spring->SetAnalogPull(.9f);
        spring->ReleaseAnalog();
        step(7);
    }
    check("countdown fixture has a ball actually struck by the spring",control::HasDeployedBall());
    check("focus, pause, inputs and bilingual countdown on a moving ball",
          resumeChecks61::run(report, prefix, [&](const std::string& name){ return capture(name, drawUi, false); }));
    check("one localized cue outside the visible ball in HD and classic rendering",resumeBallChecks62::run(report,prefix));
    check("fixed LED lattice, page timing and bilingual message layout",
          matrixLayoutChecks62::run(report,prefix,[&](const std::string& file){return capture(file,drawUi,false).saved;}));
    check("spinner blades settle visibly after the last native turn",spinnerRestChecks62::run(report,prefix));
    freshBall();
    step(360);
    inputChecks::key(launchKey.Value,true);
    step(150);
    inputChecks::key(launchKey.Value,false);
    step(12);
    check("paused cabinet art advances while the ball, score and game timers stay frozen",pausedArtChecks63::run(report,prefix));
    check("launch cue returns for a weak shot and for a saved ball in an existing mission",
          starStripChecks63::replayAndWeakLaunch(report,prefix));
    check("time remaining after impact and mirrored flipper subdivision",physicsStepChecks70::run(report));
    check("solid sphere spin, contact friction and moving steel grain",ballSpinChecks70::run(report,prefix));
    GameMenu::SetLanguage(initialLanguage.c_str());
    fprintf(report, "\n%s\n", passed ? "PASS" : "FAIL");
    return fclose(report) == 0 && passed;
}
