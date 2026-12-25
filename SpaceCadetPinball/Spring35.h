#pragma once

// The five-turn spring from study II, in original table coordinates. Reuse
// the DAT head travel, 4x frame bounds and depth, including sub-key frames.
namespace spring35
{
constexpr float seat = 414.24f, radius = 2.45f;
constexpr int turns = 5;
inline float shine(float t) { return expf(-t*t); }

// The static recess belongs to the five board palettes. Its two sides use
// the same centreline as the moving parts. Keep the red arrows outside it.
inline void socket(SDL_Surface* board)
{
	if (!study38::on || !board || S!=4 || board->w!=1460 || board->h!=1880) return;
	auto ramp=[](float d) { return Clamp(d+.5f,0.f,1.f); };
	auto mix=[](Rgb a,Rgb b,float k) {
		return Rgb{a.r+(b.r-a.r)*k,a.g+(b.g-a.g)*k,a.b+(b.b-a.b)*k};
	};
	for (int y=1524; y<1664; ++y)
	{
		auto row=reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(board->pixels)+y*board->pitch);
		const float cy=y+.5f, axis=327.15f*S+.147f*(cy-381*S);
		// The old outer edge wanders outwards by four pixels near the
		// fourth and fifth arrow. Stop in the gap before each arrowhead.
		const float cleanup=25.85f+.064f*Clamp(cy-1569.f,0.f,62.f);
		for (int i=int(axis)-26; i<=int(axis)+31; ++i)
		{
			const float x=i+.5f-axis, a=fabsf(x);
			const Rgb old=rgb(row[i]);
			// Signed distance to a rounded U. At the bottom the metal
			// washer ends at 1659.88, leaving a little over four pixels
			// for its seat and the crimson return in the visible frame.
			auto edge=[&](float half,float end,float radius) {
				const float u=a-half+radius,v=cy-end+radius;
				return hypotf(std::max(0.f,u),std::max(0.f,v))
					+std::min(0.f,std::max(u,v))-radius;
			};
			// Blend the two shoulders into the sloped lip instead of
            // leaving square corners where the red strip turns down.
            const float top=cy-1530.15f+.055f*x;
            const float bend=4.2f-Clamp(top,0.f,4.2f);
            const float shoulder=4.2f-sqrtf(std::max(0.f,4.2f*4.2f-bend*bend));
            const float outer=edge(20.5f+shoulder,1663.85f,9.3f);
			const float inner=edge(15.2f,1661.04f,4.f);
			const float lip=ramp(-outer)*ramp(inner);
			const float grain=float((i*97+y*61+i*y)%13-6)*.52f;
			Rgb col=mix({10+grain,11+grain,16+grain},
				{157+grain+21*shine((inner-2.2f)/2.5f),5+grain,8+grain},lip);
			const float repaint=ramp((x<0?22.f+shoulder:cleanup)-a)*ramp((top+0.3f)*.59f);
			col=mix(old,col,repaint);
			// A recessed steel channel with a shaded bevel. Continue the
			// recess past the original painted stop to the actual washer.
			const float inset=std::max(edge(15.13f,1661.02f,3.8f)+15.13f,1524.f+14.f-cy);
			const float trim=(x<0 ? 99.f : 71.f)*shine((inset-13.53f)/.92f)
                + 49.f*shine((cy-1525.0f+.046f*x)/.84f)*shine((x+4.f)/7.f);
			const float v=19+13*shine((x+9.6f)/3.7f)+trim-9*shine((a-12.15f)/1.15f)+grain*.22f;
			col=mix(col,{v-1,v+1,v+5},ramp(15.13f-inset));
			row[i]=pixel(col.r,col.g,col.b,row[i]>>24);
		}
	}
}

struct Helix
{
	// A slice through the near half of one turn, swept by a circular wire.
	// Mirroring this slice about the turn gives the portion behind the rod.
	struct Slice { float center, half; };
	static constexpr int scale = 64;
	Slice band[3*scale+9];
	float start, step;

	explicit Helix(float head) : start(head + 1.90f), step((seat - start) / turns)
	{
		const float wire = std::min(.615f, step * .365f);
		// First accumulate the two envelope limits, then convert to center/radius.
		for (auto& s : band) s = {step, -step};
		for (int i = 0; i <= 80; ++i)
		{
			const float t = float(i) / 80, u = -radius * cosf(t*3.14159265f);
			const float y = .5f * step * t;
			for (int j = 0; j < int(std::size(band)); ++j)
			{
				const float dx = float(j) / scale - u;
				if (fabsf(dx) >= wire) continue;
				const float d = sqrtf(wire*wire - dx*dx);
				band[j].center = std::min(band[j].center, y-d);
				band[j].half = std::max(band[j].half, y+d);
			}
		}
		for (auto& s : band) s = { (s.half+s.center)*.5f, (s.half-s.center)*.5f };
	}

	float strand(float y, float c, float half) const
	{
		const float k = Clamp(floorf((y-start-c)/step + .5f), 0.f, float(turns-1));
		return (y-start-c-k*step) / half;
	}

	bool sample(float x, float y, Rgb& c) const
	{
		const float a = fabsf(x);
		if (a>3.10f) return false;
		// Seat and moving washer overlap the two cut ends.
		const bool top = y <= start+.27f;
		if (top || fabsf(y-seat-.19f) < .54f)
		{
			// Tightest lateral clearances within the DAT key rectangles are
			// 2.73 at the tip and 2.86 at the fixed seat. Keep both lips intact.
			const float u = x / (top ? 2.71f : 2.84f);
			const float v = top ? (y-start+.27f)/.54f : (y-seat-.19f)/.54f;
			if (fabsf(u) > 1.f-.076f*v*v) return false;
			const float b = 50 + 77*std::max(0.f,1-v*v) + 77*shine((u+.42f)/.25f)
			                + 61*shine((u-.59f)/.31f) - 36*shine(u/.28f);
			c = {b, b+5, b+10};
			return true;
		}
		if (y>seat+.73f) return false;
		const auto& s = band[int(a*scale+.5f)];
		if (s.half<=0) return false;
		const float cy = x>=0 ? s.center : .5f*step-s.center;
		const float front = strand(y, .5f*step+cy, s.half);
		const float back = strand(y, .5f*step-cy, s.half);
		const bool nearWire = fabsf(front)<=1;
		// The dark return passes *behind* the piston. Only the bright front
		// of each turn can cross the shaft or cast a shadow on its face.
		if (!nearWire && a<1.035f)
		{
			const float u = x/1.035f;
			const float shadow = 1-.64f*shine((front-1.42f)/.76f);
			const float b = shadow*(37+103*sqrtf(1-u*u)+95*shine((u+.35f)/.32f)+34*shine((u-.62f)/.22f));
			c = {b*.91f, b*.97f+2, b+5};
			return true;
		}
		const float v = nearWire ? front : back;
		if (fabsf(v)>1.f) return false;
		const float end = Clamp((a-radius)/.62f,0.f,1.f);
		const float b = (47 + 118*sqrtf(1-v*v) - 24*v + 85*shine((v+.31f)/.36f)
		                 + 18*shine((x+1.8f)/.56f))*(1-.48f*end);
		float light = 1;
		if (!nearWire)
		{
			// Shaft casts to the right, with a shorter falloff on the left.
			const float side = x>0 ? .88f : .45f;
			light = (.65f + .27f*end)*(1-.52f*shine((a-1)/side))*(1-.42f*shine((front-1.5f)/.89f));
		}
		c = {b*light*.93f, b*light+3, b*light*1.04f+9};
		return true;
	}
};

inline void install()
{
	if (springFrames.size()!=SpringLast+1 || springFrames.front().box.YPosition!=381 ||
	    springFrames.front().box.XPosition!=324 || springFrames.back().box.YPosition!=405) return;
	for (int phase=0; phase<=SpringLast; ++phase)
	{
		auto& frame = springFrames[phase];
		const int key = phase/SpringSteps, sub = phase%SpringSteps;
		const float travel = float(sub)/SpringSteps;
		const float y0 = float(springFrames[key*SpringSteps].box.YPosition);
		const float y1 = float(springFrames[std::min(SpringLast,(key+1)*SpringSteps)].box.YPosition);
		const float head = y0+(y1-y0)*travel;
		const Helix coil(head);
		auto& fixed = assets.at(pb::record_table->GetBitmap(473+key)).current();
		const int w = frame.box.Width*S, h = frame.box.Height*S;
		for (int j=0; j<h; ++j)
		{
			const float y = frame.box.YPosition + float(j)/S;
			// In the new socket the legacy shaft must not pierce the red return.
			if (!study38::on && y>=seat+.73f) continue;
			auto row = sub ? frame.pixels.data()+j*w : reinterpret_cast<uint32_t*>(
				static_cast<uint8_t*>(fixed.image->pixels)+j*fixed.image->pitch);
			if (y+.5f/S<head+1.f)
			{
				// A single red rubber pad above the steel washer, following
				// the moving head in the native mask and every subframe.
				if (study38::on) for (int i=0;i<w;++i)
				{
					const float u=frame.box.XPosition+(i+.5f)/S-(327.15f+.147f*(y-381.f));
					const float v=y+.5f/S-head;
					const float roll=shine((v-.40f)/.39f);
                    const float key=shine((u+.92f)/1.04f)*shine((v-.29f)/.25f);
                    const float lip=1.f-.27f*Clamp((fabsf(u)-2.f)/.68f,0.f,1.f);
                    const float red=lip*(137.f+82.f*roll+34.f*key-26.f*v);
                    row[i]=pixel(red,10.f+13.f*roll+35.f*key,12.f+11.f*roll+28.f*key,row[i]>>24);
				}
				continue;
			}
			for (int i=0; i<w; ++i)
			{
				constexpr int aa=3;
				int n=0;
				Rgb sum{};
				for (int sy=0; sy<aa; ++sy)
				{
					const float gy = y+(sy+.5f)/(aa*S);
					const float u = frame.box.XPosition+float(i)/S-(327.15f+.147f*(gy-381.f));
					if (u>3.10f || u<-3.10f-1.f/S) continue;
					for (int sx=0; sx<aa; ++sx)
					{
						Rgb c;
						if (!coil.sample(u+(sx+.5f)/(aa*S),gy,c)) continue;
						sum.r+=c.r; sum.g+=c.g; sum.b+=c.b; ++n;
					}
				}
				const auto alpha=uint8_t((n*255+aa*aa/2)/(aa*aa));
				row[i] = n ? pixel(sum.r/n,sum.g/n,sum.b/n,alpha) : 0;
				if (!sub) fixed.coverage[j*w+i]=alpha;
			}
		}
	}
}
} // namespace spring35
