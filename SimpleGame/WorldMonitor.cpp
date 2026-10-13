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
            << ",\"alerts\":" << town.alerts << ",\"food_price\":" << town.Price() << "}";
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
            << ",\"relationship_count\":" << npc.relations.size() << ",\"learning\":["
            << Number(npc.learning[0]) << "," << Number(npc.learning[1]) << "," << Number(npc.learning[2])
            << "],\"personality\":{"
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
            << ",\"boss\":" << enemy.boss << "}";
    }
    out << "],\"resources\":[";
    for (size_t i = 0; i < m_Sites.size(); ++i)
    {
        const auto& site = m_Sites[i];
        out << (i ? "," : "") << "{\"id\":" << Quote(std::to_string(i)) << ",\"name\":" << Quote(site.name)
            << ",\"kind\":" << site.kind << ",\"x\":" << Number(site.x) << ",\"y\":" << Number(site.y)
            << ",\"stock\":" << Number(site.stock) << ",\"capacity\":" << Number(site.capacity) << "}";
    }
    out << "],\"news\":[";
    for (size_t i = 0; i < m_SocietyNews.size() && i < 12; ++i)
    {
        out << (i ? "," : "") << Quote(m_SocietyNews[i]);
    }
    out << "]}";
    return out.str();
}
