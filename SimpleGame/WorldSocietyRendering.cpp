#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace
{
void DrawResourceGround(Renderer& r, int kind, int variant)
{
    const Color earth[] = {{.37f, .28f, .17f, 1}, {.25f, .33f, .21f, 1}, {.30f, .33f, .31f, 1}};
    r.Quad({-65, -5}, {-15, -35}, {59, -10}, {66, 13}, earth[kind]);
    r.Quad({-65, -5}, {66, 13}, {14, 35}, {-55, 18}, earth[kind]);
    for (int i = 0; i < 9; ++i)
    {
        const float x = -49.f + i * 12;
        const float y = static_cast<float>((i * 17 + variant * 7) % 29) - 14;
        if (kind == 0)
        {
            r.Quad({x - 6, y - 9}, {x + 19, y + 3}, {x + 17, y + 5}, {x - 8, y - 7}, {.23f, .17f, .11f, 1});
        }
        else
        {
            r.Ellipse({x, y}, 5, 2, {.40f, .43f, .30f, 1});
            r.Triangle({x, y}, {x - 2, y - 6}, {x + 2, y - 1}, {.44f, .51f, .28f, 1});
        }
    }
    if (kind == 1)
    {
        // Paired tracks lead into the hunting ground.
        for (int i = 0; i < 5; ++i)
        {
            r.Ellipse({-21.f + i * 9, 23.f - i * 5}, 2, 1.4f, {.15f, .20f, .13f, 1});
            r.Ellipse({-16.f + i * 9, 25.f - i * 5}, 2, 1.4f, {.15f, .20f, .13f, 1});
        }
    }
    if (kind == 2)
    {
        for (int i = 0; i < 5; ++i)
        {
            const float x = -37.f + i * 17;
            r.Quad({x, 9}, {x + 12, 14}, {x + 5, 19}, {x - 8, 14}, {.48f, .48f, .39f, 1});
        }
    }
}

void DrawResourceObjects(Renderer& r, int kind, int variant, int abundance)
{
    const Color wood{.35f, .23f, .13f, 1};
    const Color edge{.62f, .46f, .26f, 1};
    if (kind == 0)
    {
        // Crop clusters thin out as this shared gathering field is depleted.
        for (int row = 0; row < 3; ++row)
        {
            for (int plant = 0; plant < abundance * 2; ++plant)
            {
                const float x = -34.f + plant * 12 + row * 6;
                const float y = -8.f + row * 11;
                const float height = 12.f + (plant + row + variant) % 3 * 3;
                r.Quad({x, y}, {x + 2, y}, {x + 1, y - height}, {x, y - height}, {.57f, .59f, .27f, 1});
                r.Ellipse({x + 1, y - height}, 2.5f, 5, {.89f, .73f, .34f, 1});
                r.Triangle({x, y - 3}, {x - 7, y - 10}, {x, y - 7}, {.43f, .55f, .25f, 1});
            }
        }
        r.Rect(-47, -45, 3, 47, wood);
        r.Quad({-58, -40}, {-34, -36}, {-35, -23}, {-58, -27}, {.38f, .51f, .30f, 1});
        r.Ellipse({-46, -48}, 5, 6, {.77f, .61f, .39f, 1});
        r.Ellipse({-46, -53}, 12, 3, {.76f, .61f, .31f, 1});
        r.Quad({-51, -58}, {-43, -58}, {-40, -53}, {-53, -53}, {.68f, .50f, .25f, 1});
        r.Quad({36, 7}, {52, 10}, {49, 23}, {37, 20}, edge);
        r.Ellipse({44, 8}, 9, 4, wood);
        r.Rect(58, -26, 2, 42, edge);
        r.Quad({55, -29}, {64, -26}, {63, -17}, {57, -19}, {.58f, .61f, .57f, 1});
    }
    else if (kind == 1)
    {
        r.Rect(-43, -55, 4, 58, wood);
        r.Rect(-11, -51, 4, 56, wood);
        r.Quad({-45, -56}, {-8, -52}, {-8, -47}, {-45, -51}, edge);
        r.Quad({-34, -47}, {-19, -45}, {-15, -23}, {-27, -15}, {.65f, .46f, .28f, 1});
        r.Triangle({-34, -47}, {-39, -29}, {-27, -15}, {.55f, .37f, .22f, 1});
        r.Ellipse({32, -12}, 18, 7, {.48f, .34f, .21f, 1});
        r.Quad({14, -12}, {49, -12}, {48, 5}, {16, 7}, wood);
        r.Ellipse({32, -12}, 17, 6, {.73f, .59f, .37f, 1});
        r.Ellipse({32, -12}, 10, 3, {.53f, .41f, .25f, 1});
        r.Quad({33, -14}, {36, -13}, {44, -35}, {41, -36}, edge);
        r.Quad({39, -39}, {51, -35}, {47, -27}, {37, -31}, {.63f, .67f, .62f, 1});
        r.Rect(-57, -34, 3, 45, wood);
        r.Quad({-60, -35}, {-43, -35}, {-36, -29}, {-43, -23}, {.71f, .57f, .32f, 1});
        // A target and bow identify hunting even when the clearing has no stock.
        r.Ellipse({4, -26}, 11, 15, {.69f, .54f, .32f, 1});
        r.Ellipse({4, -26}, 7, 10, {.82f, .75f, .55f, 1});
        r.Ellipse({4, -26}, 3, 4, {.61f, .28f, .20f, 1});
        r.Rect(2, -13, 3, 21, wood);
        for (int bundle = 0; bundle < abundance; ++bundle)
        {
            const float x = -17.f + bundle * 11;
            r.Ellipse({x, 16}, 8, 4, {.61f, .42f, .28f, 1});
            r.Rect(x - 1, 12, 2, 8, {.78f, .66f, .43f, 1});
        }
    }
    else
    {
        const Color stone{.49f, .52f, .48f, 1};
        const Color shade{.32f, .37f, .35f, 1};
        // Broken columns frame an exposed tablet, with moss crossing the masonry.
        for (int column = 0; column < 2; ++column)
        {
            const float x = -40.f + column * 70;
            const float h = column == 0 ? 52.f : 32.f;
            r.Quad({x - 10, 0}, {x + 5, 5}, {x + 5, 5 - h}, {x - 10, -h}, stone);
            r.Quad({x + 5, 5}, {x + 13, -1}, {x + 13, -h - 1}, {x + 5, 5 - h}, shade);
            r.Quad({x - 12, -h}, {x + 4, -h + 5}, {x + 14, -h - 1}, {x, -h - 6}, {.64f, .64f, .54f, 1});
            for (int joint = 1; joint < 4; ++joint)
            {
                const float y = -h * joint / 4;
                r.Quad({x - 10, y}, {x + 5, y + 5}, {x + 5, y + 6}, {x - 10, y + 1}, shade);
            }
            r.Ellipse({x, 1}, 13, 4, {.30f, .43f, .26f, 1});
        }
        r.Quad({-15, 10}, {16, 13}, {12, -23}, {-11, -27}, {.27f, .34f, .34f, 1});
        r.Quad({-11, 7}, {12, 9}, {8, -19}, {-8, -21}, {.48f, .55f, .51f, 1});
        for (int rune = 0; rune < abundance; ++rune)
        {
            const float y = -14.f + rune * 7;
            r.Quad({-5, y}, {5, y + 1}, {2, y + 3}, {-5, y + 2}, {.63f, .82f, .74f, 1});
        }
        r.Quad({-29, 19}, {-13, 22}, {-8, 17}, {-20, 12}, stone);
        r.Rect(38, -3, 2, 23, wood);
        r.Ellipse({39, -3}, 4, 3, {.84f, .69f, .38f, 1});
    }
}
}

void World::DrawNpc(Renderer& r, const SocietyNpc& npc, const ActorTransform& transform) const
{
    const Point2 p = Project(transform.x, transform.y, transform.height, r);
    const float scale = m_Zoom * transform.scale;
    const Color colors[] = {{.46f, .58f, .29f, 1},
                            {.70f, .48f, .25f, 1},
                            {.36f, .53f, .68f, 1},
                            {.36f, .49f, .42f, 1},
                            {.61f, .43f, .70f, 1},
                            {.59f, .27f, .27f, 1}};
    const int job = static_cast<int>(npc.profession);
    if (!npc.alive)
    {
        r.DrawCachedMesh("society/body/down-v1",
                         p,
                         scale,
                         [&]()
                         {
                             r.Ellipse({0, -3}, 13, 5, {.24f, .23f, .24f, 1});
                             r.Rect(-2, -24, 4, 22, {.48f, .46f, .40f, 1});
                             r.Rect(-8, -19, 16, 4, {.48f, .46f, .40f, 1});
                         });
        return;
    }
    const Color tint = npc.hitFlash > 0 ? Color{1.8f, .6f, .6f, 1} : Color{1, 1, 1, 1};
    if (!npc.appearance)
    {
        npc.appearance =
            r.Assets().Appearance(npc.name, npc.appearanceTown, job, static_cast<unsigned int>(npc.id));
    }
    AssetDrawOptions options;
    options.seconds = m_SocietyTime;
    options.tint = {tint.r, tint.g, tint.b, tint.a};
    options.clip = npc.animationMoving ? "Walk" : "Idle";
    options.yaw = npc.animationFacing;
    if (!r.Assets().DrawCharacter(r, *npc.appearance, p, scale, options))
    {
        r.DrawCachedMesh(
            "society/body/v1/" + std::to_string(job),
            p,
            scale,
            [&]()
            {
                r.Rect(-7, -15, 5, 15, {.12f, .14f, .16f, 1});
                r.Rect(2, -15, 5, 15, {.12f, .14f, .16f, 1});
                r.Quad({-9, -35}, {9, -35}, {12, -12}, {-12, -12}, colors[job]);
                r.Ellipse({0, -41}, 7, 8, {.70f, .57f, .44f, 1});
                r.Ellipse({0, -46}, 9, 4, colors[job]);
                if (job == 0 || job == 4)
                {
                    r.Rect(12, -35, 3, 33, {.53f, .41f, .25f, 1});
                }
                if (job == 2 || job == 5)
                {
                    r.Rect(11, -30, 3, 25, {.72f, .74f, .71f, 1});
                }
                if (job == 1)
                {
                    r.Rect(7, -26, 10, 13, {.37f, .27f, .16f, 1});
                }
                if (job == 3)
                {
                    r.Ellipse({13, -23}, 3, 13, {.58f, .43f, .24f, 1});
                }
            },
            tint);
    }
    if (npc.regionalFood > 0 || npc.goods > 0 || (npc.returningToMarket && npc.food > 2))
    {
        r.DrawCachedMesh(
            "village/carried-sack/v1",
            p,
            scale,
            [&]()
            {
                r.Ellipse({-13, -22}, 8, 11, {.62f, .47f, .28f, 1});
                r.Rect(-18, -33, 10, 3, {.35f, .26f, .16f, 1});
            },
            tint);
    }
}

void World::DrawNpcWork(Renderer& r, const SocietyNpc& npc, const ActorTransform& transform) const
{
    if (!npc.IsWorking(m_SocietyTime))
    {
        return;
    }
    const Point2 origin = Project(transform.x, transform.y, transform.height, r);
    const float scale = m_Zoom * transform.scale;
    const float elapsed = static_cast<float>(m_SocietyTime - (npc.workUntil - 4.5));
    const float phase = elapsed * 7.f + npc.id * .7f;
    auto point = [&](float x, float y) -> Point2
    {
        return {origin.x + x * scale, origin.y + y * scale};
    };
    Color color{1.4f, 1.05f, .35f, 1};
    if (npc.workGoal == NpcGoal::Study || npc.workGoal == NpcGoal::Teach)
    {
        color = {.5f, 1.2f, 1.5f, 1};
        const float lift = std::sin(phase) * 2;
        r.Quad(point(8, -32 + lift),
               point(17, -29 + lift),
               point(17, -16 + lift),
               point(8, -19 + lift),
               {.85f, .83f, .65f, 1});
        r.Quad(point(17, -29 + lift),
               point(26, -33 + lift),
               point(26, -20 + lift),
               point(17, -16 + lift),
               {.98f, .96f, .8f, 1});
    }
    else if (npc.workGoal == NpcGoal::Process)
    {
        const float lift = std::sin(phase) * 6;
        r.Rect(origin.x + 10 * scale,
               origin.y + (-22 + lift) * scale,
               5 * scale,
               8 * scale,
               {.45f, .29f, .17f, 1});
        r.Quad(point(10, -22 + lift),
               point(10, -37 + lift),
               point(17, -33 + lift),
               point(15, -22 + lift),
               {.85f, .87f, .83f, 1});
    }
    else if (npc.workGoal == NpcGoal::Farm || npc.workGoal == NpcGoal::Maintain)
    {
        const float swing = std::sin(phase);
        const float tipX = 18 + swing * 9;
        const float tipY = -30 - std::cos(phase) * 11;
        r.Quad(point(8, -16),
               point(11, -15),
               point(tipX + 2, tipY),
               point(tipX - 1, tipY),
               {.65f, .43f, .23f, 1});
        r.Quad(point(tipX - 5, tipY - 3),
               point(tipX + 6, tipY - 3),
               point(tipX + 6, tipY + 2),
               point(tipX - 5, tipY + 2),
               {.85f, .87f, .83f, 1});
        if (npc.workGoal == NpcGoal::Farm)
        {
            color = {.85f, .68f, .32f, 1};
        }
    }
    else
    {
        const float lift = std::sin(phase) * 4;
        r.Ellipse(point(18, -25 + lift), 5 * scale, 6 * scale, color);
        r.Ellipse(point(18, -25 + lift), 2 * scale, 3 * scale, {.6f, .39f, .12f, 1});
    }
    for (int i = 0; i < 4; ++i)
    {
        const float progress = std::fmod(elapsed * 1.25f + i * .25f + npc.id * .13f, 1.f);
        const float x = 17 + (i - 1.5f) * 7 + std::sin(phase + i) * 2;
        const float y = -12 - progress * 30;
        Color particle = color;
        particle.a = (1 - progress) * .85f;
        r.Ellipse(point(x, y), (2 - progress) * scale, (2 - progress) * scale, particle);
    }
}

void World::SyncSocietyScene(Renderer& renderer)
{
    SyncVillageScene(renderer);
    PlaceActor("world/society", "world", ActorLayer::Object, {});
    for (const auto& npc : m_Npcs)
    {
        const Point2 p = Project(npc.x, npc.y, 0, renderer);
        if (p.x < -90 || p.x > renderer.Width() + 90 || p.y < -40 || p.y > renderer.Height() + 120)
        {
            continue;
        }
        const std::string name = "world/society/npc/" + std::to_string(npc.id);
        // Draw traversal follows synchronization on the same thread. Resolve by ID without copying histories.
        const int id = npc.id;
        PlaceActor(name,
                   "world/society",
                   ActorLayer::Object,
                   {npc.x, npc.y, 0, 1},
                   [this, id](Renderer& r, const ActorTransform& at, float)
                   {
                       if (const auto* person = Npc(id))
                       {
                           DrawNpc(r, *person, at);
                       }
                   });
        PlaceActor(name + "/shadow",
                   name,
                   ActorLayer::Shadow,
                   {},
                   [this](Renderer& r, const ActorTransform& at, float)
                   {
                       r.Ellipse(Project(at.x, at.y, 0, r), 12 * m_Zoom, 5 * m_Zoom, {.02f, .03f, .04f, .4f});
                   });
        if (npc.IsWorking(m_SocietyTime))
        {
            PlaceActor(name + "/work",
                       name,
                       ActorLayer::Marker,
                       {},
                       [this, id](Renderer& r, const ActorTransform& at, float)
                       {
                           if (const auto* person = Npc(id))
                           {
                               DrawNpcWork(r, *person, at);
                           }
                       });
        }
        if (npc.alive && npc.attackUntil > m_SocietyTime)
        {
            PlaceActor(name + "/attack",
                       name,
                       ActorLayer::Projectile,
                       {},
                       [this, id](Renderer& r, const ActorTransform& at, float)
                       {
                           if (const auto* person = Npc(id))
                           {
                               DrawNpcAttack(r, *person, at);
                           }
                       });
        }
        PlaceActor(name + "/label",
                   name,
                   ActorLayer::Marker,
                   {0, 0, 61, 1},
                   [this, id](Renderer& r, const ActorTransform& at, float)
                   {
                       const auto* person = Npc(id);
                       if (!person)
                       {
                           return;
                       }
                       const Point2 label = Project(at.x, at.y, at.height, r);
                       const bool selected = id == m_SelectedNpc;
                       const Color ink = selected ? Color{1, .83f, .40f, 1} : Color{.88f, .88f, .79f, 1};
                       std::wstring caption = person->name + (person->inherited ? L" ◆" : L"") +
                                              (m_Towns[person->home].leader == id ? L" [이장]" : L"");
                       if (!person->alive)
                       {
                           caption += person->essential ? L" (치료 중)" : L" (사망)";
                       }
                       else if (person->regionalIntent != RegionalIntent::None)
                       {
                           caption += person->regionalIntent == RegionalIntent::Commerce
                                          ? L" [교역]"
                                          : (person->regionalIntent == RegionalIntent::Relief ? L" [원조]"
                                                                                              : L" [원정]");
                           if (person->regionalStage == 2)
                           {
                               caption += L" 귀환";
                           }
                       }
                       r.Text(label.x - 24 * m_Zoom, label.y, caption, ink, 13 * m_Zoom);
                       if (selected && person->alive)
                       {
                           const wchar_t* activity =
                               person->IsWorking(m_SocietyTime)
                                   ? L" · 작업 중"
                                   : (person->animationMoving ? L" · 이동 중" : L" · 대기 중");
                           r.Text(label.x - 40 * m_Zoom,
                                  label.y - 18 * m_Zoom,
                                  std::wstring(JobName(person->profession)) + L" · " +
                                      GoalName(person->goal) + activity,
                                  ink,
                                  12 * m_Zoom);
                           r.Rect(label.x - 22 * m_Zoom,
                                  label.y + 19 * m_Zoom,
                                  44 * m_Zoom,
                                  3 * m_Zoom,
                                  {.18f, .12f, .12f, 1});
                           r.Rect(label.x - 22 * m_Zoom,
                                  label.y + 19 * m_Zoom,
                                  44 * m_Zoom * (std::clamp)(person->health / person->maxHealth, 0.f, 1.f),
                                  3 * m_Zoom,
                                  {.65f, .30f, .27f, 1});
                       }
                   });
    }
    for (int i = 0; i < TownCount; ++i)
    {
        const auto& town = m_Towns[i];
        PlaceActor("world/society/town/" + std::to_string(i),
                   "world/society",
                   ActorLayer::Marker,
                   {town.x, town.y - 2, 0, 1},
                   [this, i](Renderer& r, const ActorTransform& at, float)
                   {
                       const Point2 p = Project(at.x, at.y, 0, r);
                       if (p.x < -180 || p.x > r.Width() + 180 || p.y < -100 || p.y > r.Height() + 100)
                       {
                           return;
                       }
                       r.DrawCachedMesh(
                           "society/banner-v1",
                           p,
                           m_Zoom,
                           [&]()
                           {
                               r.Rect(-2, -65, 4, 65, {.46f, .36f, .24f, 1});
                               r.Quad({2, -64}, {30, -64}, {23, -41}, {2, -41}, {.66f, .46f, .22f, 1});
                           });
                       r.Text(p.x - 60 * m_Zoom,
                              p.y - 88 * m_Zoom,
                              m_Towns[i].name,
                              {.96f, .80f, .47f, 1},
                              17 * m_Zoom);
                   });
    }
    for (size_t i = 0; i < m_Sites.size(); ++i)
    {
        const auto& site = m_Sites[i];
        PlaceActor("world/society/site/" + std::to_string(i),
                   "world/society",
                   ActorLayer::GroundEffect,
                   {site.x, site.y, 0, 1},
                   [this, i](Renderer& r, const ActorTransform& at, float)
                   {
                       const auto& site = m_Sites[i];
                       const Point2 p = Project(at.x, at.y, 0, r);
                       if (p.x < -150 * m_Zoom || p.x > r.Width() + 150 * m_Zoom || p.y < -100 * m_Zoom ||
                           p.y > r.Height() + 150 * m_Zoom)
                       {
                           return;
                       }
                       r.DrawCachedMesh("society/site-ground/v2/" + std::to_string(site.kind) + "/" +
                                            std::to_string((i / 3) % 3),
                                        p,
                                        m_Zoom,
                                        [&]()
                                        {
                                            DrawResourceGround(r, site.kind, static_cast<int>((i / 3) % 3));
                                        });
                   });
        PlaceActor("world/society/site/" + std::to_string(i) + "/objects",
                   "world/society/site/" + std::to_string(i),
                   ActorLayer::Object,
                   {},
                   [this, i](Renderer& r, const ActorTransform& at, float)
                   {
                       const auto& site = m_Sites[i];
                       const Point2 p = Project(at.x, at.y, 0, r);
                       if (p.x < -150 * m_Zoom || p.x > r.Width() + 150 * m_Zoom || p.y < -100 * m_Zoom ||
                           p.y > r.Height() + 150 * m_Zoom)
                       {
                           return;
                       }
                       const float fullness = site.capacity > 0 ? site.stock / site.capacity : 0;
                       const int abundance =
                           static_cast<int>(std::ceil((std::clamp)(fullness, 0.f, 1.f) * 3));
                       r.DrawCachedMesh("society/site-objects/v2/" + std::to_string(site.kind) + "/" +
                                            std::to_string((i / 3) % 3) + "/" + std::to_string(abundance),
                                        p,
                                        m_Zoom,
                                        [&]()
                                        {
                                            DrawResourceObjects(
                                                r, site.kind, static_cast<int>((i / 3) % 3), abundance);
                                        });
                   });
        PlaceActor(
            "world/society/site/" + std::to_string(i) + "/label",
            "world/society/site/" + std::to_string(i),
            ActorLayer::Marker,
            {0, 0, 78, 1},
            [this, i](Renderer& r, const ActorTransform& at, float)
            {
                const Point2 p = Project(at.x, at.y, at.height, r);
                if (p.x < -150 || p.x > r.Width() + 150 || p.y < -100 || p.y > r.Height() + 100)
                {
                    return;
                }
                const auto& site = m_Sites[i];
                r.Text(p.x - 65 * m_Zoom,
                       p.y,
                       site.name + (site.kind == 1 ? L" [T] " : L" [V] ") +
                           std::to_wstring(static_cast<int>(site.stock)),
                       {.85f, .78f, .56f, 1},
                       14 * m_Zoom);
                const float fullness = site.capacity > 0 ? site.stock / site.capacity : 0;
                const Color colors[] = {{.82f, .69f, .32f, 1}, {.60f, .72f, .39f, 1}, {.49f, .73f, .72f, 1}};
                r.Rect(
                    p.x - 25 * m_Zoom, p.y + 20 * m_Zoom, 50 * m_Zoom, 3 * m_Zoom, {.13f, .17f, .14f, .9f});
                r.Rect(p.x - 25 * m_Zoom,
                       p.y + 20 * m_Zoom,
                       50 * m_Zoom * (std::clamp)(fullness, 0.f, 1.f),
                       3 * m_Zoom,
                       colors[site.kind]);
            });
    }
}

void World::DrawSocietyUI(Renderer& r) const
{
    const float s = (std::min)(r.Width() / 1100.f, r.Height() / 740.f);
    const float ox = (r.Width() - 1100 * s) * .5f, oy = (r.Height() - 740 * s) * .5f;
    const Color paper{.89f, .88f, .80f, 1}, gold{.94f, .76f, .42f, 1}, muted{.61f, .67f, .65f, 1};
    auto box = [&](float x, float y, float w, float h, Color c)
    {
        r.Rect(ox + x * s, oy + y * s, w * s, h * s, c);
    };
    auto panel = [&](float x, float y, float w, float h)
    {
        box(x, y, w, h, {.035f, .05f, .06f, .94f});
        box(x, y, w, 2, {.51f, .41f, .26f, 1});
    };
    auto text =
        [&](float x, float y, const std::wstring& value, Color color, float size = 16.f, float width = 1050.f)
    {
        r.Text(ox + x * s, oy + y * s, value, color, size * s, width * s);
    };
    auto number = [](double value)
    {
        return std::to_wstring(static_cast<int>(value));
    };
    panel(16, 16, 285, 183);
    text(28, 28, m_Player.name + L" · Lv." + number(m_Player.combatLevel), gold, 21);
    text(28,
         61,
         L"체력 " + number(m_Player.health) + L"/" + number(m_Player.MaxHealth()) + L"  기력 " +
             number(m_Player.stamina),
         paper);
    box(28, 88, 258, 6, {.22f, .14f, .14f, 1});
    box(28, 88, 258 * m_Player.health / m_Player.MaxHealth(), 6, {.63f, .29f, .27f, 1});
    text(28,
         104,
         L"금화 " + number(m_Player.gold) + L"  식량 " + number(m_Player.food) + L"  전리품 " +
             number(m_Player.goods),
         paper);
    text(28,
         133,
         L"선악 " + number(m_Player.morality) + L"  희망 " + number(m_Player.hope) + L"  XP " +
             number(m_Player.combatExperience) + L"/" + number(m_Player.NextLevelExperience()),
         muted,
         14);
    text(28,
         161,
         L"힘/지능/민첩 Lv. " + number(m_Player.growth[0].Level()) + L"/" +
             number(m_Player.growth[1].Level()) + L"/" + number(m_Player.growth[2].Level()),
         muted,
         14);
    if (m_NoticeSeconds > 0)
    {
        panel(315, 16, 490, 108);
        text(328, 28, m_Notice, paper, 15, 462);
    }
    panel(819, 16, 265, 158);
    const int town = TownAt(m_PlayerX, m_PlayerY);
    const int worldMinutes = static_cast<int>(r.WorldHour() * 60) % (24 * 60);
    const int hour = worldMinutes / 60, minute = worldMinutes % 60;
    const wchar_t* periods[] = {L"밤", L"새벽", L"낮", L"낮", L"해질녘", L"밤"};
    std::wostringstream clock;
    clock << periods[hour / 4] << L" " << std::setfill(L'0') << std::setw(2) << hour << L":" << std::setw(2)
          << minute;
    text(832, 28, town >= 0 ? m_Towns[town].name : L"변경의 황야", gold, 19);
    text(832, 58, clock.str() + L" · 좌표 " + number(m_PlayerX) + L", " + number(m_PlayerY), muted, 14);
    text(832,
         84,
         m_PK ? L"PK 켜짐 · F 주민 공격" : L"PK 꺼짐 · K 전환",
         m_PK ? Color{.96f, .44f, .34f, 1} : paper,
         15);
    text(832,
         112,
         std::wstring(m_Hunting ? L"T 사냥 켜짐" : L"T 사냥 꺼짐") + L" · B 편지\nN 관찰판 · J 삶의 기록",
         muted,
         14,
         240);

    const SocietyNpc* selected = Npc(m_SelectedNpc);
    if (selected && std::hypot(selected->x - m_PlayerX, selected->y - m_PlayerY) < 10)
    {
        panel(819, 188, 265, 108);
        text(832, 201, selected->name + L" · " + JobName(selected->profession), gold, 17);
        text(832, 229, selected->alive ? GoalName(selected->goal) : L"쓰러짐", paper);
        text(832, 259, L"Tab 대상 변경 · 가까이서 E", muted, 13);
    }
    panel(16, 655, 1068, 69);
    text(30,
         667,
         L"WASD/방향키 이동 · E 대화/사물 · 1~5 선택 · Tab 주민 선택 · K PK · F 공격 · V 일하기/식사",
         paper,
         15);
    text(30,
         695,
         L"N 관찰판 · J 기록 · R 사망 후 새 삶 · 휠 확대 · H 후처리 · [ ] 노출 · Esc 창 닫기/종료",
         muted,
         14);

    if (m_SocietyPanel)
    {
        panel(100, 140, 900, 497);
        text(120, 153, L"세계 관찰판 · 개발용 전체 상태 (NPC의 지식과는 별개)", gold, 20);
        size_t index = 0;
        for (size_t i = 0; i < m_Npcs.size(); ++i)
        {
            if (m_Npcs[i].id == m_SelectedNpc)
            {
                index = i;
                break;
            }
        }
        const size_t first = index / 6 * 6;
        text(120,
             186,
             L"Tab 다음 인물/페이지 · N 닫기 · 화면 밖에서도 시간과 행동은 계속 흐릅니다.",
             muted,
             14);
        for (size_t i = first; i < m_Npcs.size() && i < first + 6; ++i)
        {
            const auto& npc = m_Npcs[i];
            const float y = 217 + static_cast<float>(i - first) * 27;
            text(120,
                 y,
                 (npc.id == m_SelectedNpc ? L"> " : L"  ") + npc.name + L" #" + number(npc.id) + L" " +
                     JobName(npc.profession) + L" | " +
                     (npc.alive ? GoalName(npc.goal) : (npc.essential ? L"치료 중" : L"사망")) + L" | HP " +
                     number(npc.health) + L" 금 " + number(npc.gold) + L" 식량 " + number(npc.food) +
                     L" 깨달음 " + number(npc.insight) + (npc.inherited ? L" [계승]" : L""),
                 npc.id == m_SelectedNpc ? gold : paper,
                 14,
                 852);
        }
        if (selected)
        {
            text(120,
                 388,
                 L"힘/지능/민첩 " + number(selected->strength) + L"/" + number(selected->intelligence) +
                     L"/" + number(selected->agility) + L" · 감정: " + selected->emotion,
                 paper,
                 14);
            std::wostringstream detail;
            detail << std::fixed << std::setprecision(1) << L"성장 배율 " << selected->learning[0] << L"/"
                   << selected->learning[1] << L"/" << selected->learning[2] << L" · 기억 "
                   << selected->memories.size() << L" · 생애 기록 " << selected->life.size() << L" · 좌표 "
                   << selected->x << L", " << selected->y;
            text(120, 414, detail.str(), muted, 14);
        }
        text(120,
             447,
             L"도로: 잔등에서 동·서·남·북 96타일마다 이웃 마을. 시장 우편함 B · 주민마다 개인 집.",
             gold,
             13);
        text(120,
             473,
             L"게시판: 귀환로의 단서는 유적에 남았다. 인물이 사라져도 이 기록은 지워지지 않는다.",
             paper,
             14);
        if (const auto* recipient = Npc(m_Player.promiseTarget))
        {
            text(120,
                 499,
                 L"내 약속: " + recipient->name + L"에게 식량 전달 · 거점 " + m_Towns[recipient->home].name,
                 gold,
                 14);
        }
        const auto& news = m_RegionalNews.empty() ? m_SocietyNews : m_RegionalNews;
        text(120, 526, L"마을 간 교역·원조·갈등 / 공개된 마을 소식", gold, 14);
        for (size_t i = 0; i < news.size() && i < 2; ++i)
        {
            text(120, 550 + static_cast<float>(i) * 34, news[i], muted, 13, 850);
        }
    }
    else if (m_JournalOpen)
    {
        panel(150, 216, 800, 414);
        text(170, 232, L"삶의 기록 · 이 이름을 이어갈 생명의 바탕", gold, 22);
        text(170,
             269,
             L"감정: " + m_Player.emotion + L" · 최근 64개 보관 · 세계는 계속 진행됩니다.",
             muted,
             15);
        size_t row = 0;
        for (const auto& event : m_Player.events)
        {
            if (row == 5)
            {
                break;
            }
            text(170,
                 310 + static_cast<float>(row++) * 55,
                 L"[" + number(event.seconds / 60) + L"분] " + event.description,
                 paper,
                 15,
                 755);
        }
        if (m_Player.events.empty())
        {
            text(170, 320, L"아직 기록이 없습니다. 주민을 만나거나 공동 밭에서 일해 보세요.", paper);
        }
        text(170, 600, L"J / Esc 닫기", muted, 14);
    }
    else if (const auto* npc = Npc(m_TalkingNpc))
    {
        panel(200, 342, 700, 293);
        text(220,
             358,
             npc->name + L" · " + JobName(npc->profession) +
                 (npc->inherited ? L" · 이전 삶을 계승한 주민" : L""),
             gold,
             21);
        text(220,
             393,
             std::wstring(L"현재 ") + GoalName(npc->goal) + L" · 식량 " + number(npc->food) + L" · 금화 " +
                 number(npc->gold),
             muted,
             15);
        const int market = TownAt(npc->x, npc->y);
        const int price = m_Towns[market >= 0 ? market : npc->home].Price();
        text(220, 426, L"1 이야기 듣기 / 기억 묻기", paper);
        text(220,
             456,
             L"2 식량 1개 사기 (" + number(price) + L" 금) · 3 물품 1개 팔기 (" + number(price) + L" 금)",
             paper);
        text(220, 486, L"4 식량 나누기 / 전달 약속 이행", paper);
        text(220, 516, L"5 다른 마을에 식량을 전하겠다고 약속하기", paper);
        text(220, 554, L"E / Esc 닫기 · 대화 중에도 위험은 계속됩니다.", muted, 14);
        text(220,
             585,
             npc->alive ? L"주민은 8초 뒤 자기 일을 이어갑니다. 이동했다면 다시 접근하세요."
                        : L"이 주민은 쓰러져 응답할 수 없습니다.",
             muted,
             14,
             658);
    }
    if (m_Defeated)
    {
        panel(175, 260, 750, 202);
        text(199, 280, L"끝난 삶이 새로운 생명이 되었습니다", gold, 27);
        text(199,
             332,
             m_Player.name + L"이라는 NPC가 당신의 기억·성향·성장·약속을 이어갑니다.",
             paper,
             18,
             700);
        text(199, 379, L"R · 같은 세계에서 새로운 여행자로 시작하기", gold, 20);
        text(199, 422, L"NPC와 마을은 이 순간에도 살아가고 있습니다.", muted, 15);
    }
}
