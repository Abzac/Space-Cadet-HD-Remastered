#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

// Mono send, stereo return. Only SFX feed this processor. The mixer calls
// Collect for each voice and Return once for the completed stereo block.
class TableReverb
{
	std::vector<float> history, left, right, sends;
	size_t p{}, l{}, r{};
	int tap[8]{}, remaining{}, tail{};
	float lowL{},lowR{},alpha{};
	bool fed{};
public:
	void Init(int hz)
	{
		const auto frames=[hz](float seconds){return std::max(1,int(std::lround(hz*seconds)));};
		tap[0]=frames(.0073f); tap[1]=frames(.0127f);
		tap[2]=frames(.0181f); tap[3]=frames(.0229f);
		tap[4]=frames(.084f); tap[5]=frames(.103f);
		tap[6]=frames(.147f); tap[7]=frames(.173f);
		history.assign(tap[7]+1,0.f);
		left.assign(frames(.0277f),0.f); right.assign(frames(.0331f),0.f);
		sends.assign(8192,0.f); // SDL requests 1024 device frames.
		tail=frames(.42f);
		alpha=1.f-std::exp(-2.f*3.141593f*2600.f/hz);
		Clear();
	}
	void Clear()
	{
		for (auto* buffer:{&history,&left,&right,&sends}) std::fill(buffer->begin(),buffer->end(),0.f);
		p=l=r=0; lowL=lowR=0.f; remaining=0; fed=false;
	}
	template<class T> void Collect(const T* stereo,int frames,float gain)
	{
		if (!gain) return;
		frames=std::min(frames,int(sends.size()));
		for (int i=0;i<frames;++i) sends[i]+=(float(stereo[2*i])+float(stereo[2*i+1]))*.5f*gain;
		fed=true;
	}
	template<class T> void Return(T* stereo,int frames,bool centered=false)
	{
		if (!fed && !remaining) return;
		if (fed) remaining=tail+std::min(frames,int(sends.size()));
		for (int i=0;i<frames && remaining>0;++i,--remaining) {
			float input=0;
			if (i<int(sends.size())) {input=sends[i]; sends[i]=0;}
			history[p]=input;
			const auto past=[&](int n){return history[(p+history.size()-tap[n])%history.size()];};
			const float earlyL=.115f*past(0)+.064f*past(2);
			const float earlyR=.105f*past(1)+.070f*past(3);
			lowL+=alpha*(left[l]-lowL); lowR+=alpha*(right[r]-lowR);
			const float backL=past(4), backR=past(5);
			// Diffuse the later arrivals through the damped delay lines.
			left[l]=earlyL+.31f*lowR+.14f*lowL+.16f*past(6);
			right[r]=earlyR+.33f*lowL-.12f*lowR+.17f*past(7);
			float wetL=earlyL+.63f*lowL+.23f*lowR, wetR=earlyR+.62f*lowR+.23f*lowL;
			if (centered) wetL=wetR=(wetL+wetR)*.5f+.09f*backL+.055f*backR;
			else {
				wetL=2.5f*wetL+.54f*backL+.15f*backR;
				wetR=2.5f*wetR+.15f*backL+.51f*backR;
			}
			add(stereo[2*i],wetL);
			add(stereo[2*i+1],wetR);
			if (++p==history.size()) p=0;
			if (++l==left.size()) l=0;
			if (++r==right.size()) r=0;
		}
		fed=false;
	}
private:
	static void add(float& dst,float x) { dst+=x; }
	static void add(Sint16& dst,float x) {
		dst=Sint16(std::lround(std::max(-32768.f,std::min(32767.f,float(dst)+x*32768.f))));
	}
};
