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
	Uint64 allowFrom = 0;
	Role role = Role::Event;
};
Voice voice, playingTap;
Uint64 nextUpdate = 0, tapEnd = 0;

bool hasAccent(Frame f) { return f.accent > 0 && (f.low > 0 || f.high > 0); }

// Mark the first four slices of a note for ordinary cues. Keep both motor tracks
// intact so the opening and the ball-loss melody can follow the whole recording.
void markAccents(Envelope& frames)
{
	Frame floor{}, previous{};
	int age = 6;
	bool fromRest = true;
	for (auto& f : frames) {
		const Frame input = f;
		const auto rises = [](float current, float valley, float prior) {
			return current >= .11f && current > prior && current-valley > .10f+.16f*valley;
		};
		const float level = std::max(input.low,input.high);
		if (level < .06f) fromRest = true;
		if (age >= 6 && ((fromRest && level >= .12f) ||
		    rises(input.low,floor.low,previous.low) || rises(input.high,floor.high,previous.high))) {
			fromRest = false;
			age = 0;
			floor = input;
		}
		if (age < 2) f.accent = 1.f;
		else if (age == 2) f.accent = .82f;
		else if (age == 3) f.accent = .52f;
		else f.accent = 0.f;
		floor.low = std::min(input.low,floor.low+.026f);
		floor.high = std::min(input.high,floor.high+.026f);
		previous = input;
		++age;
	}
}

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
	markAccents(result);
	return result;
}

void Clear()
{
	voice = playingTap = {};
	nextUpdate = tapEnd = 0;
}

void Play(const Envelope& clip, Role role)
{
	if (!enabled()) return;
	// Some original data sets reference SOUND2.WAV for game over but omit the file.
	// Use a short descending cadence only when that final cue has no recording.
	static const Envelope lossCadence{
		{.63f,.85f},{.70f,.63f},{.38f,.26f},{0,0},{0,0},{0,0},
		{1.f,.55f},{.79f,.28f},{.43f,.09f}
	};
	const Envelope& envelope = clip.empty() && role == Role::Ending ? lossCadence : clip;
	if (envelope.empty()) return;
	const auto now = SDL_GetTicks64();
	const bool fanfare = role != Role::Event;
	if (!fanfare && voice.clip && voice.role != Role::Event && now-voice.start < voice.clip->size()*frameMs) return;
	// Follow one cue at a time. If a new event lands in the gap after a tap,
	// skip just that attack; any later notes still play at their original time.
	if (fanfare) { playingTap = {}; tapEnd = 0; }
	voice = {&envelope, now, tapEnd ? tapEnd + 64 : now, role};
	nextUpdate = 0;
}

void Update(Uint64 now)
{
	if (nextUpdate && now < nextUpdate) return;
	if (!enabled()) {
		Clear();
		options::SetCueMotors(0,0,now,false,0);
		return;
	}
	// These two sequences have a musical identity beyond their attacks. Play the
	// original two-band envelope on its own clock, including breaths and note tails.
	if (voice.clip && (voice.role == Role::Opening || voice.role == Role::BallLoss)) {
		const auto& clip = *voice.clip;
		const Uint64 elapsed = now >= voice.start ? now-voice.start : 0;
		const auto index = size_t(elapsed/frameMs);
		if (index < clip.size()) {
			const bool opening = voice.role == Role::Opening;
			const float gain = opening ? 1.f : .86f;
			const auto duration = Uint32(std::min<Uint64>(80, clip.size()*frameMs - elapsed));
			options::SetCueMotors(clip[index].low*gain, clip[index].high*gain, now, opening, duration);
			nextUpdate = now + frameMs - elapsed%frameMs;
			return;
		}
		voice = {};
	}
	Frame output{};
	Uint64 delay = frameMs;
	// Finish the tap already under the player's fingers. The next cue can replace
	// the rest of the phrase, but cannot splice a new note into this short pulse.
	auto& source = now < tapEnd ? playingTap : voice;
	if (source.clip) {
		const Uint64 elapsed = now >= source.start ? now-source.start : 0;
		const size_t index = size_t(elapsed/frameMs);
		const auto& clip = *source.clip;
		if (index >= clip.size()) source = {};
		else {
			delay -= elapsed%frameMs;
			if (hasAccent(clip[index])) {
				size_t attack = index;
				while (attack > 0 && hasAccent(clip[attack-1])) --attack;
				if (source.start + attack*frameMs >= source.allowFrom) {
					const float gain = clip[index].accent * (source.role == Role::Ending ? .63f : .64f);
					output = {clip[index].low*gain, clip[index].high*gain};
					if (now >= tapEnd) {
						size_t end = index+1;
						while (end < clip.size() && hasAccent(clip[end])) ++end;
						tapEnd = source.start + end*frameMs;
						playingTap = source;
					}
				}
			}
		}
	}
	// Even if the next render frame is delayed, the motor stops at the end of the tap.
	const Uint32 duration = now < tapEnd ? Uint32(std::min<Uint64>(80, tapEnd-now)) : 0;
	options::SetCueMotors(output.low, output.high, now, source.role == Role::Ending, duration);
	nextUpdate = now + delay;
}
}
