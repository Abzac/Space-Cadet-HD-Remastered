#pragma once
#include "TCollisionComponent.h"

class TLine;

class TPlunger :
	public TCollisionComponent
{
public:
	TPlunger(TPinballTable* table, int groupIndex);
	~TPlunger() override = default;
	void Collision(TBall* ball, vector2* nextPosition, vector2* direction, float distance,
	               TEdgeSegment* edge) override;
	int Message(MessageCode code, float value) override;
	bool SetAnalogPull(float amount);
	void ReleaseAnalog();
	void CancelAnalog();
	void CancelUserPull();
	TLine* FindMovingFaceContact(const TBall& ball, float frameOffset, float& timeLimit) const;

	static void BallFeedTimer(int timerId, void* caller);
	static void PullbackTimer(int timerId, void* caller);
	static void ReleasedTimer(int timerId, void* caller);

	int PullbackTimer_;
	bool ManualFeedPending{};
	Uint64 feedVoice{};
	float MaxPullback;
	float PullbackIncrement;
	float PullbackDelay;
	int SoundIndexP1;
	int SoundIndexP2;
	bool PullbackStartedFlag{};
	bool AnalogPull{};
	float AnalogPeak{};
	int SomeCounter{};
private:
	double manualStrokeEndMs = -1.0;
	void ReleaseStroke(bool manual);
	void StrikeRestingBall();
};
