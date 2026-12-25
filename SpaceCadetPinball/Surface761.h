#pragma once
// Recover sub-pixel coverage across the discontinuities of the native
// depth map. Never interpolate a raised rail down into the lane beneath it.
// Authored HD masks and moving objects take precedence.
namespace surface761 {
constexpr int W=1460,H=1664;
struct Layer { uint16_t z; uint8_t cumulative; };
struct Edge { uint16_t front,back; uint32_t first; };
static std::vector<Layer> layers;
static std::vector<Edge> edges;
inline void prepare(const zmap_header_type* z){
    edges.clear();layers.clear();
    if(!z || z->Width*S!=W || z->Height*S<H)return;
    const auto normal=proj::CameraDirection({0,0,1});
    auto plane=[&](float x,float y){
        const auto v=proj::ViewRay(x+plateX/float(S),y+plateY/float(S));
        return -(normal.X*v.X+normal.Y*v.Y+normal.Z*v.Z);
    };
    if(plane(180,200)<.5f)return;
    edges.resize(W*H);
    // Compare heights normal to the table, not raw camera distances.
    std::vector<float> heights(z->Width*z->Height);
    for(int y=0;y<z->Height;y++)for(int x=0;x<z->Width;x++){
        auto packed=z->ZPtr1[y*z->Stride+x];
        if(packed!=65535)heights[y*z->Width+x]=proj::DepthDistance(packed)*plane(x+.5f,y+.5f);
    }
    float kernel[S][5];
    for(int f=0;f<S;f++)for(int i=0;i<5;i++){
        const float delta=i-2.f+.5f-(f+.5f)/S;
        kernel[f][i]=expf(-.5f*delta*delta/(.83f*.83f));
    }
    struct Tap { float h;int dx,dy; };
    for(int y=0;y<H/S && y<z->Height;y++)for(int x=0;x<W/S;x++){
        Tap p[169];int n=0;
        const float center=heights[y*z->Width+x];
        if(!center)continue;
        float lo=center,hi=center;
        for(int j=0;j<5;j++)for(int i=0;i<5;i++){
            if(unsigned(x+i-2)>=unsigned(z->Width) || unsigned(y+j-2)>=unsigned(z->Height))continue;
            const float h=heights[(y+j-2)*z->Width+x+i-2];
            if(h==0)continue;
            lo=std::min(lo,h);hi=std::max(hi,h);
            p[n++]={h,i,j};
        }
        // All valid samples participate, including the shallow slopes which
        // used to fall below the discontinuity threshold on the original plate.
        if(n<3)continue;
        // Estimate the tangent of an extended edge from paired gradients.
        // Grow the sampling window only along that tangent. Retain the
        // compact kernel at corners, studs, holes and close adjacent rails.
        float gx=0,gy=0,stretch=0;
        const bool flat=hi-lo<.10f;
        if(!flat && x>=7 && x+7<W/S && y>=7 && y+7<H/S){
            float energy=0;
            for(int j=-4;j<=4;j++)for(int i=-4;i<=4;i++){
                const auto a=&heights[(y+j)*z->Width+x+i];
                const float dx=a[1]-a[-1], dy=a[z->Width]-a[-z->Width];
                const float mag=hypotf(dx,dy);
                if(mag<.05f || mag>4.f)continue;
                const float w=1.f/(1.f+.18f*float(i*i+j*j));
                energy+=w*mag; gx+=w*dx;gy+=w*dy;
            }
            const float m=hypotf(gx,gy);
            if(m>.15f){
                gx/=m;gy/=m;
                const float match=violetRamp::soft((m/energy-.43f)/.51f);
                const float radius=.83f+2.65f*match;
                stretch=.5f/(.83f*.83f)-.5f/(radius*radius);
            }
            if(stretch>.005f){
                n=0;
                for(int j=-6;j<=6;j++)for(int i=-6;i<=6;i++){
                    if(fabsf(gx*i+gy*j)>3.6f)continue;
                    const float h=heights[(y+j)*z->Width+x+i];
                    if(h)p[n++]={h,i+2,j+2};
                }
            }else stretch=0.f;
        }
        if(!flat)std::sort(p,p+n,[](const Tap& a,const Tap& b){return a.h<b.h;});
        for(int j=0;j<S;j++)for(int i=0;i<S;i++){
            float total=0,weights[169],mean=0.f;
            for(int t=0;t<n;t++){
                if(stretch>0.f){
                    const float dx=p[t].dx-1.5f-(i+.5f)/S,dy=p[t].dy-1.5f-(j+.5f)/S;
                    const float tangent=dx*gy-dy*gx;
                    weights[t]=expf(-.5f*(dx*dx+dy*dy)/(.83f*.83f)+stretch*tangent*tangent);
                }else weights[t]=kernel[i][p[t].dx]*kernel[j][p[t].dy];
                total+=weights[t];
                if(flat)mean+=(p[t].h-center)*weights[t];
            }
            // Store the central part of the weighted depth distribution.
            // A screw, a sloping bevel and its wall can yield more than
            // two depths. Picking only the biggest jump leaves pinholes.
            const int u=x*S+i,v=y*S+j;
            const float den=plane((u+.5f)/S,(v+.5f)/S);
            if(den<.4f)continue;
            if(flat){
                const auto d=proj::NormalizeDepth((center+mean/total)/den);
                edges[v*W+u]={d,d,0};
                continue;
            }
            Edge e={0,0,uint32_t(layers.size())};
            float sum=0;
            int amount=0;
            // Integrate small depth variations within each face, but keep
            // separate heights across steps. No filtering across the gap.
            for(int t=0;t<n && amount<255;){
                const float h0=p[t].h;
                float mass=0.f,delta=0.f;
                do {
                    delta+=weights[t]*(p[t].h-h0);
                    mass+=weights[t++];
                }while(t<n && p[t].h-h0<.062f);
                sum+=mass;
                const int cover=int(255.f*violetRamp::soft(.5f+(sum/total-.5f)*2.65f)+.5f);
                if(cover<=amount)continue;
                const auto depth=proj::NormalizeDepth((h0+delta/mass)/den);
                if(!amount)e.front=depth;
                if(amount && depth==e.back)layers.back().cumulative=uint8_t(cover);
                else layers.push_back({depth,uint8_t(cover)});
                e.back=depth;amount=cover;
            }
            if(e.front==e.back)layers.resize(e.first);
            edges[v*W+u]=e;
        }
    }
    // The outlet is an oblique bore. The darker inside face cuts into
    // the left side, while the near lip projects up into the opening.
    // Reconstruct its two surfaces so that a descending ball crosses the
    // rim progressively, using its actual front depth, not a layer switch.
    const auto origin=proj::CameraPoint({0,0,0});
    const float ground=normal.X*origin.X+normal.Y*origin.Y+normal.Z*origin.Z;
    for(int y=1133;y<=1187;y++)for(int x=245;x<=305;x++){
        const float u=x+.5f,v=y+.5f,t=(v-1161.025f)/21.025f;
        const float h=(u-275.75f+8.08f*t)/21.9f;
        const float d=(hypotf(h,t)-1.f)*21.4f;
        if(d>6.f)continue;
        const float den=plane(u/S,v/S);
        const float lip=violetRamp::soft((h+.62f*t-.39f)/.54f);
        const float height=1.06f+.59f*lip;
        const auto top=proj::NormalizeDepth(-(ground+height)/den);
        const auto base=proj::NormalizeDepth(-ground/den);
        const auto amount=uint8_t(255.f*violetRamp::soft(.5f+d/1.65f)+.5f);
        edges[y*W+x]={amount?top:base,amount==255?top:base,uint32_t(layers.size())};
        if(amount && amount!=255){
            layers.push_back({top,amount});
            layers.push_back({base,255});
        }
    }
}
inline const Edge* edge(int x,int y){
    if(edges.empty()||unsigned(x)>=W||unsigned(y)>=H)return nullptr;
    auto& e=edges[y*W+x];
    return e.back?&e:nullptr;
}
inline float coverage(int x,int y,float face,uint16_t& depth){
    const Edge* e=edge(x,y);
    if(!e)return 0.f;
    depth=e->back;
    if(e->front==e->back || proj::DepthDistance(e->front)>face || proj::DepthDistance(depth)<=face)
        return 0.f;
    auto i=e->first;
    while(layers[i].cumulative<255 && proj::DepthDistance(layers[i+1].z)<=face)++i;
    return layers[i].cumulative/255.f;
}

// Short, measured sections where the visible overhang differs from the
// native Z. Positive distance points towards the raised face.
inline float profile(int px,int py,float altitude,bool upper){
    using violetRamp::soft;
    using exitEdge76::edge;
    using exitEdge76::Knot;
    const float x=px+.5f,y=py+.5f;
    auto aa=[](float d){return violetRamp::soft(.5f+d/1.6f);};
    if(altitude>.85f && py>=675 && py<1047 && px>=308 && px<=434){
        // Upper apron. The wall narrows into the return below the right
        // bumper. Keep the two protruding lugs on its inside edge.
        constexpr Knot inner[]={{675,327,2.1f},{690,356,1.35f},{709,375,.69f},
            {732,385,.24f},{754,388.1f,.04f},{779,387.1f,-.09f},{828,381,-.135f},
            {949,368.7f,-.105f},{975,365.5f,-.18f},{997,359.4f,-.46f},
            {1017,348,-.75f},{1047,322,-.83f}};
        constexpr Knot outer[]={{675,338,2.f},{690,364,1.32f},{709,379.5f,.64f},
            {736,389.4f,.22f},{779,394,.07f},{828,400,0},{952,386,-.15f},
            {985,375,-.57f},{1017,353,-.77f},{1047,326,-.84f}};
        const float side=edge(y,inner);
        const float reach=(y>=820 && y<965)?46.f:17.f;
        if(x>side-reach && x<edge(y,outer)+19.f){
            float d=std::min(x-side,edge(y,outer)-x);
            if(y>=792 && y<965){
                const float ear=std::min({(y-828.f+.749f*(x-381.f))*.8f,x-351.f,875.f-y});
                const float foot=std::min({x-342.f, y-925.f, 950.f-y});
                d=std::max({d,ear,foot,9.f-hypotf(x-359.f,y-851.f)});
            }
            return aa(std::min(d,edge(y,outer)-x));
        }
    }
    if(altitude>.54f && py>=1047 && py<1176 && px>=274 && px<358){
        // The glint marks the inside edge. Continue the same arc while
        // descending past the wall instead of exposing the old Z seam.
        constexpr Knot wall[]={{1047,322.f,-.83f},{1058,315.2f,-.46f},{1074,310.5f,-.16f},
            {1093,308.8f,-.06f},{1106,308.f,-.066f},{1121,306.65f,-.104f},
            {1137,304.78f,-.137f},{1148,302.65f,-.27f},{1156,299.85f,-.43f},
            {1164,295.9f,-.60f},{1170,291.8f,-.81f},{1176,285.55f,-1.30f}};
        const float h=edge(y,wall);
        if(x>h-12 && x<h+27)return aa(x-h);
    }
    if(altitude>.85f && py>=727 && py<801 && px>=218 && px<267){
        // The red guide and its silver side share a single rounded cap.
        // The dark slot in the floor behind it is below the ball.
        const float t=violetRamp::unit(((y-742.8f)*36.f-(x-244.5f)*5.5f)/(36.f*36.f+5.5f*5.5f));
        return aa(9.25f-hypotf(x-244.5f+5.5f*t,y-742.8f-36.f*t));
    }
    if(upper || altitude>=.06f)return -1.f;
    if(py>=1018 && py<1510 && px>=1178 && px<1256){
        const float left=1187.23f+.12567f*(y-1018.5f);
        if(fabsf(x-left)<6.f)return aa(x-left);
    }
    if(py>=1176 && py<1490 && px>=100 && px<166){
        const float side=156.65f-.15154f*(y-1176.5f);
        if(fabsf(x-side)<6.f)return aa(side-x);
    }
    if(py>=1129 && py<1231 && px>=320 && px<344){
        const float side=337.f-.09885f*(y-1129.5f);
        if(fabsf(x-side)<5.f)return aa(side-x);
    }
    if(py>=1193 && py<1263 && px>=209 && px<236){
        const float side=225.4f-.1285f*(y-1193.5f);
        if(fabsf(x-side)<6.f)return aa(x-side);
    }
    // Close the ground-side gap under the approach. The ramp itself
    // uses the upper path, selected once from the ball centre.
    if(py>=1390 && py<=1499 && px>=181 && px<=222){
        // The visible top starts below the native tip. Use the side
        // contour and round the end into the slanted silver guide.
        constexpr Knot side[]={{1400,201.f,-1.f},{1403,198.1f,-.65f},
            {1407,196.7f,-.17f},{1420,194.65f,-.14f},{1440,191.7f,-.135f},
            {1460,189.3f,-.105f},{1480,187.4f,-.073f},{1499,186.4f,-.06f}};
        constexpr Knot top[]={{198,1403.f,-1.f},{201.7f,1400.9f,0.f},{207,1402.6f,.2f},
            {211,1401.65f,0.f},{215,1403.45f,.68f},{222,1408.5f,.72f}};
        if(x<205.f || y<1418.f)return aa(std::min(x-edge(y,side),.88f*(y-edge(x,top))));
    }
    if(px>=579 && px<609 && py>=151 && py<174){
        const float h=154.8f+.545f*(x-581.6f);
        if(y>h-3.f && y<h+6.f && x>580.8f)return aa(.87f*(y-h));
    }
    if(py>=773 && py<830 && px>=378 && px<=420){
        // Continue the aperture past the old end of the ramp mask.
        // The small outward turn below the bar is the red return lip.
        constexpr Knot bend[]={{773,393,.08f},{787,394.8f,.17f},{801,397.8f,.1f},
            {812,401.3f,.49f},{823,405.f,.15f},{830,405.f,-.35f}};
        return aa(edge(y,bend)-x);
    }
    if(py>=528 && py<585 && px>=203 && px<=302){
        // The channel's steel wall reaches the underside of the deck.
        const float shoulder=279.8f+.31f*(y-529.f);
        if(x<shoulder+11.f && x>216.f){
            const float arch=528.1f+.00193f*(x-365.f)*(x-365.f);
            return aa(std::max(shoulder-x,y-arch));
        }
    }
    if(px>=462 && px<=644 && py>=529 && py<=780){
        // The screw above the outer edge is mounted in a rounded notch.
        // The rail beyond the screw follows the outside of the bend.
        constexpr Knot outer[]={{529,468,2.4f},{541,496,2.39f},{550,519,2.23f},{555,529,1.54f},
            {560,535,.92f},{565,538,.23f},{577,537,-.06f},{580,538,.37f},
            {595,546,.83f},{615,565,.9f},{635,582,.82f},{655,597,.67f},
            {675,609.5f,.6f},{695,621,.55f},{705,626.5f,.52f},{715,631,.26f},
            {724,632,.02f},{735,632,-.08f},{740,629,-.9f}};
        const float a=edge(y,outer);
        const float bolt=13.7f-hypotf(x-524.5f,y-575.f);
        const float d=std::min(std::max(a-x,bolt),(737.6f-.3064f*(x-630.f)-y)*.95f);
        if((x>a-22.f || (y<584 && x>516) || (y>642 && x>=515.f)) && x<a+13.f)return aa(d);
    }
    if(px>=1012 && px<1101 && py>=849 && py<925){
        // The underside of the scoop is angled, including the dark return
        // behind the bright bevel. Do not cut through the middle of the cap.
        const float t=x-1023.f;
        const float face=(883.3f+.644f*t-y)*.84f;
        const float back=(y-839.5f-.622f*(t-28.f))*.85f;
        const float left=(t+.68f*(y-879.f)+2.f)*.83f;
        const float right=(1093.2f-x-.64f*(y-890.f))*.84f;
        if(t>-10.f && right>-6.f && left>-6.f && back>-4.f)
            return aa(std::min({face,back,left,right}));
    }
    if(px>=1098 && px<1193 && py>=997 && py<1045){
        // Slanted underside of the plunger strap and the rounded post.
        const float h=x-1145.f;
        const float underside=(1025.2f-.479f*h+.0011f*h*h-y)*.90f;
        const float stud=16.8f-hypotf(x-1123.f,y-1019.f);
        const float skirt=(1185.7f+.115f*(y-1007.f)-x);
        if(x>=1120.f && skirt>2.f)return aa(std::max(underside,stud));
        if(x<1120.f && y>1009.f)return aa(stud);
    }
    return -1.f;
}
} // namespace surface761
