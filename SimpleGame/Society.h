#pragma once

#include <array>
#include <deque>
#include <map>
#include <string>
#include <vector>
#include "PlayerState.h"
#include "AssetLibrary.h"
#include <optional>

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
    Deliver,
    Procure,
    Supply,
    Teach,
    Maintain,
    Process,
    Courier,
    Migrate,
    Expedition
};

enum class RegionalIntent
{
    None,
    Commerce,
    Relief,
    Plunder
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

struct TownKnowledge
{
    bool known = false;
    float morality = 0, strength = 0, intelligence = 0, agility = 0, maintenance = 0;
    int food = 0, price = 2;
};

struct SocietyNpc
{
    static constexpr float AttackEffectSeconds = .42f;
    int id = 0;
    std::wstring name;
    // Resolve once; relocation never changes an NPC's authored appearance.
    mutable std::optional<AssetAppearance> appearance;
    int appearanceTown = 0;
    bool animationMoving = false;
    float animationFacing = 0;
    Profession profession = Profession::Farmer;
    Personality personality;
    NpcGoal goal = NpcGoal::Rest;
    int home = 0, destinationTown = 0, target = 0;
    int farm = -1;
    RegionalIntent regionalIntent = RegionalIntent::None;
    int regionalTown = -1, regionalStage = 0, regionalFood = 0, regionalPrice = 2;
    double regionalReadyAt = 0, regionalDeadline = 0;
    bool regionalSucceeded = false;
    bool regionalImport = false;
    int house = -1, migrationTown = -1, reservedHouse = -1, assignmentTown = -1;
    float migrationIn = 90;
    std::deque<unsigned int> readMessages;
    std::array<TownKnowledge, 7> knownTowns;
    unsigned int supplierCursor = 0, patrolCursor = 0;
    int repairCorner = 0, knowledgeCargo = 0, unprocessedGoods = 0;
    float supplierWait = 0, lodgeWait = 0;
    bool returningToMarket = false;
    bool assignmentHunted = false;
    double x = 0, y = 0, destinationX = 0, destinationY = 0;
    float health = 80, maxHealth = 80, fatigue = 0, hunger = 10;
    float strength = 5, agility = 5, intelligence = 5, insight = 0;
    std::array<float, 3> learning = {1, 1, 1};
    int gold = 20, food = 3, goods = 0, morality = 0;
    int wood = 0, stone = 0;
    float hitFlash = 0;
    unsigned int wildlifeThreat = 0;
    double wildlifeThreatUntil = 0;
    bool hasHuntLoot = false;
    double attackX = 0, attackY = 0, attackUntil = 0, attackAt = 0;
    bool rangedAttack = false;
    float decisionIn = 0, actionIn = 0, goalAge = 0, conversation = 0, pathIn = 0;
    double workUntil = 0;
    NpcGoal workGoal = NpcGoal::Rest;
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

    bool IsWorking(double time) const
    {
        return alive && !animationMoving && conversation <= 0 && threatTime <= 0 && goal == workGoal &&
               time < workUntil && time >= attackUntil;
    }

    bool CanFightWildlife() const
    {
        return !retired && health > maxHealth * .5f &&
               (profession == Profession::Hunter || profession == Profession::Guard ||
                personality.aggression > personality.caution);
    }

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
    float knowledge = 0, maintenance = 55;
    int repairCount = 0;
    std::wstring character;
    int specialty = 0, leader = 0, residents = 0;
    float idealMorality = 0, averageMorality = 0;
    float averageStrength = 0, averageIntelligence = 0, averageAgility = 0;
    float architectureMorality = 0;
    int technology = 1;
    std::array<float, 7> relations = {};
    std::array<double, 7> embargoUntil = {};
    int tradeVisits = 0, aidDeliveries = 0, raids = 0;
    int fieldSite = -1, huntSite = -1, ruinSite = -1;

    int Price() const
    {
        const int mouths = residents > 0 ? residents : 50;
        return food < mouths ? 6 : (food < mouths * 3 ? 4 : 2);
    }
};

enum class CropPhase
{
    Planned,
    Tilled,
    Sown,
    Growing,
    Ripe
};

struct FarmPlot
{
    static constexpr int Capacity = 36;
    int owner = 0, town = 0;
    std::wstring name;
    double x = 0, y = 0;
    CropPhase phase = CropPhase::Planned;
    int buildWork = 0, storedFood = 0, harvests = 0;
    float growth = 0, care = 0;
};

struct ResourceSite
{
    std::wstring name;
    double x = 0, y = 0;
    int kind = 0; // 0: field, 1: hunting ground, 2: ruins.
    float stock = 12, capacity = 12;
};

struct NpcHouse
{
    int town = 0, owner = 0, reservedFor = 0;
    double x = 0, y = 0;
    int width = 1, depth = 1, facing = 0, style = 0, sharedWalls = 0;
    double doorX = 0, doorY = 0;
};

struct TownMessage
{
    unsigned int id = 0;
    int origin = 0, destination = 0, author = 0, carrier = 0;
    int kind = 0, subject = 0, fee = 0, workers = 0;
    double created = 0, expires = 0, evidenceTime = 0, x = 0, y = 0;
    bool delivered = false;
    TownKnowledge information;
};
