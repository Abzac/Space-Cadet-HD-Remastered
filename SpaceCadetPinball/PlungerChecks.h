#pragma once

#include "InputChecks.h"

inline bool checkManualPlunger(FILE* out)
{
    auto table=pb::MainTable;
    auto spring=table->Plunger;
    auto ball=table->BallList.front();
    auto advance=[](int ticks, int hz) { for (int i=0;i<ticks;++i) pb::frame(1000.f/hz); };
    auto start=[&](bool keepSpace) {
        std::srand(71903);
        table->Message(MessageCode::Reset,0);
        pb::replay_level(false);
        inputChecks::key(SDLK_SPACE,true);
        if (!keepSpace) inputChecks::key(SDLK_SPACE,false);
    };
    bool ok=true;
    // Both phases of the small resting bounce, with an ordinary pull and a
    // pull held since the first press of Space during the opening light show.
    for (int hz : {60,120,240,360}) {
        fprintf(out,"Checking ordinary and preloaded strokes at %d Hz.\n",hz);
        fflush(out);
        for (bool early : {false,true}) {
            for (int phase : {0,1}) {
                start(early);
                advance(hz*5+phase,hz);
                if (!early) {
                    inputChecks::key(SDLK_SPACE,true);
                    advance(hz/2,hz);
                }
                const float charge=spring->Boost;
                const bool seated=ball->ActiveFlag && ball->AwaitingPlungerStrike && !ball->PendingPlungerLanding;
                inputChecks::key(SDLK_SPACE,false);
                const bool full=seated && charge>0 && !ball->AwaitingPlungerStrike &&
                    ball->Direction.Y<0.f && ball->Speed>=charge*.99f && ball->Speed<=charge*1.11f+.8f;
                if (!full) fprintf(out,"Resting stroke failed at %d Hz, early %d, phase %d, charge %.2f, speed %.3f, waiting %d.\n",
                    hz,early,phase,charge,ball->Speed,ball->AwaitingPlungerStrike);
                ok &= full;
            }
        }
    }
    constexpr int hz=200;
    // Locate the actual contact on the table at 5 ms resolution, then replay
    // the same drop with releases spaced across the native striker window.
    start(false);
    int landing=0;
    while (landing<600 && !(ball->ActiveFlag && !ball->PendingPlungerLanding)) {
        advance(1,hz);
        ++landing;
    }
    ok &= landing>30 && landing<600 && ball->AwaitingPlungerStrike;
    for (int lead : {8,3,1}) {
        start(false);
        spring->SetAnalogPull(.60f);
        advance(landing-lead,hz);
        const bool falling=ball->ActiveFlag && ball->PendingPlungerLanding;
        const float incoming=ball->Speed;
        spring->ReleaseAnalog();
        const bool air=ball->PendingPlungerLanding && ball->Speed==incoming;
        advance(lead,hz);
        const float speed=ball->Speed;
        const bool fired=!ball->AwaitingPlungerStrike;
        const bool correct=lead==8 ? (!fired && speed<10.f) :
            (fired && (lead==3 ? speed>20.f && speed<49.f : speed>49.f && speed<75.f));
        fprintf(out,"Fed ball, release %d ticks before contact at %d Hz: incoming %.2f, outgoing %.2f, launched %d.\n",
            lead,hz,incoming,speed,fired);
        ok &= falling && air && correct;
    }
    auto weakLaunch=[&]() {
        start(false);
        advance(hz*4,hz);
        spring->SetAnalogPull(.05f);
        spring->ReleaseAnalog();
        return !ball->AwaitingPlungerStrike;
    };
    ok &= weakLaunch();
    int back=0;
    while (!ball->AwaitingPlungerStrike && back<600) { advance(1,hz); ++back; }
    ok &= back>12 && back<600;
    for (int lead : {8,2}) {
        ok &= weakLaunch();
        advance(4,hz);
        spring->SetAnalogPull(.65f);
        advance(back-4-lead,hz);
        const float incoming=ball->Speed;
        spring->ReleaseAnalog();
        ok &= !ball->AwaitingPlungerStrike && ball->Speed==incoming;
        advance(lead,hz);
        fprintf(out,"Returning weak shot, second stroke %d ticks before contact: incoming %.2f, outgoing %.2f, waiting %d.\n",
            lead,incoming,ball->Speed,ball->AwaitingPlungerStrike);
        ok &= lead==8 ? ball->AwaitingPlungerStrike : (!ball->AwaitingPlungerStrike && ball->Direction.Y<0 && ball->Speed>32.f);
    }
    // Keep a second digital pull held through the landing, then release on
    // the shelf. The first shot's release timer must not clear the new pull.
    ok &= weakLaunch();
    advance(4,hz);
    inputChecks::key(SDLK_SPACE,true);
    advance(back+hz,hz);
    const float secondCharge=spring->Boost;
    const bool reseated=ball->AwaitingPlungerStrike && secondCharge>0.f;
    inputChecks::key(SDLK_SPACE,false);
    ok &= reseated && !ball->AwaitingPlungerStrike && ball->Direction.Y<0.f && ball->Speed>=secondCharge*.99f;
    // Exercise both chute exits by shooting actual balls with the same seed.
    auto lights=table->find_component("skill_shot_lights");
    if (!lights) return false;
    bool skillAward=false, upperExit=false;
    for (float pull : {.21f,1.f}) {
        start(false);
        advance(hz*4,hz);
        spring->SetAnalogPull(pull);
        spring->ReleaseAnalog();
        int peak=0;
        for (int tick=0;tick<4*hz;++tick) {
            advance(1,hz);
            const int count=lights->Message(MessageCode::TLightGroupGetOnCount,0);
            peak=std::max(peak,count);
            if (table->CurScore || !count || ball->AwaitingPlungerStrike) {
                if (table->CurScore==75000 && peak==3) skillAward=true;
                if (pull==1.f && peak==6 && !count && table->CurScore==0) upperExit=true;
                break;
            }
        }
        fprintf(out,"Chute at %.0f%% pull: %d steady lights reached, first score %d.\n",100.f*pull,peak,table->CurScore);
    }
    ok &= skillAward && upperExit;
    return ok;
}
