#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <cmath>
#include <queue>

void World::GenerateVillageLayout(int townIndex)
{
    const auto& town = m_Towns[townIndex];
    const Coord tx = static_cast<Coord>(std::floor(town.x));
    const Coord ty = static_cast<Coord>(std::floor(town.y));
    const Key centre(tx, ty);
    auto inside = [&](const Key& tile, int limit)
    {
        return std::abs(tile.first - tx) <= limit && std::abs(tile.second - ty) <= limit;
    };
    auto lane = [&](const Key& tile, int halfWidth)
    {
        for (int y = -halfWidth; y <= halfWidth; ++y)
        {
            for (int x = -halfWidth; x <= halfWidth; ++x)
            {
                const Key at(tile.first + x, tile.second + y);
                if (inside(at, 16))
                {
                    m_VillagePaths[at] = townIndex;
                }
            }
        }
    };
    auto connect = [&](Key from, const Key& to, int halfWidth)
    {
        lane(from, halfWidth);
        const Key origin = from;
        const Coord steps = (std::max)(std::abs(to.first - from.first), std::abs(to.second - from.second));
        for (Coord step = 1; step <= steps; ++step)
        {
            const double t = static_cast<double>(step) / steps;
            const Key next(origin.first + static_cast<Coord>(std::round((to.first - origin.first) * t)),
                           origin.second + static_cast<Coord>(std::round((to.second - origin.second) * t)));
            if (from.first != next.first)
            {
                from.first = next.first;
                lane(from, halfWidth);
            }
            if (from.second != next.second)
            {
                from.second = next.second;
                lane(from, halfWidth);
            }
        }
    };
    lane(centre, 3);
    const int directions[][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
    // Four gates meet the existing regional roads; the inner streets meander between short waypoints.
    for (int arm = 0; arm < 4; ++arm)
    {
        connect(centre, Key(tx + directions[arm][0] * 4, ty + directions[arm][1] * 4), 1);
        Key previous = centre;
        for (int distance = 4; distance <= 16; distance += 4)
        {
            const int bend =
                distance == 16 ? 0 : static_cast<int>(Hash(tx + arm * 41, ty + distance) % 5) - 2;
            const Key next(tx + directions[arm][0] * distance + directions[arm][1] * bend,
                           ty + directions[arm][1] * distance + directions[arm][0] * bend);
            connect(previous, next, 1);
            previous = next;
        }
    }
    // Small courts and dead-end lanes grow from the nearest street, rather than filling a grid.
    for (int i = 0; i < 8; ++i)
    {
        const auto random = Hash(tx + i * 17, ty + 771);
        const double angle = i * .785398163 + (static_cast<int>(random % 101) - 50) * .008;
        const double radius = 7 + ((random >> 8) % 6);
        const Key court(tx + static_cast<Coord>(std::round(std::cos(angle) * radius)),
                        ty + static_cast<Coord>(std::round(std::sin(angle) * radius)));
        Key nearest = centre;
        Coord best = 100000;
        for (const auto& path : m_VillagePaths)
        {
            if (path.second != townIndex)
            {
                continue;
            }
            const Coord distance =
                std::abs(path.first.first - court.first) + std::abs(path.first.second - court.second);
            if (distance < best)
            {
                nearest = path.first;
                best = distance;
            }
        }
        connect(nearest, court, 0);
        lane(court, i % 3 == 0 ? 1 : 0);
    }

    const size_t firstHouse = m_Houses.size();
    auto place = [&](const Key& door, int facing, int width, int depth, int style)
    {
        if (m_Houses.size() - firstHouse >= 60 || !inside(door, 16) || !m_VillagePaths.count(door))
        {
            return false;
        }
        Coord left = door.first - width / 2;
        Coord top = door.second - depth / 2;
        if (facing == 0)
        {
            left = door.first - width;
        }
        else if (facing == 1)
        {
            top = door.second - depth;
        }
        else if (facing == 2)
        {
            left = door.first + 1;
        }
        else
        {
            top = door.second + 1;
        }
        for (int y = 0; y < depth; ++y)
        {
            for (int x = 0; x < width; ++x)
            {
                const Key at(left + x, top + y);
                if (!inside(at, 15) || m_VillagePaths.count(at) || m_HouseTiles.count(at))
                {
                    return false;
                }
            }
        }
        NpcHouse house;
        house.town = townIndex;
        house.width = width;
        house.depth = depth;
        house.facing = facing;
        house.style = style;
        house.x = left + width * .5;
        house.y = top + depth * .5;
        house.doorX = door.first + .5;
        house.doorY = door.second + .5;
        const int index = static_cast<int>(m_Houses.size());
        for (int y = 0; y < depth; ++y)
        {
            for (int x = 0; x < width; ++x)
            {
                m_HouseTiles[Key(left + x, top + y)] = index;
            }
        }
        m_Houses.push_back(house);
        return true;
    };

    struct Frontage
    {
        Key door;
        int facing;
        std::uint64_t priority;
    };

    std::vector<Frontage> candidates;
    for (const auto& path : m_VillagePaths)
    {
        if (path.second != townIndex)
        {
            continue;
        }
        for (int facing = 0; facing < 4; ++facing)
        {
            candidates.push_back(
                {path.first, facing, Hash(path.first.first + facing * 491, path.first.second + 2909)});
        }
    }
    std::sort(candidates.begin(),
              candidates.end(),
              [](const Frontage& a, const Frontage& b)
              {
                  return a.priority < b.priority ||
                         (a.priority == b.priority &&
                          std::make_pair(a.door, a.facing) < std::make_pair(b.door, b.facing));
              });
    for (int pass = 0; pass < 2 && m_Houses.size() - firstHouse < 60; ++pass)
    {
        for (const auto& candidate : candidates)
        {
            const int width = pass == 0 ? 1 + static_cast<int>((candidate.priority >> 8) % 3) : 1;
            const int depth = pass == 0 ? 1 + static_cast<int>((candidate.priority >> 12) % 2) : 1;
            const int style = static_cast<int>((candidate.priority >> 16) % 6);
            if (place(candidate.door, candidate.facing, width, depth, style) && pass == 0)
            {
                // Adjacent frontages share a wall while each unit keeps its own door on the lane.
                const Key neighbour(candidate.door.first + (candidate.facing % 2 ? width : 0),
                                    candidate.door.second + (candidate.facing % 2 ? 0 : depth));
                place(neighbour, candidate.facing, width, depth, style);
            }
        }
    }
    // A bounded infill fallback reserves a connected approach before placing a small cottage.
    for (int y = -14; y <= 14 && m_Houses.size() - firstHouse < 60; ++y)
    {
        for (int x = -14; x <= 14 && m_Houses.size() - firstHouse < 60; ++x)
        {
            // Permute the fallback scan so extra cottages do not fill whole rows at one edge.
            const int index = ((y + 14) * 29 + x + 14) * 43 + static_cast<int>(Hash(tx, ty) % 841);
            const Key site(tx + (index % 841) % 29 - 14, ty + (index % 841) / 29 - 14);
            if (m_HouseTiles.count(site) || m_VillagePaths.count(site))
            {
                continue;
            }
            for (int facing = 0; facing < 4; ++facing)
            {
                const Key door(site.first + directions[facing][0], site.second + directions[facing][1]);
                if (!inside(door, 15) || m_HouseTiles.count(door))
                {
                    continue;
                }
                std::map<Key, Key> previous;
                std::queue<Key> open;
                previous[door] = door;
                open.push(door);
                Key found = door;
                bool reached = false;
                while (!open.empty())
                {
                    const Key at = open.front();
                    open.pop();
                    if (m_VillagePaths.count(at))
                    {
                        found = at;
                        reached = true;
                        break;
                    }
                    for (const auto& direction : directions)
                    {
                        const Key next(at.first + direction[0], at.second + direction[1]);
                        if (next == site || !inside(next, 15) || m_HouseTiles.count(next) ||
                            previous.count(next))
                        {
                            continue;
                        }
                        previous[next] = at;
                        open.push(next);
                    }
                }
                if (reached)
                {
                    for (Key at = found;; at = previous.at(at))
                    {
                        lane(at, 0);
                        if (at == door)
                        {
                            break;
                        }
                    }
                    if (place(door, facing, 1, 1, static_cast<int>(Hash(site.first, site.second) % 6)))
                    {
                        break;
                    }
                }
            }
        }
    }
    int attached = 0;
    for (size_t i = firstHouse; i < m_Houses.size(); ++i)
    {
        auto& house = m_Houses[i];
        const Coord left = static_cast<Coord>(std::floor(house.x - house.width * .5));
        const Coord top = static_cast<Coord>(std::floor(house.y - house.depth * .5));
        for (int side = 0; side < 4; ++side)
        {
            const int count = side % 2 ? house.width : house.depth;
            for (int j = 0; j < count; ++j)
            {
                const Key at(side == 0 ? left + house.width : (side == 2 ? left - 1 : left + j),
                             side == 1 ? top + house.depth : (side == 3 ? top - 1 : top + j));
                const auto neighbour = m_HouseTiles.find(at);
                if (neighbour != m_HouseTiles.end() && neighbour->second != static_cast<int>(i))
                {
                    house.sharedWalls |= 1 << side;
                }
            }
        }
        attached += house.sharedWalls != 0 ? 1 : 0;
    }
    int streetTiles = 0;
    for (const auto& path : m_VillagePaths)
    {
        streetTiles += path.second == townIndex ? 1 : 0;
    }
    PerformanceLog::Get().Event(
        "society/village_layout",
        "town=" + std::to_string(townIndex) + " houses=" + std::to_string(m_Houses.size() - firstHouse) +
            " attached=" + std::to_string(attached) + " street_tiles=" + std::to_string(streetTiles));
}
