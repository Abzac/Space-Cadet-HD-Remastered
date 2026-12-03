#pragma once

#include "GroupData.h"
#include "InputChecks.h"
#include "Sound.h"
#include "SurfaceAudio.h"
#include "TBumper.h"
#include "TPopupTarget.h"
#include "TFlipperEdge.h"
#include "TWall.h"
#include "loader.h"
#include "midi.h"

namespace surfaceChecks
{
struct Recording {
	std::vector<float> samples;
	size_t written{};
};
inline void SDLCALL record(void* user, Uint8* bytes, int count)
{
	Sound::LimitOutput(nullptr,bytes,count);
	auto& trace=*static_cast<Recording*>(user);
	const auto n=std::min(trace.samples.size()-trace.written,size_t(count)/sizeof(float));
	std::copy_n(reinterpret_cast<float*>(bytes),n,trace.samples.begin()+trace.written);
	trace.written+=n;
}
struct Response {float direct{},tail{},difference{},reflection{},decay{};};
inline bool listen(const std::string& path,int hz,bool spatial,bool reverb)
{
	auto table=pb::MainTable;
	auto ball=table->BallList.front();
	TWall* rail=nullptr;
	TPopupTarget* target=nullptr;
	for (auto part:table->ComponentList) {
		if (part->GroupIndex==329) rail=dynamic_cast<TWall*>(part);
		if (!target) target=dynamic_cast<TPopupTarget*>(part);
	}
	if (!rail || !target) return false;
	options::Options.SoundStereo=spatial;
	options::Options.ContactAudio=true;
	Sound::SetReverb(reverb);
	SDL_Delay(450);
	Recording trace;
	trace.samples.resize(size_t(hz)*8);
	Mix_SetPostMix(record,&trace);
	table->FlipperL->Message(MessageCode::TFlipperExtend,0);
	SDL_Delay(500);
	table->FlipperR->Message(MessageCode::TFlipperExtend,0);
	SDL_Delay(550);
	vector2 point=table->FlipperL->FlipperEdge->RotOrigin;
	vector2 normal{1,0};
	auto strike=[&](TCollisionComponent* part) {
		ball->Speed=14.f; ball->Direction={-1,0,0}; ball->AngularVelocity={};
		ball->LastImpactSoundPart=nullptr;
		part->Collision(ball,&point,&normal,0,nullptr);
	};
	strike(rail);
	SDL_Delay(540);
	point=table->FlipperR->FlipperEdge->RotOrigin;
	strike(target);
	SDL_Delay(1200);
	Mix_SetPostMix(Sound::LimitOutput,nullptr);
	auto file=fopenu(path.c_str(),"wb");
	if (!file) return false;
	const auto written=fwrite(trace.samples.data(),sizeof(float),trace.written,file);
	return fclose(file)==0 && written==trace.written && written>size_t(hz)*4;
}
inline Response impulse(int hz,Mix_Chunk* chunk,TPinballComponent* source,bool reverb,bool bypass)
{
	Mix_HaltChannel(-1);
	Sound::SetReverb(false);
	SDL_Delay(140); // Let the limiter recover from the preceding busy table mix.
	Sound::SetReverb(reverb);
	Recording trace;
	trace.samples.resize(hz);
	Mix_SetPostMix(record,&trace);
	if (bypass) Mix_PlayChannel(-1,chunk,0);
	else Sound::PlaySound(chunk,source,"impulse response");
	SDL_Delay(300);
	Mix_SetPostMix(Sound::LimitOutput,nullptr);
	Response result;
	size_t onset=0;
	for (size_t i=0;i+1<trace.written;i+=2) {
		const auto peak=std::max(std::abs(trace.samples[i]),std::abs(trace.samples[i+1]));
		if (!result.direct && peak>.12f) { result.direct=peak; onset=i; }
		else if (result.direct) {
			result.tail=std::max(result.tail,peak);
			result.difference=std::max(result.difference,std::abs(trace.samples[i]-trace.samples[i+1]));
			const float seconds=float(i-onset)/(2*hz);
			if (seconds>=.060f && seconds<=.083f)
				result.reflection=std::max(result.reflection,peak);
			if (seconds>=.160f && seconds<=.220f)
				result.decay=std::max(result.decay,peak);
		}
	}
	return result;
}
inline bool room(FILE* out,int hz)
{
	std::vector<float> signal(128,0.f);
	signal[0]=signal[1]=.5f;
	auto chunk=Mix_QuickLoad_RAW(reinterpret_cast<Uint8*>(signal.data()),Uint32(signal.size()*sizeof(float)));
	if (!chunk) return false;
	auto source=pb::MainTable->FlipperL;
	const auto dry=impulse(hz,chunk,source,false,false), wet=impulse(hz,chunk,source,true,false);
	const auto center=impulse(hz,chunk,nullptr,true,false), external=impulse(hz,chunk,nullptr,true,true);
	Mix_FreeChunk(chunk);
	fprintf(out,"Postmix impulses: direct off/on %.4f/%.4f, tail off/on %.4f/%.4f, wet L-R %.4f, centered tail %.4f L-R %.5f, unsent tail %.4f.\n",
		dry.direct,wet.direct,dry.tail,wet.tail,wet.difference,center.tail,center.difference,external.tail);
	fprintf(out,"60-83 ms reflection / direct %.3f; 160-220 ms decay / direct %.5f; centered peak / direct %.3f.\n",
		wet.reflection/wet.direct,wet.decay/wet.direct,center.tail/center.direct);
	return dry.direct>.2f && std::abs(dry.direct-wet.direct)<.001f && dry.tail<.001f &&
		wet.tail>.095f*wet.direct && wet.tail<.11f*wet.direct && wet.reflection<.025f*wet.direct && wet.decay<.01f*wet.direct &&
		wet.difference>.009f && center.tail>.055f*center.direct && center.tail<.060f*center.direct &&
		center.difference<.001f && external.direct>.2f && external.tail<.001f;
}
inline bool routes(FILE* out)
{
	auto table=pb::MainTable;
	auto dat=loader::loader_table;
	int localized=0,centered=0;
	bool correct=true;
	for (int i=0;i<int(dat->Groups.size());++i) {
		auto type=reinterpret_cast<short*>(dat->field(i,FieldTypes::ShortValue));
		if (!type || *type!=202) continue;
		int number=0;
		auto name=dat->field(i,FieldTypes::String);
		if (!name || std::sscanf(name,"sound%d.wav",&number)!=1) continue;
		Uint64 id{};
		loader::play_sound(loader::get_sound_id(i),table->FlipperL,"routing",&id);
		if (!id) continue; // Missing in the original installation.
		const std::set<int> physical{5,12,17,27,34,104,105,111};
		const bool expect=physical.count(number)!=0;
		const auto voice=std::find_if(Sound::Channels.begin(),Sound::Channels.end(),[&](const ChannelInfo& c){return c.StartOrder==id;});
		correct &= voice!=Sound::Channels.end() && voice->Positioned==expect;
		if (expect) ++localized; else ++centered;
	}
	auto latest=[]() {return *std::max_element(Sound::Channels.begin(),Sound::Channels.end(),[](const ChannelInfo& a,const ChannelInfo& b){return a.StartOrder<b.StartOrder;});};
	loader::play_sound(table->Plunger->SoundIndexP2,table->Plunger,"release");
	auto released=latest();
	loader::play_sound(table->Plunger->SoundIndexP1,table->Plunger,"feed");
	auto fed=latest();
	const float left=table->FlipperL->get_coordinates().X,right=table->FlipperR->get_coordinates().X;
	fprintf(out,"Native routes: %d mechanical, %d centered; left/right pivots %.3f/%.3f; plunger release X %.3f, feed centered %d.\n",
		localized,centered,left,right,released.Position.X,!fed.Positioned);
	return correct && localized==8 && centered==33 && left<.5f && right>.5f && released.Positioned && released.Position.X>.75f && !fed.Positioned;
}
struct Spectrum { double rms{}, edge{}; };
inline Spectrum spectrum(const Mix_Chunk* chunk)
{
	Spectrum m;
	if (!chunk || !chunk->alen) return m;
	const auto p=reinterpret_cast<const float*>(chunk->abuf);
	const int frames=int(chunk->alen/(2*sizeof(float)));
	double previous=0;
	for (int i=0;i<frames;++i) {
		const double x=p[2*i];
		m.rms+=x*x;
		m.edge+=(x-previous)*(x-previous);
		previous=x;
	}
	m.edge=std::sqrt(m.edge/std::max(m.rms,1e-12));
	m.rms=std::sqrt(m.rms/frames);
	return m;
}
inline bool impacts(FILE* out)
{
	auto table=pb::MainTable;
	auto ball=table->BallList.front();
	TWall* rail=nullptr;
	TWall* post=nullptr;
	TWall* board=nullptr;
	TBumper* bumper=nullptr;
	for (auto part:table->ComponentList) {
		if (auto wall=dynamic_cast<TWall*>(part)) {
			if (wall->GroupIndex==329) rail=wall;
			else if (wall->GroupIndex==310) post=wall;
			else if (!wall->HardHitSoundId && !wall->SoftHitSoundId) board=wall;
		}
		if (!bumper) bumper=dynamic_cast<TBumper*>(part);
	}
	if (!rail || !post || !board || !bumper) return false;
	auto latest=[]() {return int(std::max_element(Sound::Channels.begin(),Sound::Channels.end(),[](const ChannelInfo& a,const ChannelInfo& b){return a.StartOrder<b.StartOrder;})-Sound::Channels.begin());};
	vector2 point{3,5},normal{1,0};
	auto prepare=[&](float speed) {
		ball->Speed=speed;
		ball->Position={point.X,point.Y};
		ball->Direction={-1,0,0};
		ball->AngularVelocity={};
		ball->LastImpactSoundPart=nullptr;
	};
	options::Options.ContactAudio=false;
	auto start=Sound::Channels[latest()].StartOrder;
	prepare(8);
	rail->Collision(ball,&point,&normal,0,nullptr);
	const auto drySpeed=ball->Speed;
	bool ok=Sound::Channels[latest()].StartOrder==start;
	options::Options.ContactAudio=true;
	std::set<Mix_Chunk*> clips;
	auto wallHit=[&](TWall* wall,float speed) {
		prepare(speed);
		wall->Collision(ball,&point,&normal,0,nullptr);
		auto chunk=Mix_GetChunk(latest());
		clips.insert(chunk);
		ok &= ball->LastImpactSoundPart==wall;
		return chunk;
	};
	auto metal=spectrum(wallHit(rail,8));
	ok &= drySpeed==ball->Speed;
	auto postChunk=wallHit(post,8);
	wallHit(board,8);
	auto bat=table->FlipperL->FlipperEdge;
	prepare(8);
	bat->NextBallPosition=point;
	bat->CollisionDirection=normal;
	bat->FlipperFlag=MessageCode::TFlipperNull;
	bat->EdgeCollision(ball,0);
	auto rubberChunk=Mix_GetChunk(latest());
	clips.insert(rubberChunk);
	auto rubber=spectrum(rubberChunk);
	ok &= ball->LastImpactSoundPart==table->FlipperL;
	auto nativeBumper=[&]() {
		int newest=-1;
		for (int i=0;i<int(Sound::Channels.size());++i)
			if (Mix_GetChunk(i)==SurfaceAudio::BumperSound() &&
				(newest<0 || Sound::Channels[i].StartOrder>Sound::Channels[newest].StartOrder)) newest=i;
		return newest;
	};
	Mix_HaltChannel(-1);
	// DefaultCollision dispatches the same native bumper sample used in play.
	prepare(20);
	ball->Direction={-.20f,std::sqrt(.96f),0};
	bumper->DefaultCollision(ball,&point,&normal);
	if (nativeBumper()<0) return false;
	const float soft=Sound::Channels[nativeBumper()].Gain;
	auto softened=Mix_GetChunk(nativeBumper());
	prepare(20);
	bumper->DefaultCollision(ball,&point,&normal);
	const float hard=Sound::Channels[nativeBumper()].Gain;
	ok &= Mix_GetChunk(latest())==rubberChunk && ball->LastImpactSoundPart==bumper;
	auto body=spectrum(softened);
	prepare(1.7f);
	bumper->Collision(ball,&point,&normal,0,nullptr);
	ok &= ball->LastImpactSoundPart==bumper && Mix_GetChunk(latest())==rubberChunk;
	options::Options.ContactAudio=false;
	prepare(20);
	bumper->DefaultCollision(ball,&point,&normal);
	auto original=spectrum(Mix_GetChunk(latest()));
	// A target's electronic chime may also be played from a rule or timer.
	// Only the physics entry point should add the quieter post contact.
	TPopupTarget* target=nullptr;
	for (auto part:table->ComponentList)
		if ((target=dynamic_cast<TPopupTarget*>(part))) break;
	if (!target) return false;
	for (bool enabled:{false,true}) {
		options::Options.ContactAudio=enabled;
		prepare(15);
		auto before=Sound::Channels[latest()].StartOrder;
		loader::play_sound(target->HardHitSoundId,target,"rule chime");
		ok &= Sound::Channels[latest()].StartOrder==before+1 && !Sound::Channels[latest()].Positioned;
		before=Sound::Channels[latest()].StartOrder;
		target->Collision(ball,&point,&normal,0,nullptr);
		int materialVoices=0;
		for (int i=0;i<int(Sound::Channels.size());++i) {
			const auto& voice=Sound::Channels[i];
			if (voice.StartOrder>before && Mix_GetChunk(i)==postChunk) {
				++materialVoices;
				ok &= voice.Positioned && std::abs(voice.Gain-.62f)<.001f;
			}
		}
		ok &= materialVoices==(enabled?1:0);
		fprintf(out,"Drop target: contacts %d, material voices %d, standalone chime centered.\n",enabled,materialVoices);
		target->Message(MessageCode::Reset,0);
	}
	fprintf(out,"Four surface clips: %zu; rail/rubber RMS %.4f/%.4f, normalized edge %.4f/%.4f; bumper edge stock/rubber %.4f/%.4f, gains at same speed glancing/head-on %.3f/%.3f.\n",
		clips.size(),metal.rms,rubber.rms,metal.edge,rubber.edge,original.edge,body.edge,soft,hard);
	return ok && clips.size()==4 && !clips.count(nullptr) && std::abs(metal.rms-.0509)<.001 && std::abs(rubber.rms-.0461)<.001 && rubber.edge<metal.edge*.85 &&
		softened==SurfaceAudio::BumperSound() && body.edge<original.edge*.9 && soft+.20f<hard;
}
inline bool plungerLanding(FILE* out)
{
	auto table=pb::MainTable;
	auto ball=table->BallList.front();
	const bool contacts=options::Options.ContactAudio.V;
	bool ok=true;
	for (bool enabled:{false,true,true}) {
		options::Options.ContactAudio=enabled;
		ball->Disable();
		table->MultiballCount=0;
		table->Plunger->Message(MessageCode::PlungerStartFeedTimer,0);
		Uint64 last=0;
		for (const auto& voice:Sound::Channels) last=std::max(last,voice.StartOrder);
		int feed=-1,land=-1,clicks=0;
		float gain=0,x=0;
		for (int tick=0;tick<600;++tick) {
			const bool pending=ball->PendingPlungerLanding;
			pb::frame(1000.f/120.f);
			if (feed<0 && ball->ActiveFlag) feed=tick;
			if (pending && !ball->PendingPlungerLanding) land=tick;
			const auto previous=last;
			for (const auto& voice:Sound::Channels) {
				if (voice.StartOrder<=previous) continue;
				last=std::max(last,voice.StartOrder);
				if (voice.Positioned && voice.Position.X>.8f && voice.Gain<=.301f) {
					++clicks; gain=voice.Gain; x=voice.Position.X;
					ok &= tick==land;
				}
			}
		}
		fprintf(out,"Plunger feed at tick %d, first contact %d, option %d, %d quiet clicks, gain %.3f, pan X %.3f.\n",
			feed,land,enabled,clicks,gain,x);
		ok &= feed>=0 && land>feed && ball->AwaitingPlungerStrike && clicks==(enabled?1:0);
		// Send the same ball partway up the lane and listen through its return and settling.
		const auto key=options::Options.Key[~GameBindings::Plunger].Inputs[0];
		pb::InputDown(key);
		for (int i=0;i<13;++i) pb::frame(1000.f/120.f);
		pb::InputUp(key);
		int launch=ball->AwaitingPlungerStrike ? -1 : 0, returned=-1, returnClicks=0;
		for (int tick=0;tick<360;++tick) {
			const bool waiting=ball->AwaitingPlungerStrike;
			pb::frame(1000.f/120.f);
			if (waiting && !ball->AwaitingPlungerStrike) launch=tick;
			if (!waiting && ball->AwaitingPlungerStrike) returned=tick;
			const auto previous=last;
			for (const auto& voice:Sound::Channels) {
				if (voice.StartOrder<=previous) continue;
				last=std::max(last,voice.StartOrder);
				if (voice.Positioned && voice.Position.X>.8f && voice.Gain<=.301f && launch>=0 && tick>launch) {
					++returnClicks;
					ok &= tick==returned;
					gain=voice.Gain;
				}
			}
		}
		fprintf(out,"Weak launch at tick %d, returned at %d, option %d, %d landing clicks, gain %.3f.\n",
			launch,returned,enabled,returnClicks,returnClicks?gain:0.f);
		ok &= launch>=0 && returned>launch && returnClicks==(enabled?1:0);
	}
	options::Options.ContactAudio=contacts;
	return ok;
}
inline bool shortcuts()
{
	auto& o=options::Options;
	const bool music=o.Music.V, sounds=o.Sounds.V;
	inputChecks::tap(SDLK_m);
	bool ok=o.Music.V!=music && o.Sounds.V==sounds;
	inputChecks::tap(SDLK_s);
	ok &= o.Music.V!=music && o.Sounds.V!=sounds;
	for (auto scan:{SDL_SCANCODE_M,SDL_SCANCODE_S}) {
		SDL_Event e{};
		e.key.keysym.sym=scan==SDL_SCANCODE_M?0x44c:0x44b;
		e.key.keysym.scancode=scan;
		for (auto t:{SDL_KEYDOWN,SDL_KEYUP}) {
			e.type=t;
			e.key.state=t==SDL_KEYDOWN?SDL_PRESSED:SDL_RELEASED;
			winmain::event_handler(&e);
		}
	}
	return ok && o.Music.V==music && o.Sounds.V==sounds;
}
}
