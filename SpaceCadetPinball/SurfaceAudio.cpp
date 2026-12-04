#include "pch.h"
#include "SurfaceAudio.h"
#include "Sound.h"
#include "TBall.h"
#include "TPinballTable.h"
#include "options.h"
#include "pb.h"

namespace
{
using SurfaceAudio::Material;
Mix_Chunk* clips[4]{};
Mix_Chunk* bumper{};

// Give SDL_mixer the same input for its floating-point and S16 output paths.
Mix_Chunk* loadMono(const std::vector<float>& samples,int rate,float gain=1.f)
{
	const Uint32 size=Uint32(samples.size()*2);
	std::vector<Uint8> wav(44+size);
	auto file=SDL_RWFromMem(wav.data(),int(wav.size()));
	if (!file) return nullptr;
	SDL_RWwrite(file,"RIFF",1,4); SDL_WriteLE32(file,size+36);
	SDL_RWwrite(file,"WAVEfmt ",1,8); SDL_WriteLE32(file,16);
	SDL_WriteLE16(file,1); SDL_WriteLE16(file,1); SDL_WriteLE32(file,rate);
	SDL_WriteLE32(file,rate*2); SDL_WriteLE16(file,2); SDL_WriteLE16(file,16);
	SDL_RWwrite(file,"data",1,4); SDL_WriteLE32(file,size);
	for (float x:samples)
		SDL_WriteLE16(file,Uint16(Sint16(std::lround(Clamp(x*gain,-1.f,1.f)*32767.f))));
	SDL_RWseek(file,0,RW_SEEK_SET);
	return Mix_LoadWAV_RW(file,1);
}

std::vector<float> materialTone(const std::vector<float>& source,int rate,Material m)
{
	// Match energy after filtering so a rubber hit still has a distinct body.
	const float cutoff[]={2700.f,1900.f,4100.f,780.f};
	const float level[]={.78f,.68f,.96f,.84f};
	const auto k=static_cast<size_t>(m);
	const float alpha=1.f-std::exp(-2.f*float(Pi)*cutoff[k]/rate);
	std::vector<float> out(source.size());
	float low=0,body=0,energy=0,original=0;
	for (size_t i=0;i<source.size();++i) {
		low+=alpha*(source[i]-low);
		body+=alpha*(low-body);
		float tone=m==Material::Rail ? .82f*source[i]+.18f*low : body;
		if (m==Material::Post) tone*=std::exp(-float(i)/(.028f*rate));
		out[i]=tone;
		energy+=tone*tone;
		original+=source[i]*source[i];
	}
	const float gain=level[k]*std::sqrt(original/std::max(energy,1e-10f));
	for (float& sample:out) sample*=gain;
	return out;
}

std::vector<float> readSource(const std::string& name,int& rate)
{
	SDL_AudioSpec spec{};
	Uint8* raw=nullptr;
	Uint32 length=0;
	auto file=name;
	std::transform(file.begin(),file.end(),file.begin(),[](unsigned char c){return char(std::tolower(c));});
	if (!SDL_LoadWAV(pb::make_path_name(name).c_str(),&spec,&raw,&length) &&
	    !SDL_LoadWAV(pb::make_path_name(file).c_str(),&spec,&raw,&length)) return {};
	std::vector<float> source;
	if (spec.format==AUDIO_U8 && spec.channels==1 && spec.freq>0 && length>0 && length<=Uint32(spec.freq)) {
		rate=spec.freq;
		source.resize(length);
		float dc=0;
		const float a=1.f-std::exp(-2.f*float(Pi)*55.f/spec.freq);
		for (size_t i=0;i<length;++i) {
			const float s=(int(raw[i])-128)/128.f;
			dc+=a*(s-dc);
			source[i]=(s-dc)*std::min(1.f,float(length-1-i)/std::max(1.f,.002f*spec.freq));
		}
	}
	SDL_FreeWAV(raw);
	return source;
}
}

void SurfaceAudio::Init()
{
	if (pb::FullTiltMode || pb::quickFlag || pb::DatFileName.empty()) return;
	int rate=0;
	const auto tap=readSource("SOUND111.WAV",rate);
	const float contactGain=std::pow(10.f,3.f/20.f);
	if (!tap.empty())
		for (auto m:{Material::Board,Material::Post,Material::Rail,Material::Rubber})
			clips[static_cast<size_t>(m)]=loadMono(materialTone(tap,rate,m),rate,contactGain);
	auto pop=readSource("SOUND12.WAV",rate);
	if (!pop.empty()) {
		// Keep the pop mechanism audible above the softer rubber strike.
		const auto body=materialTone(pop,rate,Material::Rubber);
		for (size_t i=0;i<pop.size();++i) pop[i]=.32f*pop[i]+.68f*body[i];
		bumper=loadMono(pop,rate);
	}
}

Mix_Chunk* SurfaceAudio::BumperSound()
{
	return bumper;
}

Mix_Chunk* SurfaceAudio::RailSound()
{
	return clips[static_cast<size_t>(Material::Rail)];
}

float SurfaceAudio::ImpactGain(float speed, bool layered)
{
	return std::sqrt(Clamp((speed-.65f)/12.f,0.f,1.f))*(layered?.62f:1.f);
}

void SurfaceAudio::Close()
{
	for (auto& clip:clips) if (clip) { Mix_FreeChunk(clip); clip=nullptr; }
	if (bumper) { Mix_FreeChunk(bumper); bumper=nullptr; }
}

void SurfaceAudio::PlungerLanding(TBall& ball, float normalSpeed)
{
	if (!options::Options.ContactAudio) return;
	const float gain=.14f+.16f*std::sqrt(Clamp(normalSpeed/12.f,0.f,1.f));
	Sound::PlaySound(clips[static_cast<size_t>(Material::Rail)],&ball,"Plunger landing",gain);
}

void TableContact::Impact(SurfaceAudio::Material material,TBall& ball,const TCollisionComponent* part,float speed,bool layered,options::Pulse pulse)
{
	if (!part || !pb::MainTable || pb::MainTable->TiltLockFlag || speed<=.65f) return;
	if (pulse==options::Pulse::Surface) {
		switch (material) {
		case Material::Rail: pulse=options::Pulse::Rail; break;
		case Material::Post: pulse=options::Pulse::Post; break;
		case Material::Rubber: pulse=options::Pulse::Rubber; break;
		case Material::Board: break;
		}
	}
	options::Rumble(pulse,speed/18.f);
	if (!options::Options.ContactAudio) return;
	const float dt=pb::time_now-ball.LastImpactSoundTime;
	if (ball.LastImpactSoundPart && dt>=0.f && dt<(ball.LastImpactSoundPart==part?.055f:.014f)) return;
	const size_t idx=static_cast<size_t>(material);
	const float gain=SurfaceAudio::ImpactGain(speed,layered);
	if (Sound::PlaySound(clips[idx],&ball,"Surface impact",gain)) {
		ball.LastImpactSoundTime=pb::time_now;
		ball.LastImpactSoundPart=part;
	}
}
