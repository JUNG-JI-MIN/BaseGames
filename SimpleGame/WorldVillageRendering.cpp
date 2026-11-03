#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <cmath>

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
    const wchar_t* names[] = {L"시장·우편 게시판 [B]", L"사냥꾼 작업장", L"학자의 서고", L"경비 거점"};
    for (int town = 0; town < static_cast<int>(m_Towns.size()); ++town)
    {
        for (int job = 0; job < 4; ++job)
        {
            const auto location = Workplace(town, jobs[job]);
            const Point2 p = Project(location.first, location.second, 0, renderer);
            if (p.x < -120 * m_Zoom || p.x > renderer.Width() + 120 * m_Zoom || p.y < -100 * m_Zoom ||
                p.y > renderer.Height() + 100 * m_Zoom)
            {
                continue;
            }
            const std::string name =
                "world/village-life/workplace/" + std::to_string(town) + "/" + std::to_string(job);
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
                    if (r.Assets().DrawRole(r, roles[job], Project(at.x, at.y, 0, r), m_Zoom, options))
                    {
                        return;
                    }
                    r.DrawCachedMesh(
                        "village/workplace/v1/" + std::to_string(job),
                        Project(at.x, at.y, 0, r),
                        m_Zoom,
                        [&]()
                        {
                            const Color wood{.38f, .28f, .18f, 1};
                            r.Rect(-22, -28, 44, 9, wood);
                            r.Rect(-19, -19, 4, 19, wood);
                            r.Rect(15, -19, 4, 19, wood);
                            if (job == 0)
                            {
                                r.Rect(-25, -62, 3, 62, wood);
                                r.Rect(22, -62, 3, 62, wood);
                                r.Quad({-28, -62}, {27, -62}, {32, -42}, {-32, -42}, {.64f, .42f, .24f, 1});
                                r.Ellipse({-12, -33}, 8, 5, {.61f, .66f, .32f, 1});
                                r.Ellipse({10, -33}, 8, 5, {.72f, .48f, .29f, 1});
                            }
                            else if (job == 1)
                            {
                                r.Rect(-20, -55, 3, 36, wood);
                                r.Rect(17, -55, 3, 36, wood);
                                r.Rect(-20, -56, 40, 3, wood);
                                r.Quad({-11, -53}, {7, -53}, {13, -35}, {-14, -32}, {.48f, .40f, .31f, 1});
                            }
                            else if (job == 2)
                            {
                                r.Rect(-15, -34, 17, 6, {.49f, .35f, .48f, 1});
                                r.Rect(-12, -39, 17, 5, {.46f, .51f, .45f, 1});
                                r.Rect(7, -40, 5, 12, {.85f, .70f, .38f, 1});
                            }
                            else
                            {
                                r.Quad({-12, -48}, {12, -48}, {10, -26}, {-10, -26}, {.40f, .51f, .60f, 1});
                                r.Triangle({-10, -26}, {10, -26}, {0, -20}, {.40f, .51f, .60f, 1});
                            }
                        }, tint);
                });
            const wchar_t* title = names[job];
            PlaceActor(name + "/label",
                       name,
                       ActorLayer::Marker,
                       {0, 0, 76, 1},
                       [this, town, job, title](Renderer& r, const ActorTransform& at, float)
                       {
                           const Point2 p = Project(at.x, at.y, at.height, r);
                           std::wstring caption = title;
                           if (job == 0)
                           {
                               caption += L" · 식량 " + std::to_wstring(m_Towns[town].food);
                           }
                           if (job == 3)
                           {
                               const auto* leader = Npc(m_Towns[town].leader);
                               caption += L" · 이장 " + (leader ? leader->name : L"공석");
                           }
                           r.Text(p.x - 45 * m_Zoom, p.y, caption, {.81f, .79f, .66f, 1}, 12 * m_Zoom);
                       });
        }
    }
}
