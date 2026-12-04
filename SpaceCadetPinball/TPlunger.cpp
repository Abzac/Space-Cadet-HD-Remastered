#include "pch.h"
#include "options.h"
#include "TPlunger.h"
#include "HdRenderer.h"


#include "control.h"
#include "loader.h"
#include "maths.h"
#include "midi.h"
#include "pb.h"
#include "render.h"
#include "TBall.h"
#include "TDemo.h"
#include "TLine.h"
#include "SurfaceAudio.h"
#include "timer.h"
#include "TPinballTable.h"

TPlunger::TPlunger(TPinballTable* table, int groupIndex) : TCollisionComponent(table, groupIndex, true)
{
	visualStruct visual{};

	loader::query_visual(groupIndex, 0, &visual);
	Boost = 0.0;
	PullbackTimer_ = 0;
	SoundIndexP1 = visual.SoundIndex4;
	SoundIndexP2 = visual.SoundIndex3;
	HardHitSoundId = visual.Kicker.HardHitSoundId;
	Threshold = 1000000000.0;

    // FT:MaxPullback = 50; 3DPB: MaxPullback = 100, PullbackIncrement is floored.
    if (pb::FullTiltMode)
    {
        MaxPullback = 50;
        PullbackIncrement = MaxPullback / (ListBitmap->size() * 8.0f);
    }
    else
    {
        MaxPullback = 100;
        PullbackIncrement = std::floor(MaxPullback / (ListBitmap->size() * 8.0f));
    }

	Elasticity = 0.5f;
	Smoothness = 0.5f;
	
	PullbackDelay = 0.025f;
	float* floatArr = loader::query_float_attribute(groupIndex, 0, 601);
	table->PlungerPosition = {floatArr[0], floatArr[1]};
	if (RenderSprite && groupIndex == 473 && HdRenderer::HasPlungerMotion())
		RenderSprite->HdPlunger = this;
}

void TPlunger::Collision(TBall* ball, vector2* nextPosition, vector2* direction, float distance, TEdgeSegment* edge)
{
	if (PinballTable->TiltLockFlag || SomeCounter > 0) 
	{
		auto boost = RandFloat() * MaxPullback * 0.1f + MaxPullback;
		maths::basic_collision(ball, nextPosition, direction, Elasticity, Smoothness, 0, boost);
		ball->AwaitingPlungerStrike = false;
		if (SomeCounter)
			SomeCounter--;
		ReleaseStroke(false);
	}
	else 
	{
		float charge = Boost;
		if (Threshold == 0.f && manualStrokeEndMs >= 0.0) {
			const double contactMs = pb::time_ticks + double(pb::time_ticks_remainder) + 1000.0 * ball->WallContactOffset;
			const float fraction = float((manualStrokeEndMs - contactMs) / (1000.0 * PullbackDelay));
			charge *= Clamp(fraction,0.f,1.f);
		}
		const float boost = RandFloat() * charge * 0.1f + charge;
		const float rebound = maths::basic_collision(ball, nextPosition, direction, Elasticity, Smoothness, Threshold, boost);
		// A missed release still leaves a ball to shoot. A weak shot can
		// return and physically land on the resting plunger for another try.
		const bool arriving = ball->PendingPlungerLanding || !ball->AwaitingPlungerStrike;
		ball->AwaitingPlungerStrike = !(rebound >= Threshold && boost > 0.f);
		if (arriving && ball->AwaitingPlungerStrike) {
			options::Rumble(options::Pulse::PlungerLanding, Clamp(rebound/12.f,.38f,1.f));
			SurfaceAudio::PlungerLanding(*ball,rebound);
		}
		else if (!ball->AwaitingPlungerStrike) {
			TableContact::Impact(SurfaceAudio::Material::Rail,*ball,this,boost*.25f,true,
			                     manualStrokeEndMs > 0.0 ? options::Pulse::Launch : options::Pulse::Rail);
			if (manualStrokeEndMs >= 0.0) manualStrokeEndMs=0.0;
		}
	}
	ball->PendingPlungerLanding=false;
}

void TPlunger::ReleaseStroke(bool manual)
{
	if (!PullbackStartedFlag || SomeCounter) return;
	PullbackStartedFlag=false;
	Threshold=0.f;
	if (PullbackTimer_) timer::kill(PullbackTimer_);
	PullbackTimer_=0;
	if (manual && Boost > 0.f && MaxPullback > 0.f)
		options::Rumble(options::Pulse::Plunger, std::max(.08f,Boost / MaxPullback));
	loader::play_sound(SoundIndexP2,this,"TPlunger3");
	SpriteSet(0);
	manualStrokeEndMs=manual ? pb::time_ticks+double(pb::time_ticks_remainder)+1000.0*PullbackDelay : -1.0;
	if (manual) StrikeRestingBall();
	// Timers truncate deadlines to integer milliseconds. The collision itself
	// uses the exact endpoint, even during the last fractional millisecond.
	timer::set(manual ? PullbackDelay+.001f : PullbackDelay,this,ReleasedTimer);
}

void TPlunger::StrikeRestingBall()
{
	for (auto ball : PinballTable->BallList) {
		if (!ball->ActiveFlag || !ball->AwaitingPlungerStrike || ball->PendingPlungerLanding ||
		    ball->CollisionComp || ball->Speed >= .8f) continue;
		// Gravity leaves a resting ball oscillating within solver tolerance
		// of the shelf. Resolve that contact now, with the full released charge.
		ray_type probe{};
		probe.Origin=ball->Position;
		probe.Direction={0.f,1.f};
		probe.MinDistance=.002f;
		probe.MaxDistance=std::max(.002f,.01f*ball->Radius);
		for (auto edge : EdgeList) {
			auto shelf=dynamic_cast<TLine*>(edge);
			if (!shelf || !(shelf->CollisionGroup & ball->CollisionMask)) continue;
			const float gap=shelf->FindCollisionDistance(probe);
			if (gap>probe.MaxDistance) continue;
			ball->WallContactOffset=0.f;
			shelf->EdgeCollision(ball,gap);
			return;
		}
	}
}

TLine* TPlunger::FindMovingFaceContact(const TBall& ball, float frameOffset, float& timeLimit) const
{
	if (manualStrokeEndMs <= 0.0 || Threshold != 0.f || Boost <= 0.f ||
	    !ball.AwaitingPlungerStrike || ball.PendingPlungerLanding) return nullptr;

	const double nowMs = pb::time_ticks + double(pb::time_ticks_remainder) + 1000.0 * frameOffset;
	const float left = float((manualStrokeEndMs - nowMs) * .001);
	if (left <= 0.f) return nullptr;

	// A served ball bounces up to about two thirds of its radius. Model the
	// short follow-through of the head above the fixed rest, only after the
	// ball has landed once. The initial drop still requires a shelf contact.
	const float reach = .85f * ball.Radius;
	const float headSpeed = std::min(2.f * Boost, reach / (.5f * PullbackDelay));
	const float headTravel = std::max(0.f, PullbackDelay - left) * headSpeed;
	const float sweepTime = std::min(left, (reach - headTravel) / headSpeed);
	if (sweepTime <= 0.f) return nullptr;

	TLine* hit = nullptr;
	for (auto edge : EdgeList)
	{
		auto shelf = dynamic_cast<TLine*>(edge);
		if (!shelf || !(shelf->CollisionGroup & ball.CollisionMask) ||
		    shelf->Line.PerpendicularC.Y >= 0.f) continue;

		// Sweep against the original finite face in its moving reference
		// frame. Keep the static wall's cached contact point intact.
		auto face = shelf->Line;
		const auto& normal = face.PerpendicularC;
		ray_type ray{};
		ray.Origin = {ball.Position.X - normal.X * headTravel, ball.Position.Y - normal.Y * headTravel};
		ray.Direction = {ball.Direction.X * ball.Speed - normal.X * headSpeed,
		                 ball.Direction.Y * ball.Speed - normal.Y * headSpeed};
		const float relativeSpeed = maths::normalize_2d(ray.Direction);
		if (relativeSpeed <= 0.f) continue;
		ray.MinDistance = .002f;
		ray.MaxDistance = relativeSpeed * std::min(sweepTime, timeLimit);
		const float distance = maths::ray_intersect_line(ray, face);
		if (distance <= ray.MaxDistance)
		{
			timeLimit = std::max(0.f, distance) / relativeSpeed;
			hit = shelf;
		}
	}
	return hit;
}

bool TPlunger::SetAnalogPull(float amount)
{
	if (SomeCounter || (!AnalogPull && PullbackStartedFlag)) return false;
	if (!AnalogPull)
	{
		AnalogPull=true;
		AnalogPeak=0;
		PullbackStartedFlag=true;
		Threshold=1000000000.f;
		timer::kill(ReleasedTimer);
		loader::play_sound(HardHitSoundId,this,"TPlunger1");
	}
	amount=std::max(0.f,std::min(1.f,amount));
	AnalogPeak=std::max(AnalogPeak,amount);
	Boost=MaxPullback*amount;
	SpriteSet(int(std::round(amount*(ListBitmap->size()-1))));
	return true;
}
void TPlunger::ReleaseAnalog()
{
	if (!AnalogPull) return;
	AnalogPull=false;
	Boost=MaxPullback*AnalogPeak;
	Message(MessageCode::PlungerInputReleased,0);
}
void TPlunger::CancelAnalog()
{
	if (!AnalogPull) return;
	CancelUserPull();
}
void TPlunger::CancelUserPull()
{
	if (!PullbackStartedFlag || SomeCounter) return;
	if (PullbackTimer_) timer::kill(PullbackTimer_);
	PullbackTimer_=0;
	AnalogPull=PullbackStartedFlag=false;
	AnalogPeak=Boost=0;
	Threshold=1000000000.f;
	SpriteSet(0);
}
int TPlunger::Message(MessageCode code, float value)
{
	if (AnalogPull)
	{
		if (code==MessageCode::PlungerInputPressed || code==MessageCode::PlungerInputReleased) return 0;
		if (code==MessageCode::Reset || code==MessageCode::LooseFocus || code==MessageCode::Pause ||
			code==MessageCode::SetTiltLock || code==MessageCode::PlayerChanged || code==MessageCode::PlungerLaunchBall ||
			code==MessageCode::PlungerRelaunchBall) CancelAnalog();
	}
	switch (code)
	{
	case MessageCode::PlungerInputPressed:
		if (!PullbackStartedFlag && (!pb::FullTiltMode || PinballTable->MultiballCount > 0 && !PinballTable->
			TiltLockFlag))
		{
			timer::kill(ReleasedTimer);
			PullbackStartedFlag = true;
			Boost = 0.0;
			Threshold = 1000000000.0;
			loader::play_sound(HardHitSoundId, this, "TPlunger1");
			PullbackTimer(0, this);
		}
		break;
	case MessageCode::PlungerFeedBall:
		{
			if (PinballTable->BallCountInRect(PinballTable->PlungerPosition, PinballTable->CollisionCompOffset * 1.2f))
			{
				timer::set(1.0f, this, BallFeedTimer);
			}
			else
			{
				auto ball = PinballTable->AddBall(PinballTable->PlungerPosition);
				assertm(ball, "Failure to create ball in plunger");
				PinballTable->MultiballCount++;
				ManualFeedPending = false;
				if (ball)
				{
					ball->AwaitingPlungerStrike = true;
					ball->PendingPlungerLanding = true;
					midi::FirstBallFed(feedVoice);
				}
				PinballTable->BallInDrainFlag = 0;
				pb::tilt_no_more();
			}
			break;
		}
	case MessageCode::PlungerStartFeedTimer:
		ManualFeedPending = timer::set(0.95999998f, this, BallFeedTimer) != 0;
		loader::play_sound(SoundIndexP1, this, "TPlunger2", &feedVoice);
		break;
	case MessageCode::PlungerLaunchBall:
		PullbackStartedFlag = true;
		Boost = MaxPullback;
		ReleaseStroke(false);
		break;
	case MessageCode::PlungerInputReleased:
		ReleaseStroke(!pb::FullTiltMode && !PinballTable->TiltLockFlag && !(PinballTable->Demo && PinballTable->Demo->ActiveFlag));
		break;
	case MessageCode::Resume:
	case MessageCode::LooseFocus:
		ReleaseStroke(false);
		break;
	case MessageCode::PlungerRelaunchBall:
		SomeCounter++;
		timer::set(value, this, BallFeedTimer);
		loader::play_sound(SoundIndexP1, this, "TPlunger2_1", &feedVoice);
		PullbackStartedFlag = true;
		PullbackTimer(0, this);
		break;
	case MessageCode::PlayerChanged:
		ManualFeedPending = false;
		PullbackStartedFlag = false;
		Boost = 0.0f;
		Threshold = 1000000000.0f;
		SomeCounter = 0;
		timer::kill(BallFeedTimer);
		timer::kill(PullbackTimer);
		timer::kill(ReleasedTimer);
		break;
	case MessageCode::SetTiltLock:
		ManualFeedPending = false;
		SomeCounter = 0;
		timer::kill(BallFeedTimer);
		break;
	case MessageCode::Reset:
	{
		ManualFeedPending = false;
		PullbackStartedFlag = false;
		Boost = 0.0f;
		Threshold = 1000000000.0f;
		SomeCounter = 0;

		timer::kill(BallFeedTimer);
		timer::kill(PullbackTimer);
		timer::kill(ReleasedTimer);

		SpriteSet(0);
		break;
	}
	default:
		break;
	}

	control::handler(code, this);
	return 0;
}

void TPlunger::BallFeedTimer(int timerId, void* caller)
{
	auto plunger = static_cast<TPlunger*>(caller);
	plunger->Message(MessageCode::PlungerFeedBall, 0.0);
}

void TPlunger::PullbackTimer(int timerId, void* caller)
{
	auto plunger = static_cast<TPlunger*>(caller);
	plunger->Boost += plunger->PullbackIncrement;
	if (plunger->Boost <= plunger->MaxPullback)
	{
		if (plunger->SomeCounter)
		{
			plunger->PullbackTimer_ = timer::set(plunger->PullbackDelay / 4.0f, plunger, PullbackTimer);
		}
		else
		{
			plunger->PullbackTimer_ = timer::set(plunger->PullbackDelay, plunger, PullbackTimer);
		}
	}
	else
	{
		plunger->PullbackTimer_ = 0;
		plunger->Boost = plunger->MaxPullback;
	}

	int index = static_cast<int>(floor(
		static_cast<float>(plunger->ListBitmap->size() - 1) *
		(plunger->Boost / plunger->MaxPullback)));
	plunger->SpriteSet(index);
}

void TPlunger::ReleasedTimer(int timerId, void* caller)
{
	auto plunger = static_cast<TPlunger*>(caller);
	plunger->Threshold = 1000000000.0;
	plunger->Boost = 0.0;
}
