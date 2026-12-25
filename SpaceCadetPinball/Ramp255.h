#pragma once
// Only the wide yellow bridge below the violet entrance. The source rectangle
// ends at x=499, y=819, before either bevel closes. Pad its HD surface only;
// the DAT, collision geometry and original glass texels stay untouched.
namespace ramp255 {
constexpr int x0=392,y0=748,W=116,H=84;

// The top padding is one native row, handled by the existing mounted pass.
rectangle_type mounted(const render_sprite& sprite) {
    auto r=sprite.HdRect();
    auto it=assets.find(sprite.Bmp);
    if(it!=assets.end() && it->second.group==255 && it->second.mountY==-1){
        r.Width=W/S;r.Height=H/S;
    }
    return r;
}
void corners(SDL_Surface* dst,Layer* lamp=nullptr){
    using violetRamp::mix;
    using violetRamp::soft;
    using violetRamp::row;
    if(!dst || (!lamp && (dst->w!=1460 || dst->h!=1880)))return;
    const int ox=lamp?x0:0,oy=lamp?y0:0;
    for(int y=y0;y<y0+H;++y)for(int x=x0;x<x0+W;++x){
        if(y>=752 && y<820 && x<500)continue;
        // Straight edge fits from undamaged rows. Use the same projected
        // samples for both states, offset parallel to the long / short edges.
        const float u=x+.5f,t=float(y-819);
        const float side=y<752 ? (u-341.60f+2.14141f*t)*.423f
                                : (423.96f-u-2.14239f*t)*.423f;
        const float end=y>=820 ? (u-404.12f-.47208f*t)*.904f
                                : (522.01f+.46820f*t-u)*.906f;
        const float a=soft(.5f+std::min(side,end)/1.50f);
        if(a<=0.f)continue;
        const int ax=x+(y>=820 ? 30 : -15),ay=y+(y>=820 ? -14 : 7);
        const int bx=x+(y>=820 ? -4 : x>=500 ? -7 : 7);
        const int by=y+(y>=820 ? -9 : x>=500 ? -15 : 15);
        const auto longEdge=rgb(row(dst,ay-oy)[ax-ox]);
        const auto shortEdge=rgb(row(dst,by-oy)[bx-ox]);
        auto c=mix(longEdge,shortEdge,soft(.5f+(side-end)*.65f));
        auto& d=row(dst,y-oy)[x-ox];
        if(lamp){
            const int k=(y-y0)*W+x-x0;
            lamp->coverage[k]=uint8_t(channel(255.f*a));
            const int sx=Clamp(x,392,499),sy=Clamp(y,752,819);
            lamp->depth[k]=lamp->depth[(sy-y0)*W+sx-x0];
        } else c=mix(rgb(d),c,a);
        d=pixel(c.r,c.g,c.b);
    }
}
bool extend(SpriteArt& art){
    auto& l=art.frames[0];auto old=l.image;
    if(!old || !l.authored || S!=4 || old->w!=108 || old->h!=68 ||
       art.mountX || art.mountY || l.coverage.size()!=108*68 || l.depth.size()!=108*68)return false;
    auto image=SDL_CreateRGBSurfaceWithFormat(0,W,H,32,SDL_PIXELFORMAT_ARGB8888);
    if(!image)return false;
    SDL_FillRect(image,nullptr,0);
    std::vector<uint8_t> alpha(W*H,0);
    std::vector<uint16_t> depth(W*H,65535);
    for(int j=0;j<68;++j){
        std::copy_n(violetRamp::row(old,j),108,violetRamp::row(image,j+4));
        std::copy_n(l.coverage.begin()+j*108,108,alpha.begin()+(j+4)*W);
        std::copy_n(l.depth.begin()+j*108,108,depth.begin()+(j+4)*W);
    }
    l.image=image;l.coverage.swap(alpha);l.depth.swap(depth);
    SDL_FreeSurface(old);
    art.mountY=-1;
    corners(l.image,&l);
    return true;
}
}
