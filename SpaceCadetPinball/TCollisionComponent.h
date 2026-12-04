#pragma once
#include "maths.h"
#include "TPinballComponent.h"
#include "SurfaceAudio.h"

struct vector2;
class TEdgeSegment;
class TBall;

class TCollisionComponent : public TPinballComponent
{
public:
	std::vector<TEdgeSegment*> EdgeList;
	float Elasticity;
	float Smoothness;
	float Boost;
	float Threshold;
	int SoftHitSoundId;
	int HardHitSoundId;
	SurfaceAudio::Material ContactMaterial{SurfaceAudio::Material::Board};
	RectF AABB;

	TCollisionComponent(TPinballTable* table, int groupIndex, bool createWall);
	~TCollisionComponent() override;
	void port_draw() override;
	virtual void Collision(TBall* ball, vector2* nextPosition, vector2* direction, float distance,
	                       TEdgeSegment* edge);
	virtual int FieldEffect(TBall* ball, vector2* vecDst);
	bool DefaultCollision(TBall* ball, vector2* nextPosition, vector2* direction, options::Pulse firedPulse = options::Pulse::Surface);
protected:
	void PlayContact(TBall& ball, float speed, int nativeSound, options::Pulse pulse = options::Pulse::Surface);
};
