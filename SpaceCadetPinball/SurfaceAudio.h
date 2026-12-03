#pragma once

class TBall;
class TCollisionComponent;

namespace SurfaceAudio
{
enum class Material { Board, Post, Rail, Rubber };
void Init();
void Close();
Mix_Chunk* BumperSound();
void Impact(Material material, TBall& ball, const TCollisionComponent* part, float speed);
}
