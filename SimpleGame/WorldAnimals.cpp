#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <cmath>

namespace
{
constexpr double HuntAreaRadius = 14;
}

const World::AnimalDefinition& World::Animal(AnimalSpecies species)
{
    // Movement speeds match the pack's in-place Walk/Run reference_speed_mps, in metres per second.
    static const std::array<AnimalDefinition, 7> animals = {
        {{"Wolf", "animal.Wolf", L"늑대", 36, .3541667f, 2.4555556f, .38f, 9, 5, true},
         {"Bear", "animal.Bear", L"곰", 90, .3310345f, 2.1894737f, .62f, 14, 4.5f, true},
         {"Boar", "animal.Boar", L"멧돼지", 48, .2521739f, 1.7333333f, .42f, 11, 3.5f, true},
         {"Fox", "animal.Fox", L"여우", 18, .2714286f, 1.8641509f, .25f, 0, 3.5f, false},
         {"Deer", "animal.Deer", L"사슴", 28, .4666667f, 3.4666667f, .40f, 0, 5, false},
         {"Rabbit", "animal.Rabbit", L"토끼", 10, .1052632f, 1.1304348f, .17f, 0, 3, false},
         {"Goat", "animal.Goat", L"들염소", 32, .3227273f, 2.1218391f, .34f, 0, 4, false}}};
    const size_t index = static_cast<size_t>(species);
    return animals[index < animals.size() ? index : 0];
}

const char* World::AnimalBehaviorId(AnimalBehavior behavior)
{
    switch (behavior)
    {
        case AnimalBehavior::Wander:
            return "wander";
        case AnimalBehavior::Chase:
            return "chase";
        case AnimalBehavior::Flee:
            return "flee";
        default:
            return "idle";
    }
}

bool World::AnimalHostile(const Enemy& enemy) const
{
    return enemy.boss || (enemy.behavior == AnimalBehavior::Chase && enemy.personTarget == m_PlayerPersonId);
}

World::Enemy* World::FindAnimal(unsigned int id)
{
    if (id != 0)
    {
        for (auto& animal : m_Enemies)
        {
            if (animal.id == id && !animal.boss && animal.health > 0)
            {
                return &animal;
            }
        }
    }
    return nullptr;
}

void World::SpawnHuntingGroundAnimals(int town)
{
    int predators = 0, prey = 0;
    for (const auto& animal : m_Enemies)
    {
        if (animal.wildlifeTown == town && animal.health > 0)
        {
            if (Animal(animal.species).dangerous)
            {
                ++predators;
            }
            else
            {
                ++prey;
            }
        }
    }
    if (predators >= 1 && prey >= 3)
    {
        m_HuntingGroundSpawnIn[town] = 4;
        return;
    }

    const auto& site = m_Sites[m_Towns[town].huntSite];
    const auto roll = Hash(town, static_cast<Coord>(++m_SpawnSequence));
    const bool predator = predators == 0 && prey > 0;
    const auto species = static_cast<AnimalSpecies>(predator ? roll % 3 : 3 + roll % 4);
    for (int attempt = 0; attempt < 16; ++attempt)
    {
        const auto position = Hash(town + attempt * 13, static_cast<Coord>(roll & 0xffffffff));
        const double angle = (position % 10000) * 6.283185307 / 10000;
        const double radius = 2.5 + ((position >> 16) % 550) / 100.0;
        const double x = std::floor(site.x + std::cos(angle) * radius) + .5;
        const double y = std::floor(site.y + std::sin(angle) * radius) + .5;
        if (TownAt(x, y) >= 0 || !CanStand(x, y) || !ClearShot(site.x, site.y, x, y))
        {
            continue;
        }
        const bool occupied =
            std::any_of(m_Enemies.begin(),
                        m_Enemies.end(),
                        [&](const Enemy& other)
                        {
                            return other.health > 0 && std::hypot(other.x - x, other.y - y) < 1.5;
                        });
        if (occupied || (!m_Defeated && std::hypot(m_PlayerX - x, m_PlayerY - y) < 3))
        {
            continue;
        }
        Enemy animal{};
        animal.id = m_NextEnemyId++;
        animal.species = species;
        animal.wildlifeTown = town;
        animal.x = animal.homeX = animal.destinationX = x;
        animal.y = animal.homeY = animal.destinationY = y;
        animal.health = animal.maximumHealth = Animal(species).health;
        animal.perceiveIn = static_cast<float>(animal.id % 7) * .05f;
        m_Enemies.push_back(animal);
        m_HuntingGroundSpawnIn[town] = 12 + static_cast<float>(roll % 9);
        return;
    }
    m_HuntingGroundSpawnIn[town] = 4;
}

void World::UpdateWildlife(float seconds)
{
    if (seconds <= 0)
    {
        return;
    }
    m_Enemies.erase(std::remove_if(m_Enemies.begin(),
                                   m_Enemies.end(),
                                   [&](const Enemy& enemy)
                                   {
                                       return !enemy.boss &&
                                              (enemy.health <= 0 ||
                                               (enemy.wildlifeTown < 0 && enemy.personTarget == 0 &&
                                                std::hypot(enemy.x - m_PlayerX, enemy.y - m_PlayerY) > 22));
                                   }),
                    m_Enemies.end());
    for (int town = 0; town < TownCount; ++town)
    {
        m_HuntingGroundSpawnIn[town] -= seconds;
        if (m_HuntingGroundSpawnIn[town] <= 0)
        {
            SpawnHuntingGroundAnimals(town);
        }
    }
    for (auto& animal : m_Enemies)
    {
        if (!animal.boss && animal.health > 0)
        {
            animal.updateTime += seconds;
            if (animal.updateTime >= .25f || std::hypot(animal.x - m_PlayerX, animal.y - m_PlayerY) < 24)
            {
                UpdateAnimal(animal, animal.updateTime);
                animal.updateTime = 0;
            }
        }
    }
    for (const auto& town : m_Towns)
    {
        m_Sites[town.huntSite].stock = 0;
    }
    for (const auto& animal : m_Enemies)
    {
        if (animal.wildlifeTown >= 0 && animal.health > 0)
        {
            ++m_Sites[m_Towns[animal.wildlifeTown].huntSite].stock;
        }
    }
    for (auto& drop : m_Drops)
    {
        drop.age += seconds;
    }
    m_Drops.erase(std::remove_if(m_Drops.begin(),
                                 m_Drops.end(),
                                 [](const Drop& drop)
                                 {
                                     return drop.amount <= 0 || drop.age > 180;
                                 }),
                  m_Drops.end());
}

void World::ToggleHunting()
{
    m_Hunting = !m_Hunting;
    m_Notice = m_Hunting ? L"사냥 켜짐 · 사정거리 안의 야생동물도 자동 조준합니다. [T] 끄기"
                         : L"사냥 꺼짐 · 추격 중인 위험 동물과 보스만 자동 조준합니다. [T] 켜기";
    m_NoticeSeconds = 5;
}

void World::MoveAnimal(Enemy& enemy, double targetX, double targetY, float speed, float seconds)
{
    const double dx = targetX - enemy.x, dy = targetY - enemy.y;
    const double distance = std::hypot(dx, dy);
    if (distance < .02)
    {
        return;
    }
    const double travel = (std::min)(static_cast<double>(speed * seconds), distance);
    const int steps = (std::max)(1, static_cast<int>(std::ceil(travel / .1)));
    const double stepX = dx / distance * travel / steps, stepY = dy / distance * travel / steps;
    const auto allowed = [&](double x, double y)
    {
        return TownAt(x, y) < 0 && CanStand(x, y);
    };
    for (int step = 0; step < steps; ++step)
    {
        if (allowed(enemy.x + stepX, enemy.y))
        {
            enemy.x += stepX;
        }
        if (allowed(enemy.x, enemy.y + stepY))
        {
            enemy.y += stepY;
        }
    }
}

void World::ChooseAnimalTarget(Enemy& enemy)
{
    const auto& definition = Animal(enemy.species);
    const bool reacting = enemy.behavior == AnimalBehavior::Chase || enemy.behavior == AnimalBehavior::Flee;
    const float awareness = definition.awareness + (reacting ? 2.f : 0.f);
    enemy.personTarget = 0;
    enemy.animalTarget = 0;
    double nearest = awareness;
    auto considerPerson = [&](int id, double x, double y)
    {
        const double distance = std::hypot(x - enemy.x, y - enemy.y);
        const bool provoked = enemy.provoked > 0 && enemy.provoker == id && distance < awareness + 2;
        if ((provoked || distance < nearest) && (!definition.dangerous || TownAt(x, y) < 0) &&
            (provoked || ClearShot(enemy.x, enemy.y, x, y)))
        {
            enemy.personTarget = id;
            nearest = provoked ? 0 : distance;
        }
    };
    if (!m_Defeated)
    {
        considerPerson(m_PlayerPersonId, m_PlayerX, m_PlayerY);
    }
    for (const auto& npc : m_Npcs)
    {
        // Prey react to an attacking resident; hunters can approach undetected from bow range.
        if (npc.alive && (definition.dangerous || npc.id == enemy.provoker))
        {
            considerPerson(npc.id, npc.x, npc.y);
        }
    }
    if (enemy.personTarget != 0 || enemy.species == AnimalSpecies::Boar ||
        (definition.dangerous && enemy.preyHuntIn > 0))
    {
        return;
    }
    for (const auto& other : m_Enemies)
    {
        if (other.id == enemy.id || other.boss || other.health <= 0 ||
            definition.dangerous == Animal(other.species).dangerous || other.species == AnimalSpecies::Boar)
        {
            continue;
        }
        const double distance = std::hypot(other.x - enemy.x, other.y - enemy.y);
        if (distance < nearest && ClearShot(enemy.x, enemy.y, other.x, other.y))
        {
            nearest = distance;
            enemy.animalTarget = other.id;
        }
    }
}

void World::UpdateAnimal(Enemy& enemy, float seconds)
{
    const auto& definition = Animal(enemy.species);
    const auto before = enemy.behavior;
    const double oldX = enemy.x, oldY = enemy.y;
    enemy.provoked = (std::max)(0.f, enemy.provoked - seconds);
    enemy.hitFlash = (std::max)(0.f, enemy.hitFlash - seconds);
    enemy.preyHuntIn = (std::max)(0.f, enemy.preyHuntIn - seconds);
    enemy.attackTimer -= seconds;
    enemy.thinkIn -= seconds;
    enemy.perceiveIn -= seconds;
    if (enemy.perceiveIn <= 0)
    {
        ChooseAnimalTarget(enemy);
        enemy.perceiveIn = .35f;
    }
    const bool player = enemy.personTarget == m_PlayerPersonId && !m_Defeated;
    auto* npc = enemy.personTarget != 0 && !player ? Npc(enemy.personTarget) : nullptr;
    if (npc && !npc->alive)
    {
        npc = nullptr;
    }
    auto* animal = FindAnimal(enemy.animalTarget);
    const double x = player ? m_PlayerX : (npc ? npc->x : (animal ? animal->x : enemy.x));
    const double y = player ? m_PlayerY : (npc ? npc->y : (animal ? animal->y : enemy.y));
    const double dx = x - enemy.x, dy = y - enemy.y;
    const double distance = std::hypot(dx, dy);
    const auto* site = enemy.wildlifeTown >= 0 ? &m_Sites[m_Towns[enemy.wildlifeTown].huntSite] : nullptr;
    if (site && std::hypot(enemy.x - site->x, enemy.y - site->y) > HuntAreaRadius)
    {
        enemy.returningHome = true;
    }
    if (enemy.returningHome && std::hypot(enemy.x - enemy.homeX, enemy.y - enemy.homeY) < 5)
    {
        enemy.returningHome = false;
    }
    const bool perceived = (player || npc || animal) && !enemy.returningHome;
    const bool chase = definition.dangerous && perceived && TownAt(x, y) < 0;
    const bool flee = !definition.dangerous && perceived;
    enemy.running = chase || flee || enemy.returningHome;

    if (chase)
    {
        enemy.behavior = AnimalBehavior::Chase;
        double targetX = x, targetY = y;
        // Reuse the combat navigation field when scenery blocks the approach.
        // Perception retains a short memory after a hit, so a corner does not instantly stop pursuit.
        if (player && !ClearShot(enemy.x, enemy.y, targetX, targetY))
        {
            const Key current(static_cast<Coord>(std::floor(enemy.x)),
                              static_cast<Coord>(std::floor(enemy.y)));
            int bestCost = 100000;
            for (const auto& offset : std::array<Key, 5>{{{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}}})
            {
                const Key next(current.first + offset.first, current.second + offset.second);
                const auto cost = m_PathDistances.find(next);
                if (cost != m_PathDistances.end() && cost->second < bestCost &&
                    ClearShot(enemy.x, enemy.y, next.first + .5, next.second + .5))
                {
                    bestCost = cost->second;
                    targetX = next.first + .5;
                    targetY = next.second + .5;
                }
            }
        }
        if (distance > definition.radius + .16)
        {
            MoveAnimal(enemy, targetX, targetY, definition.runSpeed, seconds);
        }
        if (npc && distance < 3 && ClearShot(enemy.x, enemy.y, npc->x, npc->y))
        {
            if (npc->wildlifeThreat != enemy.id || npc->wildlifeThreatUntil <= m_SocietyTime)
            {
                npc->decisionIn = 0;
            }
            npc->wildlifeThreat = enemy.id;
            npc->wildlifeThreatUntil = m_SocietyTime + 3;
            npc->conversation = 0;
        }
        const double reach = definition.radius + (animal ? Animal(animal->species).radius : .25f);
        if (enemy.attackTimer <= 0 && std::hypot(x - enemy.x, y - enemy.y) <= reach &&
            ClearShot(enemy.x, enemy.y, x, y))
        {
            enemy.attackTimer = 1.5f;
            if (player)
            {
                HurtPlayer(definition.damage);
            }
            else if (npc)
            {
                npc->health -= definition.damage;
                npc->hitFlash = .3f;
                npc->workUntil = 0;
                npc->decisionIn = 0;
                npc->conversation = 0;
                if (npc->health <= 0)
                {
                    NpcDied(*npc, 0);
                    SocietyEvent("wildlife_defeat",
                                 npc->id,
                                 0,
                                 npc->name + L"이(가) " + definition.name + L"의 공격에 쓰러졌다.",
                                 x,
                                 y);
                }
            }
            else if (animal)
            {
                DamageAnimal(*animal, definition.damage, 0);
                if (animal->health <= 0)
                {
                    enemy.animalTarget = 0;
                    enemy.preyHuntIn = 18;
                }
            }
        }
    }
    else if (flee)
    {
        enemy.behavior = AnimalBehavior::Flee;
        const double length = (std::max)(.01, distance);
        const double awayX = distance > .01 ? -dx / length : 1;
        const double awayY = distance > .01 ? -dy / length : 0;
        MoveAnimal(enemy, enemy.x + awayX * 4, enemy.y + awayY * 4, definition.runSpeed, seconds);
        if (std::hypot(enemy.x - oldX, enemy.y - oldY) < 1.e-5)
        {
            // Try a lateral escape when the direct route ends at a tree or wall.
            const double side = enemy.id % 2 ? 1.0 : -1.0;
            MoveAnimal(
                enemy, enemy.x - awayY * side * 4, enemy.y + awayX * side * 4, definition.runSpeed, seconds);
        }
    }
    else if (enemy.returningHome)
    {
        enemy.behavior = AnimalBehavior::Wander;
        MoveAnimal(enemy, enemy.homeX, enemy.homeY, definition.runSpeed, seconds);
    }
    else
    {
        if (before == AnimalBehavior::Chase || before == AnimalBehavior::Flee)
        {
            enemy.thinkIn = 0;
        }
        if (enemy.thinkIn <= 0)
        {
            const auto random = Hash(enemy.id, static_cast<Coord>(++enemy.decisions));
            enemy.thinkIn = 3.f + static_cast<float>(random % 400) / 100;
            enemy.behavior = AnimalBehavior::Idle;
            if (random % 4 != 0)
            {
                const double angle = ((random >> 8) % 10000) * 6.283185307 / 10000;
                const double radius = 1 + ((random >> 24) % 400) / 100.0;
                const double x = enemy.homeX + std::cos(angle) * radius;
                const double y = enemy.homeY + std::sin(angle) * radius;
                if (TownAt(x, y) < 0 && CanStand(x, y) && ClearShot(enemy.x, enemy.y, x, y))
                {
                    enemy.destinationX = x;
                    enemy.destinationY = y;
                    enemy.behavior = AnimalBehavior::Wander;
                }
            }
        }
        if (enemy.behavior == AnimalBehavior::Wander)
        {
            MoveAnimal(enemy, enemy.destinationX, enemy.destinationY, definition.walkSpeed, seconds);
            if (std::hypot(enemy.x - enemy.destinationX, enemy.y - enemy.destinationY) < .15)
            {
                enemy.behavior = AnimalBehavior::Idle;
            }
        }
    }

    const double moveX = enemy.x - oldX, moveY = enemy.y - oldY;
    const bool wasMoving = enemy.moving, wasRunning = enemy.speed > definition.walkSpeed + .01f;
    enemy.moving = std::hypot(moveX, moveY) > 1.e-5;
    enemy.speed = enemy.moving ? (enemy.running ? definition.runSpeed : definition.walkSpeed) : 0;
    if (enemy.moving)
    {
        const double angle = std::atan2(moveX, -moveY);
        enemy.facing = static_cast<float>(std::round(angle / .785398163) * .785398163);
    }
    if (wasMoving != enemy.moving || (enemy.moving && wasRunning != enemy.running))
    {
        enemy.animationSeconds = 0;
    }
    enemy.animationSeconds += seconds;
    if (before != enemy.behavior)
    {
        PerformanceLog::Get().Event("animal_state",
                                    "id=" + std::to_string(enemy.id) + " species=" + definition.id +
                                        " state=" + AnimalBehaviorId(enemy.behavior));
    }
}

void World::DamageAnimal(Enemy& enemy, float damage, int attacker)
{
    if (enemy.health <= 0)
    {
        return;
    }
    enemy.health = (std::max)(0.f, enemy.health - damage);
    enemy.hitFlash = .24f;
    enemy.provoker = attacker;
    enemy.provoked = attacker != 0 ? 4.f : 0.f;
    enemy.perceiveIn = 0;
    if (enemy.health > 0)
    {
        return;
    }

    const bool large = enemy.species == AnimalSpecies::Bear || enemy.species == AnimalSpecies::Boar ||
                       enemy.species == AnimalSpecies::Deer;
    m_Drops.push_back({enemy.x, enemy.y, DropKind::GameLoot, large ? 2 : 1});
    auto& loot = m_Drops.back();
    loot.owner = attacker;
    loot.meat = large ? 3 : 1;
    const auto& definition = Animal(enemy.species);
    PerformanceLog::Get().Event("animal_hunted",
                                "id=" + std::to_string(enemy.id) + " species=" + definition.id +
                                    " hunter=" + std::to_string(attacker));
    if (attacker == m_PlayerPersonId)
    {
        ++m_Kills;
        ++m_Player.hunts;
        m_Player.growth[0].Add(.3f);
        // Keep the existing player progression rewards in addition to the tradable carcass loot.
        m_Drops.push_back({enemy.x + .2, enemy.y, DropKind::Crystal, 8});
        if (m_Kills % 3 == 0)
        {
            m_Drops.push_back({enemy.x + .15, enemy.y, DropKind::Healing, 25});
        }
        if (m_Kills % 4 == 0)
        {
            m_Drops.push_back({enemy.x, enemy.y + .15, DropKind::Upgrade, 1});
        }
    }
    else if (auto* hunter = Npc(attacker))
    {
        hunter->hasHuntLoot = true;
        hunter->strength += .2f * hunter->learning[0];
        hunter->agility += .1f * hunter->learning[2];
        SocietyEvent("npc_hunt",
                     hunter->id,
                     0,
                     hunter->name + L"이(가) " + definition.name +
                         L"을(를) 쓰러뜨렸다. 전리품이 현장에 떨어졌다.",
                     enemy.x,
                     enemy.y);
    }
}

void World::MarkNpcAttack(SocietyNpc& npc, double x, double y, bool ranged)
{
    npc.attackX = x;
    npc.attackY = y;
    npc.attackUntil = m_SocietyTime + SocietyNpc::AttackEffectSeconds;
    npc.attackAt = m_SocietyTime + npc.AttackCooldown();
    npc.rangedAttack = ranged;
    npc.workUntil = 0;
    const double angle = std::atan2(x - npc.x, npc.y - y);
    npc.animationFacing = static_cast<float>(std::round(angle / .785398163) * .785398163);
}

void World::ApproachWildlife(SocietyNpc& npc, double x, double y, float seconds)
{
    const double dx = x - npc.x, dy = y - npc.y;
    const double distance = std::hypot(dx, dy);
    const double travel = (std::min)(distance, seconds * (1.65 + npc.agility * .03));
    if (travel <= .001)
    {
        return;
    }
    npc.x += dx / distance * travel;
    npc.y += dy / distance * travel;
    npc.route.clear();
    npc.pathIn = 0;
    npc.workUntil = 0;
    npc.animationMoving = true;
    const double angle = std::atan2(dx, -dy);
    npc.animationFacing = static_cast<float>(std::round(angle / .785398163) * .785398163);
}

bool World::StepNpcWildlife(SocietyNpc& npc, float seconds)
{
    if (npc.retired || npc.threatTime > 0 || npc.goal == NpcGoal::Raid || npc.goal == NpcGoal::Flee ||
        npc.health <= npc.maxHealth * .5f)
    {
        return false;
    }

    Enemy* target = nullptr;
    if (npc.wildlifeThreatUntil > m_SocietyTime && npc.CanFightWildlife())
    {
        auto* threat = FindAnimal(npc.wildlifeThreat);
        if (threat && std::hypot(npc.x - threat->x, npc.y - threat->y) < 5 &&
            ClearShot(npc.x, npc.y, threat->x, threat->y))
        {
            target = threat;
        }
    }
    if (!target && npc.hasHuntLoot)
    {
        Drop* loot = nullptr;
        double nearest = 7;
        for (auto& drop : m_Drops)
        {
            if (drop.kind != DropKind::GameLoot || drop.owner != npc.id || drop.amount <= 0)
            {
                continue;
            }
            const double distance = std::hypot(npc.x - drop.x, npc.y - drop.y);
            if (distance < nearest && ClearShot(npc.x, npc.y, drop.x, drop.y))
            {
                loot = &drop;
                nearest = distance;
            }
        }
        npc.hasHuntLoot = loot != nullptr;
        if (loot)
        {
            if (nearest > .6)
            {
                ApproachWildlife(npc, loot->x, loot->y, seconds);
                return true;
            }
            npc.goods += loot->amount;
            npc.food += loot->meat;
            if (npc.profession == Profession::Hunter)
            {
                npc.unprocessedGoods += loot->amount;
                if (npc.assignmentTown >= 0)
                {
                    const auto& site = m_Sites[ActivitySite(npc, 1)];
                    npc.assignmentHunted = npc.assignmentHunted ||
                                           std::hypot(loot->x - site.x, loot->y - site.y) <= HuntAreaRadius;
                }
            }
            SocietyEvent(
                "hunt_loot", npc.id, 0, npc.name + L"이(가) 고기와 전리품을 주웠다.", loot->x, loot->y);
            loot->amount = 0;
            npc.decisionIn = 0;
            return true;
        }
    }

    if (!target && npc.goal == NpcGoal::Hunt)
    {
        const auto& site = m_Sites[ActivitySite(npc, 1)];
        if (std::hypot(npc.x - site.x, npc.y - site.y) > HuntAreaRadius)
        {
            return false;
        }
        double best = 10;
        for (auto& animal : m_Enemies)
        {
            if (animal.boss || animal.health <= 0 ||
                std::hypot(animal.x - site.x, animal.y - site.y) > HuntAreaRadius)
            {
                continue;
            }
            const double distance = std::hypot(npc.x - animal.x, npc.y - animal.y);
            const double score = distance + (Animal(animal.species).dangerous ? 3 : 0);
            if (score < best && ClearShot(npc.x, npc.y, animal.x, animal.y))
            {
                best = score;
                target = &animal;
            }
        }
    }
    if (!target)
    {
        return false;
    }

    const bool ranged = npc.profession == Profession::Hunter;
    const double reach = ranged ? 4.5 : 1.1;
    if (std::hypot(npc.x - target->x, npc.y - target->y) > reach)
    {
        ApproachWildlife(npc, target->x, target->y, seconds);
    }
    else if (m_SocietyTime >= npc.attackAt)
    {
        MarkNpcAttack(npc, target->x, target->y, ranged);
        DamageAnimal(*target, (ranged ? 16.f : 7.f) + npc.strength * .45f, npc.id);
    }
    return true;
}
