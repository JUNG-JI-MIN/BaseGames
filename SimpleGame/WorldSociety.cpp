#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <cmath>
#include <chrono>
#include <queue>
#include <sstream>
#include <windows.h>

namespace
{
std::string Utf8(const std::wstring& value)
{
    const int size = WideCharToMultiByte(
        CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
    std::string result(size, '\0');
    WideCharToMultiByte(
        CP_UTF8, 0, value.data(), static_cast<int>(value.size()), result.data(), size, nullptr, nullptr);
    return result;
}
}

const wchar_t* World::JobName(Profession job)
{
    static const wchar_t* names[] = {L"농부", L"상인", L"경비병", L"사냥꾼", L"학자", L"도적"};
    return names[static_cast<int>(job)];
}

const wchar_t* World::GoalName(NpcGoal goal)
{
    static const wchar_t* names[] = {L"휴식·치료",
                                     L"경작",
                                     L"사냥",
                                     L"거래·운송",
                                     L"연구",
                                     L"순찰",
                                     L"전투·약탈",
                                     L"도주",
                                     L"피해 신고",
                                     L"약속 이행",
                                     L"생산지 매입",
                                     L"시장 납품",
                                     L"주민 교육",
                                     L"주택 보수",
                                     L"전리품 손질·판매 대기",
                                     L"편지·의뢰 운송",
                                     L"다른 마을로 이주",
                                     L"마을 간 교역·원조·원정"};
    return names[static_cast<int>(goal)];
}

SocietyNpc* World::Npc(int id)
{
    for (auto& npc : m_Npcs)
    {
        if (npc.id == id)
        {
            return &npc;
        }
    }
    return nullptr;
}

const SocietyNpc* World::Npc(int id) const
{
    for (const auto& npc : m_Npcs)
    {
        if (npc.id == id)
        {
            return &npc;
        }
    }
    return nullptr;
}

int World::TownAt(double x, double y) const
{
    if (!m_SocietyReady)
    {
        return -1;
    }
    for (int i = 0; i < TownCount; ++i)
    {
        if (std::abs(x - m_Towns[i].x) <= TownRadius && std::abs(y - m_Towns[i].y) <= TownRadius)
        {
            return i;
        }
    }
    return -1;
}

void World::SocietyEvent(const std::string& kind,
                         int actor,
                         int target,
                         const std::wstring& message,
                         double x,
                         double y,
                         bool publicNews)
{
    PerformanceLog::Get().Event("society/" + kind,
                                "sim=" + std::to_string(m_SocietyTime) + " actor=" + std::to_string(actor) +
                                    " target=" + std::to_string(target) + " x=" + std::to_string(x) +
                                    " y=" + std::to_string(y) + " text=" + Utf8(message));
    if (kind == "regional_trade" || kind == "regional_relief" || kind == "regional_raid" ||
        kind == "trade_embargo")
    {
        m_RegionalNews.push_front(message);
        if (m_RegionalNews.size() > 8)
        {
            m_RegionalNews.pop_back();
        }
    }
    const bool witnessed =
        !m_Defeated && std::hypot(x - m_PlayerX, y - m_PlayerY) < 8 && ClearShot(m_PlayerX, m_PlayerY, x, y);
    if (publicNews || witnessed || actor == m_PlayerPersonId || target == m_PlayerPersonId)
    {
        m_SocietyNews.push_front((publicNews ? L"[마을 소식] " : L"[현장] ") + message);
        if (m_SocietyNews.size() > 40)
        {
            m_SocietyNews.pop_back();
        }
    }
}

void World::InitializeSociety()
{
    if (m_SocietyReady)
    {
        return;
    }
    m_SocietyReady = true;
    InitializeSettlements();
    constexpr int npcsPerTown = 50;
    const wchar_t* names[][15] = {{L"에다",
                                   L"마라",
                                   L"오르덴",
                                   L"렌",
                                   L"세인",
                                   L"브란",
                                   L"오웬",
                                   L"리아",
                                   L"가렌",
                                   L"로안",
                                   L"미라",
                                   L"바르",
                                   L"에린",
                                   L"테오",
                                   L"로웰"},
                                  {L"나린",
                                   L"유안",
                                   L"토르",
                                   L"이솔",
                                   L"하린",
                                   L"드렌",
                                   L"다린",
                                   L"루카",
                                   L"베른",
                                   L"아렌",
                                   L"노아",
                                   L"케른",
                                   L"소린",
                                   L"레아",
                                   L"레온"}};
    for (int i = 0; i < static_cast<int>(m_Towns.size()) * npcsPerTown; ++i)
    {
        const int townIndex = i / npcsPerTown;
        const int localIndex = i % npcsPerTown;
        SocietyNpc npc;
        npc.id = m_NextPersonId++;
        npc.name = names[townIndex % 2][localIndex % 15];
        if (townIndex >= 2 || localIndex >= 15)
        {
            npc.name += L" " + std::to_wstring(townIndex + 1) + L"-" + std::to_wstring(localIndex + 1);
        }
        npc.profession = localIndex < 15 ? static_cast<Profession>(localIndex % 6)
                                         : static_cast<Profession>((localIndex - 15) % 5);
        if (townIndex == 4 && localIndex >= 44)
        {
            npc.profession = Profession::Bandit;
        }
        npc.home = npc.destinationTown = townIndex;
        npc.appearanceTown = townIndex;
        npc.patrolCursor = localIndex / 6;
        npc.supplierCursor = localIndex / 6;
        npc.migrationIn = 45 + npc.id % 90;
        // Spread residents across a clear area away from the central campfire and corner houses.
        npc.x = m_Towns[npc.home].x - 2.4 + (localIndex % 5) * 1.2;
        npc.y = m_Towns[npc.home].y + 1.5 + (localIndex / 5) * 1.2;
        npc.essential =
            townIndex == 0 && (localIndex == 0 || localIndex == 1 || localIndex == 2 || localIndex == 4);
        const auto random = Hash(i, 994);
        npc.personality.curiosity = .25f + (random % 60) / 100.f;
        npc.personality.caution = .25f + ((random >> 8) % 60) / 100.f;
        const auto routine = Hash(npc.id, 1731);
        npc.hunger = 10.f + static_cast<float>(routine % 35);
        npc.fatigue = 5.f + static_cast<float>((routine >> 8) % 81);
        npc.food = 2 + static_cast<int>((routine >> 16) % 4);
        npc.patrolCursor = static_cast<unsigned int>((routine >> 24) % 31);
        npc.supplierCursor = static_cast<unsigned int>((routine >> 32) % 31);
        npc.decisionIn = .2f + static_cast<float>((routine >> 40) % 65) * .1f;
        npc.actionIn = static_cast<float>((routine >> 48) % 40) * .1f;
        if (npc.profession == Profession::Merchant)
        {
            npc.gold = 48;
            npc.food = 2 + static_cast<int>((routine >> 16) % 6);
            npc.personality.greed = .8f;
        }
        if (npc.profession == Profession::Farmer)
        {
            npc.personality.empathy = .8f;
        }
        if (npc.profession == Profession::Guard)
        {
            npc.strength = 14;
            npc.personality.loyalty = .95f;
            npc.personality.aggression = .8f;
            npc.personality.caution = .3f;
            npc.personality.empathy = .75f;
        }
        if (npc.profession == Profession::Scholar)
        {
            npc.personality.curiosity = .95f;
            npc.knowledgeCargo = static_cast<int>((routine >> 16) % 4);
        }
        if (npc.profession == Profession::Bandit)
        {
            const auto camp = NpcRestPosition(npc);
            npc.x = camp.first;
            npc.y = camp.second;
            npc.strength = 24;
            npc.agility = 16;
            npc.maxHealth = npc.HealthCapacity();
            npc.health = npc.maxHealth;
            npc.gold = 5;
            npc.personality = {.85f, .1f, .95f, .5f, .15f, .25f};
            npc.morality = -65;
        }
        const int variation = static_cast<int>((random >> 16) % 71) - 35;
        npc.morality = (std::clamp)(static_cast<int>(m_Towns[npc.home].idealMorality) + variation, -100, 100);
        if (localIndex % 10 == 7)
        {
            npc.morality = static_cast<int>((random >> 24) % 201) - 100;
        }
        npc.personality.aggression = (std::clamp)(.4f - npc.morality * .004f, .1f, .9f);
        npc.personality.empathy = (std::clamp)(.5f + npc.morality * .004f, .1f, .9f);
        npc.strength += m_Towns[npc.home].specialty == 0 ? 5.f : 0.f;
        npc.intelligence += m_Towns[npc.home].specialty == 1 ? 7.f : 0.f;
        npc.agility += m_Towns[npc.home].specialty == 2 ? 7.f : 0.f;
        npc.maxHealth = npc.HealthCapacity();
        npc.health = npc.maxHealth;
        EnsureHome(npc);
        const auto residence = NpcRestPosition(npc);
        npc.x = residence.first;
        npc.y = residence.second;
        npc.destinationX = npc.x;
        npc.destinationY = npc.y;
        m_Npcs.push_back(npc);
    }
    for (auto& npc : m_Npcs)
    {
        EnsureFarm(npc);
    }
    UpdateTownPolitics(0);
    PerformanceLog::Get().Event("world/geography",
        "chunk_size=20 terrain=organic-woodlands-v2 towns=7 town_spacing=96 rivers=2 river_width=9 boundary_radius=18 gate_width=5");
    m_Notice = L"일곱 마을, 주민 350명. E 교류 · V 생활 · 시장 우편함 B 편지 · N 관찰 · Tab 선택.";
    m_NoticeSeconds = 14;
    SocietyEvent("start",
                 0,
                 0,
                 L"일곱 마을의 하루가 시작되었다. 마을 사이의 소식은 편지와 상인이 운반한다.",
                 4.5,
                 3.5,
                 true);
}

void World::Remember(SocietyNpc& npc, NpcMemory memory)
{
    npc.memories.push_front(std::move(memory));
    if (npc.memories.size() > 32)
    {
        npc.memories.pop_back();
    }
}

void World::Crime(int offender, SocietyNpc& victim)
{
    victim.reported = false;
    victim.threat = offender;
    victim.threatTime = 18;
    victim.relations[offender].grievance += 15;
    victim.relations[offender].fear += 10;
    victim.relations[offender].trust -= 20;
    for (auto& witness : m_Npcs)
    {
        if (!witness.alive || witness.id == offender)
        {
            continue;
        }
        if (witness.id == victim.id || (std::hypot(witness.x - victim.x, witness.y - victim.y) < 6 &&
                                        ClearShot(witness.x, witness.y, victim.x, victim.y)))
        {
            Remember(witness,
                     {m_SocietyTime,
                      offender,
                      KnowledgeSource::Witness,
                      1,
                      victim.x,
                      victim.y,
                      true,
                      L"가해자 식별: #" + std::to_wstring(offender)});
            if (witness.profession == Profession::Guard)
            {
                witness.decisionIn = 0;
            }
            else
            {
                witness.reported = false;
            }
        }
    }
    SocietyEvent("crime",
                 offender,
                 victim.id,
                 victim.name + L"이(가) 공격받았다. 목격자만 범인을 안다.",
                 victim.x,
                 victim.y);
}

std::pair<double, double> World::NpcRestPosition(const SocietyNpc& npc) const
{
    const auto& home = m_Towns[npc.home];
    if (npc.profession == Profession::Bandit && !npc.retired)
    {
        // The road outside the settlement stays clear of houses and guard patrol destinations.
        if (npc.house >= 0)
        {
            const auto& house = m_Houses[npc.house];
            return {house.doorX, house.doorY};
        }
        return {home.x + 17, home.y + ((npc.id / 6) % 2) * 1.2};
    }

    if (npc.house >= 0)
    {
        const auto& house = m_Houses[npc.house];
        return {house.doorX, house.doorY};
    }
    return {home.x, home.y + 1.5};
}

void World::DecideNpc(SocietyNpc& npc)
{
    if (npc.retired)
    {
        const auto residence = NpcRestPosition(npc);
        if (npc.goal != NpcGoal::Rest || npc.target != 0 ||
            std::hypot(npc.destinationX - residence.first, npc.destinationY - residence.second) > .1)
        {
            npc.route.clear();
            npc.pathIn = 0;
        }
        npc.goal = NpcGoal::Rest;
        npc.target = 0;
        npc.destinationX = residence.first;
        npc.destinationY = residence.second;
        npc.decisionIn = 15;
        return;
    }
    NpcGoal chosen = NpcGoal::Rest;
    double goalX = m_Towns[npc.home].x, goalY = m_Towns[npc.home].y;
    int target = 0;
    float best = -1000;
    auto offer = [&](NpcGoal goal, float score, double x, double y, int person = 0)
    {
        if (goal == npc.blockedGoal && npc.blockedUntil > 0)
        {
            return;
        }
        const bool routine = goal == NpcGoal::Rest || goal == NpcGoal::Farm || goal == NpcGoal::Hunt ||
                             goal == NpcGoal::Study || goal == NpcGoal::Patrol || goal == NpcGoal::Procure;
        if (routine && score < 100)
        {
            // Stable preferences and slowly changing interests keep decisions coherent between updates.
            const auto preference = Hash(npc.id, 211 + static_cast<int>(goal));
            const auto interest =
                Hash(npc.id, 317 + static_cast<int>(goal) * 97 + static_cast<Coord>(m_SocietyTime / 30));
            score += static_cast<float>(preference % 17) - 8.f;
            score += static_cast<float>(interest % 7) - 3.f;
            const double travel = std::hypot(x - npc.x, y - npc.y) / (1.2 + npc.agility * .025);
            score -= static_cast<float>((std::min)(12.0, travel * (.2 + npc.personality.caution * .2)));
            int crowd = 0;
            for (const auto& other : m_Npcs)
            {
                if (other.alive && other.id != npc.id && std::hypot(other.x - x, other.y - y) < 2 &&
                    std::hypot(other.x - npc.x, other.y - npc.y) < 8 &&
                    ClearShot(npc.x, npc.y, other.x, other.y))
                {
                    ++crowd;
                }
            }
            score -= (std::min)(8, crowd * 2);
        }
        if (goal == npc.goal && npc.goalAge < 8)
        {
            score += 12;
        }
        if (score > best)
        {
            chosen = goal;
            best = score;
            goalX = x;
            goalY = y;
            target = person;
        }
    };
    const auto& home = m_Towns[npc.home];
    const auto rest = NpcRestPosition(npc);
    const bool canUseTownRelief = npc.profession != Profession::Bandit || npc.retired;
    const float restPriority = npc.food == 0 && (!canUseTownRelief || home.food == 0)
                                   ? -20.f
                                   : 10 + npc.fatigue * .6f +
                                         (npc.health <= npc.maxHealth * .5f ? 95.f : 0.f) +
                                         (npc.fatigue >= 85 ? 60.f : 0.f);
    offer(NpcGoal::Rest, restPriority, rest.first, rest.second);
    const int farm = ActivitySite(npc, 0);
    const auto& hunting = m_Sites[ActivitySite(npc, 1)];
    const auto& ruins = m_Sites[ActivitySite(npc, 2)];
    float farmPriority = (npc.profession == Profession::Farmer ? 58.f : 5.f) + (npc.food < 2 ? 60.f : 0.f) +
                         (npc.food == 0 && npc.hunger > 60 ? 60.f : 0.f) - npc.food * 2.f;
    if (npc.farm >= 0)
    {
        const auto& plot = m_Farms[npc.farm];
        if (plot.phase == CropPhase::Ripe)
        {
            farmPriority += 25;
        }
        else if (plot.phase == CropPhase::Sown || plot.phase == CropPhase::Growing)
        {
            farmPriority -= plot.care * 35;
        }
    }
    else if (m_Sites[farm].stock < 1)
    {
        farmPriority -= 80;
    }
    offer(NpcGoal::Farm,
          farmPriority,
          npc.farm >= 0 ? m_Farms[npc.farm].x : m_Sites[farm].x,
          npc.farm >= 0 ? m_Farms[npc.farm].y : m_Sites[farm].y);
    offer(NpcGoal::Hunt,
          (npc.profession == Profession::Hunter || npc.profession == Profession::Bandit ? 58.f : 10.f) +
              npc.personality.aggression * 10 - npc.fatigue * .3f - (hunting.stock < 1 ? 80.f : 0.f),
          hunting.x,
          hunting.y);
    offer(NpcGoal::Study,
          (npc.profession == Profession::Scholar ? 55.f : 0.f) + npc.personality.curiosity * 20 -
              (ruins.stock < 1 ? 80.f : 0.f),
          ruins.x,
          ruins.y);
    const auto market = Workplace(npc.home, Profession::Merchant);
    if (npc.profession != Profession::Merchant && npc.profession != Profession::Hunter)
    {
        offer(NpcGoal::Trade, npc.food > 5 || npc.goods > 0 ? 72.f : 0.f, market.first, market.second);
    }
    OfferVillageGoals(npc, offer);
    OfferRegionalGoals(npc, offer);
    if (!npc.reported && npc.threat == 0)
    {
        offer(NpcGoal::Report, 90, home.x, home.y);
    }
    if (npc.promiseTarget && npc.food > 0)
    {
        if (const auto* recipient = Npc(npc.promiseTarget))
        {
            if (recipient->alive)
            {
                const bool atWork = static_cast<int>(npc.goalAge / 12) % 2 == 0;
                const double workX = recipient->farm >= 0 ? m_Farms[recipient->farm].x
                                                          : m_Sites[ActivitySite(*recipient, 0)].x;
                const double workY = recipient->farm >= 0 ? m_Farms[recipient->farm].y
                                                          : m_Sites[ActivitySite(*recipient, 0)].y;
                const bool seen = std::hypot(recipient->x - npc.x, recipient->y - npc.y) < 8 &&
                                  ClearShot(npc.x, npc.y, recipient->x, recipient->y);
                offer(NpcGoal::Deliver,
                      80 + npc.personality.loyalty * 20,
                      seen ? recipient->x : (atWork ? workX : m_Towns[recipient->home].x),
                      seen ? recipient->y : (atWork ? workY : m_Towns[recipient->home].y),
                      recipient->id);
            }
            else
            {
                SocietyEvent("promise_unavailable",
                             npc.id,
                             recipient->id,
                             npc.name + L"의 전달 대상이 사망해 약속을 기록으로 남겼다.",
                             npc.x,
                             npc.y);
                npc.promiseTarget = 0;
            }
        }
    }
    bool guarded = false;
    int visibleAttackers = 0;
    for (const auto& other : m_Npcs)
    {
        if (!other.alive || other.id == npc.id || std::hypot(other.x - npc.x, other.y - npc.y) >= 6 ||
            !ClearShot(npc.x, npc.y, other.x, other.y))
        {
            continue;
        }
        if (other.profession == Profession::Guard)
        {
            guarded = true;
        }
        if (other.goal == NpcGoal::Raid && other.target == npc.id)
        {
            ++visibleAttackers;
        }
    }
    for (const auto& other : m_Npcs)
    {
        if (!other.alive || other.id == npc.id || std::hypot(other.x - npc.x, other.y - npc.y) > 7 ||
            !ClearShot(npc.x, npc.y, other.x, other.y))
        {
            continue;
        }
        bool knownCrime = false;
        for (const auto& memory : npc.memories)
        {
            if (memory.crime && memory.subject == other.id && memory.source != KnowledgeSource::Inherited &&
                memory.confidence >= .8f && m_SocietyTime - memory.time < 600)
            {
                knownCrime = true;
            }
        }
        if (npc.profession == Profession::Guard && knownCrime)
        {
            offer(NpcGoal::Raid, 105, other.x, other.y, other.id);
        }
        if (!guarded && npc.morality < -25 && npc.personality.greed > .6f && other.gold > 5 &&
            other.profession != Profession::Guard && other.health < npc.health * 1.2f)
        {
            offer(NpcGoal::Raid,
                  55 + npc.personality.greed * 35 + npc.personality.aggression * 10 -
                      npc.personality.caution * 10,
                  other.x,
                  other.y,
                  other.id);
        }
    }
    const bool seesPlayer = !m_Defeated && std::hypot(m_PlayerX - npc.x, m_PlayerY - npc.y) < 7 &&
                            ClearShot(npc.x, npc.y, m_PlayerX, m_PlayerY);
    if (seesPlayer)
    {
        for (const auto& memory : npc.memories)
        {
            if (npc.profession == Profession::Guard && memory.subject == m_PlayerPersonId && memory.crime &&
                memory.source != KnowledgeSource::Inherited && memory.confidence >= .8f &&
                m_SocietyTime - memory.time < 600)
            {
                offer(NpcGoal::Raid, 105, m_PlayerX, m_PlayerY, m_PlayerPersonId);
            }
        }
        if (!guarded && npc.morality < -25 && m_Player.gold > 5 && m_Player.health < npc.health * 1.2f)
        {
            offer(NpcGoal::Raid, 92, m_PlayerX, m_PlayerY, m_PlayerPersonId);
        }
    }
    if (npc.wildlifeThreatUntil > m_SocietyTime && !npc.CanFightWildlife())
    {
        offer(NpcGoal::Flee, 175, rest.first, rest.second);
    }
    if (npc.threatTime > 0)
    {
        offer(NpcGoal::Flee, 120 + npc.personality.caution * 20, rest.first, rest.second);
        const auto* threat = Npc(npc.threat);
        const bool canFight =
            npc.health > npc.maxHealth * .55f && npc.personality.aggression > npc.personality.caution;
        if (canFight && threat && threat->alive && std::hypot(threat->x - npc.x, threat->y - npc.y) < 7 &&
            ClearShot(npc.x, npc.y, threat->x, threat->y))
        {
            offer(NpcGoal::Raid, 145, threat->x, threat->y, threat->id);
        }
        if (canFight && npc.threat == m_PlayerPersonId && seesPlayer)
        {
            offer(NpcGoal::Raid, 145, m_PlayerX, m_PlayerY, m_PlayerPersonId);
        }
    }
    if (npc.profession == Profession::Bandit)
    {
        if (seesPlayer && npc.threat == m_PlayerPersonId && npc.threatTime > 0 &&
            std::hypot(m_PlayerX - npc.x, m_PlayerY - npc.y) < 6)
        {
            ++visibleAttackers;
        }
        const bool badlyHurt =
            npc.health < npc.maxHealth * .35f && (npc.threatTime > 0 || npc.goal == NpcGoal::Raid);
        if (visibleAttackers >= 2 || badlyHurt)
        {
            if (npc.retreatTime <= 0)
            {
                SocietyEvent("retreat",
                             npc.id,
                             0,
                             npc.name + L"이(가) 전투를 중단하고 외곽으로 철수한다. 확인한 공격자 " +
                                 std::to_wstring(visibleAttackers) + L"명.",
                             npc.x,
                             npc.y);
            }
            npc.retreatTime = 8;
        }
        if (npc.retreatTime > 0)
        {
            // A short commitment to escape prevents retaliation from cancelling every retreat.
            offer(NpcGoal::Flee, 210, rest.first, rest.second);
        }
    }
    if (chosen == NpcGoal::Farm || chosen == NpcGoal::Hunt || chosen == NpcGoal::Study ||
        chosen == NpcGoal::Procure || chosen == NpcGoal::Supply || chosen == NpcGoal::Process ||
        chosen == NpcGoal::Teach || chosen == NpcGoal::Trade)
    {
        const int first = static_cast<int>(Hash(npc.id, 641 + static_cast<int>(chosen)) % 8);
        for (int i = 0; i < 8; ++i)
        {
            const double angle = ((first + i) % 8) * .785398163;
            const double x = goalX + std::cos(angle) * .65;
            const double y = goalY + std::sin(angle) * .65;
            if (CanStand(x, y) && ClearShot(goalX, goalY, x, y))
            {
                goalX = x;
                goalY = y;
                break;
            }
        }
    }
    if (chosen != npc.goal || target != npc.target)
    {
        SocietyEvent("goal", npc.id, target, npc.name + L": " + GoalName(chosen), npc.x, npc.y);
        npc.goalAge = 0;
        npc.workUntil = 0;
        npc.attackVictim = 0;
        npc.supplierWait = 0;
        npc.route.clear();
        npc.pathIn = 0;
        npc.emotion = chosen == NpcGoal::Flee ? L"위험에서 벗어나고 싶은 두려움"
                                              : (chosen == NpcGoal::Raid ? L"대상을 향한 긴장" : npc.emotion);
    }
    if (std::hypot(goalX - npc.destinationX, goalY - npc.destinationY) > .75)
    {
        npc.route.clear();
        npc.pathIn = 0;
    }
    npc.goal = chosen;
    if (chosen == NpcGoal::Trade || chosen == NpcGoal::Supply)
    {
        npc.destinationTown =
            chosen == NpcGoal::Supply && npc.assignmentTown >= 0 ? npc.assignmentTown : npc.home;
    }
    npc.target = target;
    npc.destinationX = goalX;
    npc.destinationY = goalY;
    npc.decisionIn = 2.5f + static_cast<float>(Hash(npc.id, static_cast<Coord>(m_SocietyTime)) % 25) * .1f;
}

bool World::MoveNpc(SocietyNpc& npc, float seconds)
{
    const double startX = npc.x, startY = npc.y;
    if (std::hypot(npc.destinationX - npc.x, npc.destinationY - npc.y) < .45)
    {
        return true;
    }
    npc.pathIn -= seconds;
    if (npc.pathIn <= 0 && (npc.route.empty() || npc.waypoint >= npc.route.size()))
    {
        npc.pathIn = 2;
        npc.route.clear();
        npc.waypoint = 0;
        if (BuildNpcRoute(npc))
        {
            npc.failures = 0;
        }
        else
        {
            ++npc.failures;
            SocietyEvent(
                "path_failure", npc.id, npc.target, npc.name + L"이(가) 길을 다시 찾는다.", npc.x, npc.y);
            if (npc.failures >= 3)
            {
                npc.blockedGoal = npc.goal;
                npc.blockedUntil = 20;
                npc.goal = NpcGoal::Rest;
                const auto rest = NpcRestPosition(npc);
                npc.destinationX = rest.first;
                npc.destinationY = rest.second;
                npc.decisionIn = 12;
                npc.failures = 0;
            }
        }
    }
    double budget = seconds * (1.2 + npc.agility * .025) * (npc.goal == NpcGoal::Flee ? 1.3 : 1);
    while (budget > .001 && npc.waypoint < npc.route.size())
    {
        const auto point = npc.route[npc.waypoint];
        const double dx = point.first - npc.x, dy = point.second - npc.y, distance = std::hypot(dx, dy);
        if (distance < .06)
        {
            ++npc.waypoint;
            continue;
        }
        const double step = (std::min)({budget, distance, .1});
        const double x = npc.x + dx / distance * step, y = npc.y + dy / distance * step;
        if (!CanStand(x, y))
        {
            npc.route.clear();
            npc.pathIn = 2;
            npc.blockedGoal = npc.goal;
            npc.blockedUntil = 20;
            npc.decisionIn = 0;
            SocietyEvent("path_collision",
                         npc.id,
                         npc.target,
                         npc.name + L"이(가) 막힌 경로 대신 다른 목표를 찾는다.",
                         npc.x,
                         npc.y);
            break;
        }
        npc.x = x;
        npc.y = y;
        budget -= step;
    }
    const double dx = npc.x - startX, dy = npc.y - startY;
    npc.animationMoving = std::hypot(dx, dy) > 1.e-5;
    if (npc.animationMoving)
    {
        npc.workUntil = 0;
        npc.animationFacing = static_cast<float>(std::round(std::atan2(dx, -dy) / .785398163) * .785398163);
    }
    return std::hypot(npc.destinationX - npc.x, npc.destinationY - npc.y) < .45;
}

void World::NpcDied(SocietyNpc& npc, int killer)
{
    if (!npc.alive)
    {
        return;
    }
    ReleaseMigration(npc);
    // Cargo is physical property: a carrier's death transfers it with the other possessions.
    npc.food += npc.regionalFood;
    npc.regionalFood = 0;
    npc.regionalIntent = RegionalIntent::None;
    npc.regionalTown = -1;
    npc.regionalImport = false;
    if (npc.house >= 0)
    {
        m_Houses[npc.house].owner = 0;
        npc.house = -1;
    }
    for (auto& message : m_Messages)
    {
        if (!message.delivered && message.carrier == npc.id)
        {
            message.carrier = 0;
            message.x = npc.x;
            message.y = npc.y;
            SocietyEvent("letter_dropped",
                         npc.id,
                         message.subject,
                         L"운반자가 쓰러져 우편물이 현장에 남았다.",
                         npc.x,
                         npc.y);
        }
    }
    if (killer == m_PlayerPersonId)
    {
        m_Player.gold += npc.gold;
        m_Player.food += npc.food;
        m_Player.goods += npc.goods;
        m_Player.wood += npc.wood;
        m_Player.stone += npc.stone;
        m_Player.growth[0].Add(2);
    }
    else if (auto* winner = Npc(killer))
    {
        winner->gold += npc.gold;
        winner->food += npc.food;
        winner->goods += npc.goods;
        winner->wood += npc.wood;
        winner->stone += npc.stone;
    }
    npc.gold = npc.food = npc.goods = npc.wood = npc.stone = 0;
    npc.unprocessedGoods = 0;
    npc.hasHuntLoot = false;
    npc.wildlifeThreat = 0;
    npc.wildlifeThreatUntil = npc.attackAt = npc.attackUntil = 0;
    npc.returningToMarket = false;
    npc.health = 0;
    npc.alive = false;
    npc.route.clear();
    npc.recovery = npc.essential ? 60.f : 0.f;
    std::wstring outcome;
    if (npc.essential)
    {
        outcome = L"이(가) 쓰러졌다. 치료소에서 회복할 예정이다.";
    }
    else
    {
        outcome = killer ? L"이(가) 사망했다. 소지품이 승자에게 이전되었다." : L"이(가) 사망했다.";
    }
    SocietyEvent("defeat", killer, npc.id, npc.name + outcome, npc.x, npc.y);
}

void World::MarkNpcWork(SocietyNpc& npc)
{
    npc.workGoal = npc.goal;
    npc.workUntil = m_SocietyTime + 4.5;
}

void World::StepNpc(SocietyNpc& npc, float seconds)
{
    npc.animationMoving = false;
    if (!npc.alive)
    {
        if (npc.recovery > 0)
        {
            npc.recovery -= seconds;
            if (npc.recovery <= 0)
            {
                npc.alive = true;
                EnsureHome(npc);
                npc.health = npc.maxHealth * .5f;
                const auto residence = NpcRestPosition(npc);
                npc.x = residence.first;
                npc.y = residence.second;
                npc.decisionIn = 0;
                SocietyEvent("recovery",
                             npc.id,
                             0,
                             npc.name + L"이(가) 치료소에서 돌아왔다. 빼앗긴 자산은 돌아오지 않았다.",
                             npc.x,
                             npc.y,
                             true);
            }
        }
        return;
    }
    npc.goalAge += seconds;
    npc.decisionIn -= seconds;
    npc.actionIn -= seconds;
    npc.hitFlash = (std::max)(0.f, npc.hitFlash - seconds);
    npc.blockedUntil = (std::max)(0.f, npc.blockedUntil - seconds);
    npc.conversation = (std::max)(0.f, npc.conversation - seconds);
    npc.threatTime = (std::max)(0.f, npc.threatTime - seconds);
    npc.retreatTime = (std::max)(0.f, npc.retreatTime - seconds);
    if (npc.threatTime == 0)
    {
        npc.threat = 0;
    }
    npc.hunger = (std::min)(100.f, npc.hunger + seconds * .5f);
    npc.fatigue = (std::min)(100.f, npc.fatigue + seconds * .22f);
    npc.maxHealth = npc.HealthCapacity();
    if (npc.hunger > 45 && npc.food > 0)
    {
        --npc.food;
        npc.hunger -= 35;
        npc.health = (std::min)(npc.maxHealth, npc.health + 10);
    }
    if (npc.hunger > 90)
    {
        npc.health = (std::max)(1.f, npc.health - seconds * .25f);
    }
    if (npc.decisionIn <= 0)
    {
        DecideNpc(npc);
    }
    if (StepNpcWildlife(npc, seconds))
    {
        return;
    }
    if (npc.conversation > 0 && npc.threatTime == 0)
    {
        return;
    }
    // Cooperation is a local action with a real resource cost, not a global rescue.
    if (npc.actionIn <= 0 && npc.threatTime == 0 && npc.food > 3 && npc.goal != NpcGoal::Raid)
    {
        for (auto& other : m_Npcs)
        {
            if (other.id == npc.id || !other.alive || other.food > 0 ||
                (other.health > other.maxHealth * .5f && other.hunger < 45) ||
                std::hypot(other.x - npc.x, other.y - npc.y) > 2 ||
                !ClearShot(npc.x, npc.y, other.x, other.y))
            {
                continue;
            }
            const auto known = npc.relations.find(other.id);
            const bool indebted = known != npc.relations.end() && known->second.obligation > 0;
            if (npc.personality.empathy < .65f && !indebted)
            {
                continue;
            }
            --npc.food;
            ++other.food;
            npc.relations[other.id].obligation = (std::max)(0.f, npc.relations[other.id].obligation - 1);
            other.relations[npc.id].trust += 5;
            other.relations[npc.id].obligation += 1;
            npc.emotion = L"누군가에게 도움이 된 보람";
            npc.morality = (std::min)(100, npc.morality + 1);
            npc.actionIn = 5;
            Remember(other,
                     {m_SocietyTime,
                      npc.id,
                      KnowledgeSource::Witness,
                      1,
                      npc.x,
                      npc.y,
                      false,
                      npc.name + L"에게 식량을 도움받았다."});
            SocietyEvent("help",
                         npc.id,
                         other.id,
                         npc.name + L"이(가) " + other.name + L"에게 식량을 나누었다.",
                         npc.x,
                         npc.y);
            return;
        }
    }
    if (npc.goal == NpcGoal::Raid && npc.target)
    {
        auto* victim = Npc(npc.target);
        const bool player = npc.target == m_PlayerPersonId && !m_Defeated;
        const bool alive = player || (victim && victim->alive);
        const double x = player ? m_PlayerX : (victim ? victim->x : npc.x);
        const double y = player ? m_PlayerY : (victim ? victim->y : npc.y);
        const double distance = std::hypot(x - npc.x, y - npc.y);
        if (!alive || distance > 8)
        {
            npc.target = 0;
            npc.decisionIn = 0;
            return;
        }
        if (ClearShot(npc.x, npc.y, x, y))
        {
            npc.destinationX = x;
            npc.destinationY = y;
            if (npc.pathIn <= 0)
            {
                npc.route.clear();
            }
        }
        if (distance < 1.1 && npc.actionIn <= 0 && m_SocietyTime >= npc.attackAt &&
            ClearShot(npc.x, npc.y, x, y))
        {
            npc.actionIn = npc.AttackCooldown();
            MarkNpcAttack(npc, x, y, false);
            if (player)
            {
                if (npc.profession != Profession::Guard && npc.threat != m_PlayerPersonId &&
                    npc.attackVictim != m_PlayerPersonId)
                {
                    SocietyNpc playerVictim;
                    playerVictim.id = m_PlayerPersonId;
                    playerVictim.name = m_Player.name;
                    playerVictim.x = m_PlayerX;
                    playerVictim.y = m_PlayerY;
                    Crime(npc.id, playerVictim);
                    npc.attackVictim = m_PlayerPersonId;
                    m_PlayerRelations[npc.id].grievance += 10;
                }
                HurtPlayer(5 + npc.strength * .4f);
                if (npc.profession == Profession::Bandit && m_Player.gold > 0)
                {
                    const int stolen = (std::min)(3, m_Player.gold);
                    m_Player.gold -= stolen;
                    npc.gold += stolen;
                    SocietyEvent("rob_player",
                                 npc.id,
                                 m_PlayerPersonId,
                                 npc.name + L"에게 금화를 빼앗겼다.",
                                 npc.x,
                                 npc.y);
                }
            }
            else
            {
                if (npc.profession != Profession::Guard && npc.threat != victim->id &&
                    victim->threat != npc.id)
                {
                    Crime(npc.id, *victim);
                    npc.morality = (std::max)(-100, npc.morality - 3);
                }
                victim->health -= 5 + npc.strength * .4f;
                victim->threat = npc.id;
                victim->threatTime = 18;
                victim->hitFlash = .25f;
                victim->decisionIn = 0;
                if (victim->health <= 0)
                {
                    NpcDied(*victim, npc.id);
                }
                else if (npc.profession != Profession::Guard && victim->health < victim->maxHealth * .4f)
                {
                    const int stolen = (std::min)(12, victim->gold);
                    victim->gold -= stolen;
                    npc.gold += stolen;
                    const bool bandit = npc.profession == Profession::Bandit;
                    npc.goal = bandit ? NpcGoal::Flee : NpcGoal::Rest;
                    npc.retreatTime = bandit ? 8.f : 0.f;
                    npc.decisionIn = bandit ? 0.f : 18.f;
                    npc.target = 0;
                    npc.route.clear();
                    const auto rest = NpcRestPosition(npc);
                    npc.destinationX = rest.first;
                    npc.destinationY = rest.second;
                    SocietyEvent("robbery",
                                 npc.id,
                                 victim->id,
                                 npc.name + L"이(가) " + victim->name + L"에게서 금화를 빼앗았다.",
                                 npc.x,
                                 npc.y);
                }
            }
            return;
        }
    }
    const bool arrived = MoveNpc(npc, seconds);
    if (!arrived || npc.actionIn > 0)
    {
        return;
    }
    npc.actionIn = 5;
    if (ExecuteRegionalActivity(npc) || ExecuteVillageActivity(npc))
    {
        return;
    }
    auto& town = m_Towns[npc.home];
    if (npc.goal == NpcGoal::Rest || npc.goal == NpcGoal::Flee)
    {
        if (npc.food == 0 && town.food > 0 && TownAt(npc.x, npc.y) == npc.home)
        {
            --town.food;
            ++npc.food;
        }
        npc.fatigue = (std::max)(0.f, npc.fatigue - 18);
        if (npc.food > 0)
        {
            --npc.food;
            npc.hunger = (std::max)(0.f, npc.hunger - 20);
            npc.health = (std::min)(npc.maxHealth, npc.health + 18);
        }
        npc.emotion = L"다시 살아갈 여유";
    }
    else if (npc.goal == NpcGoal::Hunt)
    {
        npc.blockedGoal = NpcGoal::Hunt;
        npc.blockedUntil = 8;
        npc.decisionIn = 0;
        npc.emotion = L"사냥감을 찾지 못해 다른 일을 살펴본다";
    }
    else if (npc.goal == NpcGoal::Farm || npc.goal == NpcGoal::Study)
    {
        const int site = ActivitySite(npc, npc.goal == NpcGoal::Farm ? 0 : 2);
        if (m_Sites[site].stock < 1)
        {
            npc.blockedGoal = npc.goal;
            npc.blockedUntil = 12;
            npc.decisionIn = 0;
            npc.actionIn = 5;
            SocietyEvent("resource_empty",
                         npc.id,
                         0,
                         npc.name + L"이(가) 자원 회복 동안 다른 일을 찾는다.",
                         npc.x,
                         npc.y);
            return;
        }
        --m_Sites[site].stock;
        MarkNpcWork(npc);
        npc.fatigue = (std::min)(100.f, npc.fatigue + 5);
        if (npc.goal == NpcGoal::Study)
        {
            npc.knowledgeCargo = (std::min)(6, npc.knowledgeCargo + 1);
            npc.intelligence += .3f * npc.learning[1];
            npc.insight += .5f * npc.learning[1];
            npc.personality.empathy = (std::min)(1.f, npc.personality.empathy + .002f);
        }
        else
        {
            npc.food += 3;
            npc.strength += .2f * npc.learning[0];
            npc.agility += .1f * npc.learning[2];
        }
        npc.emotion = npc.goal == NpcGoal::Study ? L"작은 깨달음의 기쁨" : L"오늘의 양식을 마련한 안도";
        Remember(npc,
                 {m_SocietyTime,
                  0,
                  KnowledgeSource::Witness,
                  1,
                  npc.x,
                  npc.y,
                  false,
                  std::wstring(GoalName(npc.goal)) + L"을(를) 통해 성장했다."});
        SocietyEvent("work",
                     npc.id,
                     0,
                     npc.name + L": " + GoalName(npc.goal) + L"을(를) 마치고 성장했다.",
                     npc.x,
                     npc.y);
    }
    else if (npc.goal == NpcGoal::Trade)
    {
        auto& market = m_Towns[npc.destinationTown];
        const int price = market.Price();
        // Try a local person first; no money or items are created by a transaction.
        bool traded = false;
        for (auto& buyer : m_Npcs)
        {
            if (buyer.id != npc.id && buyer.alive && buyer.food < 2 && buyer.gold >= price && npc.food > 3 &&
                std::hypot(buyer.x - npc.x, buyer.y - npc.y) < 3)
            {
                --npc.food;
                ++buyer.food;
                npc.gold += price;
                buyer.gold -= price;
                npc.relations[buyer.id].trust += 1;
                buyer.relations[npc.id].trust += 2;
                SocietyEvent("trade_pair",
                             npc.id,
                             buyer.id,
                             npc.name + L"와 " + buyer.name + L"이(가) 식량을 거래했다.",
                             npc.x,
                             npc.y);
                traded = true;
                break;
            }
        }
        if (!traded && (npc.food > 3 || npc.goods > 0) && market.treasury >= price)
        {
            if (npc.goods > 0)
            {
                --npc.goods;
                npc.unprocessedGoods = (std::min)(npc.unprocessedGoods, npc.goods);
                ++market.goods;
            }
            else
            {
                --npc.food;
                ++market.food;
            }
            market.treasury -= price;
            npc.gold += price;
            traded = true;
        }
        else if (!traded && npc.food <= 3 && market.food > 0 && npc.gold >= price)
        {
            --market.food;
            ++npc.food;
            npc.gold -= price;
            market.treasury += price;
            traded = true;
        }
        if (traded)
        {
            MarkNpcWork(npc);
            npc.intelligence += .1f * npc.learning[1];
            SocietyEvent("market", npc.id, 0, npc.name + L"이(가) 마을 시장에서 거래했다.", npc.x, npc.y);
        }
        npc.decisionIn = 0;
        if (!traded)
        {
            npc.fatigue += 5;
            npc.goal = NpcGoal::Farm;
            npc.decisionIn = 8;
            npc.destinationX = npc.farm >= 0 ? m_Farms[npc.farm].x : m_Sites[ActivitySite(npc, 0)].x;
            npc.destinationY = npc.farm >= 0 ? m_Farms[npc.farm].y : m_Sites[ActivitySite(npc, 0)].y;
            npc.route.clear();
        }
    }
    else if (npc.goal == NpcGoal::Report)
    {
        for (auto& guard : m_Npcs)
        {
            if (guard.id == npc.id || !guard.alive || guard.profession != Profession::Guard ||
                std::hypot(guard.x - npc.x, guard.y - npc.y) > 7 ||
                !ClearShot(npc.x, npc.y, guard.x, guard.y))
            {
                continue;
            }
            for (const auto& memory : npc.memories)
            {
                if (memory.crime && memory.source == KnowledgeSource::Witness &&
                    m_SocietyTime - memory.time < 180)
                {
                    auto report = memory;
                    report.source = KnowledgeSource::Report;
                    report.confidence = .85f;
                    Remember(guard, report);
                    const int origin = TownAt(npc.x, npc.y);
                    if (origin >= 0)
                    {
                        for (const auto& road : m_Roads)
                        {
                            if (road.first == origin || road.second == origin)
                            {
                                QueueTownMessage(origin,
                                                 road.first == origin ? road.second : road.first,
                                                 1,
                                                 memory.subject,
                                                 npc.id,
                                                 memory.time);
                            }
                        }
                    }
                    guard.decisionIn = 0;
                    npc.reported = true;
                    ++town.alerts;
                    town.alertTime = 90;
                    SocietyEvent("report",
                                 npc.id,
                                 guard.id,
                                 npc.name + L"이(가) 목격한 범죄를 신고했다. 경비가 경계한다.",
                                 npc.x,
                                 npc.y,
                                 true);
                    break;
                }
            }
            if (npc.reported)
            {
                break;
            }
        }
        if (!npc.reported)
        {
            npc.blockedGoal = NpcGoal::Report;
            npc.blockedUntil = 12;
            npc.decisionIn = 0;
        }
    }
    else if (npc.goal == NpcGoal::Deliver)
    {
        if (auto* recipient = Npc(npc.promiseTarget))
        {
            if (recipient->alive && npc.food > 0 &&
                std::hypot(recipient->x - npc.x, recipient->y - npc.y) < 4)
            {
                --npc.food;
                ++recipient->food;
                npc.promiseTarget = 0;
                recipient->relations[npc.id].trust += 8;
                npc.morality = (std::min)(100, npc.morality + 3);
                SocietyEvent("promise",
                             npc.id,
                             recipient->id,
                             npc.name + L"이(가) 물려받은 약속을 이행했다.",
                             npc.x,
                             npc.y,
                             true);
            }
        }
    }
}

void World::UpdateSociety(float seconds)
{
    InitializeSociety();
    if (seconds <= 0)
    {
        return;
    }
    const auto updateStarted = std::chrono::steady_clock::now();
    int fineSteps = 0, coarseSteps = 0;
    m_SocietyTime += seconds;
    UpdateVillageLife(seconds);
    UpdateRegion(seconds);
    m_PlayerAttackIn = (std::max)(0.f, m_PlayerAttackIn - seconds);
    for (auto& site : m_Sites)
    {
        if (site.kind != 1)
        {
            site.stock = (std::min)(site.capacity, site.stock + seconds * (site.kind == 0 ? .25f : .1f));
        }
    }
    for (auto& town : m_Towns)
    {
        town.alertTime = (std::max)(0.f, town.alertTime - seconds);
        if (town.alertTime == 0)
        {
            town.alerts = 0;
        }
    }
    for (auto& npc : m_Npcs)
    {
        const bool isNearPlayer = std::hypot(npc.x - m_PlayerX, npc.y - m_PlayerY) < 18;
        npc.coarseTime += seconds;
        const float step = isNearPlayer ? .1f : 1.f;
        while (npc.coarseTime >= step)
        {
            npc.coarseTime -= step;
            if (isNearPlayer)
            {
                ++fineSteps;
            }
            else
            {
                ++coarseSteps;
            }
            StepNpc(npc, step);
        }
    }
    m_SocietyCpuMs +=
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - updateStarted).count();
    m_SocietyFineSteps += fineSteps;
    m_SocietyCoarseSteps += coarseSteps;
    m_SocietyLogIn -= seconds;
    if (m_SocietyLogIn <= 0)
    {
        m_SocietyLogIn = 5;
        long long gold = m_Player.gold, villageFood = 0, villageGoods = 0;
        for (const auto& town : m_Towns)
        {
            gold += town.treasury;
            villageFood += town.food;
            villageGoods += town.goods;
        }
        for (const auto& message : m_Messages)
        {
            gold += message.fee;
        }
        for (const auto& npc : m_Npcs)
        {
            gold += npc.gold;
            std::ostringstream state;
            state << "sim=" << m_SocietyTime << " id=" << npc.id << " name=" << Utf8(npc.name)
                  << " alive=" << npc.alive << " inherited=" << npc.inherited << " retired=" << npc.retired
                  << " job=" << static_cast<int>(npc.profession) << " goal=" << static_cast<int>(npc.goal)
                  << " x=" << npc.x << " y=" << npc.y << " hp=" << npc.health << " gold=" << npc.gold
                  << " food=" << npc.food << " regional_food=" << npc.regionalFood
                  << " regional_intent=" << static_cast<int>(npc.regionalIntent)
                  << " regional_town=" << npc.regionalTown << " regional_stage=" << npc.regionalStage
                  << " goods=" << npc.goods << " insight=" << npc.insight
                  << " strength=" << npc.strength << " intelligence=" << npc.intelligence
                  << " agility=" << npc.agility << " hunger=" << npc.hunger << " fatigue=" << npc.fatigue
                  << " morality=" << npc.morality << " target=" << npc.target
                  << " promise=" << npc.promiseTarget << " aggression=" << npc.personality.aggression
                  << " empathy=" << npc.personality.empathy << " greed=" << npc.personality.greed
                  << " caution=" << npc.personality.caution << " loyalty=" << npc.personality.loyalty
                  << " curiosity=" << npc.personality.curiosity << " growth=" << npc.learning[0] << "/"
                  << npc.learning[1] << "/" << npc.learning[2] << " memories=" << npc.memories.size()
                  << " relations=" << npc.relations.size() << " emotion=" << Utf8(npc.emotion);
            state << " farm=" << npc.farm << " knowledge_cargo=" << npc.knowledgeCargo
                  << " unprocessed_goods=" << npc.unprocessedGoods
                  << " returning_to_market=" << npc.returningToMarket << " home=" << npc.home
                  << " house=" << npc.house << " migration_to=" << npc.migrationTown
                  << " assignment=" << npc.assignmentTown;
            PerformanceLog::Get().Event("society/state", state.str());
        }
        for (size_t i = 0; i < m_Farms.size(); ++i)
        {
            const auto& plot = m_Farms[i];
            PerformanceLog::Get().Event(
                "society/farm_state",
                "sim=" + std::to_string(m_SocietyTime) + " farm=" + std::to_string(i) +
                    " owner=" + std::to_string(plot.owner) + " town=" + std::to_string(plot.town) +
                    " phase=" + std::to_string(static_cast<int>(plot.phase)) +
                    " growth=" + std::to_string(plot.growth) + " care=" + std::to_string(plot.care) +
                    " stock=" + std::to_string(plot.storedFood) +
                    " harvests=" + std::to_string(plot.harvests));
        }
        for (size_t i = 0; i < m_Towns.size(); ++i)
        {
            const auto& town = m_Towns[i];
            PerformanceLog::Get().Event(
                "society/village_state",
                "sim=" + std::to_string(m_SocietyTime) + " town=" + std::to_string(i) +
                    " food=" + std::to_string(town.food) + " goods=" + std::to_string(town.goods) +
                    " treasury=" + std::to_string(town.treasury) + " knowledge=" +
                    std::to_string(town.knowledge) + " maintenance=" + std::to_string(town.maintenance) +
                    " repairs=" + std::to_string(town.repairCount) + " leader=" +
                    std::to_string(town.leader) + " avg_morality=" + std::to_string(town.averageMorality) +
                    " avg_strength=" + std::to_string(town.averageStrength) +
                    " avg_intelligence=" + std::to_string(town.averageIntelligence) +
                    " avg_agility=" + std::to_string(town.averageAgility));
        }
        PerformanceLog::Get().Event("society/economy",
                                    "sim=" + std::to_string(m_SocietyTime) +
                                        " conserved_gold=" + std::to_string(gold) +
                                        " village_food=" + std::to_string(villageFood) +
                                        " village_goods=" + std::to_string(villageGoods) +
                                        " mail_count=" + std::to_string(m_Messages.size()));
        PerformanceLog::Get().Event("society/performance",
                                    "cpu_ms_interval=" + std::to_string(m_SocietyCpuMs) +
                                        " fine_steps=" + std::to_string(m_SocietyFineSteps) +
                                        " coarse_steps=" + std::to_string(m_SocietyCoarseSteps) +
                                        " population=" + std::to_string(m_Npcs.size()));
        m_SocietyCpuMs = 0;
        m_SocietyFineSteps = m_SocietyCoarseSteps = 0;
    }
}
