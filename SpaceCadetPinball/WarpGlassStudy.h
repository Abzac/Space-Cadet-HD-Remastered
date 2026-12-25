// Space Warp. Fit the generated material separately to the existing seat.
// The lit state uses the glass transmission of the very same star inlay.
namespace spaceWarp
{
float smooth(float x)
{
    x=Clamp(x,0.f,1.f);
    return x*x*(3.f-2.f*x);
}
Rgb over(Rgb a,Rgb b,float t)
{
    return {a.r+t*(b.r-a.r), a.g+t*(b.g-a.g), a.b+t*(b.b-a.b)};
}
Rgb texel(const SDL_Surface* mat,float x,float y)
{
    const auto p=static_cast<const Uint8*>(mat->pixels)+int(y)*mat->pitch;
    return rgb(reinterpret_cast<const Uint32*>(p)[int(x)]);
}
Rgb sample(const SDL_Surface* mat,float dx,float dy,Rgb base,bool lit)
{
    // Projections in native 4x table space. The bronze flange and its slot
    // are stationary. Only the translucent centre receives the backlight.
    const float u=dx/22.45f,v=dy/15.75f,r=hypotf(u,v);
    if (r<1.f)
    {
        const auto glass=texel(mat,616.5f+484.f*u,647.f+385.f*v);
        const float crown=expf(-4.3f*(u*u+v*v));
        const Rgb resting{glass.r*(.99f+.08f*crown),glass.g+12.f*crown,glass.b*1.07f+13.f*crown};
        if (!lit) return resting;
        // The pearly insert absorbs green light. Preserve the soft reflection
        // above it and scatter the transmitted light inside the acrylic.
        const float window=smooth((glass.b-.9f*glass.r-2.f)/32.f);
        const float deposit=glass.r+.18f*glass.g;
        // The lower half of the glass is darker. Tighten the transition only
        // at the five fading tips, leaving the central star and upper reflection alone.
        const float tips=smooth((r-.42f)/.18f)*smooth((v+.20f)/.16f);
        const float falloff=191.f-tips*(21.f+10.f*smooth(v*1.75f));
        const float star=smooth((deposit-52.f)/falloff)*(1.f-window);
        const float power=(1.f-star)*smooth((1.f-r)*2.8f);
        const float haze=expf(-12.f*(r-.38f)*(r-.38f));
        const Rgb glow{
            5.f+glass.r*.16f+power*(2.f+67.f*haze)+window*93.f,
            6.f+glass.g*.175f+power*(203.f+94.f*haze)+window*71.f,
            6.f+glass.b*.205f+power*(24.f+95.f*haze)+window*110.f};
        return over(resting,glow,smooth((1.f-r)*9.f));
    }
    const float q=hypotf(dx/26.85f,dy/18.05f);
    const float outer=hypotf(dx/39.65f,(dy+.2f)/26.55f);
    if (outer>=1.f) return base;
    if (q<1.f) {
        const float feather=smooth((r-1.f)*25.f);
        return over(texel(mat,616.5f+484.f*u/r,647.f+385.f*v/r),{17,23,17},feather);
    }
    if (lit) return base;
    const float t=(q-1.f)/(q-outer);
    const float px=dx/26.85f/q,py=dy/18.05f/q;
    const float ox=dx/39.65f/outer,oy=(dy+.2f)/26.55f/outer;
    const auto brass=texel(mat,(1.f-t)*(617.f+500.f*px)+t*(619.f+577.f*ox),
                               (1.f-t)*(647.f+397.f*py)+t*(665.f+460.f*oy));
    // Roll the flat flange into a rounded bevel at the outer edge.
    const float relief=1.f+.13f*expf(-32.f*(t-.76f)*(t-.76f))-.16f*expf(-14.f*t*t)-.23f*smooth((t-.86f)/.14f);
    return {brass.r*relief,brass.g*.88f*relief,brass.b*.76f*relief};
}

void paint(const SDL_Surface* mat,SDL_Surface* target,bool lit,int x0,int y0,int w,int h)
{
    if (!mat || !target || S!=4 || w!=52 || h!=40 || x0<0 || y0<0 ||
        x0+w>target->w || y0+h>target->h) return;
    // The table plate includes the flange. The rollover uses its original
    // z map and coverage; neither its contact shape nor its timer is touched.
    const int pad=lit ? 0 : 14;
    if (x0<pad || y0<pad || x0+w+pad>target->w || y0+h+pad>target->h) return;
    constexpr int n=8;
    for(int y=-pad;y<h+pad;++y)
    {
        auto row=reinterpret_cast<Uint32*>(static_cast<Uint8*>(target->pixels)+(y+y0)*target->pitch)+x0;
        for(int x=-pad;x<w+pad;++x)
        {
            const Rgb base=rgb(row[x]);
            Rgb sum{};
            for(int j=0;j<n;++j) for(int i=0;i<n;++i)
            {
                const auto c=sample(mat,x+(i+.5f)/n-26.f,y+(j+.5f)/n-19.8f,base,lit);
                sum.r+=c.r; sum.g+=c.g; sum.b+=c.b;
            }
            row[x]=pixel(sum.r/(n*n),sum.g/(n*n),sum.b/(n*n),row[x]>>24);
        }
    }
}
}
