#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>
#include <windows.h>

namespace
{
std::string Utf8(const std::wstring& value)
{
    if (value.empty())
    {
        return {};
    }

    const int size = WideCharToMultiByte(
        CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
    std::string result(size, '\0');
    WideCharToMultiByte(
        CP_UTF8, 0, value.data(), static_cast<int>(value.size()), result.data(), size, nullptr, nullptr);
    return result;
}

std::string Quote(const std::string& value)
{
    const char* hex = "0123456789abcdef";
    std::string result = "\"";
    for (unsigned char ch : value)
    {
        if (ch == '"' || ch == '\\')
        {
            result += '\\';
            result += static_cast<char>(ch);
        }
        else if (ch < 32)
        {
            result += "\\u00";
            result += hex[ch >> 4];
            result += hex[ch & 15];
        }
        else
        {
            result += static_cast<char>(ch);
        }
    }
    return result + "\"";
}

std::string Quote(const std::wstring& value)
{
    return Quote(Utf8(value));
}

// Invalid numeric state must not produce invalid JSON.
double Number(double value)
{
    return std::isfinite(value) ? value : 0;
}
}

std::string
World::MonitorSnapshot(const std::string& worldId, const std::string& sessionId, std::uint64_t sequence) const
{
    const auto sentAt = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::system_clock::now().time_since_epoch())
                            .count();
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::boolalpha << std::setprecision(15);
    out << "{\"schema_version\":1,\"type\":\"world.snapshot\",\"world_id\":" << Quote(worldId)
        << ",\"session_id\":" << Quote(sessionId) << ",\"sequence\":" << sequence
        << ",\"sent_at_ms\":" << sentAt << ",\"world\":{\"seed\":" << Quote(std::to_string(m_WorldSeed))
        << ",\"simulation_seconds\":" << Number(m_SocietyTime) << ",\"loaded_chunks\":" << m_Chunks.size()
        << ",\"chunk_size\":" << ChunkSize
        << ",\"monster_scope\":\"loaded_near_player\"}"
        << ",\"player\":{\"id\":" << Quote(std::to_string(m_PlayerPersonId))
        << ",\"name\":" << Quote(m_Player.name) << ",\"x\":" << Number(m_PlayerX)
        << ",\"y\":" << Number(m_PlayerY) << ",\"health\":" << Number(m_Player.health)
        << ",\"max_health\":" << Number(m_Player.MaxHealth()) << ",\"alive\":" << !m_Defeated
        << ",\"gold\":" << m_Player.gold << "},\"villages\":[";

    for (size_t i = 0; i < m_Towns.size(); ++i)
    {
        const auto& town = m_Towns[i];
        out << (i ? "," : "") << "{\"id\":" << Quote(std::to_string(i)) << ",\"name\":" << Quote(town.name)
            << ",\"x\":" << Number(town.x) << ",\"y\":" << Number(town.y) << ",\"food\":" << town.food
            << ",\"goods\":" << town.goods << ",\"treasury\":" << town.treasury
            << ",\"alerts\":" << town.alerts << ",\"food_price\":" << town.Price()
            << ",\"knowledge\":" << Number(town.knowledge) << ",\"maintenance\":" << Number(town.maintenance)
            << ",\"repair_count\":" << town.repairCount << ",\"radius\":" << TownRadius
            << ",\"character\":" << Quote(town.character)
            << ",\"leader_id\":" << Quote(town.leader ? std::to_string(town.leader) : "")
            << ",\"average_morality\":" << Number(town.averageMorality)
            << ",\"architecture_morality\":" << Number(town.architectureMorality)
            << ",\"technology\":" << TownTechnology(static_cast<int>(i)) << ",\"boundary_radius\":18"
            << ",\"average_strength\":" << Number(town.averageStrength)
            << ",\"average_intelligence\":" << Number(town.averageIntelligence)
            << ",\"average_agility\":" << Number(town.averageAgility)
            << ",\"trade_visits\":" << town.tradeVisits << ",\"aid_deliveries\":" << town.aidDeliveries
            << ",\"raids\":" << town.raids << ",\"diplomacy\":[";
        for (int other = 0; other < TownCount; ++other)
        {
            out << (other ? "," : "") << "{\"village_id\":" << Quote(std::to_string(other))
                << ",\"relation\":" << Number(town.relations[other])
                << ",\"embargo_seconds\":" << (std::max)(0.0, town.embargoUntil[other] - m_SocietyTime) << "}";
        }
        out << "]}";
    }
    out << "],\"npcs\":[";

    for (size_t i = 0; i < m_Npcs.size(); ++i)
    {
        const auto& npc = m_Npcs[i];
        out << (i ? "," : "") << "{\"id\":" << Quote(std::to_string(npc.id))
            << ",\"name\":" << Quote(npc.name) << ",\"home_village_id\":" << Quote(std::to_string(npc.home))
            << ",\"profession\":" << Quote(std::wstring(JobName(npc.profession)))
            << ",\"profession_code\":" << static_cast<int>(npc.profession)
            << ",\"goal_code\":" << static_cast<int>(npc.goal)
            << ",\"farm_id\":" << Quote(npc.farm >= 0 ? std::to_string(npc.farm) : "")
            << ",\"house_id\":" << Quote(npc.house >= 0 ? std::to_string(npc.house) : "")
            << ",\"migration_village_id\":"
            << Quote(npc.migrationTown >= 0 ? std::to_string(npc.migrationTown) : "")
            << ",\"assignment_village_id\":"
            << Quote(npc.assignmentTown >= 0 ? std::to_string(npc.assignmentTown) : "")
            << ",\"knowledge_cargo\":" << npc.knowledgeCargo
            << ",\"regional_intent\":" << static_cast<int>(npc.regionalIntent)
            << ",\"regional_stage\":" << npc.regionalStage << ",\"regional_food\":" << npc.regionalFood
            << ",\"regional_import\":" << npc.regionalImport
            << ",\"regional_village_id\":" << Quote(npc.regionalTown >= 0 ? std::to_string(npc.regionalTown) : "")
            << ",\"unprocessed_goods\":" << npc.unprocessedGoods
            << ",\"returning_to_market\":" << npc.returningToMarket
            << ",\"goal\":" << Quote(std::wstring(GoalName(npc.goal))) << ",\"x\":" << Number(npc.x)
            << ",\"y\":" << Number(npc.y) << ",\"health\":" << Number(npc.health)
            << ",\"max_health\":" << Number(npc.maxHealth) << ",\"alive\":" << npc.alive
            << ",\"inherited\":" << npc.inherited << ",\"retired\":" << npc.retired
            << ",\"essential\":" << npc.essential << ",\"gold\":" << npc.gold << ",\"food\":" << npc.food
            << ",\"goods\":" << npc.goods << ",\"wood\":" << npc.wood << ",\"stone\":" << npc.stone
            << ",\"morality\":" << npc.morality << ",\"hunger\":" << Number(npc.hunger)
            << ",\"fatigue\":" << Number(npc.fatigue) << ",\"strength\":" << Number(npc.strength)
            << ",\"intelligence\":" << Number(npc.intelligence) << ",\"agility\":" << Number(npc.agility)
            << ",\"insight\":" << Number(npc.insight) << ",\"emotion\":" << Quote(npc.emotion)
            << ",\"target_id\":" << Quote(npc.target ? std::to_string(npc.target) : "")
            << ",\"promise_target_id\":" << Quote(npc.promiseTarget ? std::to_string(npc.promiseTarget) : "")
            << ",\"recovery_seconds\":" << (std::max)(0.0, Number(npc.recovery))
            << ",\"memory_count\":" << npc.memories.size() << ",\"life_event_count\":" << npc.life.size()
            << ",\"relationship_count\":" << npc.relations.size() << ",\"known_village_ids\":[";
        bool firstKnown = true;
        for (int town = 0; town < TownCount; ++town)
        {
            if (npc.knownTowns[town].known)
            {
                out << (firstKnown ? "" : ",") << Quote(std::to_string(town));
                firstKnown = false;
            }
        }
        out << "],\"learning\":[" << Number(npc.learning[0]) << "," << Number(npc.learning[1]) << ","
            << Number(npc.learning[2]) << "],\"personality\":{"
            << "\"aggression\":" << Number(npc.personality.aggression)
            << ",\"empathy\":" << Number(npc.personality.empathy)
            << ",\"greed\":" << Number(npc.personality.greed)
            << ",\"caution\":" << Number(npc.personality.caution)
            << ",\"loyalty\":" << Number(npc.personality.loyalty)
            << ",\"curiosity\":" << Number(npc.personality.curiosity) << "}}";
    }
    out << "],\"monsters\":[";
    for (size_t i = 0; i < m_Enemies.size(); ++i)
    {
        const auto& enemy = m_Enemies[i];
        out << (i ? "," : "") << "{\"id\":" << Quote(std::to_string(enemy.id)) << ",\"x\":" << Number(enemy.x)
            << ",\"y\":" << Number(enemy.y) << ",\"health\":" << Number(enemy.health)
            << ",\"max_health\":" << Number(enemy.maximumHealth) << ",\"alive\":" << (enemy.health > 0)
            << ",\"boss\":" << enemy.boss;
        if (!enemy.boss)
        {
            const auto& species = Animal(enemy.species);
            out << ",\"species_index\":" << static_cast<int>(enemy.species)
                << ",\"species_id\":" << Quote(species.id)
                << ",\"name\":" << Quote(std::wstring(species.name))
                << ",\"model_id\":" << Quote(std::string("embers_animals_v2/MOB_") + species.id + "_01")
                << ",\"behavior\":" << Quote(AnimalBehaviorId(enemy.behavior))
                << ",\"hostile\":" << AnimalHostile(enemy);
        }
        out << "}";
    }
    out << "],\"resources\":[";
    for (size_t i = 0; i < m_Sites.size(); ++i)
    {
        const auto& site = m_Sites[i];
        out << (i ? "," : "") << "{\"id\":" << Quote(std::to_string(i)) << ",\"name\":" << Quote(site.name)
            << ",\"kind\":" << site.kind << ",\"x\":" << Number(site.x) << ",\"y\":" << Number(site.y)
            << ",\"stock\":" << Number(site.stock) << ",\"capacity\":" << Number(site.capacity) << "}";
    }
    out << "],\"farms\":[";
    for (size_t i = 0; i < m_Farms.size(); ++i)
    {
        const auto& plot = m_Farms[i];
        out << (i ? "," : "") << "{\"id\":" << Quote(std::to_string(i)) << ",\"name\":" << Quote(plot.name)
            << ",\"owner_id\":" << Quote(plot.owner ? std::to_string(plot.owner) : "")
            << ",\"home_village_id\":" << Quote(std::to_string(plot.town)) << ",\"x\":" << Number(plot.x)
            << ",\"y\":" << Number(plot.y) << ",\"chunk_x\":" << ChunkAt(plot.x)
            << ",\"chunk_y\":" << ChunkAt(plot.y) << ",\"phase_code\":" << static_cast<int>(plot.phase)
            << ",\"phase\":" << Quote(std::wstring(CropName(plot.phase)))
            << ",\"growth\":" << Number(plot.growth) << ",\"care\":" << Number(plot.care)
            << ",\"stored_food\":" << plot.storedFood << ",\"capacity\":" << FarmPlot::Capacity
            << ",\"harvests\":" << plot.harvests << "}";
    }
    out << "],\"houses\":[";
    for (size_t i = 0; i < m_Houses.size(); ++i)
    {
        const auto& house = m_Houses[i];
        out << (i ? "," : "") << "{\"id\":" << Quote(std::to_string(i))
            << ",\"home_village_id\":" << Quote(std::to_string(house.town))
            << ",\"owner_id\":" << Quote(house.owner ? std::to_string(house.owner) : "")
            << ",\"reserved_for_id\":" << Quote(house.reservedFor ? std::to_string(house.reservedFor) : "")
            << ",\"x\":" << Number(house.x) << ",\"y\":" << Number(house.y) << ",\"width\":" << house.width
            << ",\"depth\":" << house.depth << ",\"facing\":" << house.facing << ",\"style\":" << house.style
            << ",\"shared_walls\":" << house.sharedWalls << ",\"door_x\":" << Number(house.doorX)
            << ",\"door_y\":" << Number(house.doorY) << "}";
    }
    out << "],\"village_paths\":[";
    std::map<std::pair<int, Coord>, std::vector<Coord>> pathRows;
    for (const auto& path : m_VillagePaths)
    {
        pathRows[{path.second, path.first.second}].push_back(path.first.first);
    }
    bool firstPath = true;
    for (auto& row : pathRows)
    {
        auto& columns = row.second;
        std::sort(columns.begin(), columns.end());
        for (size_t i = 0; i < columns.size();)
        {
            const Coord begin = columns[i];
            Coord end = begin;
            while (++i < columns.size() && columns[i] == end + 1)
            {
                end = columns[i];
            }
            out << (firstPath ? "" : ",") << "{\"home_village_id\":" << Quote(std::to_string(row.first.first))
                << ",\"x1\":" << begin + .5 << ",\"y1\":" << row.first.second + .5 << ",\"x2\":" << end + .5
                << ",\"y2\":" << row.first.second + .5 << ",\"width\":1}";
            firstPath = false;
        }
    }
    out << "],\"roads\":[";
    for (size_t i = 0; i < m_Roads.size(); ++i)
    {
        out << (i ? "," : "") << "{\"from_village_id\":" << Quote(std::to_string(m_Roads[i].first))
            << ",\"to_village_id\":" << Quote(std::to_string(m_Roads[i].second)) << "}";
    }
    out << "],\"letters\":[";
    for (size_t i = 0; i < m_Messages.size(); ++i)
    {
        const auto& letter = m_Messages[i];
        const auto* carrier = !letter.delivered ? Npc(letter.carrier) : nullptr;
        out << (i ? "," : "") << "{\"id\":" << Quote(std::to_string(letter.id))
            << ",\"origin_village_id\":" << Quote(std::to_string(letter.origin))
            << ",\"destination_village_id\":" << Quote(std::to_string(letter.destination))
            << ",\"carrier_id\":" << Quote(letter.carrier ? std::to_string(letter.carrier) : "")
            << ",\"subject_id\":" << Quote(letter.subject ? std::to_string(letter.subject) : "")
            << ",\"kind\":" << letter.kind << ",\"fee\":" << letter.fee
            << ",\"delivered\":" << letter.delivered << ",\"created_seconds\":" << Number(letter.created)
            << ",\"expires_seconds\":" << Number(letter.expires)
            << ",\"x\":" << Number(carrier ? carrier->x : letter.x)
            << ",\"y\":" << Number(carrier ? carrier->y : letter.y) << "}";
    }
    out << "],\"waterways\":[";
    // Geometry covers the seven-town region; water continues procedurally beyond this map extent.
    bool firstWater = true;
    for (int axis = 0; axis < 2; ++axis)
    {
        for (int at = -144; at < 160; at += 4)
        {
            const double a = RiverCenter(axis, at), b = RiverCenter(axis, at + 4);
            out << (firstWater ? "" : ",") << "{\"x1\":" << (axis == 0 ? a : at)
                << ",\"y1\":" << (axis == 0 ? at : a) << ",\"x2\":" << (axis == 0 ? b : at + 4)
                << ",\"y2\":" << (axis == 0 ? at + 4 : b) << ",\"width\":9}";
            firstWater = false;
        }
    }
    out << "],\"bridges\":[";
    bool firstBridge = true;
    for (const auto& road : m_Roads)
    {
        const auto& a = m_Towns[road.first];
        const auto& b = m_Towns[road.second];
        for (Coord y = static_cast<Coord>(std::floor((std::min)(a.y, b.y) - 1.5));
             y <= static_cast<Coord>(std::ceil((std::max)(a.y, b.y) + 1.5)); ++y)
        {
            for (Coord x = static_cast<Coord>(std::floor((std::min)(a.x, b.x) - 1.5));
                 x <= static_cast<Coord>(std::ceil((std::max)(a.x, b.x) + 1.5)); ++x)
            {
                if (RiverAt(x + .5, y + .5) && OnIntertownRoad(x + .5, y + .5))
                {
                    out << (firstBridge ? "" : ",") << "{\"x\":" << x + .5 << ",\"y\":" << y + .5 << "}";
                    firstBridge = false;
                }
            }
        }
    }
    out << "],\"regional_news\":[";
    for (size_t i = 0; i < m_RegionalNews.size(); ++i)
    {
        out << (i ? "," : "") << Quote(m_RegionalNews[i]);
    }
    out << "],\"news\":[";
    for (size_t i = 0; i < m_SocietyNews.size() && i < 12; ++i)
    {
        out << (i ? "," : "") << Quote(m_SocietyNews[i]);
    }
    out << "]}";
    return out.str();
}
