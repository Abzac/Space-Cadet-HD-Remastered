#include "pch.h"
#include "TDrain.h"


#include "control.h"
#include "loader.h"
#include "TBall.h"
#include "TTableLayer.h"
#include "TEdgeManager.h"
#include "timer.h"
#include "TPinballTable.h"

TDrain::TDrain(TPinballTable* table, int groupIndex) : TCollisionComponent(table, groupIndex, true)
{
	Timer = 0;
	TimerTime = *loader::query_float_attribute(groupIndex, 0, 407);
}

int TDrain::Message(MessageCode code, float value)
{
	if (code == MessageCode::Reset)
	{
		if (Timer)
		{
			timer::kill(Timer);
			Timer = 0;
		}
		PinballTable->BallInDrainFlag = 0;
	}
	return 0;
}

void TDrain::Collision(TBall* ball, vector2* nextPosition, vector2* direction, float distance, TEdgeSegment* edge)
{
	const auto location=edge && nextPosition ? TTableLayer::edge_manager->NormalizeBox(*nextPosition) : ball->get_coordinates();
	VisualPosNormX=location.X;
	VisualPosNormY=location.Y;
	EntrySpeed=edge && direction ? std::abs(maths::DotProduct(ball->Direction,*direction))*ball->Speed : ball->Speed;
	if (edge) TableContact::Impact(SurfaceAudio::Material::Board,*ball,this,EntrySpeed,true);
	if (ball->ActiveFlag) options::Rumble(options::Pulse::Drain,1.f);
	ball->Disable();
	--PinballTable->MultiballCount;
	if (PinballTable->MultiballCount <= 0)
	{
		PinballTable->MultiballCount = 0;
		PinballTable->BallInDrainFlag = 1;
		Timer = timer::set(TimerTime, this, TimerCallback);
	}
	control::handler(MessageCode::ControlCollision, this);
}

void TDrain::TimerCallback(int timerId, void* caller)
{
	auto drain = static_cast<TDrain*>(caller);
	control::handler(MessageCode::ControlTimerExpired, drain);
}
