// Space Warp rollover: the same eight-point insert is front-lit at rest
// and seen in silhouette against the green lamp on contact.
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

Rgb sample(float u,float v,Rgb base,bool lit)
{
    const float r=hypotf(u,v);
    if(r>=.98f) return base;
    constexpr float step=.7853981634f;
    const float angle=atan2f(v,u);
    const int arm=int(roundf(angle/step));
    const float local=angle-step*arm;
    const float along=r*cosf(local), across=r*sinf(local);
    const float tip=(arm%2) ? .755f : ((arm%4) ? .69f : .805f);
    constexpr float waist=.285f;
    const float end=waist*.92387953f, halfWidth=waist*.38268343f;
    const float d=halfWidth*(tip-along)/(tip-end)-fabsf(across);
    const float star=smooth(.5f+d/.043f);
    const float glint=expf(-11.f*(u+.24f)*(u+.24f)-51.f*(v+.365f)*(v+.365f));
    const float streak=expf(-9.f*(u+.3f)*(u+.3f)-148.f*(v+.47f+.19f*u)*(v+.47f+.19f*u));
    const float heart=expf(-7.f*r*r);
    const float ridge=tanhf(62.f*across)*sinf(step*arm+1.07f);
    const float bevel=expf(-1350.f*d*d);
    if(!lit)
    {
        const float shine=expf(-57.f*(v+.036f)*(v+.036f)-2.5f*u*u);
        const float light=141.f+53.f*heart+61.f*shine-28.f*r-19.f*v+
                          48.f*ridge*smooth(3.2f*r)+25.f*glint-12.f*bevel;
        const Rgb silver{light+9.f,light+6.f+r*5.f,light-4.f-r*9.f};
        const float contact=smooth((d+.10f)/.085f);
        base=over(base,{5.f,34.f,22.f},.29f*contact);
        return over(over(base,silver,.96f*star),{209.f,255.f,235.f},.21f*streak);
    }

    // Light escapes between the spokes. A small screen reflection remains
    // above the star while the lamp is lit, just as on the resting dome.
    const float gap=cosf(4.f*local);
    const float petal=expf(-3.1f*gap*gap-8.f*(r-.54f)*(r-.54f));
    const float focus=expf(-50.f*(r-.335f)*(r-.335f));
    const float room=glint*23.f+streak*34.f;
    const float caustic=expf(-28.f*u*u-68.f*(v-.28f)*(v-.28f));
    const Rgb glass{6.f+room+petal*20.f+focus*petal*(61.f+184.f*caustic),
                    105.f+54.f*(1.f-r*r)+petal*151.f+room,
                    28.f+petal*(52.f+focus*(83.f+156.f*caustic))+room};
    const float shade=27.f+15.f*ridge+15.f*heart+room+37.f*bevel+caustic*32.f;
    const Rgb fill=over(glass,{shade,shade+9.f,shade+3.f},star);
    return over(base,fill,smooth((.98f-r)/.15f));
}

void paint(SDL_Surface* target,bool lit,int x0,int y0,int w,int h)
{
    if(!target || S!=4 || w!=52 || h!=40 || x0<0 || y0<0 ||
       x0+w>target->w || y0+h>target->h) return;
    // The projected centre is shared by the table plate and the lit sprite.
    // Only the inside of the glass is changed. Preserve mask, depth and bezel.
    constexpr int n=4;
    for(int y=0;y<h;++y)
    {
        auto row=reinterpret_cast<Uint32*>(static_cast<Uint8*>(target->pixels)+(y+y0)*target->pitch)+x0;
        for(int x=0;x<w;++x)
        {
            const Rgb base=rgb(row[x]);
            Rgb sum{};
            for(int j=0;j<n;++j) for(int i=0;i<n;++i)
            {
                const float u=(x+(i+.5f)/n-26.1f)/20.f;
                const float v=(y+(j+.5f)/n-19.85f)/14.5f;
                const auto c=sample(u,v,base,lit);
                sum.r+=c.r; sum.g+=c.g; sum.b+=c.b;
            }
            row[x]=pixel(sum.r/(n*n),sum.g/(n*n),sum.b/(n*n),row[x]>>24);
        }
    }
}
}
