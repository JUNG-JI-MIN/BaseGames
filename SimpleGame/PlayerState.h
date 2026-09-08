#pragma once
#include <algorithm>
#include <array>
#include <deque>
#include <string>

// Gameplay observations, not a psychological profile of the real user.
struct GrowthStat
{
    float experience = 0;
    int Level() const { return 1 + static_cast<int>(experience / 10.f); }
    float Progress() const { return experience - (Level()-1)*10.f; }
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
    float health = 72, stamina = 80, hope = 35;
    int morality = 0, wood = 0, stone = 0;
    std::wstring emotion = L"조심스러운 기대";
    // Strength, intelligence, agility. Values are provisional prototype rules.
    std::array<GrowthStat, 3> growth;
    std::deque<LifeEvent> events;
    unsigned int totalEvents = 0;
    double livedSeconds = 0;
    void Clamp()
    {
        health = (std::max)(0.f, (std::min)(100.f, health));
        stamina = (std::max)(0.f, (std::min)(100.f, stamina));
        hope = (std::max)(0.f, (std::min)(100.f, hope));
        morality = (std::max)(-100, (std::min)(100, morality));
    }
};
