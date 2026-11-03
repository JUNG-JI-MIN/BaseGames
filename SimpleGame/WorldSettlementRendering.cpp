#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <cmath>

void World::DrawSettlementHouse(Renderer& r,
                                const NpcHouse& house,
                                const ActorTransform& transform,
                                bool repaired) const
{
    AssetDrawOptions options;
    const Color tint = TownTint(house.town);
    options.tint = {tint.r, tint.g, tint.b, tint.a};
    options.yaw = (house.facing + 1) * 1.570796327f;
    options.footprint = {house.width - .04f, house.depth - .04f};
    if (r.Assets().DrawRole(r,
                            "house.residential",
                            Project(transform.x, transform.y, transform.height, r),
                            m_Zoom * transform.scale,
                            options,
                            static_cast<unsigned int>(house.style)))
    {
        return;
    }
    const std::string key = "village/medieval-house/v1/" + std::to_string(house.width) + "/" +
                            std::to_string(house.depth) + "/" + std::to_string(house.style) + "/" +
                            std::to_string(house.facing) + "/" + std::to_string(house.sharedWalls) +
                            (repaired ? "/repaired" : "/worn");
    r.DrawCachedMesh(
        key,
        Project(transform.x, transform.y, transform.height, r),
        m_Zoom * transform.scale,
        [&]()
        {
            const float wx = house.width * .5f - .02f, wy = house.depth * .5f - .02f;
            const float eaves = house.style >= 3 ? 58.f : 40.f;
            const float ridge = eaves + 27 + (house.style % 3) * 5;
            const Color timber{.18f, .12f, .085f, 1};
            const Color plaster[] = {{.63f, .57f, .43f, 1}, {.47f, .49f, .44f, 1}, {.57f, .47f, .36f, 1}};
            const Color roofing[] = {{.24f, .29f, .31f, 1}, {.43f, .30f, .22f, 1}, {.51f, .43f, .25f, 1}};
            auto shade = [](Color c, float value)
            {
                return Color{c.r * value, c.g * value, c.b * value, c.a};
            };
            auto p = [](float x, float y, float height)
            {
                return Point2{(x - y) * 32, (x + y) * 16 - height};
            };
            auto panelX = [&](float a, float b, float low, float high, Color color)
            {
                r.Quad(p(wx, a, low), p(wx, b, low), p(wx, b, high), p(wx, a, high), color);
            };
            auto panelY = [&](float a, float b, float low, float high, Color color)
            {
                r.Quad(p(a, wy, low), p(b, wy, low), p(b, wy, high), p(a, wy, high), color);
            };
            const Color wall = plaster[house.style % 3];
            panelX(-wy, wy, 0, eaves, shade(wall, .75f));
            panelY(-wx, wx, 0, eaves, wall);
            panelX(-wy, wy, 0, 8, {.31f, .32f, .29f, 1});
            panelY(-wx, wx, 0, 8, {.39f, .39f, .34f, 1});
            panelX(-wy, wy, eaves - 4, eaves, timber);
            panelY(-wx, wx, eaves - 4, eaves, timber);
            for (int beam = 0; beam <= house.depth; ++beam)
            {
                const float y = -wy + (wy * 2) * beam / house.depth;
                panelX(y - .025f, y + .025f, 0, eaves, timber);
            }
            for (int beam = 0; beam <= house.width; ++beam)
            {
                const float x = -wx + (wx * 2) * beam / house.width;
                panelY(x - .025f, x + .025f, 0, eaves, timber);
            }
            if (house.style >= 3)
            {
                panelX(-wy, wy, 29, 32, timber);
                panelY(-wx, wx, 29, 32, timber);
            }
            const Color light = repaired ? Color{2.2f, 1.25f, .40f, 1} : Color{.95f, .66f, .28f, 1};
            for (int window = 0; window < house.width; ++window)
            {
                const float x = -wx + (window + .5f) * (wx * 2) / house.width;
                const bool doorway = house.facing == 1 && eaves < 50 &&
                                     std::abs(x - static_cast<float>(house.doorX - house.x)) < .3f;
                if (!(house.sharedWalls & 2) && !doorway)
                {
                    panelY(x - .12f, x + .12f, eaves - 23, eaves - 11, timber);
                    panelY(x - .09f, x + .09f, eaves - 21, eaves - 13, light);
                    panelY(x - .018f, x + .018f, eaves - 21, eaves - 13, timber);
                }
            }
            const bool sideDoorway = house.facing == 0 && eaves < 50 && std::abs(house.doorY - house.y) < .3;
            if (!(house.sharedWalls & 1) && !sideDoorway)
            {
                panelX(-.12f, .12f, eaves - 23, eaves - 11, timber);
                panelX(-.09f, .09f, eaves - 21, eaves - 13, shade(light, .8f));
            }
            if (house.facing == 0)
            {
                const float y = static_cast<float>(house.doorY - house.y);
                panelX(y - .16f, y + .16f, 1, 25, timber);
                panelX(y - .12f, y + .12f, 1, 22, {.33f, .23f, .14f, 1});
            }
            if (house.facing == 1)
            {
                const float x = static_cast<float>(house.doorX - house.x);
                panelY(x - .16f, x + .16f, 1, 25, timber);
                panelY(x - .12f, x + .12f, 1, 22, {.38f, .27f, .16f, 1});
            }
            // Straight gables and narrow eaves use the same rectangular footprint as the collision model.
            const bool swap = house.style % 2 != 0;
            const float roofW = (swap ? wy : wx) + .035f;
            const float roofD = (swap ? wx : wy) + .035f;
            auto roofPoint = [&](float x, float y, float z)
            {
                return swap ? p(y, x, z) : p(x, y, z);
            };
            const Point2 a = roofPoint(-roofW, -roofD, eaves);
            const Point2 b = roofPoint(roofW, -roofD, eaves);
            const Point2 c = roofPoint(roofW, roofD, eaves);
            const Point2 d = roofPoint(-roofW, roofD, eaves);
            const Point2 back = roofPoint(0, -roofD, ridge);
            const Point2 front = roofPoint(0, roofD, ridge);
            const Color roof = roofing[house.style % 3];
            if (!swap)
            {
                r.Triangle(d, c, front, shade(wall, .9f));
                r.Quad(a, d, front, back, shade(roof, .75f));
                r.Quad(b, c, front, back, roof);
            }
            else
            {
                r.Triangle(d, c, front, shade(wall, .75f));
                r.Quad(b, c, front, back, shade(roof, .75f));
                r.Quad(a, d, front, back, roof);
            }
            if (house.style % 3 == 1)
            {
                const float x = wx * .4f, y = -wy * .35f;
                r.Quad(p(x - .08f, y, ridge - 5),
                       p(x + .08f, y, ridge - 5),
                       p(x + .08f, y, ridge + 10),
                       p(x - .08f, y, ridge + 10),
                       {.35f, .34f, .31f, 1});
            }
        }, tint);
}

void World::DrawBoundary(Renderer& r, int town, bool alongX, const ActorTransform& at) const
{
    const int tier = TownTechnology(town);
    r.DrawCachedMesh("village/boundary/v1/" + std::to_string(tier) + "/" + std::to_string(alongX),
                     Project(at.x, at.y, at.height, r), m_Zoom * at.scale,
                     [&]()
                     {
                         auto p = [alongX](float x, float y, float z) -> Point2
                         {
                             if (!alongX)
                             {
                                 std::swap(x, y);
                             }
                             return {(x - y) * 32, (x + y) * 16 - z};
                         };
                         auto block = [&](float left, float right, float low, float high, Color c)
                         {
                             const float d = tier == 1 ? .13f : .26f;
                             r.Quad(p(left, -d, low), p(right, -d, low), p(right, -d, high), p(left, -d, high), c);
                             r.Quad(p(left, d, low), p(right, d, low), p(right, d, high), p(left, d, high), c);
                             r.Quad(p(right, -d, low), p(right, d, low), p(right, d, high), p(right, -d, high),
                                    {c.r * .7f, c.g * .7f, c.b * .7f, 1});
                             r.Quad(p(left, -d, high), p(right, -d, high), p(right, d, high), p(left, d, high),
                                    {c.r * 1.2f, c.g * 1.2f, c.b * 1.2f, 1});
                         };
                         if (tier == 1)
                         {
                             for (int post = 0; post < 4; ++post)
                             {
                                 const float x = -.5f + post * .25f;
                                 block(x, x + .22f, 0, 35, {.37f, .25f, .16f, 1});
                                 r.Triangle(p(x, .13f, 35), p(x + .22f, .13f, 35),
                                            p(x + .11f, .13f, 43), {.46f, .32f, .20f, 1});
                             }
                         }
                         else
                         {
                             const float height = tier == 3 ? 65.f : 34.f;
                             for (int row = 0; row < (tier == 3 ? 5 : 3); ++row)
                             {
                                 const float low = height * row / (tier == 3 ? 5 : 3);
                                 const float high = height * (row + 1) / (tier == 3 ? 5 : 3) - 1;
                                 block(-.5f, -.01f, low, high, {.40f, .42f, .40f, 1});
                                 block(.01f, .5f, low, high, {.45f, .46f, .42f, 1});
                             }
                             if (tier == 3)
                             {
                                 block(-.5f, -.22f, height, height + 10, {.46f, .48f, .44f, 1});
                                 block(.22f, .5f, height, height + 10, {.46f, .48f, .44f, 1});
                             }
                         }
                     }, TownTint(town));
}
