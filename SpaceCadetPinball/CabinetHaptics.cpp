#include "pch.h"
#include "CabinetHaptics.h"
#include "options.h"
#include "winmain.h"

namespace CabinetHaptics
{
namespace
{
constexpr Uint32 frameMs = 32;
struct Voice
{
	const Envelope* clip = nullptr;
	Uint64 start = 0;
};
// Reserve a voice for the table fanfare even when other cues overlap.
Voice fanfare, events[2];
Uint64 nextUpdate = 0;

bool enabled()
{
	return options::Options.EventVibration && options::Options.RumbleStrength.V > 0 &&
	       winmain::CanAdvanceGame() && !winmain::DemoActive;
}
}

Envelope FromWave(const char* path)
{
	SDL_AudioSpec spec{};
	Uint8* raw = nullptr;
	Uint32 length = 0;
	if (!SDL_LoadWAV(path, &spec, &raw, &length)) return {};

	SDL_AudioCVT cvt{};
	const int convert = SDL_BuildAudioCVT(&cvt, spec.format, spec.channels, spec.freq,
	                                     AUDIO_F32SYS, 1, spec.freq);
	if (convert < 0 || !length || spec.freq < 1000 || spec.freq > 192000 ||
	    Uint64(length) * cvt.len_mult > 32*1024*1024) {
		SDL_FreeWAV(raw);
		return {};
	}
	std::vector<float> samples((size_t(length)*cvt.len_mult + sizeof(float)-1) / sizeof(float));
	memcpy(samples.data(), raw, length);
	SDL_FreeWAV(raw);
	cvt.buf = reinterpret_cast<Uint8*>(samples.data());
	cvt.len = static_cast<int>(length);
	if (convert && SDL_ConvertAudio(&cvt) < 0) return {};
	const size_t count = (convert ? cvt.len_cvt : cvt.len) / sizeof(float);

	// Follow the low end with the heavy motor. Bright notes and attacks drive the light motor.
	const float lowpass = 1.f - std::exp(-2.f*3.141593f*190.f/spec.freq);
	float bass = 0, previousTreble = 0, peak = .12f;
	Envelope result;
	for (size_t first = 0; first < count;) {
		const size_t end = std::min(count, (result.size()+1)*frameMs*size_t(spec.freq)/1000);
		float lowPower = 0, highPower = 0;
		for (size_t i = first; i < end; ++i) {
			bass += lowpass * (samples[i]-bass);
			const float treble = samples[i]-bass;
			lowPower += bass*bass;
			highPower += treble*treble;
		}
		float low = std::sqrt(lowPower/float(end-first));
		float high = std::sqrt(highPower/float(end-first));
		const float attack = std::max(0.f, high-previousTreble);
		previousTreble = high;
		Frame frame{low + .22f*high, .82f*high + .65f*attack};
		peak = std::max(peak, std::max(frame.low, frame.high));
		result.push_back(frame);
		first = end;
	}
	// Preserve rests and dynamics; a quiet recording cannot amplify its noise floor to full scale.
	for (auto& f : result) {
		const auto drive = [peak](float v) { return std::pow(std::max(0.f,v-.009f)/peak, .74f); };
		f = {drive(f.low), drive(f.high)};
	}
	return result;
}

void Clear()
{
	fanfare = {};
	for (auto& event : events) event = {};
	nextUpdate = 0;
}

void Play(const Envelope& clip, Role role)
{
	if (!enabled()) return;
	// Some original data sets reference SOUND2.WAV for game over but omit the file.
	// Use a short descending cadence only when that final cue has no recording.
	static const Envelope lossCadence{
		{.55f,.80f},{.70f,.85f},{.60f,.53f},{.35f,.22f},{.12f,0},
		{0,0},{0,0},{0,0},
		{.88f,.54f},{1,.57f},{.96f,.45f},{.90f,.33f},{.81f,.23f},
		{.70f,.14f},{.58f,.08f},{.46f,.04f},{.34f,0},{.22f,0},{.10f,0}
	};
	const Envelope& envelope = clip.empty() && role == Role::Ending ? lossCadence : clip;
	if (envelope.empty()) return;
	const auto now = SDL_GetTicks64();
	if (role != Role::Event) {
		Clear();
		fanfare = {&envelope, now};
	} else {
		// Prefer a free slot, then the oldest cue. Re-triggering a sound restarts its envelope.
		Voice* target = &events[0];
		for (auto& event : events) {
			if (event.clip == &clip) { target = &event; break; }
			if (!event.clip || (target->clip && event.start < target->start)) target = &event;
		}
		*target = {&clip, now};
	}
	nextUpdate = 0;
}

void Update(Uint64 now)
{
	if (nextUpdate && now < nextUpdate) return;
	if (!enabled()) {
		Clear();
		options::SetCueMotors(0,0,now,false);
		return;
	}
	Frame mix{};
	Uint64 delay = frameMs;
	const auto sample = [&](Voice& voice, float gain) {
		if (!voice.clip) return;
		const Uint64 elapsed = now >= voice.start ? now-voice.start : 0;
		const auto index = elapsed/frameMs;
		if (index >= voice.clip->size()) { voice = {}; return; }
		const auto& frame = (*voice.clip)[size_t(index)];
		mix.low = std::max(mix.low, frame.low*gain);
		mix.high = std::max(mix.high, frame.high*gain);
		delay = std::min(delay, frameMs - elapsed%frameMs);
	};
	sample(fanfare,1.f);
	for (auto& event : events) sample(event, fanfare.clip ? .42f : .72f);
	options::SetCueMotors(mix.low, mix.high, now, fanfare.clip != nullptr);
	nextUpdate = now + delay;
}
}
