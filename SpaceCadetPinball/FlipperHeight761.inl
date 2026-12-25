// Fit each moving bat in sprite space. The native depth has two nearly flat
// levels (0.18 at the skirt, 0.70 at the face), but its four-texel islands
// cross the new rubber. Reconstruct the bevel from the HD materials once,
// with the final camera. Keep the original depth for lighting, colour and reflections.
namespace flipperHeight761 {
inline void prepare(const gdrv_bitmap8& board)
{
    if (S != 4 || board.Width * S != 1460 || board.Height * S != 1880) return;
    const auto normal = proj::CameraDirection({0,0,1});
    const float ground = dot(normal, proj::CameraPoint({0,0,0}));
    if (ground >= -1.f) return;
    // A soft transition about the face/skirt seam. A bright glint on the
    // rubber must not turn into a peak, nor a screw into a depression.
    constexpr int radius = 10;
    float weights[radius+1], total = 0.f;
    for (int j=0; j<=radius; ++j) {
        weights[j] = expf(-.5f*j*j/(3.25f*3.25f));
        total += (j==0 ? 1.f : 2.f)*weights[j];
    }
    for (auto& f:weights) f/=total;
    struct Sample { float face,solid; };
    for (auto& pair:assets) {
        auto& art = pair.second;
        if (art.group<355 || art.group>370) continue;
        auto& l = art.frames[0];
        if (!l.authored || !l.image || l.coverage.empty()) continue;
        const int w=l.image->w, h=l.image->h;
        if (l.coverage.size()!=size_t(w)*h || l.depth.size()!=l.coverage.size()) continue;
        const int x0=plateX+(pair.first->XPosition-board.XPosition+art.mountX)*S;
        const int y0=plateY+(pair.first->YPosition-board.YPosition+art.mountY)*S;
        std::vector<Sample> material(w*h), horizontal(w*h);
        for (int y=0;y<h;++y) {
            const auto line = violetRamp::row(l.image,y);
            for (int x=0;x<w;++x) {
                const int k=y*w+x;
                const auto c=rgb(line[x]);
                const float a=l.coverage[k]/255.f;
                const float ivory=violetRamp::soft((c.g-.40f*c.r)/std::max(1.f,.32f*c.r));
                material[k]={a*ivory,a};
            }
            for (int x=0;x<w;++x) {
                auto& p=horizontal[y*w+x];
                for (int u=std::max(0,x-radius);u<=std::min(w-1,x+radius);++u) {
                    const auto v=material[y*w+u];
                    const float t=weights[abs(u-x)];
                    p.face+=v.face*t;
                    p.solid+=v.solid*t;
                }
            }
        }
        // Keep the hard cap flat, the red shoulder lower and gently rounded.
        // Alpha is applied separately at rasterisation; never multiply Z by it.
        if (l.clipDepth.size()!=l.depth.size()) l.clipDepth=l.depth;
        for (int y=0;y<h;++y) for (int x=0;x<w;++x) {
            const int k=y*w+x;
            if (l.coverage[k]<=fringeAlpha || l.depth[k]==65535) continue;
            Sample p{};
            for (int v=std::max(0,y-radius);v<=std::min(h-1,y+radius);++v) {
                const auto q=horizontal[v*w+x];
                const float t=weights[abs(v-y)];
                p.face+=q.face*t;
                p.solid+=q.solid*t;
            }
            const float edge=violetRamp::soft((p.solid-.43f)/.56f);
            const float height=.18f+.115f*edge+.405f*p.face;
            const auto ray=proj::ViewRay((x0+x+.5f)/S,(y0+y+.5f)/S);
            const float den=dot(ray,normal);
            if (den>=-.4f) continue;
            const auto z=proj::NormalizeDepth((ground+height)/den);
            if (z!=65535 && z) l.clipDepth[k]=z;
        }
#ifdef SPACECADET_CLIP_AUDIT
        if (SDL_getenv("SEAM_GLASS") && SDL_getenv("SPACECADET_VERIFY_DIR")) {
            const std::string folder=SDL_getenv("SPACECADET_VERIFY_DIR");
            const auto name=folder+"/flipper-"+std::to_string(art.group)+".bin";
            if (auto file=SDL_RWFromFile(name.c_str(),"wb")) {
                const int header[]={x0,y0,w,h};
                SDL_RWwrite(file,header,sizeof header,1);
                SDL_RWwrite(file,l.coverage.data(),1,l.coverage.size());
                SDL_RWwrite(file,l.clipDepth.data(),sizeof(uint16_t),l.clipDepth.size());
                SDL_RWclose(file);
            }
        }
#endif
    }
}
} // namespace flipperHeight761
