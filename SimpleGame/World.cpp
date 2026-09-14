#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace
{
Color Shade(Color c, float factor)
{
    return {c.r * factor, c.g * factor, c.b * factor, c.a};
}
}

World::Coord World::ChunkAt(double position)
{
    return static_cast<Coord>(std::floor(position / ChunkSize));
}

std::uint64_t World::Hash(Coord x, Coord y) const
{
    // Unsigned arithmetic makes the seeded hash well-defined for negative coordinates.
    std::uint64_t value = static_cast<std::uint64_t>(x) * 0x9e3779b97f4a7c15ULL;
    value ^= static_cast<std::uint64_t>(y) * 0xbf58476d1ce4e5b9ULL;
    value ^= m_WorldSeed;
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31);
}

World::Tile World::Generate(Coord x, Coord y) const
{
    const int lx = static_cast<int>((x % ChunkSize + ChunkSize) % ChunkSize);
    const int ly = static_cast<int>((y % ChunkSize + ChunkSize) % ChunkSize);
    const Coord cx = (x - lx) / ChunkSize;
    const Coord cy = (y - ly) / ChunkSize;
    const auto hash = Hash(x, y);
    const bool settlement = (cx == 0 && cy == 0) || Hash(cx, cy) % 7 == 0;

    // Shared two-tile roads and clear chunk borders form a connected global network.
    Tile tile = {
        lx == 3 || lx == 4 || ly == 3 || ly == 4, static_cast<float>(hash % 100) / 100.f, Prop::None};

    // A guaranteed clearing for the boss, joined to the global road network.
    if (x >= 14 && x <= 23 && y >= -1 && y <= 8)
    {
        tile.road = true;
        return tile;
    }

    // Blocking scenery occupies isolated anchors only: no closed obstacle rings.
    const bool anchor = (lx == 1 || lx == 5) && (ly == 1 || ly == 5);
    if (anchor)
    {
        if (settlement && hash % 3 == 0)
        {
            tile.prop = Prop::House;
        }
        else
        {
            tile.prop = hash % 3 == 0 ? Prop::Rock : Prop::Tree;
        }
    }

    if (settlement && lx == 3 && ly == 5)
    {
        tile.prop = Prop::Villager;
    }

    // Keep guaranteed tutorial resources and a camp, while surrounding chunks vary by seed.
    if (x == 1 && y == 1)
    {
        tile.prop = Prop::House;
    }
    if (x == 5 && y == 1)
    {
        tile.prop = Prop::Tree;
    }
    if (x == 5 && y == 5)
    {
        tile.prop = Prop::Rock;
    }
    if (x == 3 && y == 3)
    {
        tile.prop = Prop::Fire;
    }

    return tile;
}

bool World::CanStand(double x, double y) const
{
    // Simple circular player against single-tile prop footprints.
    const Coord tx = static_cast<Coord>(std::floor(x));
    const Coord ty = static_cast<Coord>(std::floor(y));
    for (Coord iy = ty - 1; iy <= ty + 1; ++iy)
    {
        for (Coord ix = tx - 1; ix <= tx + 1; ++ix)
        {
            const Prop prop = Generate(ix, iy).prop;
            if (prop == Prop::None || prop == Prop::Villager)
            {
                continue;
            }
            const double half = prop == Prop::House ? .48 : (prop == Prop::Tree ? .17 : .25);
            const double dx = (std::max)(0.0, std::abs(x - (ix + .5)) - half);
            const double dy = (std::max)(0.0, std::abs(y - (iy + .5)) - half);
            if (dx * dx + dy * dy < .16 * .16)
            {
                return false;
            }
        }
    }
    return true;
}

void World::ChangeZoom(float factor)
{
    m_Zoom = (std::max)(.65f, (std::min)(1.8f, m_Zoom * factor));
}

void World::ResetView()
{
    if (m_Defeated || m_LevelCleared)
    {
        RestartLevel();
    }
    m_Zoom = 1.f;
}

void World::Update(float seconds, float screenX, float screenY, int width, int height)
{
    const float realSeconds = seconds;
    // Menus pause the complete simulation, not just player movement.
    if (m_PanelOpen || m_JournalOpen || m_Defeated)
    {
        seconds = 0;
        screenX = screenY = 0;
    }
    m_Player.livedSeconds += seconds;
    m_NoticeSeconds = (std::max)(0.f, m_NoticeSeconds - seconds);
    m_ActionCooldown = (std::max)(0.f, m_ActionCooldown - realSeconds);
    if (m_PanelOpen || m_JournalOpen)
    {
        screenX = screenY = 0;
    }
    const double oldX = m_PlayerX, oldY = m_PlayerY;
    // Inverse isometric projection: input directions follow screen directions.
    double dx = screenX + screenY * 2.0;
    double dy = -screenX + screenY * 2.0;
    const double length = std::sqrt(dx * dx + dy * dy);
    if (length > 0)
    {
        const float speed = m_Player.stamina < 10 ? 1.8f : 3.2f;
        dx *= seconds * speed / length;
        dy *= seconds * speed / length;
        if (CanStand(m_PlayerX + dx, m_PlayerY))
        {
            m_PlayerX += dx;
        }
        if (CanStand(m_PlayerX, m_PlayerY + dy))
        {
            m_PlayerY += dy;
        }
    }
    const double distance = std::hypot(m_PlayerX - oldX, m_PlayerY - oldY);
    if (distance > 0)
    {
        m_Player.stamina -= seconds * 2.f;
        m_Player.growth[2].Add(static_cast<float>(distance) * .035f);
    }
    else
    {
        m_Player.stamina += seconds * 3.f;
    }
    m_Player.Clamp();
    UpdateCombat(seconds);
    m_CameraX = m_PlayerX;
    m_CameraY = m_PlayerY;
    const Coord cx = ChunkAt(m_CameraX), cy = ChunkAt(m_CameraY);
    // Include vertical prop height so roofs do not disappear at the lower screen edge.
    const double span = width / (128.0 * m_Zoom) + height / (64.0 * m_Zoom) + 6;
    const int radius = static_cast<int>(std::ceil(span / ChunkSize)) + 1;
    for (auto it = m_Chunks.begin(); it != m_Chunks.end();)
    {
        if (std::abs(it->first.first - cx) > radius || std::abs(it->first.second - cy) > radius)
        {
            it = m_Chunks.erase(it);
        }
        else
        {
            ++it;
        }
    }
    for (Coord y = cy - radius; y <= cy + radius; ++y)
    {
        for (Coord x = cx - radius; x <= cx + radius; ++x)
        {
            const Key key(x, y);
            if (m_Chunks.find(key) != m_Chunks.end())
            {
                continue;
            }
            Chunk chunk;
            for (int ly = 0; ly < ChunkSize; ++ly)
            {
                for (int lx = 0; lx < ChunkSize; ++lx)
                {
                    chunk[ly * ChunkSize + lx] = Generate(x * ChunkSize + lx, y * ChunkSize + ly);
                }
            }
            m_Chunks.emplace(key, chunk);
        }
    }
}

Point2 World::Project(double x, double y, float height, const Renderer& r) const
{
    // Subtract the camera in double precision before converting to GPU floats.
    const double dx = x - m_CameraX, dy = y - m_CameraY;
    return {r.Width() * .5f + static_cast<float>((dx - dy) * 32) * m_Zoom,
            r.Height() * .54f + (static_cast<float>((dx + dy) * 16) - height) * m_Zoom};
}

void World::DrawProp(
    Renderer& r, Point2 p, Prop prop, float variation, float time, bool player, float emission) const
{
    if (prop == Prop::Fire)
    {
        r.DrawCachedMesh("prop/fire-base",
                         p,
                         m_Zoom,
                         [&]()
                         {
                             r.Ellipse({0, 0}, 14, 7, {.32f, .33f, .30f, 1});
                             r.Ellipse({0, 0}, 10, 5, {.10f, .08f, .06f, 1});
                         });

        BuildProp(r, p, m_Zoom, prop, variation, time, player, emission);
        return;
    }

    const int variant = prop == Prop::Tree ? static_cast<int>(std::round(variation * 100)) : 0;
    const std::string key = "prop/" + std::to_string(static_cast<int>(prop)) + "/" + std::to_string(variant) +
                            "/" + std::to_string(player) + "/" + std::to_string(emission);
    r.DrawCachedMesh(key,
                     p,
                     m_Zoom,
                     [&]()
                     {
                         BuildProp(r, {0, 0}, 1, prop, variation, 0, player, emission);
                     });
}

void World::BuildProp(Renderer& r,
                      Point2 p,
                      float scale,
                      Prop prop,
                      float variation,
                      float time,
                      bool player,
                      float emission) const
{
    const float s = scale;
    auto point = [=](float x, float y) -> Point2
    {
        return {p.x + x * s, p.y + y * s};
    };
    auto rect = [&](float x, float y, float w, float h, Color c)
    {
        r.Rect(p.x + x * s, p.y + y * s, w * s, h * s, c);
    };
    auto quad = [&](Point2 a, Point2 b, Point2 c, Point2 d, Color color)
    {
        r.Quad(point(a.x, a.y), point(b.x, b.y), point(c.x, c.y), point(d.x, d.y), color);
    };
    const Color wood = {.16f, .115f, .085f, 1};
    if (prop == Prop::House)
    {
        // One-tile timber house. The base, walls and roof share the same depth anchor.
        quad({0, 15}, {29, 0}, {29, -35}, {0, -20}, {.29f, .28f, .24f, 1});
        quad({0, 15}, {-29, 0}, {-29, -35}, {0, -20}, {.39f, .37f, .30f, 1});
        quad({-29, -35}, {0, -20}, {0, -60}, {-29, -75}, {.19f, .20f, .20f, 1});
        quad({0, -20}, {29, -35}, {0, -76}, {-29, -75}, {.27f, .28f, .26f, 1});
        // Front gable and steep slate roof.
        r.Triangle(point(0, -20), point(29, -35), point(0, -60), {.34f, .32f, .26f, 1});
        quad({-29, -75}, {0, -60}, {0, -64}, {-29, -79}, wood);
        quad({0, -64}, {29, -35}, {32, -36}, {0, -69}, wood);
        quad({-29, 0}, {-26, 1.5f}, {-26, -33.5f}, {-29, -35}, wood);
        rect(-1, -22, 3, 37, wood);
        quad({-29, -16}, {0, -1}, {0, -5}, {-29, -20}, wood);
        quad({-20, 5}, {-10, 10}, {-10, -13}, {-20, -18}, wood);
        // Only the visible window emits; beams and foreground objects can occlude it.
        quad({9, -9}, {19, -14}, {19, -28}, {9, -23}, Shade({2.4f, 1.25f, .35f, 1}, emission));
        quad({13, -11}, {15, -12}, {15, -26}, {13, -25}, wood);
        quad({9, -16}, {19, -21}, {19, -23}, {9, -18}, wood);
        rect(-12, -83, 8, 19, {.25f, .25f, .24f, 1});
        rect(-14, -85, 12, 4, {.34f, .34f, .30f, 1});
    }
    else if (prop == Prop::Tree)
    {
        const float h = 52 + variation * 20;
        rect(-3, -26, 6, 29, wood);
        for (int i = 0; i < 3; ++i)
        {
            const float base = -14.f - i * 13, half = 23.f - i * 5;
            r.Triangle(point(-half, base), point(0, -h - i * 5), point(0, base + 5), {.095f, .16f, .14f, 1});
            r.Triangle(point(0, base + 5), point(0, -h - i * 5), point(half, base), {.13f, .22f, .18f, 1});
        }
    }
    else if (prop == Prop::Rock)
    {
        quad({-13, 0}, {0, 7}, {13, 0}, {2, -11}, {.30f, .33f, .32f, 1});
        r.Triangle(point(-13, 0), point(-7, -10), point(2, -11), {.40f, .43f, .40f, 1});
    }
    else if (prop == Prop::Fire)
    {
        const float flicker = std::sin(time * 8 + variation * 6) * 2;
        const float energy = emission * (1.f + .035f * std::sin(time * 5.3f + variation * 6));
        r.Triangle(point(-8, 0), point(-2, -24 - flicker), point(8, 0), Shade({3.2f, .85f, .12f, 1}, energy));
        r.Triangle(point(-4, 0), point(3, -17 + flicker), point(5, 0), Shade({4.f, 2.1f, .55f, 1}, energy));
    }
    else if (prop == Prop::Villager || player)
    {
        const Color cloak = player ? Color{.22f, .47f, .57f, 1} : Color{.48f, .32f, .25f, 1};
        rect(-5, -8, 4, 9, wood);
        rect(2, -8, 4, 9, wood);
        quad({-8, -8}, {8, -8}, {5, -25}, {-5, -25}, cloak);
        r.Triangle(point(-8, -8), point(-5, -25), point(0, -8), Shade(cloak, .7f));
        r.Ellipse(point(0, -29), 5 * s, 6 * s, {.66f, .53f, .40f, 1});
        r.Ellipse(point(0, -33), 6 * s, 4 * s, Shade(cloak, .65f));
        if (player)
        {
            rect(9, -17, 2, 14, wood);
            rect(7, -20, 6, 7, {2.7f, 1.5f, .4f, 1});
            r.Triangle(point(0, -46), point(-4, -52), point(4, -52), {.73f, .88f, .88f, 1});
        }
    }
}

void World::Draw(Renderer& r, float time) const
{
    struct Sprite
    {
        Point2 position;
        double depth, tie;
        Prop prop;
        float variation;
        bool player;
        float emission;
        const Enemy* enemy = nullptr;
    };

    std::vector<Sprite> sprites;
    for (const auto& entry : m_Chunks)
    {
        const double originX = static_cast<double>(entry.first.first * ChunkSize);
        const double originY = static_cast<double>(entry.first.second * ChunkSize);
        const Point2 center = Project(originX + 4, originY + 4, 0, r);
        if (center.x < -300 * m_Zoom || center.x > r.Width() + 300 * m_Zoom || center.y < -160 * m_Zoom ||
            center.y > r.Height() + 260 * m_Zoom)
        {
            continue;
        }

        const std::string terrainKey = "terrain/v1/" + std::to_string(m_WorldSeed) + "/" +
                                       std::to_string(entry.first.first) + "/" +
                                       std::to_string(entry.first.second) + (m_Grid ? "/grid" : "/plain");
        r.DrawCachedMesh(terrainKey,
                         Project(originX, originY, 0, r),
                         m_Zoom,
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
                                     const Tile& tile = entry.second[y * ChunkSize + x];
                                     const float fx = static_cast<float>(x);
                                     const float fy = static_cast<float>(y);
                                     Color color =
                                         tile.road ? Color{.28f, .25f, .20f, 1} : Color{.16f, .215f, .18f, 1};
                                     color = Shade(color, .88f + tile.variation * .22f);
                                     r.Quad(local(fx, fy),
                                            local(fx + 1, fy),
                                            local(fx + 1, fy + 1),
                                            local(fx, fy + 1),
                                            color);

                                     if (m_Grid)
                                     {
                                         r.Quad(local(fx + .035f, fy + .035f),
                                                local(fx + .965f, fy + .035f),
                                                local(fx + .965f, fy + .965f),
                                                local(fx + .035f, fy + .965f),
                                                Shade(color, 1.2f));
                                     }

                                     if (tile.road && tile.variation > .45f)
                                     {
                                         const Point2 p = local(fx + .5f, fy + .5f);
                                         r.Ellipse({p.x - 6, p.y + 2}, 3, 1.5f, {.36f, .32f, .25f, .7f});
                                     }
                                 }
                             }
                         });
        for (int y = 0; y < ChunkSize; ++y)
        {
            for (int x = 0; x < ChunkSize; ++x)
            {
                const double wx = static_cast<double>(entry.first.first * ChunkSize + x);
                const double wy = static_cast<double>(entry.first.second * ChunkSize + y);
                const Tile& tile = entry.second[y * ChunkSize + x];
                const Point2 p = Project(wx + .5, wy + .5, 0, r);
                if (p.x < -100 * m_Zoom || p.x > r.Width() + 100 * m_Zoom || p.y < -40 * m_Zoom ||
                    p.y > r.Height() + 120 * m_Zoom)
                {
                    continue;
                }
                if (tile.prop != Prop::None)
                {
                    const ObjectState& state =
                        StateAt(Key(entry.first.first * ChunkSize + x, entry.first.second * ChunkSize + y));
                    const bool strengthened = (tile.prop == Prop::House && state.repaired) ||
                                              (tile.prop == Prop::Fire && state.helped);
                    sprites.push_back({p,
                                       (wx - m_CameraX) + (wy - m_CameraY) + 1,
                                       wx - m_CameraX,
                                       tile.prop,
                                       tile.variation,
                                       false,
                                       strengthened ? 1.3f : 1.f});
                }
            }
        }
    }
    sprites.push_back({Project(m_PlayerX, m_PlayerY, 0, r),
                       (m_PlayerX - m_CameraX) + (m_PlayerY - m_CameraY),
                       m_PlayerX - m_CameraX,
                       Prop::None,
                       0,
                       true,
                       1.f});
    for (const Enemy& enemy : m_Enemies)
    {
        sprites.push_back({Project(enemy.x, enemy.y, 0, r),
                           enemy.x - m_CameraX + enemy.y - m_CameraY,
                           enemy.x - m_CameraX,
                           Prop::None,
                           0,
                           false,
                           1,
                           &enemy});
    }

    DrawCombatGround(r, time);

    // All shadows belong to the ground layer; then painter-sort upright objects.
    for (const auto& item : sprites)
    {
        const float radius = item.prop == Prop::House ? 29.f : (item.prop == Prop::Tree ? 18.f : 9.f);
        r.Ellipse(item.position, radius * m_Zoom, radius * .4f * m_Zoom, {.025f, .035f, .04f, .30f});
    }
    std::stable_sort(sprites.begin(),
                     sprites.end(),
                     [](const Sprite& a, const Sprite& b)
                     {
                         return a.depth == b.depth ? a.tie < b.tie : a.depth < b.depth;
                     });
    for (const auto& item : sprites)
    {
        if (item.enemy)
        {
            DrawEnemy(r, *item.enemy);
        }
        else if (!item.player || m_Invulnerability <= 0 || static_cast<int>(time * 14) % 2 == 0)
        {
            DrawProp(r, item.position, item.prop, item.variation, time, item.player, item.emission);
        }
    }

    DrawCombatEffects(r);

    for (const auto& entry : m_ObjectStates)
    {
        if (!entry.second.helped && !entry.second.repaired)
        {
            continue;
        }
        Point2 p = Project(entry.first.first + .5, entry.first.second + .5, 0, r);
        if (p.x < 0 || p.x > r.Width() || p.y < 0 || p.y > r.Height() + 100)
        {
            continue;
        }
        const Prop prop = Generate(entry.first.first, entry.first.second).prop;
        const float offset = prop == Prop::House ? 98.f : 48.f;
        r.Ellipse({p.x, p.y - offset * m_Zoom}, 3 * m_Zoom, 3 * m_Zoom, {.96f, .76f, .36f, 1});
    }
    const Target target = m_PanelOpen ? m_Interaction : FindTarget();
    if (!m_JournalOpen && target.prop != Prop::None)
    {
        const Point2 p = Project(target.key.first + .5, target.key.second + .5, 0, r);
        r.Triangle({p.x - 5, p.y + 15}, {p.x + 5, p.y + 15}, {p.x, p.y + 10}, {.96f, .80f, .43f, 1});
    }

    // A subtle frame leaves the world readable without introducing unimplemented stats.
    const float w = static_cast<float>(r.Width()), h = static_cast<float>(r.Height());
    for (int i = 0; i < 16; ++i)
    {
        const Color c = {.025f, .035f, .05f, .012f};
        const float inset = i * 3.f;
        r.Rect(inset, inset, w - inset * 2, 3, c);
        r.Rect(inset, h - inset - 3, w - inset * 2, 3, c);
        r.Rect(inset, inset, 3, h - inset * 2, c);
        r.Rect(w - inset - 3, inset, 3, h - inset * 2, c);
    }
    r.BeginOverlay();
    DrawUI(r);
    DrawCombatUI(r);
}
