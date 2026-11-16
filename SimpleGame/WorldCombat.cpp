#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <queue>

World::World()
{
    m_WorldSeed =
        static_cast<std::uint64_t>(std::chrono::high_resolution_clock::now().time_since_epoch().count());
    m_Notice = L"잔등 마을 · 살아 있는 변경. 주민들과 함께 새로운 삶을 시작합니다.";
    m_NoticeSeconds = 12;
}

void World::SetSeed(std::uint64_t seed)
{
    m_WorldSeed = seed;
    m_Chunks.clear();
    RestartLevel();
}

void World::RestartLevel()
{
    m_Scene.Clear();
    // Explicit new world initialization only. A player's next life never calls this.
    m_Npcs.clear();
    m_Farms.clear();
    m_Houses.clear();
    m_Roads.clear();
    m_Messages.clear();
    m_HouseTiles.clear();
    m_VillagePaths.clear();
    m_FarmChunks.clear();
    m_NextMessageId = 1;
    m_RegionAccumulator = m_PoliticsIn = 0;
    m_DispatchIn = 8;
    m_Sites.clear();
    m_PlayerRelations.clear();
    m_SocietyNews.clear();
    m_RegionalNews.clear();
    m_SocietyReady = m_PK = m_SocietyPanel = m_HeirPending = false;
    m_TalkingNpc = m_SelectedNpc = 0;
    m_SocietyTime = 0;
    m_SocietyCpuMs = 0;
    m_SocietyFineSteps = m_SocietyCoarseSteps = 0;
    m_SocietyLogIn = m_PlayerAttackIn = 0;
    m_PlayerPersonId = m_LifeNumber = 1;
    m_NextPersonId = 100;
    m_Player = PlayerState{};
    m_PlayerX = m_CameraX = 4.5;
    m_PlayerY = m_CameraY = 3.5;
    m_PanelOpen = m_JournalOpen = false;
    m_Enemies.clear();
    m_Projectiles.clear();
    m_Drops.clear();
    m_DangerZones.clear();
    m_PathDistances.clear();
    m_ObjectStates.clear();
    m_SpawnSequence = 0;
    m_AnimalSpawnSequence = 0;
    m_Hunting = false;
    m_NextEnemyId = 1;
    m_SpawnTimer = 2;
    m_ShotTimer = m_PathTimer = m_Invulnerability = m_ActionCooldown = 0;
    m_Kills = m_CrystalsCollected = 0;
    m_BossSpawned = m_LevelCleared = m_Defeated = false;
    m_Notice = L"같은 지형으로 다시 시작합니다. 결정석을 모으고, 강화 조각을 찾으세요.";
    m_NoticeSeconds = 8;
}

bool World::ClearShot(double ax, double ay, double bx, double by) const
{
    const double distance = std::hypot(bx - ax, by - ay);
    const int steps = (std::max)(1, static_cast<int>(std::ceil(distance / .12)));

    for (int step = 1; step <= steps; ++step)
    {
        const double t = static_cast<double>(step) / steps;
        if (!CanStand(ax + (bx - ax) * t, ay + (by - ay) * t))
        {
            return false;
        }
    }

    return true;
}

void World::RebuildPaths()
{
    m_PathDistances.clear();
    std::queue<Key> pending;
    const Coord px = static_cast<Coord>(std::floor(m_PlayerX));
    const Coord py = static_cast<Coord>(std::floor(m_PlayerY));

    // A player can stand at the edge of a blocked tile. Seed adjacent reachable centers too.
    for (Coord y = py - 1; y <= py + 1; ++y)
    {
        for (Coord x = px - 1; x <= px + 1; ++x)
        {
            if (CanStand(x + .5, y + .5) && ClearShot(m_PlayerX, m_PlayerY, x + .5, y + .5))
            {
                m_PathDistances.emplace(Key(x, y), 0);
                pending.emplace(x, y);
            }
        }
    }

    const int offsets[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    while (!pending.empty())
    {
        const Key current = pending.front();
        pending.pop();
        const int cost = m_PathDistances.at(current);

        for (const auto& offset : offsets)
        {
            const Key next(current.first + offset[0], current.second + offset[1]);
            if (std::abs(next.first - px) > 24 || std::abs(next.second - py) > 24 ||
                m_PathDistances.find(next) != m_PathDistances.end())
            {
                continue;
            }

            if (CanStand(next.first + .5, next.second + .5) &&
                CanStand((next.first + current.first) * .5 + .5, (next.second + current.second) * .5 + .5))
            {
                m_PathDistances.emplace(next, cost + 1);
                pending.push(next);
            }
        }
    }
}

void World::SpawnEnemy()
{
    const auto population = std::count_if(m_Enemies.begin(),
                                          m_Enemies.end(),
                                          [](const Enemy& enemy)
                                          {
                                              return !enemy.boss;
                                          });
    if (population >= 14 || TownAt(m_PlayerX, m_PlayerY) >= 0)
    {
        return;
    }

    AnimalSpecies species = AnimalSpecies::Wolf;
    bool available = false;
    for (unsigned int choice = 0; choice < 7; ++choice)
    {
        species = static_cast<AnimalSpecies>((m_AnimalSpawnSequence + choice) % 7);
        const auto count = std::count_if(m_Enemies.begin(),
                                         m_Enemies.end(),
                                         [&](const Enemy& enemy)
                                         {
                                             return !enemy.boss && enemy.species == species;
                                         });
        if (count < 2)
        {
            available = true;
            break;
        }
    }
    if (!available)
    {
        return;
    }

    for (int attempt = 0; attempt < 32; ++attempt)
    {
        const auto random = Hash(static_cast<Coord>(++m_SpawnSequence), 731);
        const double angle = (random % 10000) * 6.283185307 / 10000.0;
        const double radius = 7.5 + ((random >> 16) % 250) / 100.0;
        const Coord tx = static_cast<Coord>(std::floor(m_PlayerX + std::cos(angle) * radius));
        const Coord ty = static_cast<Coord>(std::floor(m_PlayerY + std::sin(angle) * radius));
        if (m_PathDistances.find(Key(tx, ty)) == m_PathDistances.end())
        {
            continue;
        }

        const double x = tx + .5, y = ty + .5;
        if (TownAt(x, y) >= 0)
        {
            continue;
        }
        const bool occupied = std::any_of(m_Enemies.begin(),
                                          m_Enemies.end(),
                                          [&](const Enemy& enemy)
                                          {
                                              return std::hypot(enemy.x - x, enemy.y - y) < 1;
                                          });
        if (occupied)
        {
            continue;
        }

        const auto& definition = Animal(species);
        const float health = definition.health * (m_Kills < 4 ? 1.f : 1.15f);
        Enemy enemy;
        enemy.id = m_NextEnemyId++;
        enemy.x = x;
        enemy.y = y;
        enemy.health = enemy.maximumHealth = health;
        enemy.species = species;
        enemy.speed = 0;
        enemy.homeX = enemy.destinationX = x;
        enemy.homeY = enemy.destinationY = y;
        enemy.thinkIn = static_cast<float>((random >> 24) % 200) / 100;
        m_Enemies.push_back(enemy);
        m_AnimalSpawnSequence = static_cast<unsigned int>(species) + 1;
        PerformanceLog::Get().Event("animal_spawn",
                                    "id=" + std::to_string(enemy.id) + " species=" + definition.id +
                                        " health=" + std::to_string(health) + " x=" + std::to_string(x) +
                                        " y=" + std::to_string(y));
        return;
    }
}

void World::AddExperience(int amount)
{
    if (m_Player.combatLevel >= 20)
    {
        return;
    }

    m_Player.combatExperience += amount;
    const int previousLevel = m_Player.combatLevel;
    while (m_Player.combatLevel < 20 && m_Player.combatExperience >= m_Player.NextLevelExperience())
    {
        m_Player.combatExperience -= m_Player.NextLevelExperience();
        ++m_Player.combatLevel;
        m_Player.health += 22;
    }
    if (m_Player.combatLevel == 20)
    {
        m_Player.combatExperience = 0;
    }

    if (m_Player.combatLevel != previousLevel)
    {
        m_Player.emotion = L"살아남을 수 있다는 자신감";
        Record(Key(static_cast<Coord>(std::floor(m_PlayerX)), static_cast<Coord>(std::floor(m_PlayerY))),
               L"전투 레벨 " + std::to_wstring(m_Player.combatLevel) +
                   L". 공격력과 최대 체력이 오르고 발사 간격이 줄었다.");
    }
    m_Player.Clamp();
}

void World::HurtPlayer(float damage)
{
    if (m_Invulnerability > 0 || m_Defeated)
    {
        return;
    }

    m_Player.health -= damage;
    m_Player.Clamp();
    m_Invulnerability = .9f;
    m_Player.emotion = L"위협 속의 긴장";
    if (m_Player.health <= 0)
    {
        m_Defeated = true;
        m_HeirPending = true;
        m_TalkingNpc = 0;
        m_PanelOpen = m_JournalOpen = false;
        Record(Key(static_cast<Coord>(std::floor(m_PlayerX)), static_cast<Coord>(std::floor(m_PlayerY))),
               L"삶이 끝났다. 이름과 기억, 감정, 성장과 미해결 약속이 새로운 NPC에게 남는다.");
    }
}

void World::UpdateCombat(float seconds)
{
    if (seconds <= 0 || m_Defeated)
    {
        return;
    }

    m_Invulnerability = (std::max)(0.f, m_Invulnerability - seconds);
    m_ShotTimer = (std::max)(0.f, m_ShotTimer - seconds);
    m_PathTimer -= seconds;
    if (m_PathTimer <= 0)
    {
        RebuildPaths();
        m_PathTimer = .4f;
    }

    m_SpawnTimer -= seconds;
    if (m_SpawnTimer <= 0)
    {
        SpawnEnemy();
        m_SpawnTimer = 2.2f;
    }

    for (Enemy& enemy : m_Enemies)
    {
        if (enemy.health <= 0)
        {
            continue;
        }

        const double distance = std::hypot(m_PlayerX - enemy.x, m_PlayerY - enemy.y);
        if (enemy.boss)
        {
            // The sentinel stays inside the guaranteed clearing; attacks have visible warning time.
            if (distance < 11)
            {
                enemy.attackTimer -= seconds;
                if (enemy.attackTimer <= 0)
                {
                    const bool enraged = enemy.health < enemy.maximumHealth * .5f;
                    m_DangerZones.push_back({m_PlayerX, m_PlayerY, 1.45f, 1.3f, 1.3f});
                    if (enraged)
                    {
                        m_DangerZones.push_back({m_PlayerX + 1.8, m_PlayerY, 1.3f, 1.8f, 1.8f});
                    }
                    enemy.attackTimer = enraged ? 2.5f : 3.6f;
                }
            }
        }
        else
        {
            UpdateAnimal(enemy, seconds);
        }

        if (enemy.boss && std::hypot(m_PlayerX - enemy.x, m_PlayerY - enemy.y) < .9)
        {
            HurtPlayer(20);
        }
    }

    for (DangerZone& zone : m_DangerZones)
    {
        const float before = zone.remaining;
        zone.remaining -= seconds;
        if (before > 0 && zone.remaining <= 0 &&
            std::hypot(m_PlayerX - zone.x, m_PlayerY - zone.y) < zone.radius + .16f)
        {
            HurtPlayer(24);
        }
    }
    m_DangerZones.erase(std::remove_if(m_DangerZones.begin(),
                                       m_DangerZones.end(),
                                       [](const DangerZone& zone)
                                       {
                                           return zone.remaining < -.3f;
                                       }),
                        m_DangerZones.end());

    if (m_Defeated)
    {
        return;
    }

    // Acquire a visible target in range. The projectile flies straight after firing.
    const Enemy* target = nullptr;
    double nearest = m_Player.AttackRange();
    for (const Enemy& enemy : m_Enemies)
    {
        const double distance = std::hypot(enemy.x - m_PlayerX, enemy.y - m_PlayerY);
        if (enemy.health > 0 && (m_Hunting || AnimalHostile(enemy)) && distance <= nearest &&
            ClearShot(m_PlayerX, m_PlayerY, enemy.x, enemy.y))
        {
            nearest = distance;
            target = &enemy;
        }
    }
    if (target && m_ShotTimer <= 0)
    {
        const double dx = nearest > .001 ? (target->x - m_PlayerX) / nearest : 1;
        const double dy = nearest > .001 ? (target->y - m_PlayerY) / nearest : 0;
        m_Projectiles.push_back({m_PlayerX, m_PlayerY, dx, dy, m_Player.AttackRange(), m_Player.Damage()});
        m_ShotTimer = m_Player.ShotCooldown();
    }

    for (Projectile& shot : m_Projectiles)
    {
        // Small swept steps prevent tunnelling through thin obstacles or moving enemies.
        double travel = (std::min)(static_cast<double>(shot.remaining), seconds * 11.0);
        while (travel > .0001 && shot.remaining > 0)
        {
            const double step = (std::min)(travel, .07);
            shot.x += shot.dx * step;
            shot.y += shot.dy * step;
            shot.remaining -= static_cast<float>(step);
            travel -= step;
            if (!CanStand(shot.x, shot.y))
            {
                shot.remaining = 0;
                break;
            }

            for (Enemy& enemy : m_Enemies)
            {
                if (enemy.health > 0 && std::hypot(enemy.x - shot.x, enemy.y - shot.y) <
                                            (enemy.boss ? .85 : Animal(enemy.species).radius))
                {
                    enemy.health -= shot.damage;
                    enemy.provoked = 8;
                    shot.remaining = 0;
                    break;
                }
            }
        }
    }
    m_Projectiles.erase(std::remove_if(m_Projectiles.begin(),
                                       m_Projectiles.end(),
                                       [](const Projectile& shot)
                                       {
                                           return shot.remaining <= .001f;
                                       }),
                        m_Projectiles.end());

    for (const Enemy& enemy : m_Enemies)
    {
        if (enemy.health > 0)
        {
            continue;
        }

        if (enemy.boss)
        {
            m_LevelCleared = true;
            m_Drops.push_back({enemy.x, enemy.y, DropKind::Crystal, 60});
            m_Drops.push_back({enemy.x + .2, enemy.y, DropKind::Upgrade, 2});
            m_Drops.push_back({enemy.x, enemy.y + .2, DropKind::Healing, 50});
            m_Player.hope += 20;
            Record(Key(18, 3), L"잿빛 파수꾼을 쓰러뜨렸다. 레벨 1 완료. 변경에 잠시 평온이 돌아왔다.");
        }
        else
        {
            PerformanceLog::Get().Event(
                "animal_hunted", "id=" + std::to_string(enemy.id) + " species=" + Animal(enemy.species).id);
            ++m_Kills;
            ++m_Player.hunts;
            m_Player.growth[0].Add(.3f);
            // Guaranteed cadence teaches all three drops; randomness cannot block progression.
            m_Drops.push_back({enemy.x, enemy.y, DropKind::Crystal, 8});
            if (m_Kills % 3 == 0)
            {
                m_Drops.push_back({enemy.x + .15, enemy.y, DropKind::Healing, 25});
            }
            if (m_Kills % 4 == 0)
            {
                m_Drops.push_back({enemy.x, enemy.y + .15, DropKind::Upgrade, 1});
            }
        }
    }
    m_Enemies.erase(std::remove_if(m_Enemies.begin(),
                                   m_Enemies.end(),
                                   [&](const Enemy& enemy)
                                   {
                                       return enemy.health <= 0 ||
                                              (!enemy.boss &&
                                               std::hypot(enemy.x - m_PlayerX, enemy.y - m_PlayerY) > 22);
                                   }),
                    m_Enemies.end());
    if (m_LevelCleared)
    {
        m_DangerZones.clear();
    }

    for (Drop& drop : m_Drops)
    {
        drop.age += seconds;
        double distance = std::hypot(m_PlayerX - drop.x, m_PlayerY - drop.y);
        if (distance < m_Player.PickupRange())
        {
            drop.attracted = true;
        }
        if (drop.attracted && distance > .001)
        {
            const double step = (std::min)(distance, seconds * 8.5);
            drop.x += (m_PlayerX - drop.x) / distance * step;
            drop.y += (m_PlayerY - drop.y) / distance * step;
            distance -= step;
        }
        if (distance < .25)
        {
            if (drop.kind == DropKind::Crystal)
            {
                ++m_CrystalsCollected;
                AddExperience(drop.amount);
            }
            else if (drop.kind == DropKind::Healing)
            {
                m_Player.health += drop.amount;
            }
            else
            {
                m_Player.weaponRank = (std::min)(10, m_Player.weaponRank + drop.amount);
                Record(
                    Key(static_cast<Coord>(std::floor(m_PlayerX)), static_cast<Coord>(std::floor(m_PlayerY))),
                    L"강화 조각을 흡수했다. 무기 +" + std::to_wstring(m_Player.weaponRank) +
                        L". 공격력과 발사 속도가 향상된다.");
            }
            drop.amount = 0;
        }
    }
    m_Drops.erase(std::remove_if(m_Drops.begin(),
                                 m_Drops.end(),
                                 [](const Drop& drop)
                                 {
                                     return drop.amount == 0 || drop.age > 180;
                                 }),
                  m_Drops.end());

    if (!m_BossSpawned && m_Kills >= 12 && m_CrystalsCollected >= 5 && m_Player.combatLevel >= 3 &&
        m_Player.weaponRank >= 1)
    {
        Enemy boss;
        boss.id = m_NextEnemyId++;
        boss.x = 36.5;
        boss.y = -20.5;
        const double positions[3][2] = {{36.5, -20.5}, {39.5, -18.5}, {33.5, -23.5}};
        for (const auto& position : positions)
        {
            if (std::hypot(position[0] - m_PlayerX, position[1] - m_PlayerY) >
                std::hypot(boss.x - m_PlayerX, boss.y - m_PlayerY))
            {
                boss.x = position[0];
                boss.y = position[1];
            }
        }
        boss.health = boss.maximumHealth = 300;
        boss.speed = 0;
        boss.boss = true;
        m_Enemies.push_back(boss);
        m_BossSpawned = true;
        Record(Key(18, 3), L"보스가 깨어났다. 동쪽 공터의 잿빛 파수꾼을 찾아가 붉은 예고 영역을 피하세요.");
    }
    m_Player.Clamp();
}
