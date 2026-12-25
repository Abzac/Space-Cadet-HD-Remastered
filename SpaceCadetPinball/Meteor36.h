#pragma once

namespace meteor36 {
// The two printed meteor heads have different outlines. Borrow only the
// broad red shading from the left one, using this plate's own palette.
inline void install(SDL_Surface* board) {
    if (!board || board->w!=1460 || board->h!=1880) return;
    using decals35::row;
    auto luma=[](Rgb c){ return .2126f*c.r + .7152f*c.g + .0722f*c.b; };
    float mean=0;
    int count=0;
    for (int j=-10;j<=10;++j) for (int i=-10;i<=10;++i) {
        if (i*i+j*j>100) continue;
        mean+=luma(rgb(row(board,1448+j)[974+i]));
        ++count;
    }
    mean/=count;
    for (int y=1435;y<=1463;++y) for (int x=960;x<=988;++x) {
        // Stay inside the dark keyline and clear of the diagonal guide.
        if ((x-978)*(x-978)+(y-1445)*(y-1445)>19*19 || x+y>2442) continue;
        auto& dst=row(board,y)[x];
        const auto src=rgb(dst);
        const float amount=decals35::unit((std::min(src.g,src.b)-50.f)/34.f);
        if (!amount) continue;

        const int u=486+int(roundf((974-x)*.80f));
        const int v=1446+int(roundf((y-1448)*.72f));
        Rgb ink{};
        for (int j=-1;j<=1;++j) for (int i=-1;i<=1;++i) {
            const auto c=rgb(row(board,v+j)[u+i]);
            ink.r+=c.r; ink.g+=c.g; ink.b+=c.b;
        }
        // Keep the right-hand grain, rim sheen and a trace of its red fleck.
        const float light=(luma(src)-mean)*.66f;
        const float fleck=(src.r-116.f)*.09f;
        const Rgb tint={ink.r/9+light+fleck, ink.g/9+light-.25f*fleck, ink.b/9+light-.25f*fleck};
        const auto out=decals35::mix(src,tint,amount);
        dst=pixel(out.r,out.g,out.b,dst>>24);
    }
}
}
