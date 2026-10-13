#pragma once

#include <array>
#include <deque>
#include <map>
#include <string>
#include <vector>
#include "PlayerState.h"

enum class Profession
{
    Farmer,
    Merchant,
    Guard,
    Hunter,
    Scholar,
    Bandit
};
enum class NpcGoal
{
    Rest,
    Farm,
    Hunt,
    Trade,
    Study,
    Patrol,
    Raid,
    Flee,
    Report,
    Deliver
};
enum class KnowledgeSource
{
    Witness,
    Report,
    Inherited
};

struct Personality
{
    float aggression = .3f, empathy = .5f, greed = .4f;
    float caution = .5f, loyalty = .5f, curiosity = .5f;
};

struct NpcRelationship
{
    float trust = 0, fear = 0, attachment = 0, grievance = 0, obligation = 0;
};

struct NpcMemory
{
    double time = 0;
    int subject = 0;
    KnowledgeSource source = KnowledgeSource::Witness;
    float confidence = 1;
    double x = 0, y = 0;
    bool crime = false;
    std::wstring description;
};

struct SocietyNpc
{
    int id = 0;
    std::wstring name;
    Profession profession = Profession::Farmer;
    Personality personality;
    NpcGoal goal = NpcGoal::Rest;
    int home = 0, destinationTown = 0, target = 0;
    double x = 0, y = 0, destinationX = 0, destinationY = 0;
    float health = 80, maxHealth = 80, fatigue = 0, hunger = 10;
    float strength = 5, agility = 5, intelligence = 5, insight = 0;
    std::array<float, 3> learning = {1, 1, 1};
    int gold = 20, food = 3, goods = 0, morality = 0;
    int wood = 0, stone = 0;
    float hitFlash = 0;
    float decisionIn = 0, actionIn = 0, goalAge = 0, conversation = 0, pathIn = 0;
    float coarseTime = 0, recovery = 0, threatTime = 0;
    float retreatTime = 0;
    int threat = 0, failures = 0, attackVictim = 0;
    float blockedUntil = 0;
    NpcGoal blockedGoal = NpcGoal::Rest;
    int promiseTarget = 0;
    bool alive = true, essential = false, inherited = false, reported = true;
    bool retired = false;
    std::wstring emotion = L"오늘을 살아갈 준비";
    std::map<int, NpcRelationship> relations;
    std::deque<NpcMemory> memories;
    std::deque<LifeEvent> life;
    std::vector<std::pair<double, double>> route;
    size_t waypoint = 0;

    float HealthCapacity() const
    {
        return 70 + strength * 2 + (profession == Profession::Bandit ? 40.f : 0.f);
    }

    float AttackCooldown() const
    {
        return profession == Profession::Bandit ? 1.1f : 1.5f;
    }
};

struct Settlement
{
    std::wstring name;
    double x = 0, y = 0;
    int food = 35, treasury = 180;
    int alerts = 0, goods = 0;
    float alertTime = 0;

    int Price() const
    {
        return food < 12 ? 6 : (food < 25 ? 4 : 2);
    }
};

struct ResourceSite
{
    std::wstring name;
    double x = 0, y = 0;
    int kind = 0; // 0: field, 1: hunting ground, 2: ruins.
    float stock = 12, capacity = 12;
};
