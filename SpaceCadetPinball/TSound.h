#pragma once
#include "TPinballComponent.h"
#include "CabinetHaptics.h"

class TSound :
	public TPinballComponent
{
public:
	TSound(TPinballTable* table, int groupIndex);
	float Play(TPinballComponent *soundSource, const char* info, float impactSpeed=-1.f,
	           CabinetHaptics::Role role=CabinetHaptics::Role::Event);

	int SoundIndex;
};
