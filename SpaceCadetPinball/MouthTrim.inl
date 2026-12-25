// The scoop has an open floor. End the two side rails independently and
// let the blue guide stop at the dark opening. Composited under the ball.
constexpr int mx=1005,my=902,mw=72,mh=49;
SDL_Texture* trim=nullptr;
void buildMouth(){
    uint32_t samples[mw*mh]{};
    for(int j=0;j<mh;j++)for(int i=0;i<mw;i++){
        const float x=float(mx+i),y=float(my+j);
        const float edge=909.45f+.649f*(x-1010.f);
        const float h=y-edge;
        const float blue=smooth((x-1044.4f+.32f*(y-946.f))/2.6f)*smooth((1058.f-.34f*(y-945.f)-x)/3.4f);
        const float open=smooth((h-.15f)/3.0f);
        float k=smooth((x-1008.1f)/1.8f)*smooth((1060.1f-x)/1.6f)*smooth((h+4.0f)/1.55f)*smooth((4.65f-h)/1.85f);
        const float cuff=smooth((x-1046.f)/2.3f)*smooth((1059.f-x)/2.f)*smooth((y-934.f)/2.f)*smooth((948.f-y)/3.f);
        k=std::max(k,cuff);
        const float br=blue*open*60.f;
        const float scar=expf(-.5f*((x-1030.f)/5.f)*((x-1030.f)/5.f));
        Rgb color={4.f+10.f*open+br*.68f,3.8f+(16.f+6.f*scar)*open+br*.69f,4.4f+(33.f+10.f*scar)*open+br};
        // Continue the right metal cheek along its existing tangent.
        // Fit the centreline and thickness to the undamaged y=920..932 segment.
        // Fade across the true normal at the toe and mask the old tip on both sides.
        const float d=x-(1065.005f-.59653f*(y-935.5f));
        const float along=(y-942.0f)-.44f*d;
        const float end=smooth((y-929.5f)/4.0f)*smooth((945.2f-y)/2.3f)*
            smooth((5.1f-fabsf(d+.25f))/1.5f);
        const float cap=smooth((1.20f-along)/2.15f);
        const float m=(134.f+7.f*smooth((y-932.f)/7.f))*expf(-.39f*d*d)*cap;
        const float side=smooth((d-.4f)/2.65f)*smooth((943.f-y)/6.5f);
        const float lip=smooth((h+.5f)/3.5f);
        Rgb metal{4.f+35.f*side+5.f*lip+1.053f*m,3.f+21.f*side+8.f*lip+.98f*m,4.f+18.f*side+21.f*lip+.936f*m};
        const float alpha=end+k*(1-end);
        if(alpha>0.f){
            const float a=end/alpha;
            samples[j*mw+i]=pixel(color.r+a*(metal.r-color.r),color.g+a*(metal.g-color.g),
                                 color.b+a*(metal.b-color.b),channel(255.f*alpha));
        }
    }
    trim=SDL_CreateTexture(winmain::Renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STATIC,mw,mh);
    if(trim){
        SDL_SetTextureBlendMode(trim,SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(trim,SDL_ScaleModeLinear);
        if (SDL_UpdateTexture(trim,nullptr,samples,4*mw) != 0) {
            SDL_DestroyTexture(trim);
            trim=nullptr;
        }
    }
}
