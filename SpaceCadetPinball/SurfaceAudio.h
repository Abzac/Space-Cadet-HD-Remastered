#pragma once
#include "options.h"

class TBall;
class TCollisionComponent;

namespace SurfaceAudio
{
enum class Material { Board, Post, Rail, Rubber };
void Init();
void Close();
Mix_Chunk* BumperSound();
Mix_Chunk* RailSound();
float ImpactGain(float speed, bool layered);
void PlungerLanding(TBall& ball, float normalSpeed);
}

namespace TableContact
{
void Impact(SurfaceAudio::Material material, TBall& ball, const TCollisionComponent* part, float speed,
            bool layered=false, options::Pulse pulse=options::Pulse::Surface);
}
