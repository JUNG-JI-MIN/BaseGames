#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <cmath>

namespace
{
void DrawWorkplaceStructure(Renderer& r, int job)
{
    const Color timber{.30f, .20f, .13f, 1};
    const Color cutWood{.62f, .45f, .27f, 1};
    if (job == 0)
    {
        r.Rect(-32, -71, 4, 78, timber);
        r.Rect(29, -71, 4, 78, timber);
        for (int stripe = 0; stripe < 8; ++stripe)
        {
            const float x = -36.f + stripe * 9;
            const Color cloth = stripe % 2 == 0 ? Color{.76f, .34f, .23f, 1} : Color{.91f, .79f, .52f, 1};
            r.Quad({x + 4, -73}, {x + 13, -73}, {x + 9, -52}, {x, -52}, cloth);
            r.Rect(x, -52, 9, 5, cloth);
            r.Ellipse({x + 4.5f, -47}, 4.5f, 3, cloth);
        }
        r.Quad({-30, -27}, {29, -27}, {34, -17}, {-34, -17}, cutWood);
        r.Rect(-32, -17, 64, 24, timber);
        for (int plank = 0; plank < 8; ++plank)
        {
            r.Rect(-30.f + plank * 8, -15, 6, 21, {.51f, .35f, .20f, 1});
        }
    }
    else if (job == 1)
    {
        r.Rect(-30, -65, 5, 71, timber);
        r.Rect(25, -57, 5, 66, timber);
        r.Quad({-36, -67}, {7, -82}, {38, -52}, {-2, -41}, {.38f, .46f, .29f, 1});
        for (int seam = 0; seam < 4; ++seam)
        {
            const float x = -29.f + seam * 11;
            r.Quad({x, -66 - seam * 3.f},
                   {x + 1, -66 - seam * 3.f},
                   {x + 34, -43 - seam * 3.f},
                   {x + 32, -43 - seam * 3.f},
                   {.51f, .56f, .36f, 1});
        }
        r.Rect(-22, -43, 3, 42, cutWood);
        r.Rect(13, -43, 3, 42, cutWood);
        r.Rect(-22, -43, 38, 4, cutWood);
        r.Quad({-14, -38}, {6, -38}, {12, -15}, {-4, -9}, {.68f, .49f, .31f, 1});
        r.Triangle({-14, -38}, {-20, -17}, {-4, -9}, {.55f, .38f, .24f, 1});
    }
    else if (job == 2)
    {
        r.Rect(-31, -67, 62, 71, timber);
        r.Rect(-26, -62, 52, 61, {.28f, .25f, .25f, 1});
        const Color covers[] = {
            {.42f, .57f, .52f, 1}, {.61f, .35f, .29f, 1}, {.55f, .45f, .65f, 1}, {.72f, .59f, .31f, 1}};
        for (int shelf = 0; shelf < 3; ++shelf)
        {
            const float y = -61.f + shelf * 20;
            for (int book = 0; book < 8; ++book)
            {
                const float height = 10.f + (book + shelf) % 3 * 2;
                const float x = -24.f + book * 6;
                r.Rect(x, y + 15 - height, 5, height, covers[(book + shelf) % 4]);
                r.Rect(x + 1, y + 17 - height, 3, 1, {.86f, .75f, .47f, 1});
            }
            r.Rect(-27, y + 16, 54, 3, cutWood);
        }
        r.Triangle({-38, -68}, {0, -89}, {38, -68}, {.35f, .36f, .51f, 1});
        r.Quad({0, -89}, {38, -68}, {42, -63}, {0, -83}, {.46f, .45f, .61f, 1});
        r.Ellipse({0, -74}, 4, 4, {.87f, .73f, .39f, 1});
    }
    else
    {
        r.Quad({-29, -3}, {0, -17}, {30, -3}, {0, 12}, {.51f, .53f, .50f, 1});
        r.Quad({-29, -3}, {0, 12}, {0, 22}, {-29, 7}, {.37f, .39f, .37f, 1});
        r.Quad({0, 12}, {30, -3}, {30, 7}, {0, 22}, {.43f, .45f, .42f, 1});
        r.Rect(-22, -74, 6, 77, timber);
        r.Rect(17, -74, 6, 77, timber);
        r.Rect(-24, -65, 49, 5, cutWood);
        r.Quad({-23, -19}, {20, -55}, {23, -51}, {-20, -15}, cutWood);
        r.Triangle({-34, -75}, {0, -99}, {35, -75}, {.29f, .42f, .54f, 1});
        r.Triangle({0, -99}, {35, -75}, {7, -70}, {.39f, .52f, .64f, 1});
        r.Rect(-36, -76, 74, 4, timber);
        r.Rect(-25, -8, 51, 5, cutWood);
    }
}

void DrawWorkplaceDetails(Renderer& r, int job)
{
    const Color wood{.38f, .25f, .15f, 1};
    const Color brass{.82f, .63f, .30f, 1};
    if (job == 0)
    {
        // Separate produce baskets, a scale, and a letter box make trade and mail visible.
        for (int basket = 0; basket < 3; ++basket)
        {
            const float x = -28.f + basket * 23;
            r.Quad({x - 9, 5}, {x + 9, 8}, {x + 7, 19}, {x - 8, 16}, {.61f, .43f, .24f, 1});
            r.Ellipse({x, 6}, 10, 4, wood);
            const Color produce[] = {{.74f, .30f, .21f, 1}, {.57f, .69f, .30f, 1}, {.88f, .64f, .25f, 1}};
            for (int fruit = 0; fruit < 4; ++fruit)
            {
                const float fx = x - 6 + fruit * 4;
                r.Ellipse({fx, 3.f - fruit % 2 * 3}, 3.5f, 3, produce[basket]);
                r.Rect(fx, -2.f - fruit % 2 * 3, 1, 3, {.29f, .41f, .18f, 1});
            }
        }
        r.Rect(42, -39, 4, 50, wood);
        r.Rect(34, -44, 20, 19, {.29f, .43f, .46f, 1});
        r.Triangle({32, -44}, {44, -52}, {56, -44}, {.66f, .32f, .24f, 1});
        r.Rect(38, -40, 12, 3, {.12f, .22f, .24f, 1});
        r.Rect(39, -33, 10, 6, {.93f, .84f, .63f, 1});
        r.Triangle({39, -33}, {49, -33}, {44, -29}, {.67f, .49f, .31f, 1});
        r.Rect(-50, -22, 2, 28, brass);
        r.Rect(-61, -22, 25, 2, brass);
        r.Ellipse({-59, -11}, 7, 2, brass);
        r.Ellipse({-39, -11}, 7, 2, brass);
        r.Rect(-59, -20, 1, 9, brass);
        r.Rect(-39, -20, 1, 9, brass);
    }
    else if (job == 1)
    {
        r.Quad({-21, 1}, {17, 6}, {26, 19}, {-28, 15}, {.67f, .51f, .32f, 1});
        r.Quad({-20, 5}, {16, 9}, {18, 14}, {-23, 12}, {.47f, .34f, .22f, 1});
        r.Rect(-25, 14, 4, 10, wood);
        r.Rect(20, 17, 4, 9, wood);
        r.Ellipse({-9, 3}, 8, 3, {.77f, .66f, .45f, 1});
        r.Quad({3, 5}, {17, 8}, {18, 5}, {6, 2}, {.70f, .74f, .69f, 1});
        r.Rect(-47, -45, 3, 52, wood);
        r.Quad({-46, -43}, {-37, -35}, {-33, -19}, {-36, -2}, {.72f, .52f, .29f, 1});
        r.Quad({-46, -43}, {-45, -42}, {-35, -3}, {-36, -2}, {.89f, .82f, .62f, 1});
        r.Quad({35, -7}, {47, -10}, {50, 13}, {39, 16}, {.43f, .30f, .19f, 1});
        for (int arrow = 0; arrow < 3; ++arrow)
        {
            const float x = 36.f + arrow * 4;
            r.Rect(x, -28 + arrow * 2.f, 1.5f, 28, brass);
            r.Triangle({x - 3, -28 + arrow * 2.f},
                       {x + 4, -28 + arrow * 2.f},
                       {x, -21 + arrow * 2.f},
                       {.80f, .74f, .59f, 1});
        }
    }
    else if (job == 2)
    {
        r.Quad({-27, 3}, {22, 8}, {31, 20}, {-32, 14}, {.60f, .41f, .25f, 1});
        r.Rect(-28, 14, 4, 13, wood);
        r.Rect(24, 19, 4, 10, wood);
        r.Quad({-12, 5}, {3, 4}, {4, 13}, {-11, 14}, {.91f, .83f, .62f, 1});
        r.Quad({3, 4}, {17, 8}, {17, 16}, {4, 13}, {.79f, .71f, .52f, 1});
        r.Quad({2, 5}, {4, 6}, {5, 13}, {3, 13}, wood);
        r.Rect(19, 1, 5, 6, {.23f, .27f, .32f, 1});
        r.Triangle({21, 3}, {23, -12}, {29, -17}, {.89f, .89f, .73f, 1});
        r.Rect(-45, -7, 15, 4, {.43f, .34f, .54f, 1});
        r.Rect(-44, -12, 15, 4, {.37f, .52f, .46f, 1});
        r.Rect(-46, -17, 15, 4, {.66f, .37f, .28f, 1});
        r.Rect(43, -29, 3, 39, brass);
        r.Ellipse({44, -26}, 12, 12, {.32f, .54f, .56f, 1});
        r.Quad({36, -33}, {42, -36}, {48, -29}, {40, -24}, {.60f, .68f, .40f, 1});
        r.Ellipse({44, -14}, 11, 3, brass);
        r.Ellipse({44, 10}, 10, 3, wood);
    }
    else
    {
        r.Rect(-47, -51, 3, 66, wood);
        r.Triangle({-51, -49}, {-42, -49}, {-46, -63}, {.73f, .76f, .72f, 1});
        r.Rect(-37, -42, 3, 57, wood);
        r.Triangle({-40, -42}, {-31, -42}, {-36, -56}, {.73f, .76f, .72f, 1});
        r.Quad({-24, -23}, {-3, -21}, {-5, -2}, {-15, 6}, {.72f, .62f, .37f, 1});
        r.Quad({-21, -20}, {-6, -18}, {-8, -4}, {-15, 2}, {.30f, .45f, .59f, 1});
        r.Rect(-16, -18, 3, 16, brass);
        r.Quad({33, -6}, {51, -6}, {48, 1}, {36, 1}, {.29f, .30f, .29f, 1});
        r.Rect(40, 0, 4, 16, wood);
        r.Ellipse({42, 17}, 12, 4, {.38f, .39f, .35f, 1});
    }
}
}

void World::SyncVillageScene(Renderer& renderer)
{
    PlaceActor("world/village-life", "world", ActorLayer::Object, {});
    for (size_t i = 0; i < m_Farms.size(); ++i)
    {
        const auto& plot = m_Farms[i];
        const Point2 screen = Project(plot.x, plot.y, 0, renderer);
        if (screen.x < -180 * m_Zoom || screen.x > renderer.Width() + 180 * m_Zoom ||
            screen.y < -120 * m_Zoom || screen.y > renderer.Height() + 120 * m_Zoom)
        {
            continue;
        }
        const std::string name = "world/village-life/farm/" + std::to_string(i);
        PlaceActor(
            name,
            "world/village-life",
            ActorLayer::GroundEffect,
            {plot.x, plot.y, 0, 1},
            [this, i](Renderer& r, const ActorTransform& at, float)
            {
                const auto& field = m_Farms[i];
                const int phase = static_cast<int>(field.phase);
                const char* cropRoles[] = {"", "farm.tilled", "farm.sown", "farm.growing", "farm.ripe"};
                if (phase >= 1 && phase <= 4)
                {
                    bool rendered = true;
                    for (int y = -1; y <= 1 && rendered; ++y)
                    {
                        for (int x = -1; x <= 1; ++x)
                        {
                            if (!r.Assets().DrawRole(
                                    r, cropRoles[phase], Project(at.x + x, at.y + y, 0, r), m_Zoom))
                            {
                                rendered = false;
                                break;
                            }
                        }
                    }
                    if (rendered)
                    {
                        return;
                    }
                }
                r.DrawCachedMesh(
                    "village/farm/v1/" + std::to_string(phase),
                    Project(at.x, at.y, 0, r),
                    m_Zoom,
                    [&]()
                    {
                        const Color soil =
                            phase == 0 ? Color{.27f, .31f, .22f, .8f} : Color{.32f, .24f, .15f, 1};
                        for (int y = -1; y <= 1; ++y)
                        {
                            for (int x = -1; x <= 1; ++x)
                            {
                                const float px = static_cast<float>((x - y) * 32);
                                const float py = static_cast<float>((x + y) * 16);
                                r.Quad({px, py - 15}, {px + 30, py}, {px, py + 15}, {px - 30, py}, soil);
                                if (phase >= 1)
                                {
                                    for (int line = -1; line <= 1; ++line)
                                    {
                                        const float d = line * 6.f;
                                        r.Quad({px - 18 + d, py - 7 + d * .5f},
                                               {px + 12 + d, py + 8 + d * .5f},
                                               {px + 10 + d, py + 9 + d * .5f},
                                               {px - 20 + d, py - 6 + d * .5f},
                                               {.19f, .14f, .10f, 1});
                                    }
                                }
                                if (phase >= 2)
                                {
                                    const float height = phase == 2 ? 3.f : (phase == 3 ? 10.f : 17.f);
                                    const Color crop =
                                        phase == 4 ? Color{.84f, .69f, .29f, 1} : Color{.41f, .61f, .29f, 1};
                                    for (int plant = -1; plant <= 1; ++plant)
                                    {
                                        const float dx = plant * 10.f;
                                        r.Triangle({px + dx - 2, py},
                                                   {px + dx + 2, py},
                                                   {px + dx, py - height},
                                                   crop);
                                        r.Ellipse({px + dx, py - height}, 2, 1.5f, crop);
                                    }
                                }
                            }
                        }
                        // Corner stakes mark the plot even before the owner finishes tilling.
                        for (const Point2 corner :
                             {Point2{0, -48}, Point2{96, 0}, Point2{0, 48}, Point2{-96, 0}})
                        {
                            r.Rect(corner.x - 1, corner.y - 8, 2, 8, {.57f, .43f, .26f, 1});
                        }
                    });
            });
        PlaceActor(name + "/store",
                   name,
                   ActorLayer::Object,
                   {1.7, 1.5, 0, 1},
                   [this, i](Renderer& r, const ActorTransform& at, float)
                   {
                       const int sacks = (std::min)(3, (m_Farms[i].storedFood + 5) / 6);
                       if (sacks > 0)
                       {
                           AssetDrawOptions options;
                           options.scale = {.45f, .45f, .45f};
                           bool rendered = true;
                           for (int sack = 0; sack < sacks; ++sack)
                           {
                               const Point2 origin = Project(at.x + sack * .2, at.y, 0, r);
                               if (!r.Assets().DrawRole(r, "farm.sack", origin, m_Zoom, options))
                               {
                                   rendered = false;
                                   break;
                               }
                           }
                           if (rendered)
                           {
                               return;
                           }
                       }
                       r.DrawCachedMesh("village/farm-store/v1/" + std::to_string(sacks),
                                        Project(at.x, at.y, 0, r),
                                        m_Zoom,
                                        [&]()
                                        {
                                            for (int sack = 0; sack < sacks; ++sack)
                                            {
                                                r.Ellipse({sack * 7.f - 7, -7}, 5, 8, {.69f, .53f, .32f, 1});
                                                r.Rect(sack * 7.f - 10, -14, 6, 2, {.39f, .28f, .16f, 1});
                                            }
                                        });
                   });
        PlaceActor(
            name + "/label",
            name,
            ActorLayer::Marker,
            {0, 0, 68, 1},
            [this, i](Renderer& r, const ActorTransform& at, float)
            {
                const auto& field = m_Farms[i];
                const Point2 p = Project(at.x, at.y, at.height, r);
                const auto* owner = Npc(field.owner);
                const std::wstring label =
                    field.name + L" · " +
                    (owner && owner->alive && !owner->retired ? CropName(field.phase) : L"주인 부재") +
                    L" · 창고 " + std::to_wstring(field.storedFood) + L" [V 도움]";
                r.Text(p.x - 80 * m_Zoom, p.y, label, {.92f, .82f, .54f, 1}, 13 * m_Zoom);
                if (field.phase == CropPhase::Sown || field.phase == CropPhase::Growing)
                {
                    r.Rect(
                        p.x - 32 * m_Zoom, p.y + 18 * m_Zoom, 64 * m_Zoom, 3 * m_Zoom, {.19f, .25f, .18f, 1});
                    r.Rect(p.x - 32 * m_Zoom,
                           p.y + 18 * m_Zoom,
                           64 * m_Zoom * field.growth,
                           3 * m_Zoom,
                           {.66f, .73f, .37f, 1});
                }
            });
    }
    const Profession jobs[] = {
        Profession::Merchant, Profession::Hunter, Profession::Scholar, Profession::Guard};
    const wchar_t* names[] = {L"시장 · 우편소 [B]", L"사냥꾼 작업장", L"학자의 서고", L"경비 거점"};
    for (int town = 0; town < static_cast<int>(m_Towns.size()); ++town)
    {
        for (int job = 0; job < 4; ++job)
        {
            const auto location = Workplace(town, jobs[job]);
            const Point2 p = Project(location.first, location.second, 0, renderer);
            if (p.x < -180 * m_Zoom || p.x > renderer.Width() + 180 * m_Zoom || p.y < -100 * m_Zoom ||
                p.y > renderer.Height() + 200 * m_Zoom)
            {
                continue;
            }
            const std::string name =
                "world/village-life/workplace/" + std::to_string(town) + "/" + std::to_string(job);
            if (job == 3)
            {
                renderer.AddWorldLight({p.x + 42 * m_Zoom, p.y - 12 * m_Zoom}, 100 * m_Zoom, .85f);
            }
            PlaceActor(
                name,
                "world/village-life",
                ActorLayer::Object,
                {location.first, location.second, 0, 1},
                [this, job, town](Renderer& r, const ActorTransform& at, float)
                {
                    const char* roles[] = {
                        "workplace.market", "workplace.hunter", "workplace.scholar", "workplace.guard"};
                    AssetDrawOptions options;
                    const Color tint = TownTint(town);
                    options.tint = {tint.r, tint.g, tint.b, tint.a};
                    options.footprint = {1.5f, 1.5f};
                    options.scale.y = .65f;
                    const Point2 origin = Project(at.x, at.y, 0, r);
                    if (!r.Assets().DrawRole(r, roles[job], origin, m_Zoom, options))
                    {
                        r.DrawCachedMesh(
                            "village/workplace-structure/v2/" + std::to_string(job),
                            origin,
                            m_Zoom,
                            [&]()
                            {
                                DrawWorkplaceStructure(r, job);
                            },
                            tint);
                    }
                    // Foreground tools decorate both loaded models and procedural structures.
                    r.DrawCachedMesh("village/workplace-details/v2/" + std::to_string(job),
                                     origin,
                                     m_Zoom,
                                     [&]()
                                     {
                                         DrawWorkplaceDetails(r, job);
                                     });
                    if (job == 3)
                    {
                        const float flutter = static_cast<float>(std::sin(m_SocietyTime * 2.4 + town)) * 3;
                        r.Quad({origin.x + 18 * m_Zoom, origin.y - 63 * m_Zoom},
                               {origin.x + (36 + flutter) * m_Zoom, origin.y - 60 * m_Zoom},
                               {origin.x + (33 + flutter) * m_Zoom, origin.y - 39 * m_Zoom},
                               {origin.x + 18 * m_Zoom, origin.y - 43 * m_Zoom},
                               {.69f * tint.r, .33f * tint.g, .25f * tint.b, 1});
                        const float flicker = static_cast<float>(std::sin(m_SocietyTime * 7 + town)) * 2;
                        r.Ellipse({origin.x + 42 * m_Zoom, origin.y - 12 * m_Zoom},
                                  8 * m_Zoom,
                                  (10 + flicker) * m_Zoom,
                                  {1.4f, .64f, .17f, .85f});
                        r.Triangle({origin.x + 38 * m_Zoom, origin.y - 7 * m_Zoom},
                                   {origin.x + 46 * m_Zoom, origin.y - 7 * m_Zoom},
                                   {origin.x + (43 + flicker) * m_Zoom, origin.y - 27 * m_Zoom},
                                   {1.7f, .87f, .30f, 1});
                    }
                });
            PlaceActor(name + "/ground",
                       name,
                       ActorLayer::GroundEffect,
                       {},
                       [this, job](Renderer& r, const ActorTransform& at, float)
                       {
                           r.DrawCachedMesh("village/workplace-ground/v2/" + std::to_string(job),
                                            Project(at.x, at.y, 0, r),
                                            m_Zoom,
                                            [&]()
                                            {
                                                const Color ground[] = {{.43f, .36f, .24f, 1},
                                                                        {.30f, .35f, .22f, 1},
                                                                        {.37f, .36f, .34f, 1},
                                                                        {.35f, .38f, .38f, 1}};
                                                r.Ellipse({0, 5}, 73, 30, {.08f, .11f, .08f, .25f});
                                                r.Quad({-63, 0}, {0, -25}, {65, 5}, {3, 34}, ground[job]);
                                                for (int stone = 0; stone < 7; ++stone)
                                                {
                                                    const float x = -46.f + stone * 15;
                                                    const float y = 16.f - std::abs(stone - 3) * 4;
                                                    r.Ellipse({x, y}, 5, 2, {.55f, .52f, .40f, 1});
                                                }
                                            });
                       });
            const wchar_t* title = names[job];
            PlaceActor(name + "/label",
                       name,
                       ActorLayer::Marker,
                       {0, 0, 116, 1},
                       [this, town, job, title](Renderer& r, const ActorTransform& at, float)
                       {
                           const Point2 p = Project(at.x, at.y, at.height, r);
                           std::wstring caption = title;
                           const bool nearby = std::hypot(at.x - m_PlayerX, at.y - m_PlayerY) < 6;
                           if (nearby && job == 0)
                           {
                               caption += L" · 식량 " + std::to_wstring(m_Towns[town].food);
                           }
                           if (nearby && job == 3)
                           {
                               const auto* leader = Npc(m_Towns[town].leader);
                               caption += L" · 이장 " + (leader ? leader->name : L"공석");
                           }
                           r.Text(p.x - 54 * m_Zoom, p.y, caption, {.91f, .84f, .66f, 1}, 12 * m_Zoom);
                       });
        }
    }
}
