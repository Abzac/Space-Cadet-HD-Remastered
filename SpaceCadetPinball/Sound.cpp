#include "pch.h"
#include "options.h"
#include "Sound.h"
#include "SurfaceAudio.h"
#include "maths.h"
#include "StereoPeakLimiter.h"
#include "TableReverb.h"
#include "pb.h"
#include "loader.h"
#include "TPinballTable.h"
#include "TFlipper.h"
#include "TPlunger.h"

bool Sound::enabled_flag = false;
std::vector<ChannelInfo> Sound::Channels{};
int Sound::Volume = MIX_MAX_VOLUME;
bool Sound::MixOpen = false;
namespace
{
	Uint64 nextStartOrder = 0;
	int previewChannel = -1, previewStep = 0;
	Uint64 nextPreviewStep = 0;
	ChannelInfo previewVoice{};
	StereoPeakLimiter outputLimiter;
	bool floatStereo = false;
	TableReverb room, centeredRoom;
	bool roomWanted=false, sfxOn=false, suspended=false, roomSupported=false;
	SDL_atomic_t roomActive{},roomRevision{},sendLevel[options::MaxSoundChannels+1]{};
	int lastRoomRevision=0;
	void updateRoom()
	{
		const int active=roomWanted && sfxOn && (!suspended || previewChannel >= 0) && roomSupported;
		if (SDL_AtomicSet(&roomActive,active)!=active) SDL_AtomicAdd(&roomRevision,1);
	}
	bool roomReady()
	{
		const int revision=SDL_AtomicGet(&roomRevision);
		if (revision!=lastRoomRevision) {room.Clear(); centeredRoom.Clear(); lastRoomRevision=revision;}
		return SDL_AtomicGet(&roomActive)!=0;
	}
	void SDLCALL collectRoom(int channel,void* pcm,int bytes,void* receiver)
	{
		if (!roomReady() || channel<0 || channel>options::MaxSoundChannels) return;
		const float gain=SDL_AtomicGet(&sendLevel[channel])/float(MIX_MAX_VOLUME);
		auto& bus=*static_cast<TableReverb*>(receiver);
		if (floatStereo) bus.Collect(static_cast<float*>(pcm),bytes/(2*sizeof(float)),gain);
		else bus.Collect(static_cast<Sint16*>(pcm),bytes/(2*sizeof(Sint16)),gain/32768.f);
	}
}

void SDLCALL Sound::LimitOutput(void*, Uint8* pcm, int bytes)
{
	if (roomReady()) {
		if (floatStereo) {
			room.Return(reinterpret_cast<float*>(pcm),bytes/(2*sizeof(float)));
			centeredRoom.Return(reinterpret_cast<float*>(pcm),bytes/(2*sizeof(float)),true);
		} else {
			room.Return(reinterpret_cast<Sint16*>(pcm),bytes/(2*sizeof(Sint16)));
			centeredRoom.Return(reinterpret_cast<Sint16*>(pcm),bytes/(2*sizeof(Sint16)),true);
		}
	}
	if (floatStereo) outputLimiter.Process(reinterpret_cast<float*>(pcm), bytes / (2 * sizeof(float)));
}

void Sound::Init(bool mixOpen, int channels, bool enableFlag, int volume)
{
	MixOpen = mixOpen;
	int frequency, outputs;
	Uint16 format;
	roomSupported=mixOpen && Mix_QuerySpec(&frequency,&format,&outputs) && outputs==2 &&
		(format==AUDIO_F32SYS || format==AUDIO_S16SYS);
	floatStereo=roomSupported && format==AUDIO_F32SYS;
	roomWanted=options::Options.RoomAudio.V;
	suspended=false;
	if (roomSupported) {
		room.Init(frequency);
		centeredRoom.Init(frequency);
		if (floatStereo) outputLimiter=StereoPeakLimiter(frequency);
		Mix_SetPostMix(LimitOutput,nullptr);
	}
	Volume = volume;
	SetChannels(channels);
	Enable(enableFlag);
	if (mixOpen) SurfaceAudio::Init();
}

void Sound::Enable(bool enableFlag)
{
	if (!enableFlag) StopPreview();
	enabled_flag = enableFlag;
	sfxOn=enableFlag; updateRoom();
	if (MixOpen && !enableFlag)
		Mix_HaltChannel(-1);
}

void Sound::Activate()
{
	StopPreview();
	suspended=false; updateRoom();
	if (MixOpen)
		Mix_Resume(-1);
}

void Sound::Deactivate()
{
	StopPreview();
	suspended=true; updateRoom();
	if (MixOpen)
		Mix_Pause(-1);
}

void Sound::Close()
{
	Enable(false);
	if (MixOpen)
		Mix_SetPostMix(nullptr, nullptr);
	SurfaceAudio::Close();
	Channels.clear();
}

bool Sound::IsVoicePlaying(Uint64 startOrder)
{
	if (!MixOpen || !startOrder) return false;
	for (size_t i = 0; i < Channels.size(); ++i)
		if (Channels[i].StartOrder == startOrder) return Mix_Playing(static_cast<int>(i)) != 0;
	return false;
}

Uint64 Sound::PlaySound(Mix_Chunk* wavePtr, TPinballComponent* soundSource, const char*, float gain)
{
	if (!MixOpen || !wavePtr || !enabled_flag || Channels.empty())
		return 0;
	auto channel = Mix_GroupAvailable(-1);
	if (channel < 0 || size_t(channel) >= Channels.size())
	{
		auto oldest = std::min_element(Channels.begin(), Channels.end(), [](const ChannelInfo& a, const ChannelInfo& b)
		{
			return a.StartOrder < b.StartOrder;
		});
		channel = static_cast<int>(std::distance(Channels.begin(), oldest));
		// Stopping releases the previous effect chain. Configure the new
		// source before its first audio callback, including on voice stealing.
		Mix_HaltChannel(channel);
	}

	const auto position = soundSource && options::Options.SoundStereo ? soundSource->get_coordinates() : vector2{};
	return PlayOnChannel(channel, Channels[channel], wavePtr, soundSource ? &position : nullptr, gain);
}

Uint64 Sound::PlayOnChannel(int channel, ChannelInfo& voice, Mix_Chunk* wavePtr, const vector2* source, float gain)
{
	if (options::Options.SoundStereo && source)
	{
		const auto position = *source;
		voice.Position = position;
		const float pan=position.X>=0.f && position.X<=1.f ? (position.X-.5f)*2.f : 0.f;
		// The opposite ear still gets 63% of the near level at the outer rail.
		const float distanceFromEdge=1.f-std::abs(pan);
		const float ratio=.63f+.37f*distanceFromEdge*distanceFromEdge;
		const float nearGain=1.f/std::sqrt(1.f+ratio*ratio);
		const Uint8 nearLevel=Uint8(std::lround(255.f*nearGain));
		const Uint8 farLevel=Uint8(std::lround(255.f*nearGain*ratio));
		Mix_SetPanning(channel,pan>0.f?farLevel:nearLevel,pan<0.f?farLevel:nearLevel);
		voice.Positioned = true;
	}
	else if (voice.Positioned)
	{
		Mix_SetPanning(channel,255,255);
		voice.Positioned = false;
	}
	// Several sounds can start in the same simulation tick.
	voice.Gain=Clamp(gain,0.f,1.f);
	const int level=int(std::lround(Volume*voice.Gain));
	Mix_Volume(channel,level);
	voice.ChunkVolume=wavePtr->volume;
	if (roomSupported && channel<=options::MaxSoundChannels) {
		SDL_AtomicSet(&sendLevel[channel],level*voice.ChunkVolume/MIX_MAX_VOLUME);
		Mix_RegisterEffect(channel,collectRoom,nullptr,source?&room:&centeredRoom);
	}
	if (Mix_PlayChannel(channel, wavePtr, 0) != -1)
		return voice.StartOrder = ++nextStartOrder;
	if (roomSupported) Mix_UnregisterEffect(channel,collectRoom);
	return 0;
}

bool Sound::CanPreview()
{
	const auto table = pb::MainTable;
	return suspended && MixOpen && enabled_flag && !Channels.empty() && table && table->FlipperL && table->Plunger;
}

void Sound::StartPreview()
{
	StopPreview();
	if (!CanPreview()) return;
	// Paused voices still own their channels, even on a busy 32-voice table.
	const int extra = int(Channels.size());
	if (Mix_AllocateChannels(extra + 1) != extra + 1) return;
	previewChannel = extra;
	previewVoice = {};
	previewStep = 0;
	nextPreviewStep = SDL_GetTicks64();
	updateRoom();
	UpdatePreview(nextPreviewStep);
}

void Sound::UpdatePreview(Uint64 now)
{
	if (previewChannel < 0 || now < nextPreviewStep) return;
	if (!CanPreview() || previewStep >= 3) { StopPreview(); return; }
	auto table = pb::MainTable;
	Mix_Chunk* clip = nullptr;
	vector2 position{};
	float gain = 1.f;
	switch (previewStep++) {
	case 0:
		clip = loader::sound_clip(table->FlipperL->HardHitSoundId);
		position = table->FlipperL->get_coordinates();
		break;
	case 1:
		if (options::Options.ContactAudio) clip = SurfaceAudio::RailSound();
		position = {.88f, .5f};
		gain = SurfaceAudio::ImpactGain(8.f, false);
		break;
	case 2:
		clip = loader::sound_clip(table->Plunger->SoundIndexP2);
		position = table->Plunger->get_coordinates();
		break;
	}
	if (clip) {
		Mix_HaltChannel(previewChannel);
		PlayOnChannel(previewChannel, previewVoice, clip, &position, gain);
	}
	nextPreviewStep = now + (previewStep == 3 ? 1000 : 500);
}

void Sound::StopPreview()
{
	if (previewChannel < 0) return;
	Mix_HaltChannel(previewChannel);
	Mix_AllocateChannels(int(Channels.size()));
	previewChannel = -1;
	updateRoom();
}

Mix_Chunk* Sound::LoadWaveFile(const std::string& lpName)
{
	if (!MixOpen)
		return nullptr;

	auto wavFile = fopenu(lpName.c_str(), "r");
	if (!wavFile)
		return nullptr;
	fclose(wavFile);

	return Mix_LoadWAV(lpName.c_str());
}

void Sound::FreeSound(Mix_Chunk* wave)
{
	if (MixOpen && wave)
		Mix_FreeChunk(wave);
}

void Sound::SetChannels(int channels)
{
	StopPreview();
	if (channels <= 0)
		channels = options::DefSoundChannels;

	const int allocated = MixOpen ? Mix_AllocateChannels(channels) : channels;
	Channels.resize(std::max(0, allocated));
	SetVolume(Volume);
}

void Sound::SetVolume(int volume)
{
	Volume = volume;
	if (previewChannel >= 0) {
		const int level = int(std::lround(volume * previewVoice.Gain));
		SDL_AtomicSet(&sendLevel[previewChannel], level * previewVoice.ChunkVolume / MIX_MAX_VOLUME);
		Mix_Volume(previewChannel, level);
	}
	if (MixOpen)
		for (size_t i=0;i<Channels.size();++i) {
			const int level=int(std::lround(volume*Channels[i].Gain));
			if (i<options::MaxSoundChannels) SDL_AtomicSet(&sendLevel[i],level*Channels[i].ChunkVolume/MIX_MAX_VOLUME);
			Mix_Volume(int(i),level);
		}
}

void Sound::SetReverb(bool enabled)
{
	roomWanted=enabled;
	updateRoom();
}
