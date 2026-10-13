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
                                     L"약속 이행"};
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
    for (int i = 0; i < 2; ++i)
    {
        if (std::abs(x - m_Towns[i].x) <= 6 && std::abs(y - m_Towns[i].y) <= 6)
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
    m_Towns = {Settlement{L"잔등 마을", 4.5, 3.5, 44, 240}, Settlement{L"귀환로 쉼터", -19.5, 3.5, 12, 240}};
    m_Sites = {{L"잔등 공동 밭", 9.5, 8.5, 0, 18, 18},
               {L"쉼터 공동 밭", -14.5, 8.5, 0, 18, 18},
               {L"동쪽 사냥터", 14.5, 11.5, 1, 10, 10},
               {L"서쪽 사냥터", -26.5, 11.5, 1, 10, 10},
               {L"기억의 유적", 18.5, -7.5, 2, 12, 12}};
    constexpr int npcsPerTown = 15;
    const wchar_t* names[][npcsPerTown] = {{L"에다",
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
        npc.name = names[townIndex][localIndex];
        npc.profession = static_cast<Profession>(localIndex % 6);
        npc.home = npc.destinationTown = townIndex;
        // Spread residents across a clear area away from the central campfire and corner houses.
        npc.x = m_Towns[npc.home].x - 2.4 + (localIndex % 5) * 1.2;
        npc.y = m_Towns[npc.home].y + 1.5 + (localIndex / 5) * 1.2;
        npc.essential =
            townIndex == 0 && (localIndex == 0 || localIndex == 1 || localIndex == 2 || localIndex == 4);
        const auto random = Hash(i, 994);
        npc.personality.curiosity = .25f + (random % 60) / 100.f;
        npc.personality.caution = .25f + ((random >> 8) % 60) / 100.f;
        npc.decisionIn = i * .13f;
        if (npc.profession == Profession::Merchant)
        {
            npc.gold = 48;
            npc.food = 7;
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
        npc.destinationX = npc.x;
        npc.destinationY = npc.y;
        m_Npcs.push_back(npc);
    }
    m_Notice = L"잔등에 도착했다. E 주민과 교류 · V 밭/사냥터/유적 활동 · N 마을 소식 · Tab 주민 선택.";
    m_NoticeSeconds = 14;
    SocietyEvent("start",
                 0,
                 0,
                 L"두 마을의 하루가 시작되었다. 잔등의 게시판에는 귀환로의 단서가 남아 있다.",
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
        return {home.x + (npc.home == 0 ? 8.0 : -8.0), home.y + ((npc.id / 6) % 2) * 1.2};
    }

    return {home.x, home.y};
}

void World::DecideNpc(SocietyNpc& npc)
{
    if (npc.retired)
    {
        if (npc.goal != NpcGoal::Rest || npc.target != 0 ||
            std::hypot(npc.destinationX - m_Towns[npc.home].x, npc.destinationY - m_Towns[npc.home].y) > .1)
        {
            npc.route.clear();
            npc.pathIn = 0;
        }
        npc.goal = NpcGoal::Rest;
        npc.target = 0;
        npc.destinationX = m_Towns[npc.home].x;
        npc.destinationY = m_Towns[npc.home].y;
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
    const float restPriority =
        npc.food == 0 && (!canUseTownRelief || home.food == 0)
            ? -20.f
            : 10 + npc.fatigue * .6f + (npc.health <= npc.maxHealth * .5f ? 95.f : 0.f);
    offer(NpcGoal::Rest, restPriority, rest.first, rest.second);
    const int farm = npc.home;
    offer(NpcGoal::Farm,
          (npc.profession == Profession::Farmer ? 58.f : 5.f) + (npc.food < 2 ? 60.f : 0.f) +
              (npc.food == 0 && npc.hunger > 60 ? 60.f : 0.f) - npc.food * 2.f,
          m_Sites[farm].x,
          m_Sites[farm].y);
    offer(NpcGoal::Hunt,
          (npc.profession == Profession::Hunter || npc.profession == Profession::Bandit ? 58.f : 10.f) +
              npc.personality.aggression * 10 - npc.fatigue * .3f,
          m_Sites[2 + npc.home].x,
          m_Sites[2 + npc.home].y);
    offer(NpcGoal::Study,
          (npc.profession == Profession::Scholar ? 55.f : 0.f) + npc.personality.curiosity * 20,
          m_Sites[4].x,
          m_Sites[4].y);
    offer(NpcGoal::Trade,
          (npc.food > 5 || npc.goods > 0 ? 72.f : 0.f) +
              (npc.profession == Profession::Merchant ? 35.f : 0.f),
          m_Towns[npc.destinationTown].x,
          m_Towns[npc.destinationTown].y);
    if (npc.profession == Profession::Guard)
    {
        const bool side = static_cast<int>(m_SocietyTime / 10 + npc.id) % 2 == 0;
        offer(NpcGoal::Patrol, 60 + npc.personality.loyalty * 15, home.x + (side ? 5 : -5), home.y);
    }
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
                const auto& farmSite = m_Sites[recipient->home];
                const bool seen = std::hypot(recipient->x - npc.x, recipient->y - npc.y) < 8 &&
                                  ClearShot(npc.x, npc.y, recipient->x, recipient->y);
                offer(NpcGoal::Deliver,
                      80 + npc.personality.loyalty * 20,
                      seen ? recipient->x : (atWork ? farmSite.x : m_Towns[recipient->home].x),
                      seen ? recipient->y : (atWork ? farmSite.y : m_Towns[recipient->home].y),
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
                memory.confidence >= .8f && m_SocietyTime - memory.time < 180)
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
                m_SocietyTime - memory.time < 180)
            {
                offer(NpcGoal::Raid, 105, m_PlayerX, m_PlayerY, m_PlayerPersonId);
            }
        }
        if (!guarded && npc.morality < -25 && m_Player.gold > 5 && m_Player.health < npc.health * 1.2f)
        {
            offer(NpcGoal::Raid, 92, m_PlayerX, m_PlayerY, m_PlayerPersonId);
        }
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
    if (chosen != npc.goal || target != npc.target)
    {
        SocietyEvent("goal", npc.id, target, npc.name + L": " + GoalName(chosen), npc.x, npc.y);
        npc.goalAge = 0;
        npc.attackVictim = 0;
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
    npc.target = target;
    npc.destinationX = goalX;
    npc.destinationY = goalY;
    npc.decisionIn = 3 + (npc.id % 4) * .4f;
}

bool World::MoveNpc(SocietyNpc& npc, float seconds)
{
    if (std::hypot(npc.destinationX - npc.x, npc.destinationY - npc.y) < .45)
    {
        return true;
    }
    npc.pathIn -= seconds;
    if (npc.pathIn <= 0 && (npc.route.empty() || npc.waypoint >= npc.route.size()))
    {
        const auto pathStarted = std::chrono::steady_clock::now();
        npc.pathIn = 2;
        npc.route.clear();
        npc.waypoint = 0;
        const Key start(static_cast<Coord>(std::floor(npc.x)), static_cast<Coord>(std::floor(npc.y)));
        const Key goal(static_cast<Coord>(std::floor(npc.destinationX)),
                       static_cast<Coord>(std::floor(npc.destinationY)));
        std::map<Key, Key> previous;
        std::queue<Key> open;
        previous[start] = start;
        open.push(start);
        const int offsets[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        while (!open.empty() && previous.size() < 4096 && previous.find(goal) == previous.end())
        {
            const Key current = open.front();
            open.pop();
            for (const auto& offset : offsets)
            {
                const Key next(current.first + offset[0], current.second + offset[1]);
                if (std::abs(next.first - start.first) > 56 || std::abs(next.second - start.second) > 56 ||
                    previous.count(next) || !CanStand(next.first + .5, next.second + .5) ||
                    !ClearShot(current.first + .5, current.second + .5, next.first + .5, next.second + .5))
                {
                    continue;
                }
                previous[next] = current;
                open.push(next);
            }
        }
        if (previous.count(goal))
        {
            for (Key at = goal; at != start; at = previous.at(at))
            {
                npc.route.push_back({at.first + .5, at.second + .5});
            }
            std::reverse(npc.route.begin(), npc.route.end());
            if (ClearShot(npc.x, npc.y, start.first + .5, start.second + .5))
            {
                npc.route.insert(npc.route.begin(), {start.first + .5, start.second + .5});
            }
            npc.route.push_back({npc.destinationX, npc.destinationY});
            npc.failures = 0;
            const double elapsed =
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - pathStarted)
                    .count();
            PerformanceLog::Get().Event(
                "society/path",
                "id=" + std::to_string(npc.id) + " visited=" + std::to_string(previous.size()) +
                    " waypoints=" + std::to_string(npc.route.size()) + " cpu_ms=" + std::to_string(elapsed));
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
    return std::hypot(npc.destinationX - npc.x, npc.destinationY - npc.y) < .45;
}

void World::NpcDied(SocietyNpc& npc, int killer)
{
    if (!npc.alive)
    {
        return;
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
    npc.health = 0;
    npc.alive = false;
    npc.route.clear();
    npc.recovery = npc.essential ? 60.f : 0.f;
    SocietyEvent("defeat",
                 killer,
                 npc.id,
                 npc.name + (npc.essential ? L"이(가) 쓰러졌다. 치료소에서 회복할 예정이다."
                                           : L"이(가) 사망했다. 소지품이 승자에게 이전되었다."),
                 npc.x,
                 npc.y);
}

void World::StepNpc(SocietyNpc& npc, float seconds)
{
    if (!npc.alive)
    {
        if (npc.recovery > 0)
        {
            npc.recovery -= seconds;
            if (npc.recovery <= 0)
            {
                npc.alive = true;
                npc.health = npc.maxHealth * .5f;
                npc.x = m_Towns[npc.home].x;
                npc.y = m_Towns[npc.home].y;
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
        if (distance < 1.1 && npc.actionIn <= 0 && ClearShot(npc.x, npc.y, x, y))
        {
            npc.actionIn = npc.AttackCooldown();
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
    else if (npc.goal == NpcGoal::Farm || npc.goal == NpcGoal::Hunt || npc.goal == NpcGoal::Study)
    {
        const int site =
            npc.goal == NpcGoal::Farm ? npc.home : (npc.goal == NpcGoal::Hunt ? 2 + npc.home : 4);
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
        npc.fatigue = (std::min)(100.f, npc.fatigue + 5);
        if (npc.goal == NpcGoal::Study)
        {
            npc.intelligence += .3f * npc.learning[1];
            npc.insight += .5f * npc.learning[1];
            npc.personality.empathy = (std::min)(1.f, npc.personality.empathy + .002f);
        }
        else
        {
            npc.food += npc.goal == NpcGoal::Farm ? 3 : 2;
            npc.strength += .2f * npc.learning[0];
            npc.agility += .1f * npc.learning[2];
            if (npc.goal == NpcGoal::Hunt)
            {
                ++npc.goods;
                npc.health = (std::max)(1.f, npc.health - 3);
            }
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
            npc.intelligence += .1f * npc.learning[1];
            SocietyEvent("market", npc.id, 0, npc.name + L"이(가) 마을 시장에서 거래했다.", npc.x, npc.y);
        }
        if (npc.profession == Profession::Merchant)
        {
            npc.destinationTown = 1 - npc.destinationTown;
            npc.decisionIn = 0;
            npc.route.clear();
        }
        else
        {
            npc.decisionIn = 0;
        }
        if (!traded)
        {
            npc.fatigue += 5;
            npc.goal = NpcGoal::Farm;
            npc.decisionIn = 8;
            npc.destinationX = m_Sites[npc.home].x;
            npc.destinationY = m_Sites[npc.home].y;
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
    else if (npc.goal == NpcGoal::Patrol && town.treasury > 0)
    {
        --town.treasury;
        ++npc.gold;
        npc.fatigue = (std::max)(0.f, npc.fatigue - 3);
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
    m_PlayerAttackIn = (std::max)(0.f, m_PlayerAttackIn - seconds);
    for (auto& site : m_Sites)
    {
        site.stock = (std::min)(site.capacity, site.stock + seconds * (site.kind == 0 ? .25f : .1f));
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
        long long gold = m_Player.gold + m_Towns[0].treasury + m_Towns[1].treasury;
        for (const auto& npc : m_Npcs)
        {
            gold += npc.gold;
            std::ostringstream state;
            state << "sim=" << m_SocietyTime << " id=" << npc.id << " name=" << Utf8(npc.name)
                  << " alive=" << npc.alive << " inherited=" << npc.inherited << " retired=" << npc.retired
                  << " job=" << static_cast<int>(npc.profession) << " goal=" << static_cast<int>(npc.goal)
                  << " x=" << npc.x << " y=" << npc.y << " hp=" << npc.health << " gold=" << npc.gold
                  << " food=" << npc.food << " goods=" << npc.goods << " insight=" << npc.insight
                  << " strength=" << npc.strength << " intelligence=" << npc.intelligence
                  << " agility=" << npc.agility << " hunger=" << npc.hunger << " fatigue=" << npc.fatigue
                  << " morality=" << npc.morality << " target=" << npc.target
                  << " promise=" << npc.promiseTarget << " aggression=" << npc.personality.aggression
                  << " empathy=" << npc.personality.empathy << " greed=" << npc.personality.greed
                  << " caution=" << npc.personality.caution << " loyalty=" << npc.personality.loyalty
                  << " curiosity=" << npc.personality.curiosity << " growth=" << npc.learning[0] << "/"
                  << npc.learning[1] << "/" << npc.learning[2] << " memories=" << npc.memories.size()
                  << " relations=" << npc.relations.size() << " emotion=" << Utf8(npc.emotion);
            PerformanceLog::Get().Event("society/state", state.str());
        }
        PerformanceLog::Get().Event(
            "society/economy",
            "sim=" + std::to_string(m_SocietyTime) + " conserved_gold=" + std::to_string(gold) +
                " village_food=" + std::to_string(m_Towns[0].food + m_Towns[1].food) +
                " village_goods=" + std::to_string(m_Towns[0].goods + m_Towns[1].goods));
        PerformanceLog::Get().Event("society/performance",
                                    "cpu_ms_interval=" + std::to_string(m_SocietyCpuMs) +
                                        " fine_steps=" + std::to_string(m_SocietyFineSteps) +
                                        " coarse_steps=" + std::to_string(m_SocietyCoarseSteps) +
                                        " population=" + std::to_string(m_Npcs.size()));
        m_SocietyCpuMs = 0;
        m_SocietyFineSteps = m_SocietyCoarseSteps = 0;
    }
}
