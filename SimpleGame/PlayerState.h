#pragma once
#include <algorithm>
#include <array>
#include <deque>
#include <string>

// Gameplay observations, not a psychological profile of the real user.
struct GrowthStat
{
    float experience = 0;

    int Level() const
    {
        return 1 + static_cast<int>(experience / 10.f);
    }

    float Progress() const
    {
        return experience - (Level() - 1) * 10.f;
    }

    void Add(float amount)
    {
        experience += amount;
    }
};

struct LifeEvent
{
    double seconds;
    long long x, y;
    std::wstring description;
};

struct PlayerState
{
    std::wstring name = L"카일";
    int gold = 24, food = 3, goods = 0;
    int hunts = 0, trades = 0, gifts = 0, raids = 0, studies = 0, farms = 0;
    int desperateThefts = 0;
    int promiseTarget = 0;
    float health = 100, stamina = 100, hope = 35;
    int combatLevel = 1;
    int combatExperience = 0;
    int weaponRank = 0;

    int NextLevelExperience() const
    {
        return 20 + (combatLevel - 1) * 12;
    }

    float MaxHealth() const
    {
        return 100.f + (combatLevel - 1) * 12.f;
    }

    float Damage() const
    {
        return 10.f + (combatLevel - 1) * 2.f + weaponRank * 3.f;
    }

    float ShotCooldown() const
    {
        return (std::max)(.25f, .85f - (combatLevel - 1) * .055f - weaponRank * .035f);
    }

    float AttackRange() const
    {
        return 6.5f;
    }

    float PickupRange() const
    {
        return 2.4f + (std::min)(combatLevel - 1, 6) * .15f;
    }

    int morality = 0, wood = 0, stone = 0;
    std::wstring emotion = L"조심스러운 기대";
    // Strength, intelligence, agility. Values are provisional prototype rules.
    std::array<GrowthStat, 3> growth;
    std::deque<LifeEvent> events;
    unsigned int totalEvents = 0;
    double livedSeconds = 0;

    void Clamp()
    {
        health = (std::max)(0.f, (std::min)(MaxHealth(), health));
        stamina = (std::max)(0.f, (std::min)(100.f, stamina));
        hope = (std::max)(0.f, (std::min)(100.f, hope));
        morality = (std::max)(-100, (std::min)(100, morality));
    }
};
