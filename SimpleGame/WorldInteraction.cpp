#include "stdafx.h"
#include "World.h"
#include <cmath>
#include <iomanip>
#include <sstream>

bool World::Reachable(const Key& key) const
{
    const double dx = key.first + .5 - m_PlayerX, dy = key.second + .5 - m_PlayerY;
    const double distance = std::hypot(dx, dy);
    if (distance > 1.55)
    {
        return false;
    }
    // Stop at the target footprint; test the approach against intervening props.
    for (double step = .12; step < distance - .72; step += .12)
    {
        if (!CanStand(m_PlayerX + dx * step / distance, m_PlayerY + dy * step / distance))
        {
            return false;
        }
    }
    return true;
}

World::Target World::FindTarget() const
{
    Target target;
    double nearest = 1.55 * 1.55;
    const Coord px = static_cast<Coord>(std::floor(m_PlayerX)),
                py = static_cast<Coord>(std::floor(m_PlayerY));
    for (Coord y = py - 2; y <= py + 2; ++y)
    {
        for (Coord x = px - 2; x <= px + 2; ++x)
        {
            const Prop prop = Generate(x, y, false).prop;
            if (prop == Prop::None || prop == Prop::Wall)
            {
                continue;
            }
            const double dx = x + .5 - m_PlayerX, dy = y + .5 - m_PlayerY, distance = dx * dx + dy * dy;
            if (distance < nearest && Reachable(Key(x, y)))
            {
                target.key = Key(x, y);
                target.prop = prop;
                nearest = distance;
            }
        }
    }
    return target;
}

const World::ObjectState& World::StateAt(const Key& key) const
{
    static const ObjectState untouched;
    Key address = key;
    const auto house = m_HouseTiles.find(key);
    if (house != m_HouseTiles.end())
    {
        const auto& dwelling = m_Houses[house->second];
        address = Key(static_cast<Coord>(std::floor(dwelling.x - dwelling.width * .5)),
                      static_cast<Coord>(std::floor(dwelling.y - dwelling.depth * .5)));
    }
    const auto it = m_ObjectStates.find(address);
    return it == m_ObjectStates.end() ? untouched : it->second;
}

void World::Record(const Key& key, const std::wstring& message)
{
    m_Player.events.push_front({m_Player.livedSeconds, key.first, key.second, message});
    if (m_Player.events.size() > 64)
    {
        m_Player.events.pop_back();
    }
    ++m_Player.totalEvents;
    m_Notice = message;
    m_NoticeSeconds = 7;
}

void World::Interact()
{
    if (m_Defeated)
    {
        return;
    }
    if (m_TalkingNpc)
    {
        m_TalkingNpc = 0;
        return;
    }
    const SocietyNpc* selected = Npc(m_SelectedNpc);
    const int nearby = selected && selected->alive &&
                               std::hypot(selected->x - m_PlayerX, selected->y - m_PlayerY) < 2.2 &&
                               ClearShot(m_PlayerX, m_PlayerY, selected->x, selected->y)
                           ? selected->id
                           : NearestNpc(2.2);
    if (nearby)
    {
        m_SelectedNpc = m_TalkingNpc = nearby;
        Npc(nearby)->conversation = 8;
        m_PanelOpen = m_JournalOpen = m_SocietyPanel = false;
        return;
    }
    if (m_PanelOpen)
    {
        m_PanelOpen = false;
        return;
    }
    m_JournalOpen = false;
    m_SocietyPanel = false;
    m_Interaction = FindTarget();
    m_PanelOpen = m_Interaction.prop != Prop::None;
    if (!m_PanelOpen)
    {
        m_Notice = L"대상 가까이 다가가세요. 발밑의 금빛 표식이 대상을 알려줍니다.";
        m_NoticeSeconds = 4;
    }
}

void World::ToggleJournal()
{
    m_TalkingNpc = 0;
    m_SocietyPanel = false;
    m_JournalOpen = !m_JournalOpen;
    m_PanelOpen = false;
}

bool World::ClosePanel()
{
    const bool wasOpen = m_PanelOpen || m_JournalOpen || m_TalkingNpc || m_SocietyPanel;
    m_PanelOpen = m_JournalOpen = m_SocietyPanel = false;
    m_TalkingNpc = 0;
    return wasOpen;
}

void World::Choose(int choice)
{
    if (m_TalkingNpc)
    {
        ChooseNpc(choice);
        return;
    }
    if (!m_PanelOpen || choice < 1 || choice > 3)
    {
        return;
    }
    if (!Reachable(m_Interaction.key))
    {
        m_PanelOpen = false;
        return;
    }
    if (m_ActionCooldown > 0)
    {
        return;
    }
    Key stateKey = m_Interaction.key;
    const auto house = m_HouseTiles.find(stateKey);
    if (house != m_HouseTiles.end())
    {
        const auto& dwelling = m_Houses[house->second];
        stateKey = Key(static_cast<Coord>(std::floor(dwelling.x - dwelling.width * .5)),
                       static_cast<Coord>(std::floor(dwelling.y - dwelling.depth * .5)));
    }
    ObjectState& state = m_ObjectStates[stateKey];
    auto reject = [&](const wchar_t* reason)
    {
        m_Notice = reason;
        m_NoticeSeconds = 4;
    };
    auto effort = [&](float cost) -> bool
    {
        if (m_Player.stamina < cost)
        {
            reject(L"기력이 부족합니다. 잠시 멈추거나 모닥불에서 쉬세요.");
            return false;
        }
        m_Player.stamina -= cost;
        return true;
    };
    std::wstring message;
    switch (m_Interaction.prop)
    {
        case Prop::Tree:
            if (choice != 1)
            {
                return;
            }
            if (state.gathered)
            {
                reject(L"이 나무 아래의 마른 가지는 이미 거두었습니다.");
                return;
            }
            if (!effort(10))
            {
                return;
            }
            state.gathered = true;
            m_Player.wood += 2;
            m_Player.growth[0].Add(2);
            m_Player.emotion = L"작은 준비";
            message = L"살아 있는 나무를 남겨 두고 마른 가지를 거두었다. 장작 +2, 힘 경험 +2.";
            break;
        case Prop::Rock:
            if (choice == 1)
            {
                if (state.gathered)
                {
                    reject(L"옮길 수 있는 돌은 이미 모았습니다.");
                    return;
                }
                if (!effort(12))
                {
                    return;
                }
                state.gathered = true;
                ++m_Player.stone;
                m_Player.growth[0].Add(3);
                m_Player.emotion = L"묵묵한 인내";
                message = L"무너진 담장을 떠올리며 돌을 모았다. 돌 +1, 힘 경험 +3.";
            }
            else if (choice == 2)
            {
                if (state.studied)
                {
                    reject(L"기억한 문양입니다. 새로운 단서는 아직 없습니다.");
                    return;
                }
                state.studied = true;
                ++m_Player.studies;
                m_Player.growth[1].Add(3);
                m_Player.emotion = L"풀리지 않는 의문";
                message = L"돌에 새겨진 두 인물 중 하나는 얼굴이 없다. 이 문양을 기억한다. 지능 경험 +3.";
            }
            else
            {
                return;
            }
            break;
        case Prop::Fire:
            if (choice == 1)
            {
                if (m_Player.health >= m_Player.MaxHealth() && m_Player.stamina >= 100 && state.rested)
                {
                    reject(L"충분히 쉬었습니다. 불은 조용히 타오릅니다.");
                    return;
                }
                m_Player.health += 15;
                m_Player.stamina += 30;
                if (!state.rested)
                {
                    m_Player.hope += 4;
                }
                state.rested = true;
                m_Player.emotion = L"잠깐의 안도";
                message = L"불 곁에서 숨을 고른다. 체력 +15, 기력 +30. 다시 걸을 힘이 생겼다.";
            }
            else if (choice == 2)
            {
                if (state.helped)
                {
                    reject(L"이 불에는 이미 장작을 보탰습니다.");
                    return;
                }
                if (m_Player.wood < 1)
                {
                    reject(L"마른 장작 1개가 필요합니다. 나무 아래에서 모을 수 있습니다.");
                    return;
                }
                --m_Player.wood;
                ++m_Player.gifts;
                state.helped = true;
                m_Player.hope += 8;
                m_Player.morality += 3;
                m_Player.emotion = L"온기를 나누는 마음";
                message = L"낯선 이도 몸을 녹일 수 있도록 장작을 보탰다. 희망 +8, 선 성향 +3.";
            }
            else
            {
                return;
            }
            break;
        case Prop::House:
            if (choice == 1)
            {
                if (state.repaired || state.robbed)
                {
                    reject(L"이 집에 남긴 선택은 되돌릴 수 없습니다.");
                    return;
                }
                if (m_Player.wood < 2 || m_Player.stone < 1)
                {
                    reject(L"수리에는 장작 2개와 돌 1개가 필요합니다.");
                    return;
                }
                if (!effort(15))
                {
                    return;
                }
                m_Player.wood -= 2;
                --m_Player.stone;
                state.repaired = true;
                ++m_Player.gifts;
                m_Player.morality += 8;
                m_Player.hope += 12;
                m_Player.growth[0].Add(4);
                m_Player.emotion = L"누군가를 지켰다는 기쁨";
                message =
                    L"바람이 새는 벽을 고쳤다. 안쪽에서 감사의 목소리가 들린다. 희망 +12, 선 +8, 힘 경험 +4.";
            }
            else if (choice == 2)
            {
                if (state.repaired || state.robbed)
                {
                    reject(L"이 집에는 이미 선택의 흔적을 남겼습니다.");
                    return;
                }
                if (m_Player.health <= 5)
                {
                    reject(L"몸이 너무 약해졌습니다. 먼저 모닥불에서 회복하세요.");
                    return;
                }
                if (!effort(8))
                {
                    return;
                }
                state.robbed = true;
                ++m_Player.raids;
                if (m_Player.health < 25 && m_Player.food == 0)
                {
                    ++m_Player.desperateThefts;
                }
                ++m_Player.wood;
                ++m_Player.stone;
                m_Player.health -= 5;
                m_Player.morality -= 8;
                m_Player.hope -= 5;
                m_Player.emotion = L"마음에 남은 가시";
                message = L"살림을 뜯어 챙기다 손을 다쳤다. 장작·돌 +1, 체력 -5, 악 성향 +8. 창 안의 시선을 "
                          L"기억한다.";
            }
            else
            {
                return;
            }
            break;
        case Prop::Villager:
            if (choice == 1)
            {
                if (state.robbed)
                {
                    reject(L"주민: 가져갈 것은 가져갔잖소. 지금은 말하고 싶지 않소.");
                    return;
                }
                if (state.listened)
                {
                    reject(
                        state.helped
                            ? L"주민: 그날의 장작을 기억하오. 이 겨울도 견뎌 보겠소."
                            : L"주민: 얼굴 없는 문양을 보거든 기억해 주시오. 아직 할 이야기는 그것뿐이오.");
                    return;
                }
                state.listened = true;
                state.trust += 1;
                m_Player.growth[1].Add(2);
                m_Player.hope += 3;
                m_Player.emotion = L"타인의 슬픔에 대한 공감";
                message = L"주민은 사라진 이와 얼굴 없는 문양을 이야기했다. 그 말을 기억한다. 신뢰 +1, 지능 "
                          L"경험 +2.";
            }
            else if (choice == 2)
            {
                if (state.helped || state.robbed)
                {
                    reject(L"이 주민과의 선택은 이미 기록되었습니다.");
                    return;
                }
                if (m_Player.wood < 2)
                {
                    reject(L"나눌 장작 2개가 필요합니다.");
                    return;
                }
                m_Player.wood -= 2;
                state.helped = true;
                state.trust += 3;
                m_Player.hope += 10;
                m_Player.morality += 6;
                m_Player.emotion = L"누군가와 이어진 마음";
                message = L"주민에게 겨울을 날 장작을 나누었다. 신뢰 +3, 희망 +10, 선 성향 +6.";
            }
            else
            {
                if (state.helped || state.robbed)
                {
                    reject(L"이 주민과의 선택은 이미 기록되었습니다.");
                    return;
                }
                if (!effort(8))
                {
                    return;
                }
                state.robbed = true;
                state.trust -= 4;
                ++m_Player.wood;
                m_Player.hope -= 7;
                m_Player.morality -= 10;
                m_Player.emotion = L"불편한 죄책감";
                message =
                    L"주민의 마지막 장작을 빼앗았다. 장작 +1, 신뢰 -4, 악 성향 +10. 주민이 얼굴을 돌렸다.";
            }
            break;
        default:
            return;
    }
    m_Player.Clamp();
    m_ActionCooldown = 1.f;
    Record(m_Interaction.key, message);
    m_PanelOpen = false;
}

void World::DrawUI(Renderer& r) const
{
    if (!m_PanelOpen)
    {
        DrawSocietyUI(r);
        return;
    }
    // Uniform logical canvas: panels scale together and remain inside the window.
    const float scale = (std::min)(r.Width() / 1100.f, r.Height() / 740.f);
    const float width = r.Width() / scale, height = r.Height() / scale;
    const Color paper = {.90f, .87f, .77f, 1}, muted = {.62f, .66f, .65f, 1}, gold = {.89f, .71f, .39f, 1};
    auto box = [&](float x, float y, float w, float h, Color c)
    {
        r.Rect(x * scale, y * scale, w * scale, h * scale, c);
    };
    auto text =
        [&](float x, float y, const std::wstring& value, Color c, float size = 17.f, float wrap = 1000.f)
    {
        return r.Text(x * scale, y * scale, value, c, size * scale, wrap * scale) / scale;
    };
    auto panel = [&](float x, float y, float w, float h)
    {
        box(x, y, w, h, {.045f, .065f, .07f, .94f});
        box(x, y, w, 2, gold);
        box(x, y + h - 1, w, 1, {.30f, .31f, .25f, 1});
    };
    auto number = [](float value)
    {
        return std::to_wstring(static_cast<int>(value));
    };
    auto bar = [&](float y, const wchar_t* label, float value, Color c, float maximum = 100.f)
    {
        text(32, y, label, paper, 16);
        text(260, y, number(value), paper, 16);
        box(92, y + 5, 152, 9, {.12f, .15f, .15f, 1});
        box(92, y + 5, 152 * value / maximum, 9, c);
    };
    panel(18, 18, 292, 298);
    text(32, 30, L"아직 쓰이고 있는 삶", gold, 21);
    bar(67, L"체력", m_Player.health, {.66f, .28f, .26f, 1}, m_Player.MaxHealth());
    bar(96, L"기력", m_Player.stamina, {.35f, .58f, .49f, 1});
    bar(125, L"희망", m_Player.hope, {.84f, .65f, .30f, 1});
    text(32, 161, L"감정  " + m_Player.emotion, paper, 16, 258);
    text(32, 190, L"악", muted, 15);
    text(266, 190, L"선", muted, 15);
    box(66, 201, 188, 3, {.27f, .30f, .29f, 1});
    box(159, 197, 2, 11, muted);
    box(158 + m_Player.morality * .94f, 195, 5, 14, gold);
    text(32,
         223,
         L"장작  " + std::to_wstring(m_Player.wood) + L"     돌  " + std::to_wstring(m_Player.stone),
         paper,
         17);
    text(32, 256, L"삶의 기록 " + std::to_wstring(m_Player.totalEvents) + L"개   [J] 펼치기", gold, 16);
    text(32, 284, L"이동은 기력을 쓰고, 멈추면 회복합니다.", muted, 13);

    panel(width - 246, 18, 228, 190);
    text(width - 232, 31, L"살아온 방식의 성장", gold, 19);
    const wchar_t* labels[] = {L"힘", L"지능", L"민첩"};
    for (int i = 0; i < 3; ++i)
    {
        const GrowthStat& stat = m_Player.growth[i];
        const float y = 68.f + i * 39;
        text(width - 232, y, std::wstring(labels[i]) + L"  Lv." + std::to_wstring(stat.Level()), paper, 16);
        text(width - 113, y, number(stat.Progress()) + L" / 10", muted, 14);
        box(width - 232, y + 25, 198, 4, {.15f, .18f, .17f, 1});
        box(width - 232, y + 25, 198 * stat.Progress() / 10.f, 4, gold);
    }

    if (m_NoticeSeconds > 0)
    {
        panel(324, 18, width - 584, 116);
        text(337, 30, L"남겨진 흔적", gold, 16);
        text(337, 57, m_Notice, paper, 15, width - 610);
    }

    const Target target = m_PanelOpen ? m_Interaction : FindTarget();
    auto name = [](Prop prop) -> const wchar_t*
    {
        switch (prop)
        {
            case Prop::Tree:
                return L"마른 가지가 쌓인 나무";
            case Prop::Rock:
                return L"문양이 새겨진 돌";
            case Prop::House:
                return L"바람이 새는 집";
            case Prop::Fire:
                return L"길가의 모닥불";
            case Prop::Villager:
                return L"겨울을 걱정하는 주민";
            default:
                return L"";
        }
    };
    if (!m_PanelOpen && !m_JournalOpen)
    {
        panel(width * .5f - 285, height - 100, 570, 80);
        text(width * .5f - 268,
             height - 89,
             target.prop == Prop::None ? L"사거리 안의 적을 자동 공격합니다. 드랍 아이템 가까이 이동하세요."
                                       : std::wstring(L"[E] ") + name(target.prop),
             gold,
             18);
        text(width * .5f - 268,
             height - 56,
             L"WASD 이동 · E 행동 · J 기록 · H 후처리 · [ ] 노출 · Esc 종료",
             muted,
             14);
    }
    if (m_PanelOpen)
    {
        const ObjectState& state = StateAt(target.key);
        const float x = width * .5f - 360, y = height - 304;
        panel(x, y, 720, 284);
        text(x + 20, y + 14, name(target.prop), gold, 22);
        std::wstring description, options[3];
        switch (target.prop)
        {
            case Prop::Tree:
                description = L"나무는 아직 살아 있습니다. 떨어진 가지로 누군가의 밤을 덥힐 수 있습니다.";
                options[0] = state.gathered ? L"1  가지를 모두 거두었습니다"
                                            : L"1  마른 가지 모으기  |  기력 -10 / 장작 +2 / 힘 경험 +2";
                break;
            case Prop::Rock:
                description = L"거친 돌 표면에 얼굴 없는 인물이 새겨져 있습니다. 누구를 기억하는 표식일까요?";
                options[0] = state.gathered ? L"1  돌을 이미 모았습니다"
                                            : L"1  돌 모으기  |  기력 -12 / 돌 +1 / 힘 경험 +3";
                options[1] = state.studied ? L"2  문양을 기억하고 있습니다"
                                           : L"2  문양 조사하기  |  지능 경험 +3 / 단서를 기록";
                break;
            case Prop::Fire:
                description =
                    state.helped
                        ? L"당신이 보탠 장작이 타오릅니다. 이 온기는 다음 나그네에게도 남을 것입니다."
                        : L"불은 작지만 아직 꺼지지 않았습니다. 잠시 쉬거나 다음 사람을 위해 온기를 "
                          L"남기세요.";
                options[0] = L"1  숨 고르기  |  체력 +15 / 기력 +30";
                options[1] = state.helped ? L"2  이미 온기를 나누었습니다"
                                          : L"2  장작 보태기  |  장작 -1 / 희망 +8 / 선 +3";
                break;
            case Prop::House:
                description =
                    state.repaired
                        ? L"고친 벽 안쪽에서 조용한 생활 소리가 들립니다. 오늘 밤은 조금 덜 추울 것입니다."
                        : (state.robbed
                               ? L"뜯겨 나간 자리로 바람이 스며듭니다. 당신의 선택이 이 집에 남았습니다."
                               : L"벽 틈새로 바람이 들어갑니다. 창 안에는 누군가의 생활이 남아 있습니다.");
                options[0] = (state.repaired || state.robbed)
                                 ? L"1  이 집에 남긴 선택이 기록되어 있습니다"
                                 : L"1  벽 수리하기  |  장작 -2 / 돌 -1 / 기력 -15 / 선 +8";
                options[1] = (state.repaired || state.robbed)
                                 ? L"2  이 집에 남긴 선택이 기록되어 있습니다"
                                 : L"2  살림 뜯어가기  |  장작·돌 +1 / 체력 -5 / 기력 -8 / 악 +8";
                break;
            case Prop::Villager:
                description =
                    state.robbed
                        ? L"주민은 당신을 피해 얼굴을 돌립니다."
                        : (state.helped
                               ? L"“장작을 나눠 준 일을 기억하오. 아직 이곳에도 좋은 사람이 남았구려.”"
                               : L"“밤마다 집이 식어 가오. 그래도 아직 떠나지 못한 사람이 있소.”");
                description += L"  [신뢰 " + std::to_wstring(state.trust) + L"]";
                options[0] = L"1  이야기 듣기  |  기억과 관계";
                options[1] = (state.helped || state.robbed)
                                 ? L"2  이 주민과의 선택이 기록되어 있습니다"
                                 : L"2  장작 나누기  |  장작 -2 / 신뢰 +3 / 희망 +10 / 선 +6";
                options[2] = (state.helped || state.robbed)
                                 ? L"3  이 주민과의 선택이 기록되어 있습니다"
                                 : L"3  장작 빼앗기  |  기력 -8 / 장작 +1 / 신뢰 -4 / 악 +10";
                break;
            default:
                break;
        }
        text(x + 20, y + 51, description, paper, 17, 680);
        for (int i = 0; i < 3; ++i)
        {
            text(
                x + 20, y + 119 + i * 35.f, options[i], i == 2 ? Color{.84f, .56f, .46f, 1} : paper, 16, 680);
        }
        text(
            x + 20, y + 248, L"숫자 키로 선택  ·  E / Esc 닫기  ·  세상과 전투는 계속 진행됩니다", muted, 14);
    }
    if (m_JournalOpen)
    {
        const float x = width * .5f - 372, y = height * .5f - 226;
        panel(x, y, 744, 452);
        text(x + 20, y + 16, L"삶의 기록 — 언젠가 태어날 생명의 바탕", gold, 23);
        text(x + 20,
             y + 54,
             L"최근 기록 64개를 이번 플레이 동안 보관합니다. 아래에는 최근 5개를 펼칩니다.",
             muted,
             15);
        for (int i = 0; i < 3; ++i)
        {
            std::wostringstream rate;
            rate << labels[i] << L"  " << std::fixed << std::setprecision(1);
            if (m_Player.livedSeconds < 60)
            {
                rate << L"성장 관측 중";
            }
            else
            {
                rate << (m_Player.growth[i].experience / m_Player.livedSeconds * 60) << L" XP/분";
            }
            text(x + 20 + i * 235.f, y + 87, rate.str(), paper, 16);
        }
        if (m_Player.events.empty())
        {
            text(x + 20, y + 140, L"아직 기록이 없습니다. 누군가의 이야기에 귀를 기울여 보세요.", paper, 18);
        }
        int row = 0;
        for (const LifeEvent& event : m_Player.events)
        {
            if (row >= 5)
            {
                break;
            }
            const auto minute = static_cast<int>(event.seconds / 60);
            text(x + 20,
                 y + 132 + row * 54.f,
                 L"[" + std::to_wstring(minute) + L"분] " + event.description,
                 paper,
                 15,
                 700);
            ++row;
        }
        text(x + 20,
             y + 411,
             L"J / Esc 닫기  ·  세상과 전투는 계속 진행됩니다. 성장률은 실제 진행 시간 기준입니다.",
             muted,
             14);
    }
}
