#pragma once
#include "maths.h"
#include "TPinballComponent.h"

struct ChannelInfo
{
	Uint64 StartOrder{};
	vector2 Position;
	bool Positioned{};
	float Gain{1.f};
	int ChunkVolume{MIX_MAX_VOLUME};
};

class Sound
{
public:
	static std::vector<ChannelInfo> Channels;

	static void Init(bool mixOpen, int channels, bool enableFlag, int volume);
	static void Enable(bool enableFlag);
	static void Activate();
	static void Deactivate();
	static void Close();
	static bool CanPreview();
	static void StartPreview();
	static void UpdatePreview(Uint64 now);
	static void StopPreview();
	static bool IsVoicePlaying(Uint64 startOrder);
	static Uint64 PlaySound(Mix_Chunk* wavePtr, TPinballComponent *soundSource, const char* info, float gain=1.f);
	static Mix_Chunk* LoadWaveFile(const std::string& lpName);
	static void FreeSound(Mix_Chunk* wave);
	static void SetChannels(int channels);
	static void SetVolume(int volume);
	static void SetReverb(bool enabled);
	static void SDLCALL LimitOutput(void*, Uint8* pcm, int bytes);
private:
	static Uint64 PlayOnChannel(int channel, ChannelInfo& voice, Mix_Chunk* wave, const vector2* source, float gain);
	static bool enabled_flag;
	static int Volume;
	static bool MixOpen;
};
