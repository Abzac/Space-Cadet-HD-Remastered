#include "pch.h"
#include "TWall.h"


#include "control.h"
#include "HdRenderer.h"
#include "SurfaceAudio.h"
#include "TBall.h"
#include "render.h"
#include "timer.h"

TWall::TWall(TPinballTable* table, int groupIndex) : TCollisionComponent(table, groupIndex, true)
{
	if (RenderSprite)
		SpriteSet(-1);
}

int TWall::Message(MessageCode code, float value)
{
	if (code == MessageCode::Reset && Timer)
	{
		timer::kill(Timer);
		TimerExpired(Timer, this);
	}
	return 0;
}

void TWall::Collision(TBall* ball, vector2* nextPosition, vector2* direction, float distance, TEdgeSegment* edge)
{
	const float incoming=-maths::DotProduct(ball->Direction,*direction)*ball->Speed;
	const bool fired=DefaultCollision(ball,nextPosition,direction);
	if (!HardHitSoundId && !SoftHitSoundId) {
		// In the Windows table these two rails feed the bats. The nineteen
		// circular wall records are posts; the remaining contours are fixed walls.
		auto material=SurfaceAudio::Material::Board;
		if (GroupIndex==329 || GroupIndex==330) material=SurfaceAudio::Material::Rail;
		else if (GroupIndex>=310 && GroupIndex<=328) material=SurfaceAudio::Material::Post;
		SurfaceAudio::Impact(material,*ball,this,incoming);
	}
	if (fired)
	{
		if (ListBitmap)
		{
			SpriteSet(0);
			if (RenderSprite) HdRenderer::WallContact(RenderSprite->Bmp);
			Timer = timer::set(0.1f, this, TimerExpired);
		}
		control::handler(MessageCode::ControlCollision, this);
	}
}

void TWall::TimerExpired(int timerId, void* caller)
{
	auto wall = static_cast<TWall*>(caller);
	wall->SpriteSet(-1);
	wall->Timer = 0;
	wall->MessageField = 0;
}
