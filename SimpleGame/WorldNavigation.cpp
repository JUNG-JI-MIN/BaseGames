#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <queue>
#include <tuple>

bool World::BuildNpcRoute(SocietyNpc& npc)
{
    const auto started = std::chrono::steady_clock::now();
    std::vector<std::pair<double, double>> stops;
    const int startTown = NearestTown(npc.x, npc.y);
    const int endTown = NearestTown(npc.destinationX, npc.destinationY);
    if (startTown != endTown)
    {
        for (int town : TownRoute(startTown, endTown))
        {
            stops.push_back({m_Towns[town].x, m_Towns[town].y});
        }
    }
    else
    {
        const auto& town = m_Towns[startTown];
        auto inside = [&](double x, double y)
        {
            return std::abs(x - town.x) < 18.5 && std::abs(y - town.y) < 18.5;
        };
        if (inside(npc.x, npc.y) != inside(npc.destinationX, npc.destinationY))
        {
            // Explicitly route local farm trips through a gate. A short corner-to-field
            // search rectangle otherwise excludes both gates around that corner.
            const int directions[][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            std::pair<double, double> gate;
            double best = 1e30;
            for (const auto& direction : directions)
            {
                const double x = town.x + direction[0] * 18;
                const double y = town.y + direction[1] * 18;
                const double distance = std::abs(npc.x - x) + std::abs(npc.y - y) +
                                        std::abs(npc.destinationX - x) + std::abs(npc.destinationY - y);
                if (distance < best)
                {
                    best = distance;
                    gate = {x, y};
                }
            }
            stops.push_back(gate);
        }
    }
    stops.push_back({npc.destinationX, npc.destinationY});
    std::vector<std::pair<double, double>> route;
    double x = npc.x, y = npc.y;
    size_t visited = 0;
    for (const auto& stop : stops)
    {
        const Key start(static_cast<Coord>(std::floor(x)), static_cast<Coord>(std::floor(y)));
        const Key goal(static_cast<Coord>(std::floor(stop.first)),
                       static_cast<Coord>(std::floor(stop.second)));
        using Search = std::tuple<double, std::uint64_t, Key>;
        std::priority_queue<Search, std::vector<Search>, std::greater<Search>> open;
        std::map<Key, Key> previous;
        std::map<Key, int> cost;
        auto heuristic = [&](const Key& at)
        {
            return static_cast<double>(std::abs(at.first - goal.first) + std::abs(at.second - goal.second));
        };
        previous[start] = start;
        cost[start] = 0;
        auto tieBreak = [&](const Key& at)
        {
            return Hash(at.first + npc.id * 31, at.second + npc.id * 17);
        };
        open.push({heuristic(start), tieBreak(start), start});
        const int offsets[][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        bool reached = false;
        while (!open.empty() && previous.size() < 2048)
        {
            const Search current = open.top();
            open.pop();
            const Key at = std::get<2>(current);
            if (std::get<0>(current) > cost.at(at) + heuristic(at))
            {
                continue;
            }
            if (at == goal)
            {
                reached = true;
                break;
            }
            for (const auto& offset : offsets)
            {
                const Key next(at.first + offset[0], at.second + offset[1]);
                if (next.first < (std::min)(start.first, goal.first) - 8 ||
                    next.first > (std::max)(start.first, goal.first) + 8 ||
                    next.second < (std::min)(start.second, goal.second) - 8 ||
                    next.second > (std::max)(start.second, goal.second) + 8 ||
                    !CanStand(next.first + .5, next.second + .5))
                {
                    continue;
                }
                const int nextCost = cost.at(at) + 1;
                const auto found = cost.find(next);
                if (found != cost.end() && found->second <= nextCost)
                {
                    continue;
                }
                cost[next] = nextCost;
                previous[next] = at;
                open.push({nextCost + heuristic(next), tieBreak(next), next});
            }
        }
        visited += previous.size();
        if (!reached)
        {
            PerformanceLog::Get().Event("society/path_budget",
                                        "id=" + std::to_string(npc.id) +
                                            " visited=" + std::to_string(visited));
            return false;
        }
        std::vector<std::pair<double, double>> segment;
        for (Key at = goal; at != start; at = previous.at(at))
        {
            segment.push_back({at.first + .5, at.second + .5});
        }
        std::reverse(segment.begin(), segment.end());
        // Join off-centre rest/doorway positions to the grid before following cell centres.
        if (ClearShot(x, y, start.first + .5, start.second + .5))
        {
            route.push_back({start.first + .5, start.second + .5});
        }
        route.insert(route.end(), segment.begin(), segment.end());
        route.push_back(stop);
        x = stop.first;
        y = stop.second;
    }
    npc.route = std::move(route);
    npc.waypoint = 0;
    PerformanceLog::Get().Event("society/path",
                                "id=" + std::to_string(npc.id) + " visited=" + std::to_string(visited) +
                                    " waypoints=" + std::to_string(npc.route.size()) + " cpu_ms=" +
                                    std::to_string(std::chrono::duration<double, std::milli>(
                                                       std::chrono::steady_clock::now() - started)
                                                       .count()));
    return true;
}
