#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <cmath>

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
    return enemy.boss || (Animal(enemy.species).dangerous && enemy.behavior == AnimalBehavior::Chase);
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

void World::UpdateAnimal(Enemy& enemy, float seconds)
{
    const auto& definition = Animal(enemy.species);
    const auto before = enemy.behavior;
    const double oldX = enemy.x, oldY = enemy.y;
    const double dx = m_PlayerX - enemy.x, dy = m_PlayerY - enemy.y;
    const double distance = std::hypot(dx, dy);
    enemy.provoked = (std::max)(0.f, enemy.provoked - seconds);
    enemy.thinkIn -= seconds;
    const float awareness = definition.awareness +
                            ((before == AnimalBehavior::Chase || before == AnimalBehavior::Flee) ? 2.f : 0.f);
    const bool visible = distance < awareness && ClearShot(enemy.x, enemy.y, m_PlayerX, m_PlayerY);
    const bool perceived = visible || enemy.provoked > 0;
    if (definition.dangerous && visible && TownAt(m_PlayerX, m_PlayerY) < 0)
    {
        enemy.provoked = (std::max)(enemy.provoked, 1.2f);
    }
    const bool chase = definition.dangerous && perceived && TownAt(m_PlayerX, m_PlayerY) < 0;
    const bool flee = !definition.dangerous && perceived;
    enemy.running = chase || flee;

    if (chase)
    {
        enemy.behavior = AnimalBehavior::Chase;
        double targetX = m_PlayerX, targetY = m_PlayerY;
        // Reuse the combat navigation field when scenery blocks the approach.
        // Perception retains a short memory after a hit, so a corner does not instantly stop pursuit.
        if (!ClearShot(enemy.x, enemy.y, targetX, targetY))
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
    if (AnimalHostile(enemy) &&
        std::hypot(m_PlayerX - enemy.x, m_PlayerY - enemy.y) < definition.radius + .16)
    {
        HurtPlayer(definition.damage);
    }
}
