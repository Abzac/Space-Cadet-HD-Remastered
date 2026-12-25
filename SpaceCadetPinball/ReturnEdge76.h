#pragma once

// HD pixel coordinates relative to the plate. The moving ball and the
// contact shadow use the same subpixel edge, independent of lamp state.
namespace returnEdge76 {
struct Point { float x, y; };

inline float segmentSquared(Point p, Point a, Point b)
{
    const float dx=b.x-a.x, dy=b.y-a.y;
    const float u=p.x-a.x, v=p.y-a.y;
    const float t=violetRamp::unit((u*dx+v*dy)/(dx*dx+dy*dy));
    const float x=u-t*dx, y=v-t*dy;
    return x*x+y*y;
}

inline float side(Point p, Point a, Point b)
{
    return (p.y-a.y)*(b.x-a.x)-(p.x-a.x)*(b.y-a.y);
}

inline float coverage(float d)
{
    return violetRamp::soft(.5f+d/1.55f);
}

inline float opacity(int px, int py)
{
    if (py<1109 || py>=1394) return -1.f;
    const float x=px+.5f, y=py+.5f;
    const float u=x<730.f ? x : 1460.f-x;

    if (u>=380.f && u<535.f) {
        // The two slingshots share one silhouette. These are the centres
        // of the three corner radii on the metal rim, not the screws.
        constexpr Point a{416.7f,1134.1f}, b{401.5f,1307.2f}, c{501.5f,1370.7f};
        const Point p{u,y};
        if (side(p,a,b)<=0.f && side(p,b,c)<=0.f && side(p,c,a)<=0.f)
            return 1.f;
        const float d2=std::min(segmentSquared(p,a,b),
                       std::min(segmentSquared(p,b,c),segmentSquared(p,c,a)));
        return coverage(12.85f-sqrtf(d2));
    }

    if (px>=1116 && px<1186 && py>=1110 && py<1376) {
        // Follow the red bar all the way to its round screw end. A separate
        // short metal saddle joins the post to the existing wire mask.
        // The last depth cell behind its foot ends at scanline 1363.
        // Include that cell even when only the ball's rim touches it.
        const Point p{x,y};
        const float bar=10.55f-sqrtf(segmentSquared(p,{1139.46f,1130.65f},{1160.65f,1333.15f}));
        if (py<1327) return coverage(bar);
        const float saddle=7.58f-sqrtf(segmentSquared(p,{1146.8f,1347.2f},{1160.9f,1335.75f}));
        return coverage(std::max(bar,saddle));
    }
    return -1.f;
}
}
