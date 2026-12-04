#pragma once

#include <vector>
#include "SDL_stdinc.h"

namespace CabinetHaptics
{
	enum class Role { Event, Opening, BallLoss, Ending };
	struct Frame { float low, high; float accent = 1.f; };
	using Envelope = std::vector<Frame>;

	Envelope FromWave(const char* path);
	void Play(const Envelope& clip, Role role);
	void Update(Uint64 now);
	void Clear();
}
