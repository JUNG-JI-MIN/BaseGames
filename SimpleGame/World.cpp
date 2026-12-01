#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <cmath>
#include <chrono>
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

bool World::RiverAt(double x, double y) const
{
    // Two meandering waterways divide the existing region between town centres.
    return std::abs(x - RiverCenter(0, y)) < 4.5 ||
           std::abs(y - RiverCenter(1, x)) < 4.5;
}

double World::RiverCenter(int axis, double position) const
{
    return axis == 0 ? 52.5 + std::sin(position * .045) * 4 :
                       51.5 + std::sin(position * .04) * 4;
}

int World::BoundaryTown(Coord x, Coord y) const
{
    for (int i = 0; i < TownCount; ++i)
    {
        const Coord dx = std::abs(x - static_cast<Coord>(std::floor(m_Towns[i].x)));
        const Coord dy = std::abs(y - static_cast<Coord>(std::floor(m_Towns[i].y)));
        // Five-tile gates on all four sides preserve access to roads and farmland.
        if ((dx == 18 && dy <= 18 && dy > 2) || (dy == 18 && dx <= 18 && dx > 2))
        {
            return i;
        }
    }
    return -1;
}

Color World::TownTint(int town) const
{
    const float morality = m_Towns[town].architectureMorality;
    return morality > 25 ? Color{.96f, .89f, .73f, 1}
                         : (morality < -25 ? Color{.79f, .66f, .56f, 1} : Color{.79f, .83f, .79f, 1});
}

int World::TownTechnology(int town) const
{
    return m_Towns[town].technology;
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

float World::TerrainNoise(double x, double y, int salt) const
{
    const Coord ix = static_cast<Coord>(std::floor(x)), iy = static_cast<Coord>(std::floor(y));
    const double fx = x - ix, fy = y - iy;
    const double u = fx * fx * (3 - 2 * fx), v = fy * fy * (3 - 2 * fy);
    auto sample = [&](Coord a, Coord b)
    {
        return (Hash(a + salt * 7919, b - salt * 104729) & 65535) / 65535.0;
    };
    const double a = sample(ix, iy) * (1 - u) + sample(ix + 1, iy) * u;
    const double b = sample(ix, iy + 1) * (1 - u) + sample(ix + 1, iy + 1) * u;
    return static_cast<float>(a * (1 - v) + b * v);
}

World::Tile World::Generate(Coord x, Coord y, bool visual) const
{
    const auto hash = Hash(x, y);
    Tile tile = {false, .5f, Prop::None};
    // Coherent ground colour removes the independent random checkerboard on every tile.
    tile.variation = visual ? TerrainNoise(x / 14.0, y / 14.0, 31) : .5f;
    tile.offsetX = (static_cast<int>((hash >> 16) % 101) - 50) * .003f;
    tile.offsetY = (static_cast<int>((hash >> 24) % 101) - 50) * .003f;
    tile.scale = .78f + static_cast<float>((hash >> 32) % 7) * .07f;

    // Reserve connected settlement and work footprints in world coordinates.
    if (m_SocietyReady)
    {
        if (RiverAt(x + .5, y + .5))
        {
            tile.water = true;
            tile.bridge = OnIntertownRoad(x + .5, y + .5);
            tile.road = tile.bridge;
            return tile;
        }
        if (BoundaryTown(x, y) >= 0)
        {
            tile.prop = Prop::Wall;
            tile.road = false;
            return tile;
        }
        const auto house = m_HouseTiles.find(Key(x, y));
        if (house != m_HouseTiles.end())
        {
            tile.prop = Prop::House;
            tile.road = false;
            return tile;
        }
        const auto fields = m_FarmChunks.equal_range(Key(ChunkAt(x + .5), ChunkAt(y + .5)));
        for (auto field = fields.first; field != fields.second; ++field)
        {
            const auto& plot = m_Farms[field->second];
            const double dx = std::abs(x + .5 - plot.x), dy = std::abs(y + .5 - plot.y);
            if (dx <= 2 && dy <= 2)
            {
                tile.road = dx > 1 || dy > 1;
                return tile;
            }
        }
        for (const auto& town : m_Towns)
        {
            const Coord tx = static_cast<Coord>(std::floor(town.x));
            const Coord ty = static_cast<Coord>(std::floor(town.y));
            const Coord dx = std::abs(x - tx), dy = std::abs(y - ty);
            // Reserve gate approaches even where no regional road leaves this town.
            // The old global grid incidentally kept these clear; natural forests must do so explicitly.
            if ((dx <= 2 && dy >= 16 && dy <= 21) || (dy <= 2 && dx >= 16 && dx <= 21))
            {
                tile.road = true;
                return tile;
            }
            if (std::abs(x - tx) <= TownRadius && std::abs(y - ty) <= TownRadius)
            {
                tile.road = m_VillagePaths.count(Key(x, y)) != 0;
                if (x == tx - 1 && y == ty)
                {
                    tile.prop = Prop::Fire;
                }
                else if (!tile.road && std::abs(x - tx) + std::abs(y - ty) > 7 && hash % 61 == 0)
                {
                    tile.prop = hash % 5 == 0 ? Prop::Rock : Prop::Tree;
                }
                return tile;
            }
        }
        if (OnIntertownRoad(x + .5, y + .5))
        {
            tile.road = true;
            return tile;
        }
        for (const auto& site : m_Sites)
        {
            if (std::abs(x + .5 - site.x) <= 2 && std::abs(y + .5 - site.y) <= 2)
            {
                tile.road = site.kind != 0;
                return tile;
            }
        }
    }

    // A guaranteed clearing for the boss, joined to the global road network.
    if (x >= 32 && x <= 41 && y >= -25 && y <= -16)
    {
        tile.road = true;
        return tile;
    }

    // Local priority sampling produces irregular, separated tree anchors within broad forest patches.
    // Keep blocking neighbours separated so their footprints cannot form a closed obstacle ring.
    const float forest = TerrainNoise(x / 22.0, y / 22.0, 73);
    const int density = static_cast<int>((std::max)(0.f, forest - .30f) * 430);
    bool anchor = static_cast<int>(hash % 1000) < density;
    if (anchor)
    {
        for (int dy = -1; dy <= 1 && anchor; ++dy)
        {
            for (int dx = -1; dx <= 1; ++dx)
            {
                if ((dx != 0 || dy != 0) && Hash(x + dx, y + dy) % 1000 <= hash % 1000)
                {
                    anchor = false;
                    break;
                }
            }
        }
    }
    if (anchor)
    {
        tile.prop = hash % 9 == 0 ? Prop::Rock : Prop::Tree;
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
            const Coord cx = ChunkAt(ix + .5), cy = ChunkAt(iy + .5);
            const auto loaded = m_Chunks.find(Key(cx, cy));
            const Tile tile = loaded == m_Chunks.end() ? Generate(ix, iy, false) :
                              loaded->second[static_cast<size_t>((iy - cy * ChunkSize) * ChunkSize + ix - cx * ChunkSize)];
            const Prop prop = tile.prop;
            if (tile.water && !tile.bridge)
            {
                const double dx = (std::max)(0.0, std::abs(x - (ix + .5)) - .5);
                const double dy = (std::max)(0.0, std::abs(y - (iy + .5)) - .5);
                if (dx * dx + dy * dy < .16 * .16)
                {
                    return false;
                }
            }
            if (prop == Prop::None || prop == Prop::Villager)
            {
                continue;
            }
            const bool natural = prop == Prop::Tree || prop == Prop::Rock;
            const double half = prop == Prop::Wall ? .5 :
                                (prop == Prop::House ? .48 : (prop == Prop::Tree ? .17 : .25) * tile.scale);
            const double dx = (std::max)(0.0, std::abs(x - (ix + .5 + (natural ? tile.offsetX : 0))) - half);
            const double dy = (std::max)(0.0, std::abs(y - (iy + .5 + (natural ? tile.offsetY : 0))) - half);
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
    if (m_Defeated)
    {
        NewLife();
    }
    m_Zoom = 1.f;
}

void World::Update(float seconds, float screenX, float screenY, int width, int height)
{
    InitializeSociety();
    const float realSeconds = seconds;
    UpdateWildlife(realSeconds);
    // Conversation and inspectors stop input, never the society simulation.
    if (m_Defeated)
    {
        seconds = 0;
        screenX = screenY = 0;
    }
    m_Player.livedSeconds += seconds;
    m_NoticeSeconds = (std::max)(0.f, m_NoticeSeconds - seconds);
    m_ActionCooldown = (std::max)(0.f, m_ActionCooldown - realSeconds);
    if (m_PanelOpen || m_JournalOpen || m_TalkingNpc || m_SocietyPanel)
    {
        screenX = screenY = 0;
    }
    const double oldX = m_PlayerX, oldY = m_PlayerY;
    // Normalize in screen space before the inverse projection, preserving equal pixel speed on both axes.
    const double length = std::hypot(screenX, screenY);
    if (length > 0)
    {
        const double speed = (m_Player.stamina < 10 ? 2.7 : 4.8) / std::sqrt(2.0);
        const double dx = (screenX + screenY * 2.0) / length * seconds * speed;
        const double dy = (-screenX + screenY * 2.0) / length * seconds * speed;
        const int steps =
            (std::max)(1, static_cast<int>(std::ceil((std::max)(std::abs(dx), std::abs(dy)) / .12)));
        for (int step = 0; step < steps; ++step)
        {
            if (CanStand(m_PlayerX + dx / steps, m_PlayerY))
            {
                m_PlayerX += dx / steps;
            }
            if (CanStand(m_PlayerX, m_PlayerY + dy / steps))
            {
                m_PlayerY += dy / steps;
            }
        }
    }
    const double distance = std::hypot(m_PlayerX - oldX, m_PlayerY - oldY);
    m_PlayerMoving = distance > 1.e-5;
    if (m_PlayerMoving)
    {
        // Quantize orientation to keep static pose cache variants bounded.
        const double yaw = std::atan2(m_PlayerX - oldX, -(m_PlayerY - oldY));
        m_PlayerFacing = static_cast<float>(std::round(yaw / .785398163) * .785398163);
    }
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
    UpdateSociety(realSeconds);
    // Do not grow the NPC vector while NPC combat is iterating over it.
    CreateHeir();
    m_CameraX = m_PlayerX;
    m_CameraY = m_PlayerY;
    // Include vertical prop height so roofs do not disappear at the lower screen edge.
    const double span = width / (128.0 * m_Zoom) + height / (64.0 * m_Zoom) + 6;
    const Coord left = ChunkAt(m_CameraX - span), right = ChunkAt(m_CameraX + span);
    const Coord top = ChunkAt(m_CameraY - span), bottom = ChunkAt(m_CameraY + span);
    for (auto it = m_Chunks.begin(); it != m_Chunks.end();)
    {
        if (it->first.first < left || it->first.first > right ||
            it->first.second < top || it->first.second > bottom)
        {
            it = m_Chunks.erase(it);
        }
        else
        {
            ++it;
        }
    }
    for (Coord y = top; y <= bottom; ++y)
    {
        for (Coord x = left; x <= right; ++x)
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

void World::DrawProp(Renderer& r,
                     Point2 p,
                     Prop prop,
                     float variation,
                     float time,
                     bool player,
                     float emission,
                     float actorScale) const
{
    AssetDrawOptions options;
    options.seconds = time;
    options.clip = "Idle";
    const float zoom = m_Zoom * actorScale;
    if (player || prop == Prop::Villager)
    {
        const auto appearance = r.Assets().Appearance(L"여행자", -1, 3, 71);
        options.yaw = player ? m_PlayerFacing : 0;
        options.clip = player && m_PlayerMoving ? "Run" : "Idle";
        if (r.Assets().DrawCharacter(r, appearance, p, zoom, options))
        {
            if (player)
            {
                r.Triangle({p.x, p.y - 67 * zoom},
                           {p.x - 4 * zoom, p.y - 73 * zoom},
                           {p.x + 4 * zoom, p.y - 73 * zoom},
                           {.73f, .88f, .88f, 1});
            }
            return;
        }
    }
    const char* role = prop == Prop::Tree    ? "prop.tree"
                       : prop == Prop::Rock  ? "prop.rock"
                       : prop == Prop::House ? "prop.house"
                       : prop == Prop::Fire  ? "prop.fire"
                                             : "";
    const unsigned int assetVariant = static_cast<unsigned int>(std::abs(variation) * 1000);
    if (*role && r.Assets().DrawRole(r, role, p, zoom, options, assetVariant))
    {
        return;
    }
    if (prop == Prop::Fire)
    {
        r.DrawCachedMesh("prop/fire-base",
                         p,
                         (m_Zoom * actorScale),
                         [&]()
                         {
                             r.Ellipse({0, 0}, 14, 7, {.32f, .33f, .30f, 1});
                             r.Ellipse({0, 0}, 10, 5, {.10f, .08f, .06f, 1});
                         });

        BuildProp(r, p, (m_Zoom * actorScale), prop, variation, time, player, emission);
        return;
    }

    const int variant = prop == Prop::Tree ? static_cast<int>(std::round(variation * 100)) : 0;
    const std::string key = "prop/" + std::to_string(static_cast<int>(prop)) + "/" + std::to_string(variant) +
                            "/" + std::to_string(player) + "/" + std::to_string(emission);
    r.DrawCachedMesh(key,
                     p,
                     (m_Zoom * actorScale),
                     [&]()
                     {
                         // The geometry must be identical for every use of this persistent key.
                         const float meshVariation = prop == Prop::Tree ? variant / 100.f : variation;
                         BuildProp(r, {0, 0}, 1, prop, meshVariation, 0, player, emission);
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

void World::Draw(Renderer& renderer, float time)
{
    const auto start = std::chrono::steady_clock::now();
    renderer.SetEnvironment(m_SocietyTime, m_CameraX, m_CameraY, m_Zoom);
    SyncScene(renderer);
    const auto synchronized = std::chrono::steady_clock::now();
    m_Scene.Draw(renderer, time);
    renderer.RecordSceneTimings(
        std::chrono::duration<double, std::milli>(synchronized - start).count(),
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - synchronized).count());
}
