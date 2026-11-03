#include "stdafx.h"
#include "World.h"
#include <cmath>

Actor& World::PlaceActor(const std::string& name,
                         const std::string& parent,
                         ActorLayer layer,
                         ActorTransform transform,
                         Actor::DrawFunction draw)
{
    Actor& actor = m_Scene.Ensure(name);
    m_Scene.Attach(name, parent);
    actor.SetTransform(transform);
    actor.SetLayer(layer);
    actor.SetVisible(true);
    actor.SetDrawFunction(std::move(draw));
    return actor;
}

void World::DrawTerrain(Renderer& r,
                        const Chunk& chunk,
                        const Key& key,
                        const ActorTransform& transform) const
{
    const std::string mesh = "terrain/organic-villages-v4/" + std::to_string(m_WorldSeed) + "/" +
                             std::to_string(key.first) + "/" + std::to_string(key.second) + "/" +
                             FarmTerrainKey(key) + (m_Grid ? "/grid" : "/plain");
    r.DrawCachedMesh(
        mesh,
        Project(transform.x, transform.y, transform.height, r),
        m_Zoom * transform.scale,
        [&]()
        {
            auto local = [](float x, float y) -> Point2
            {
                return {(x - y) * 32, (x + y) * 16};
            };
            for (int y = 0; y < ChunkSize; ++y)
            {
                for (int x = 0; x < ChunkSize; ++x)
                {
                    const Tile& tile = chunk[y * ChunkSize + x];
                    const float fx = static_cast<float>(x), fy = static_cast<float>(y);
                    Color color = tile.road ? Color{.28f, .25f, .20f, 1} : Color{.16f, .215f, .18f, 1};
                    const float factor = .88f + tile.variation * .22f;
                    color.r *= factor;
                    color.g *= factor;
                    color.b *= factor;
                    r.Quad(local(fx, fy), local(fx + 1, fy), local(fx + 1, fy + 1), local(fx, fy + 1), color);
                    if (m_Grid)
                    {
                        Color grid = {color.r * 1.2f, color.g * 1.2f, color.b * 1.2f, 1};
                        r.Quad(local(fx + .035f, fy + .035f),
                               local(fx + .965f, fy + .035f),
                               local(fx + .965f, fy + .965f),
                               local(fx + .035f, fy + .965f),
                               grid);
                    }
                    if (tile.road && tile.variation > .45f)
                    {
                        const Point2 p = local(fx + .5f, fy + .5f);
                        r.Ellipse({p.x - 6, p.y + 2}, 3, 1.5f, {.36f, .32f, .25f, .7f});
                    }
                }
            }
        });
}

void World::SyncScene(Renderer& renderer)
{
    m_Scene.BeginSync();
    PlaceActor("world", "", ActorLayer::Terrain, {});
    PlaceActor("world/terrain", "world", ActorLayer::Terrain, {});
    PlaceActor("world/enemies", "world", ActorLayer::Object, {});
    PlaceActor("world/drops", "world", ActorLayer::Drop, {});
    PlaceActor("world/projectiles", "world", ActorLayer::Projectile, {});
    PlaceActor("world/dangers", "world", ActorLayer::GroundEffect, {});

    auto shadow = [this](const std::string& parent, float radius)
    {
        PlaceActor(parent + "/shadow",
                   parent,
                   ActorLayer::Shadow,
                   {},
                   [this, radius](Renderer& r, const ActorTransform& world, float)
                   {
                       const float size = radius * m_Zoom * world.scale;
                       r.Ellipse(Project(world.x, world.y, world.height, r),
                                 size,
                                 size * .4f,
                                 {.025f, .035f, .04f, .30f});
                   });
    };

    for (const auto& entry : m_Chunks)
    {
        const Key key = entry.first;
        const Chunk chunk = entry.second;
        const std::string name =
            "world/terrain/" + std::to_string(key.first) + "/" + std::to_string(key.second);
        const double x = static_cast<double>(key.first * ChunkSize);
        const double y = static_cast<double>(key.second * ChunkSize);
        Actor& terrain = PlaceActor(name,
                                    "world/terrain",
                                    ActorLayer::Terrain,
                                    {x, y, 0, 1},
                                    [this, key, chunk](Renderer& r, const ActorTransform& world, float)
                                    {
                                        DrawTerrain(r, chunk, key, world);
                                    });
        const Point2 center = Project(x + 4, y + 4, 0, renderer);
        terrain.SetVisible(center.x >= -300 * m_Zoom && center.x <= renderer.Width() + 300 * m_Zoom &&
                           center.y >= -160 * m_Zoom && center.y <= renderer.Height() + 260 * m_Zoom);

        for (int ly = 0; ly < ChunkSize; ++ly)
        {
            for (int lx = 0; lx < ChunkSize; ++lx)
            {
                const Tile tile = chunk[ly * ChunkSize + lx];
                if (tile.prop == Prop::None)
                {
                    continue;
                }
                const Key address(key.first * ChunkSize + lx, key.second * ChunkSize + ly);
                const auto dwelling = m_HouseTiles.find(address);
                const int houseIndex = dwelling == m_HouseTiles.end() ? -1 : dwelling->second;
                if (houseIndex >= 0)
                {
                    const auto& house = m_Houses[houseIndex];
                    const Key anchor(static_cast<Coord>(std::floor(house.x - house.width * .5)),
                                     static_cast<Coord>(std::floor(house.y - house.depth * .5)));
                    if (address != anchor)
                    {
                        continue;
                    }
                }
                const ObjectState state =
                    StateAt(Key(key.first * ChunkSize + lx, key.second * ChunkSize + ly));
                const bool boosted =
                    (tile.prop == Prop::House && state.repaired) || (tile.prop == Prop::Fire && state.helped);
                const std::string prop = name + "/prop/" + std::to_string(ly * ChunkSize + lx);
                const auto* home = houseIndex >= 0 ? &m_Houses[houseIndex] : nullptr;
                PlaceActor(
                    prop,
                    name,
                    ActorLayer::Object,
                    {home ? home->x - x : lx + .5, home ? home->y - y : ly + .5, 0, 1},
                    [this, tile, boosted, houseIndex](Renderer& r, const ActorTransform& world, float time)
                    {
                        if (houseIndex >= 0)
                        {
                            DrawSettlementHouse(r, m_Houses[houseIndex], world, boosted);
                            return;
                        }
                        DrawProp(r,
                                 Project(world.x, world.y, world.height, r),
                                 tile.prop,
                                 tile.variation,
                                 time,
                                 false,
                                 boosted ? 1.3f : 1.f,
                                 world.scale);
                    });
                shadow(prop,
                       home ? 15.f * (home->width + home->depth)
                            : (tile.prop == Prop::House ? 29.f : (tile.prop == Prop::Tree ? 18.f : 9.f)));
                if (dwelling != m_HouseTiles.end())
                {
                    const auto& house = m_Houses[houseIndex];
                    if ((m_SelectedNpc != 0 && house.owner == m_SelectedNpc) ||
                        std::hypot(house.x - m_PlayerX, house.y - m_PlayerY) < 4)
                    {
                        PlaceActor(
                            prop + "/owner",
                            prop,
                            ActorLayer::Marker,
                            {0, 0, 126, 1},
                            [this, houseIndex](Renderer& r, const ActorTransform& at, float)
                            {
                                const auto& home = m_Houses[houseIndex];
                                const auto* owner = Npc(home.owner);
                                const Point2 p = Project(at.x, at.y, at.height, r);
                                const std::wstring title = owner
                                                               ? owner->name + L"의 집"
                                                               : (home.reservedFor ? L"입주 예약" : L"빈집");
                                r.Text(p.x - 45 * m_Zoom, p.y, title, {.88f, .82f, .64f, 1}, 12 * m_Zoom);
                            });
                    }
                }
                if (state.helped || state.repaired)
                {
                    const float height = tile.prop == Prop::House ? 98.f : 48.f;
                    PlaceActor(prop + "/aid",
                               prop,
                               ActorLayer::Marker,
                               {0, 0, height, 1},
                               [this](Renderer& r, const ActorTransform& world, float)
                               {
                                   r.Ellipse(Project(world.x, world.y, world.height, r),
                                             3 * m_Zoom * world.scale,
                                             3 * m_Zoom * world.scale,
                                             {.96f, .76f, .36f, 1});
                               });
                }
            }
        }
    }

    PlaceActor("world/player", "world", ActorLayer::Object, {m_PlayerX, m_PlayerY, 0, 1});
    PlaceActor(
        "world/player/body",
        "world/player",
        ActorLayer::Object,
        {},
        [this](Renderer& r, const ActorTransform& world, float time)
        {
            if (m_Invulnerability <= 0 || static_cast<int>(time * 14) % 2 == 0)
            {
                DrawProp(
                    r, Project(world.x, world.y, world.height, r), Prop::None, 0, time, true, 1, world.scale);
            }
        });
    shadow("world/player", 9);
    if (!m_Defeated)
    {
        PlaceActor("world/player/attack-range",
                   "world/player",
                   ActorLayer::GroundEffect,
                   {},
                   [this](Renderer& r, const ActorTransform& world, float)
                   {
                       DrawRange(r, world, m_Player.AttackRange(), {.70f, .73f, .57f, .20f});
                   });
        PlaceActor("world/player/pickup-range",
                   "world/player",
                   ActorLayer::GroundEffect,
                   {},
                   [this](Renderer& r, const ActorTransform& world, float)
                   {
                       DrawRange(r, world, m_Player.PickupRange(), {.28f, .69f, .74f, .24f});
                   });
    }

    for (const Enemy& enemy : m_Enemies)
    {
        const std::string name = "world/enemies/" + std::to_string(enemy.id);
        PlaceActor(name,
                   "world/enemies",
                   ActorLayer::Object,
                   {enemy.x, enemy.y, 0, 1},
                   [this, enemy](Renderer& r, const ActorTransform& world, float)
                   {
                       Enemy display = enemy;
                       display.x = world.x;
                       display.y = world.y;
                       DrawEnemy(r, display, world.scale, world.height);
                   });
        shadow(name, enemy.boss ? 18.f : Animal(enemy.species).radius * 32);
    }
    for (const Drop& drop : m_Drops)
    {
        PlaceActor("world/drops/" + std::to_string(drop.actorId),
                   "world/drops",
                   ActorLayer::Drop,
                   {drop.x, drop.y, 0, 1},
                   [this, drop](Renderer& r, const ActorTransform& world, float time)
                   {
                       DrawDrop(r, drop, world, time);
                   });
    }
    for (const Projectile& shot : m_Projectiles)
    {
        PlaceActor("world/projectiles/" + std::to_string(shot.actorId),
                   "world/projectiles",
                   ActorLayer::Projectile,
                   {shot.x, shot.y, 14, 1},
                   [this, shot](Renderer& r, const ActorTransform& world, float)
                   {
                       DrawProjectile(r, shot, world);
                   });
    }
    for (const DangerZone& zone : m_DangerZones)
    {
        PlaceActor("world/dangers/" + std::to_string(zone.actorId),
                   "world/dangers",
                   ActorLayer::GroundEffect,
                   {zone.x, zone.y, 0, 1},
                   [this, zone](Renderer& r, const ActorTransform& world, float)
                   {
                       DrawDanger(r, zone, world);
                   });
    }

    const Target target = m_PanelOpen ? m_Interaction : FindTarget();
    if (!m_JournalOpen && target.prop != Prop::None)
    {
        PlaceActor("world/target",
                   "world",
                   ActorLayer::Marker,
                   {target.key.first + .5, target.key.second + .5, 0, 1},
                   [this](Renderer& r, const ActorTransform& world, float)
                   {
                       const Point2 p = Project(world.x, world.y, world.height, r);
                       r.Triangle(
                           {p.x - 5, p.y + 15}, {p.x + 5, p.y + 15}, {p.x, p.y + 10}, {.96f, .80f, .43f, 1});
                   });
    }

    PlaceActor("frame",
               "",
               ActorLayer::Frame,
               {},
               [](Renderer& r, const ActorTransform&, float)
               {
                   const float w = static_cast<float>(r.Width()), h = static_cast<float>(r.Height());
                   for (int i = 0; i < 16; ++i)
                   {
                       const float inset = i * 3.f;
                       const Color color = {.025f, .035f, .05f, .012f};
                       r.Rect(inset, inset, w - inset * 2, 3, color);
                       r.Rect(inset, h - inset - 3, w - inset * 2, 3, color);
                       r.Rect(inset, inset, 3, h - inset * 2, color);
                       r.Rect(w - inset - 3, inset, 3, h - inset * 2, color);
                   }
               });
    PlaceActor("ui", "", ActorLayer::UI, {});
    PlaceActor("ui/status",
               "ui",
               ActorLayer::UI,
               {},
               [this](Renderer& r, const ActorTransform&, float)
               {
                   DrawUI(r);
               });
    SyncSocietyScene(renderer);
    m_Scene.EndSync();
}
