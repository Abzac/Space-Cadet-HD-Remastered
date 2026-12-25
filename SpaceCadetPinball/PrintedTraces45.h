#pragma once
#include <initializer_list>

// Fine teal lines on the fixed plate, in the same 4x space as the inserts.
// Sample the surviving print on each plate independently. In particular,
// the SDR plates and the high-saturation release plate use different ink.
namespace printedTraces45 {
struct Knot {
    float x,y,radius,strength;
};
using Stroke = std::initializer_list<Knot>;
struct Sample { int x,y; };

inline void patch(SDL_Surface* plate, std::initializer_list<Sample> samples,
                  std::initializer_list<Stroke> arms, bool besideEjector=false)
{
    auto row=[&](int y) {
        return reinterpret_cast<Uint32*>(static_cast<Uint8*>(plate->pixels)+y*plate->pitch);
    };
    Rgb ink{};
    for(auto p:samples) {
        const auto c=rgb(row(p.y)[p.x]);
        ink.r+=c.r; ink.g+=c.g; ink.b+=c.b;
    }
    const float inv=1.f/float(samples.size());
    ink={ink.r*inv,ink.g*inv,ink.b*inv};
    int left=plate->w,top=plate->h,right=0,bottom=0;
    for(auto arm:arms)for(auto p:arm) {
        left=std::min(left,int(p.x)-5);
        top=std::min(top,int(p.y)-5);
        right=std::max(right,int(p.x)+5);
        bottom=std::max(bottom,int(p.y)+5);
    }
    if(left<0 || top<0 || right>=plate->w || bottom>=plate->h)return;
    const auto smooth=[](float x) {
        x=Clamp(x,0.f,1.f);
        return x*x*(3.f-2.f*x);
    };
    for(int y=top;y<=bottom;++y) {
        auto dst=row(y);
        for(int x=left;x<=right;++x) {
            // Unite all arms before depositing ink so forks never get two coats.
            float distance=2.65f,opacity=0;
            for(auto arm:arms) {
                auto p=*arm.begin();
                for(auto it=arm.begin()+1;it!=arm.end();++it) {
                    const Knot q=*it;
                    const float dx=q.x-p.x,dy=q.y-p.y;
                    const float u=Clamp(((x-p.x)*dx+(y-p.y)*dy)/(dx*dx+dy*dy),0.f,1.f);
                    const float d=hypotf(x-p.x-u*dx,y-p.y-u*dy)-(p.radius+u*(q.radius-p.radius));
                    if(d<distance) {
                        distance=d;
                        opacity=p.strength+u*(q.strength-p.strength);
                    }
                    p=q;
                }
            }
            if(opacity<=0)continue;
            auto paper=rgb(dst[x]);
            const float g=paper.g;
            // A fragment of the old line sits just outside the new stroke.
            // Use the unprinted paper below it, clear of the lens and metal.
            if(besideEjector && x>=1003 && x<=1006 && y>=881 && y<=884 && g>46)
                paper=rgb(row(y+5)[x]);
            else if(paper.r>96 || paper.b<paper.r+6 || g<paper.r-1)continue;

            // Both the softened pigment and the darker fringe were measured
            // across neighbouring intact strands. Avoid darkening their joins.
            const float a=smooth(.5f-distance/2.17f);
            const float edge=.34f*smooth((2.65f-distance)/2.17f)*smooth((.92f+distance)/1.32f)
                             *smooth((ink.g*.83f-g)/32.f);
            const float grain=Clamp((g-34.f)*.135f,-3.f,3.f);
            auto coat=[&](float base,float dye,float dark) {
                const float outline=std::max(0.f,base-edge*dark);
                return base+opacity*(outline+(dye+grain-outline)*a-base);
            };
            dst[x]=pixel(coat(paper.r,ink.r,27),coat(paper.g,ink.g,46),
                         coat(paper.b,ink.b,54),dst[x]>>24);
        }
    }
}

inline void install(SDL_Surface* plate)
{
    if(!plate || plate->w!=1460 || plate->h!=1880)return;
    // Three local ink samples, then (x, y, half-width, relative strength).
    // 1. Pink lane to the large blue ring
    patch(plate, {{540,854}, {554,855}, {568,856}}, {
        {
            {497.8f,903.5f,1.31f,0}, {500,901.85f,1.28f,0.97f}, {503.5f,900.36f,1.3f,1.02f},
            {512,900.52f,1.23f,0.99f}, {518.7f,901.03f,1.12f,0.93f}, {531.5f,900.13f,1.24f,0.96f},
            {534.4f,899.5f,1.38f,1.01f}, {540,896.55f,1.2f,0.95f}, {548.9f,892.6f,1.23f,0.96f},
            {551,892.15f,1.36f,0.98f}, {556,892.67f,1.2f,0.98f}, {568,891.95f,1.21f,0.95f},
            {574.2f,892.2f,1.34f,0.99f}, {580.5f,894.6f,1.22f,0.95f}, {586.9f,901.18f,1.24f,1.01f},
            {594.75f,904.15f,1.63f,0.98f}, {596.33f,904.8f,1.94f,0.97f}, {598.49f,905,2.24f,0}
        }
    });
    // 2. Right wing to the bumper bank
    patch(plate, {{624,447}, {622,451}, {619,463}}, {
        {
            {618.55f,463,1.07f,0}, {617.7f,467.3f,1.04f,0.74f}, {615,471,1.04f,0.88f},
            {610,475.13f,1.34f,1.02f}, {609.53f,481,1.12f,0.98f}, {609.1f,489.5f,1.07f,0.88f},
            {611.6f,493.2f,1.15f,0.88f}, {619.25f,496.88f,1.02f,0.92f}, {628,498.45f,1.09f,0.98f},
            {630.25f,499.3f,1.21f,0.93f}, {637.5f,506.2f,1.13f,0.91f}, {641.6f,507.7f,1.07f,0.66f},
            {643.7f,508.7f,0.8f,0}
        },
        {
            {610,475,1.25f,1.01f}, {602.6f,473.5f,1.04f,0.92f}, {600,472,1.08f,0.94f},
            {596,467,1.03f,0.86f}, {590,462.5f,1.06f,0.81f}, {587.3f,460.7f,0.8f,0}
        }
    });
    // 3. Two branches beneath the flame
    patch(plate, {{985,811}, {964,805}, {964,792}}, {
        {
            {979.85f,833.14f,0.9f,0}, {981.9f,833,1.2f,0.76f}, {985.4f,833.54f,1.11f,1},
            {989.2f,833.33f,1.12f,1.04f}, {993.65f,830.1f,1.05f,0.84f}, {995.25f,826.6f,0.88f,0.36f},
            {995.9f,824.8f,0.7f,0}
        },
        {
            {1007.67f,870.22f,0.83f,0}, {1007.78f,873.3f,1.11f,0.81f}, {1007.68f,878,1.06f,0.94f},
            {1007.17f,882.32f,1.13f,0.97f}, {1007.87f,885.75f,1.17f,0.97f}, {1008.81f,891.3f,1.16f,0.95f},
            {1008.2f,898,1.03f,0.93f}, {1008.15f,902.2f,1.16f,1.05f}, {1007.56f,904.6f,1.12f,0}
        }
    }, true);
    // 4. Right spike of the pink burst
    patch(plate, {{781,1357}, {784,1360}, {785,1362}}, {
        {
            {784,1360,1.12f,0}, {786.6f,1363.9f,1.04f,0.95f}, {789,1366.89f,1.09f,1},
            {793.09f,1371.34f,1.01f,0.92f}, {796.14f,1374.74f,0.94f,0.88f}, {799,1377.6f,0.89f,0.93f},
            {800.3f,1379.23f,0.86f,0.92f}, {801.46f,1380.13f,0.72f,0}
        }
    });
    // 5. From the blue insert around the olive lens
    patch(plate, {{884,385}, {876,393}, {870,401}}, {
        {
            {905,396.7f,0.98f,0}, {907,398.1f,0.95f,0.6f}, {911.7f,403.58f,1.08f,0.85f},
            {912.72f,406,1.13f,0.86f}, {913.16f,412,1.02f,0.88f}, {914.96f,417.83f,1.01f,0.92f},
            {914,422.33f,1.12f,0.95f}, {905.29f,429.52f,1.18f,0.94f}, {904.44f,432.36f,1.1f,0.9f},
            {904.55f,439.3f,1.09f,0.92f}, {904.68f,441.6f,1.05f,0.86f}, {904.58f,443.6f,1.01f,0}
        },
        {
            {916.2f,448.66f,0.82f,0}, {918.76f,446.6f,0.98f,0.69f}, {925.33f,444.42f,1.12f,0.8f},
            {934.3f,444.4f,1.04f,0.84f}, {942,441.96f,1.21f,0.86f}, {946.83f,438.51f,0.99f,0.8f},
            {951.8f,432.4f,1.2f,0.74f}, {954.2f,428.6f,0.96f,0}
        }
    });
    // 6. Beneath the three yellow targets
    patch(plate, {{637,328}, {639,332}, {640,334}}, {
        {
            {593.7f,329.52f,0.68f,0}, {593.4f,333.78f,0.98f,0.59f}, {593.47f,338.33f,1.13f,0.94f},
            {594.3f,344,1.02f,0.94f}, {597,348.6f,1.05f,1}, {605.2f,354.65f,1.15f,0.96f},
            {606.5f,357,1.12f,0.91f}, {607.42f,362.5f,1.01f,0.94f}, {609.9f,366.4f,1.12f,0.96f},
            {613.78f,370.1f,1.12f,0.72f}, {618.6f,377.15f,0.93f,0.01f}
        }
    });
    // 7. Left spike of the burst
    patch(plate, {{679,1376}, {700,1369}, {707,1368}}, {
        {
            {588.02f,1366.4f,0.45f,0}, {591.4f,1363.5f,0.9f,0.65f}, {596.17f,1359.36f,1.06f,0.89f},
            {600.2f,1351.63f,1.16f,0.93f}, {604,1346.62f,1.11f,0.95f}, {608.1f,1344.8f,1.13f,0.97f},
            {612.3f,1343.15f,1.03f,0.87f}, {614.9f,1342.1f,1.01f,0}
        }
    });
    // 8. Leftmost rollover to post
    patch(plate, {{372,1256}, {379,1251}, {386,1266}}, {
        {
            {182.94f,1241.05f,0.8f,0}, {184.18f,1243.5f,0.95f,0.78f}, {186,1247,1.06f,0.89f},
            {193.8f,1250.8f,1.28f,1}, {198.1f,1251.38f,1.09f,0.98f}, {207.53f,1254.3f,1.15f,0.88f},
            {213.3f,1257.2f,1.13f,0.83f}, {216.8f,1258.1f,0.79f,0}
        }
    });
    // 9. Left return lane
    patch(plate, {{161,1372}, {171,1371}, {191,1438}}, {
        {
            {144.6f,1399.7f,1.07f,0}, {147,1399.35f,1.23f,0.84f}, {158.5f,1398.2f,1.12f,0.95f},
            {162.37f,1398.64f,1.15f,0.96f}, {168.12f,1401.42f,1.21f,0.99f}, {177.4f,1401.76f,1.18f,0.97f},
            {182.56f,1402.79f,1.07f,0.92f}, {193.75f,1402.63f,1.16f,0.91f}, {197.1f,1403.21f,0.88f,0}
        }
    });
    // 10. Under the left guide
    patch(plate, {{318,1395}, {339,1387}, {346,1383}}, {
        {
            {415.17f,1426.32f,0.82f,0}, {415,1431,1.21f,0.68f}, {414.97f,1436.8f,1.29f,0.99f},
            {414.47f,1441.32f,1.31f,1.08f}, {414.31f,1447.5f,1.2f,1.03f}, {411,1454,1.03f,0.91f},
            {410.63f,1457.3f,0.79f,0.43f}, {410,1460.54f,0.56f,0}
        }
    });
    // 11. Right guide and fork above the ship
    patch(plate, {{895,1377}, {909,1378}, {940,1271}}, {
        {
            {1113,1374.9f,0.76f,0}, {1118.26f,1375.99f,1.06f,0.44f}, {1122.1f,1377.22f,1.19f,0.57f},
            {1125.21f,1382.7f,1.07f,0.63f}, {1125.08f,1387.82f,0.91f,0.58f}, {1126.84f,1394.2f,1.08f,0.6f},
            {1126.76f,1399.35f,1.32f,0.66f}, {1126.31f,1407.4f,1.07f,0.58f}, {1126.62f,1412,1,0.54f},
            {1126.5f,1418.03f,1,0.58f}, {1126.2f,1421.84f,0.73f,0}
        },
        {
            {1126.76f,1399.35f,1.2f,0.66f}, {1135.46f,1402.82f,1.01f,0.54f}, {1145.6f,1403.83f,0.96f,0.53f},
            {1153.42f,1406,1,0.52f}, {1162.36f,1408.8f,1.12f,0.49f}, {1167.85f,1416.4f,1.01f,0.43f},
            {1177.5f,1426.26f,0.96f,0.44f}, {1188.23f,1439.4f,1.07f,0.42f}, {1193.63f,1441.45f,0.99f,0.44f},
            {1204,1443.76f,0.94f,0.37f}, {1212,1452.36f,0.97f,0.26f}, {1218.7f,1456.26f,0.72f,0}
        }
    });
}
} // namespace printedTraces45
