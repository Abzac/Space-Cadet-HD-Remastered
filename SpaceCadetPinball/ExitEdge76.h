#pragma once
// Ground-level clearance below the exit apron. All measurements are in
// 4x plate space. Follow the underside, not the highlight on top of it.
namespace exitEdge76 {
struct Knot { float y, x, slope; };
template<size_t N> inline float edge(float y, const Knot (&curve)[N]) {
    size_t i=1;
    while(i+1<N && y>curve[i].y)++i;
    const auto &a=curve[i-1], &b=curve[i];
    const float h=b.y-a.y, t=violetRamp::unit((y-a.y)/h), s=1.f-t;
    return a.x+(b.x-a.x)*t*t*(3.f-2.f*t)+h*t*s*(s*a.slope-t*b.slope);
}
// End points meet the retained depth at the first and last scanlines.
// The step in the artwork below the right curve is the head of the red post.
constexpr Knot right[]={
    {1006.5f,380.f,0.f},{1015.f,377.2f,-.5f},{1026.f,366.4f,-1.03f},
    {1045.f,351.1f,-.84f},{1064.f,333.7f,-.63f},{1078.f,327.f,-.35f},
    {1094.f,323.3f,-.15f},{1117.5f,320.6f,-.11f}
};
// Left opening is bounded by the return guide and the curved violet lip.
// The two curves overlap at the head of the slot, so it closes naturally.
constexpr Knot guide[]={
    {1015.5f,246.f,-.8f},{1039.f,227.2f,-.97f},{1054.f,211.9f,-.93f},
    {1066.f,201.4f,-.8f},{1083.f,188.4f,-.7f},{1103.f,176.f,-.52f},
    {1124.f,167.f,-.36f},{1148.f,158.8f,-.25f},{1175.5f,156.f,0.f}
};
constexpr Knot lip[]={
    {1015.5f,212.2f,.91f},{1035.f,228.1f,.56f},{1053.f,235.1f,.22f},
    {1071.f,236.7f,0.f},{1099.f,234.7f,-.14f},{1122.5f,229.84f,-.33f}
};

inline float opacity(int px,int py) {
    if(py<1006 || py>1175 || px<143 || px>=396)return -1.f;
    const float x=px+.5f,y=py+.5f;
    if(px>=306 && py<=1128) {
        float d=edge(y,right)-x;
        if(py>=1117 && px<349) {
            // Rounded head of the red post. Its steel fastener and the
            // opening below the apron retain their original depth.
            const float cap=330.5f+2.3f*violetRamp::soft((y-1122.f)/6.f);
            const float dx=std::max(0.f,x-cap), dy=std::max(0.f,1121.55f-y);
            d=std::max(d,3.2f-hypotf(dx,dy));
        }
        return fabsf(d)<13.f ? violetRamp::soft(.5f+d/1.75f) : -1.f;
    }
    if(px<=248 && py>=1015) {
        const float wall=edge(y,guide);
        const float plate=py<1122 ? edge(y,lip) : exitLip(py);
        if(fabsf(x-wall)<13.f || fabsf(x-plate)<14.f)
            return violetRamp::soft(.5f+std::max(wall-x,x-plate)/1.65f);
    }
    return -1.f;
}
} // namespace exitEdge76
