#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

void World::DrawRange(Renderer& r, const ActorTransform& transform, float radius, Color color) const
{
    std::ostringstream key;
    key << "range64/v1/" << std::hexfloat << radius;
    r.DrawCachedMesh(
        key.str(),
        Project(transform.x, transform.y, transform.height, r),
        m_Zoom * transform.scale,
        [&]()
        {
            const float inner = (std::max)(0.f, radius - .035f);
            auto local = [](double angle, float distance) -> Point2
            {
                const double x = std::cos(angle) * distance, y = std::sin(angle) * distance;
                return {static_cast<float>((x - y) * 32), static_cast<float>((x + y) * 16)};
            };
            for (int segment = 0; segment < 64; ++segment)
            {
                const double a = segment * 6.283185307 / 64;
                const double b = (segment + 1) * 6.283185307 / 64;
                r.Quad(local(a, radius), local(b, radius), local(b, inner), local(a, inner), {1, 1, 1, 1});
            }
        },
        color);
}

void World::DrawDanger(Renderer& r, const DangerZone& zone, const ActorTransform& transform) const
{
    const Point2 center = Project(transform.x, transform.y, transform.height, r);
    const float radiusX = zone.radius * 45.2548f * m_Zoom * transform.scale;
    const float radiusY = radiusX * .5f;
    const bool detonated = zone.remaining <= 0;
    const float progress = 1.f - (std::max)(0.f, zone.remaining) / zone.duration;
    r.Ellipse(center, radiusX, radiusY, {.65f, .12f, .13f, detonated ? .6f : .19f});
    DrawRange(r, transform, zone.radius, {1.f, .28f, .19f, .85f});
    r.Ellipse(center, radiusX * progress, radiusY * progress, {.9f, .22f, .11f, .23f});
}

void World::DrawDrop(Renderer& r, const Drop& drop, const ActorTransform& transform, float time) const
{
    const Point2 origin =
        Project(transform.x,
                transform.y,
                transform.height + (6 + std::sin(time * 3 + drop.age) * 2) * transform.scale,
                r);
    r.DrawCachedMesh("drop/" + std::to_string(static_cast<int>(drop.kind)),
                     origin,
                     m_Zoom * transform.scale,
                     [&]()
                     {
                         if (drop.kind == DropKind::GameLoot)
                         {
                             const Color leather{.66f, .36f, .19f, 1};
                             const Color cord{.92f, .72f, .39f, 1};
                             r.Ellipse({0, 0}, 9, 6, leather);
                             r.Quad({-6, -5}, {-9, -11}, {5, -11}, {7, -5}, leather);
                             r.Rect(-7, -6, 14, 2, cord);
                             r.Ellipse({1, 1}, 3, 2, cord);
                             return;
                         }
                         const Color color =
                             drop.kind == DropKind::Crystal
                                 ? Color{.25f, 1.3f, 1.6f, 1}
                                 : (drop.kind == DropKind::Upgrade ? Color{1.9f, 1.1f, .25f, 1}
                                                                   : Color{.93f, .32f, .38f, 1});
                         if (drop.kind == DropKind::Healing)
                         {
                             r.Rect(-2, -6, 4, 12, color);
                             r.Rect(-6, -2, 12, 4, color);
                         }
                         else
                         {
                             r.Quad({0, -7}, {5, 0}, {0, 7}, {-5, 0}, color);
                         }
                     });
    if (drop.kind == DropKind::GameLoot && std::hypot(drop.x - m_PlayerX, drop.y - m_PlayerY) < 5)
    {
        r.Text(origin.x - 17 * m_Zoom, origin.y - 30 * m_Zoom, L"전리품", {.96f, .78f, .46f, 1}, 12 * m_Zoom);
    }
}

void World::DrawNpcAttack(Renderer& r, const SocietyNpc& npc, const ActorTransform& transform) const
{
    const float progress = (std::clamp)(1.f - static_cast<float>(npc.attackUntil - m_SocietyTime) /
                                                  SocietyNpc::AttackEffectSeconds,
                                        0.f,
                                        1.f);
    const float fade = 1 - progress;
    const float scale = m_Zoom * transform.scale;
    const Point2 origin = Project(transform.x, transform.y, 20, r);
    const Point2 impact = Project(npc.attackX, npc.attackY, npc.rangedAttack ? 12.f : 20.f, r);
    const float dx = impact.x - origin.x, dy = impact.y - origin.y;
    if (npc.rangedAttack)
    {
        const float head = (std::min)(1.f, progress * 5);
        const float tail = (std::max)(0.f, head - .48f);
        r.Quad({origin.x + dx * tail, origin.y + dy * tail - scale},
               {origin.x + dx * head, origin.y + dy * head - 2 * scale},
               {origin.x + dx * head, origin.y + dy * head + 2 * scale},
               {origin.x + dx * tail, origin.y + dy * tail + scale},
               {1.55f, 1.2f, .51f, fade});
    }
    else
    {
        const float angle = std::atan2(dy, dx) - 1.1f + progress * 1.6f;
        auto arc = [&](float offset, float radius) -> Point2
        {
            return {origin.x + std::cos(angle + offset) * radius * scale,
                    origin.y + std::sin(angle + offset) * radius * scale};
        };
        for (int segment = 0; segment < 5; ++segment)
        {
            const float start = segment * .25f, end = start + .25f;
            r.Quad(arc(start, 18), arc(end, 18), arc(end, 25), arc(start, 25), {1.5f, .82f, .36f, fade});
        }
    }
    if (!npc.rangedAttack || progress > .15f)
    {
        const float size = (3 + 6 * progress) * scale;
        const Color spark{1.55f, 1.3f, .66f, fade};
        r.Triangle({impact.x - size, impact.y - size},
                   {impact.x, impact.y - size * .3f},
                   {impact.x - size * .3f, impact.y},
                   spark);
        r.Triangle({impact.x + size, impact.y + size},
                   {impact.x, impact.y + size * .3f},
                   {impact.x + size * .3f, impact.y},
                   spark);
    }
}

void World::DrawEnemy(Renderer& r, const Enemy& enemy, float actorScale, float height) const
{
    const Point2 p = Project(enemy.x, enemy.y, height, r);
    const float s = m_Zoom * actorScale * (enemy.boss ? 2.2f : 1.f);
    const float margin = 160 * s;
    if (p.x < -margin || p.x > r.Width() + margin || p.y < -margin || p.y > r.Height() + margin)
    {
        return;
    }

    const bool enraged = enemy.boss && enemy.health < enemy.maximumHealth * .5f;
    AssetDrawOptions options;
    options.seconds = enemy.boss ? m_SocietyTime : enemy.animationSeconds;
    options.clip = enemy.moving ? (enemy.running ? "Run" : "Walk") : "Idle";
    options.yaw = enemy.facing;
    if (enemy.hitFlash > 0)
    {
        options.tint = {1.65f, .68f, .52f, 1};
    }
    const char* role = enemy.boss ? "enemy.boss" : Animal(enemy.species).role;
    if (!r.Assets().DrawRole(r, role, p, s, options))
    {
        r.DrawCachedMesh("enemy/" + std::to_string(enemy.boss) + "/" + std::to_string(enraged),
                         p,
                         s,
                         [&]()
                         {
                             const Point2 p = {0, 0};
                             const float s = 1;
                             const Color body =
                                 enemy.boss ? Color{.32f, .28f, .31f, 1} : Color{.43f, .22f, .22f, 1};
                             r.Quad({p.x - 10 * s, p.y},
                                    {p.x + 10 * s, p.y},
                                    {p.x + 7 * s, p.y - 26 * s},
                                    {p.x - 7 * s, p.y - 26 * s},
                                    body);
                             r.Ellipse({p.x, p.y - 29 * s}, 7 * s, 7 * s, {.29f, .29f, .28f, 1});
                             const Color eye =
                                 enraged ? Color{2.8f, .3f, .13f, 1} : Color{1.6f, .53f, .18f, 1};
                             r.Rect(p.x - 4 * s, p.y - 31 * s, 3 * s, 2 * s, eye);
                             r.Rect(p.x + 1 * s, p.y - 31 * s, 3 * s, 2 * s, eye);
                             if (enemy.boss)
                             {
                                 r.Triangle({p.x - 8 * s, p.y - 31 * s},
                                            {p.x - 10 * s, p.y - 43 * s},
                                            {p.x - 2 * s, p.y - 34 * s},
                                            {.5f, .44f, .35f, 1});
                                 r.Triangle({p.x + 8 * s, p.y - 31 * s},
                                            {p.x + 10 * s, p.y - 43 * s},
                                            {p.x + 2 * s, p.y - 34 * s},
                                            {.5f, .44f, .35f, 1});
                             }
                         });
    }

    float top = 48;
    if (!enemy.boss)
    {
        const auto asset = r.Assets().FindRole(role);
        if (asset)
        {
            top = asset->Size().y * 32 + 12;
        }
        const bool chasing = enemy.behavior == AnimalBehavior::Chase;
        const std::wstring caption =
            Animal(enemy.species).name + std::wstring(enemy.behavior == AnimalBehavior::Flee ? L" · 도주"
                                                      : chasing                              ? L" · 추격"
                                                                                             : L"");
        r.Text(p.x - 20 * s,
               p.y - (top + 18) * s,
               caption,
               chasing ? Color{.94f, .57f, .40f, 1} : Color{.78f, .84f, .68f, 1},
               12 * s);
    }
    r.Rect(p.x - 14 * s, p.y - top * s, 28 * s, 3 * s, {.08f, .09f, .09f, 1});
    r.Rect(p.x - 14 * s,
           p.y - top * s,
           28 * s * (std::max)(0.f, enemy.health) / enemy.maximumHealth,
           3 * s,
           {.78f, .27f, .22f, 1});
}

void World::DrawProjectile(Renderer& r, const Projectile& shot, const ActorTransform& transform) const
{
    const float size = m_Zoom * transform.scale;
    const Point2 head = Project(transform.x, transform.y, transform.height, r);
    const Point2 tail = Project(transform.x - shot.dx * .3 * transform.scale,
                                transform.y - shot.dy * .3 * transform.scale,
                                transform.height,
                                r);
    r.Quad({head.x, head.y - 2 * size},
           {head.x, head.y + 2 * size},
           {tail.x, tail.y + size},
           {tail.x, tail.y - size},
           {.55f, 1.4f, 2.1f, 1});
    r.Ellipse(head, 2.8f * size, 2.8f * size, {1.5f, 2.f, 2.4f, 1});
}

void World::DrawCombatUI(Renderer& r) const
{
    if (m_PanelOpen || m_JournalOpen)
    {
        return;
    }

    const float scale = (std::min)(r.Width() / 1100.f, r.Height() / 740.f);
    const float width = r.Width() / scale;
    const float height = r.Height() / scale;
    const Color ink = {.90f, .87f, .77f, 1}, gold = {.92f, .72f, .36f, 1}, muted = {.63f, .68f, .67f, 1};
    auto rect = [&](float x, float y, float w, float h, Color color)
    {
        r.Rect(x * scale, y * scale, w * scale, h * scale, color);
    };
    auto text =
        [&](float x, float y, const std::wstring& value, Color color, float size = 16, float wrap = 1000)
    {
        r.Text(x * scale, y * scale, value, color, size * scale, wrap * scale);
    };
    auto panel = [&](float x, float y, float w, float h)
    {
        rect(x, y, w, h, {.045f, .065f, .07f, .94f});
        rect(x, y, w, 2, gold);
    };
    auto decimal = [](float value)
    {
        std::wostringstream output;
        output << std::fixed << std::setprecision(2) << value;
        return output.str();
    };

    panel(18, 328, 292, 196);
    text(32,
         341,
         L"전투 Lv." + std::to_wstring(m_Player.combatLevel) + L"  ·  무기 +" +
             std::to_wstring(m_Player.weaponRank),
         gold,
         20);
    text(32,
         374,
         m_Player.combatLevel >= 20 ? L"최대 레벨"
                                    : L"경험치 " + std::to_wstring(m_Player.combatExperience) + L" / " +
                                          std::to_wstring(m_Player.NextLevelExperience()),
         ink);
    rect(32, 400, 258, 6, {.15f, .19f, .20f, 1});
    rect(32,
         400,
         258 * (m_Player.combatLevel >= 20
                    ? 1.f
                    : static_cast<float>(m_Player.combatExperience) / m_Player.NextLevelExperience()),
         6,
         {.30f, .72f, .82f, 1});
    text(32,
         415,
         L"피해 " + std::to_wstring(static_cast<int>(m_Player.Damage())) + L"   발사 간격 " +
             decimal(m_Player.ShotCooldown()) + L"초",
         ink);
    text(32,
         445,
         L"최대 체력 " + std::to_wstring(static_cast<int>(m_Player.MaxHealth())) + L"   사거리 6.5",
         ink);
    text(32, 475, L"작은 청록 원 = 자동 습득 범위", muted, 14);
    text(32, 497, L"큰 옅은 원 = 자동 공격 범위", muted, 14);

    panel(width - 246, 220, 228, 340);
    text(width - 232, 234, L"레벨 1 · 잿빛 변경", gold, 19);
    text(width - 232, 270, L"1. 적 처치 " + std::to_wstring(m_Kills) + L" / 12", ink);
    text(width - 232, 300, L"2. 결정석 " + std::to_wstring(m_CrystalsCollected) + L" / 5", ink);
    text(width - 232, 330, L"3. 전투 Lv.3 / 무기 +1", ink);
    text(width - 232,
         365,
         m_BossSpawned ? L"4. 보스가 깨어났습니다" : L"조건 달성 시 보스 해금",
         gold,
         16,
         198);
    text(width - 232, 407, L"청록 결정: 경험치\n금빛 조각: 무기 강화\n붉은 십자: 체력 회복", muted, 15, 198);
    text(width - 232, 493, L"적의 접촉과 붉은 예고 영역을 피하세요.", muted, 15, 198);

    for (const Enemy& enemy : m_Enemies)
    {
        if (!enemy.boss)
        {
            continue;
        }
        panel(324, 148, width - 584, 80);
        text(337,
             159,
             enemy.health < enemy.maximumHealth * .5f ? L"잿빛 파수꾼 · 격노" : L"잿빛 파수꾼",
             gold,
             20);
        text(width - 412, 162, std::to_wstring(static_cast<int>(enemy.health)) + L" / 300", ink, 15);
        rect(337, 195, width - 610, 8, {.16f, .12f, .12f, 1});
        rect(337, 195, (width - 610) * enemy.health / enemy.maximumHealth, 8, {.77f, .26f, .22f, 1});

        const double distance = std::hypot(enemy.x - m_PlayerX, enemy.y - m_PlayerY);
        if (distance > m_Player.AttackRange())
        {
            const double dx = enemy.x - m_PlayerX, dy = enemy.y - m_PlayerY;
            const double sx = dx - dy, sy = (dx + dy) * .5;
            const double length = std::hypot(sx, sy);
            const Point2 center = Project(m_PlayerX, m_PlayerY, 0, r);
            const float ux = static_cast<float>(sx / length), uy = static_cast<float>(sy / length);
            const float x = center.x + ux * 90 * scale, y = center.y + uy * 90 * scale;
            r.Triangle({x + ux * 10 * scale, y + uy * 10 * scale},
                       {x - uy * 6 * scale, y + ux * 6 * scale},
                       {x + uy * 6 * scale, y - ux * 6 * scale},
                       gold);
            text(337,
                 207,
                 L"금빛 화살표를 따라 공터로 · 거리 " + std::to_wstring(static_cast<int>(distance)),
                 muted,
                 13);
        }
    }

    if (m_Defeated || m_LevelCleared)
    {
        const float x = width * .5f - 250;
        const float y = height * .5f - 70;
        panel(x, y, 500, 140);
        text(x + 20,
             y + 16,
             m_Defeated ? L"전투불능 · 다시 준비할 시간" : L"레벨 1 완료 · 남겨진 작은 희망",
             gold,
             24);
        text(x + 20,
             y + 57,
             m_Defeated ? L"결정석과 강화 조각을 모으며 거리를 유지해 보세요."
                        : L"보스의 드랍을 챙기고 주변을 더 탐험할 수 있습니다.",
             ink,
             16,
             460);
        text(x + 20, y + 101, L"R: 같은 지형으로 새 도전 (이번 진행 초기화)", muted, 15);
    }
}
