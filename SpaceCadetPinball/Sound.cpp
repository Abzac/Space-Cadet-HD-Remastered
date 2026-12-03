#include "pch.h"
#include "options.h"
#include "Sound.h"
#include "SurfaceAudio.h"
#include "maths.h"
#include "StereoPeakLimiter.h"
#include "TableReverb.h"

bool Sound::enabled_flag = false;
std::vector<ChannelInfo> Sound::Channels{};
int Sound::Volume = MIX_MAX_VOLUME;
bool Sound::MixOpen = false;
namespace
{
	Uint64 nextStartOrder = 0;
	StereoPeakLimiter outputLimiter;
	bool floatStereo = false;
	TableReverb room, centeredRoom;
	bool roomWanted=false, sfxOn=false, suspended=false, roomSupported=false;
	SDL_atomic_t roomActive{},roomRevision{},sendLevel[options::MaxSoundChannels]{};
	int lastRoomRevision=0;
	void updateRoom()
	{
		const int active=roomWanted && sfxOn && !suspended && roomSupported;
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
		if (!roomReady() || channel<0 || channel>=options::MaxSoundChannels) return;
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
	enabled_flag = enableFlag;
	sfxOn=enableFlag; updateRoom();
	if (MixOpen && !enableFlag)
		Mix_HaltChannel(-1);
}

void Sound::Activate()
{
	suspended=false; updateRoom();
	if (MixOpen)
		Mix_Resume(-1);
}

void Sound::Deactivate()
{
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
	if (channel == -1)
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

	auto& voice = Channels[channel];
	if (options::Options.SoundStereo && soundSource)
	{
		const auto position = soundSource->get_coordinates();
		voice.Position = position;
		const float pan=position.X>=0.f && position.X<=1.f ? (position.X-.5f)*2.f : 0.f;
		// Widen the two flipper positions while conserving dry stereo power.
		const float center=1.f-std::abs(pan);
		const float square=center*center;
		const float ratio=.09f+.91f*square*square*center;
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
	if (roomSupported && channel<options::MaxSoundChannels) {
		SDL_AtomicSet(&sendLevel[channel],level*voice.ChunkVolume/MIX_MAX_VOLUME);
		Mix_RegisterEffect(channel,collectRoom,nullptr,soundSource?&room:&centeredRoom);
	}
	if (Mix_PlayChannel(channel, wavePtr, 0) != -1)
		return voice.StartOrder = ++nextStartOrder;
	if (roomSupported) Mix_UnregisterEffect(channel,collectRoom);
	return 0;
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
	if (channels <= 0)
		channels = options::DefSoundChannels;

	const int allocated = MixOpen ? Mix_AllocateChannels(channels) : channels;
	Channels.resize(std::max(0, allocated));
	SetVolume(Volume);
}

void Sound::SetVolume(int volume)
{
	Volume = volume;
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
