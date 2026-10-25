#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <cmath>

int World::NearestNpc(double range) const
{
    int id = 0;
    for (const auto& npc : m_Npcs)
    {
        const double distance = std::hypot(npc.x - m_PlayerX, npc.y - m_PlayerY);
        if (npc.alive && distance < range && ClearShot(m_PlayerX, m_PlayerY, npc.x, npc.y))
        {
            range = distance;
            id = npc.id;
        }
    }
    return id;
}

void World::TogglePK()
{
    m_PK = !m_PK;
    m_Notice = m_PK ? L"PK 활성화. Tab으로 대상을 고른 뒤 F로 공격합니다. 목격·신고와 원한이 남습니다."
                    : L"PK 해제. 주민을 공격하지 않습니다.";
    m_NoticeSeconds = 7;
}

void World::CycleNpc()
{
    std::vector<int> candidates;
    for (const auto& npc : m_Npcs)
    {
        if (m_SocietyPanel || (npc.alive && std::hypot(npc.x - m_PlayerX, npc.y - m_PlayerY) < 10))
        {
            candidates.push_back(npc.id);
        }
    }
    if (candidates.empty())
    {
        m_SelectedNpc = 0;
        return;
    }
    const auto current = std::find(candidates.begin(), candidates.end(), m_SelectedNpc);
    m_SelectedNpc =
        current == candidates.end() || current + 1 == candidates.end() ? candidates.front() : *(current + 1);
}

void World::ToggleSociety()
{
    m_SocietyPanel = !m_SocietyPanel;
    m_TalkingNpc = 0;
    m_PanelOpen = m_JournalOpen = false;
    if (!m_SelectedNpc && !m_Npcs.empty())
    {
        m_SelectedNpc = m_Npcs.front().id;
    }
}

void World::AttackNpc()
{
    if (m_Defeated || m_PlayerAttackIn > 0)
    {
        return;
    }
    if (!m_PK)
    {
        m_Notice = L"주민 공격은 K로 PK를 켠 뒤 F를 누르세요.";
        m_NoticeSeconds = 4;
        return;
    }
    auto* victim = Npc(m_SelectedNpc ? m_SelectedNpc : NearestNpc(3));
    if (!victim || !victim->alive || std::hypot(victim->x - m_PlayerX, victim->y - m_PlayerY) > 3 ||
        !ClearShot(m_PlayerX, m_PlayerY, victim->x, victim->y))
    {
        m_Notice = L"선택한 주민에게 3타일 이내로 접근하세요. Tab으로 주변 대상을 바꿉니다.";
        m_NoticeSeconds = 4;
        return;
    }
    m_TalkingNpc = 0;
    m_PanelOpen = m_JournalOpen = m_SocietyPanel = false;
    m_PlayerAttackIn = m_Player.ShotCooldown();
    if (victim->threat != m_PlayerPersonId || victim->threatTime <= 0)
    {
        Crime(m_PlayerPersonId, *victim);
        ++m_Player.raids;
        if (m_Player.health < 25 && m_Player.food == 0)
        {
            ++m_Player.desperateThefts;
        }
        m_Player.morality -= 8;
        m_PlayerRelations[victim->id].grievance += 4;
        Record(Key(static_cast<Coord>(victim->x), static_cast<Coord>(victim->y)),
               L"주민 " + victim->name + L"을(를) 공격했다. 현재 인물의 책임으로 기록된다.");
    }
    victim->health -= m_Player.Damage();
    victim->decisionIn = 0;
    victim->conversation = 0;
    victim->hitFlash = .25f;
    m_Player.emotion = L"폭력 뒤의 긴장";
    m_Player.Clamp();
    if (victim->health <= 0)
    {
        NpcDied(*victim, m_PlayerPersonId);
    }
}

void World::ChooseNpc(int choice)
{
    auto* npc = Npc(m_TalkingNpc);
    if (!npc || !npc->alive || m_Defeated)
    {
        m_TalkingNpc = 0;
        return;
    }
    if (std::hypot(npc->x - m_PlayerX, npc->y - m_PlayerY) > 2.5 ||
        !ClearShot(m_PlayerX, m_PlayerY, npc->x, npc->y))
    {
        m_Notice = L"주민이 이동했습니다. 다시 가까이 다가가세요.";
        m_NoticeSeconds = 4;
        m_TalkingNpc = 0;
        return;
    }
    if (m_ActionCooldown > 0)
    {
        return;
    }
    auto& relation = npc->relations[m_PlayerPersonId];
    const int town = TownAt(npc->x, npc->y);
    const int price = m_Towns[town >= 0 ? town : npc->home].Price();
    const bool hostile = relation.grievance > 20 || npc->threat == m_PlayerPersonId;
    std::wstring message;
    if (choice == 1)
    {
        message = npc->name + L": “지금은 " + GoalName(npc->goal) + L"이(가) 필요하오.”";
        if (npc->inherited)
        {
            message += L" 같은 이름의 이전 삶을 기억하지만 별개의 인물이다.";
        }
        if (!npc->memories.empty())
        {
            const auto& memory = npc->memories.front();
            message += memory.source == KnowledgeSource::Report ? L" 들은 이야기: " : L" 기억: ";
            message += memory.description;
        }
        npc->conversation = 8;
        m_Player.growth[1].Add(.2f);
        relation.trust += .2f;
    }
    else if (choice == 2)
    {
        if (hostile)
        {
            message = L"원한 때문에 거래를 거절했다.";
        }
        else if (town < 0)
        {
            message = L"거래는 마을 시장 안에서 할 수 있다.";
        }
        else if (npc->food <= 0 || m_Player.gold < price)
        {
            message = L"상대의 식량 또는 내 금화가 부족하다.";
        }
        else
        {
            --npc->food;
            ++m_Player.food;
            m_Player.gold -= price;
            npc->gold += price;
            ++m_Player.trades;
            m_Player.emotion = L"거래로 이어진 작은 신뢰";
            relation.trust += 1;
            m_PlayerRelations[npc->id].trust += 1;
            message = npc->name + L"에게 식량 1개를 샀다. 금화 -" + std::to_wstring(price);
        }
    }
    else if (choice == 3)
    {
        if (hostile)
        {
            message = L"원한 때문에 거래를 거절했다.";
        }
        else if (town < 0)
        {
            message = L"거래는 마을 시장 안에서 할 수 있다.";
        }
        else if ((m_Player.food <= 0 && m_Player.goods <= 0) || npc->gold < price)
        {
            message = L"내 식량·전리품 또는 상대의 금화가 부족하다.";
        }
        else
        {
            if (m_Player.goods > 0)
            {
                --m_Player.goods;
                ++npc->goods;
            }
            else
            {
                --m_Player.food;
                ++npc->food;
            }
            m_Player.gold += price;
            npc->gold -= price;
            ++m_Player.trades;
            m_Player.emotion = L"오늘의 수입을 마련한 안도";
            relation.trust += 1;
            m_PlayerRelations[npc->id].trust += 1;
            message = npc->name + L"에게 물품 1개를 팔았다.";
        }
    }
    else if (choice == 4)
    {
        if (m_Player.food <= 0)
        {
            message = L"나눌 식량이 없다. V로 공동 밭에서 일할 수 있다.";
        }
        else
        {
            --m_Player.food;
            ++npc->food;
            ++m_Player.gifts;
            m_Player.emotion = L"식량과 함께 나눈 온기";
            relation.trust += 6;
            relation.obligation += 1;
            relation.grievance = (std::max)(0.f, relation.grievance - 4);
            m_PlayerRelations[npc->id].attachment += 3;
            m_Player.morality += 3;
            message = npc->name + L"에게 식량을 나누었다. 서로의 관계가 달라졌다.";
            if (m_Player.promiseTarget == npc->id)
            {
                m_Player.promiseTarget = 0;
                m_Player.hope += 8;
                message += L" 전달 약속도 지켰다.";
            }
        }
    }
    else if (choice == 5)
    {
        if (const auto* recipient = Npc(m_Player.promiseTarget))
        {
            if (!recipient->alive)
            {
                m_Player.promiseTarget = 0;
            }
        }
        if (m_Player.promiseTarget)
        {
            message = L"이미 맡은 식량 전달 약속부터 이행하세요.";
        }
        else
        {
            for (const auto& recipient : m_Npcs)
            {
                if (recipient.alive && recipient.home != npc->home &&
                    recipient.profession == Profession::Farmer)
                {
                    m_Player.promiseTarget = recipient.id;
                    message = recipient.name +
                              L"에게 식량 1개를 전하겠다고 약속했다. E 대화 → 4 나눔으로 이행한다.";
                    break;
                }
            }
            if (message.empty())
            {
                message = L"지금 전달할 사람이 없다.";
            }
        }
    }
    else
    {
        return;
    }
    m_ActionCooldown = 1;
    m_Player.Clamp();
    Record(Key(static_cast<Coord>(npc->x), static_cast<Coord>(npc->y)), message);
    SocietyEvent("player_interaction", m_PlayerPersonId, npc->id, message, npc->x, npc->y);
}

void World::WorkNearby()
{
    if (m_Defeated || m_ActionCooldown > 0)
    {
        return;
    }
    for (auto& plot : m_Farms)
    {
        if (std::hypot(plot.x - m_PlayerX, plot.y - m_PlayerY) >= 2.5 ||
            !ClearShot(m_PlayerX, m_PlayerY, plot.x, plot.y))
        {
            continue;
        }
        auto* owner = Npc(plot.owner);
        if (!owner || !owner->alive || owner->retired)
        {
            m_Notice = L"주인이 돌아올 때까지 밭과 수확물을 남겨 둡니다.";
        }
        else if (m_Player.stamina < 8)
        {
            m_Notice = L"밭을 도우려면 기력이 8 이상 필요합니다.";
        }
        else if (plot.phase == CropPhase::Tilled || plot.phase == CropPhase::Ripe || plot.care >= 1)
        {
            m_Notice = L"지금은 농부의 파종·수확을 기다리면 됩니다.";
        }
        else
        {
            m_Player.stamina -= 8;
            m_ActionCooldown = 3;
            ++m_Player.farms;
            m_Player.growth[0].Add(1);
            if (plot.phase == CropPhase::Planned)
            {
                if (++plot.buildWork >= 3)
                {
                    plot.phase = CropPhase::Tilled;
                    SocietyEvent("farm_create",
                                 m_PlayerPersonId,
                                 owner->id,
                                 plot.name + L"의 개간을 마쳤다.",
                                 plot.x,
                                 plot.y);
                }
            }
            else
            {
                plot.care = (std::min)(1.f, plot.care + .2f);
            }
            owner->relations[m_PlayerPersonId].trust += 1;
            m_Player.emotion = L"이웃의 삶을 돕는 작은 보람";
            m_Notice = plot.name + L"에서 일을 도왔다. 수확물은 농부의 창고에 남는다.";
            Record(Key(static_cast<Coord>(plot.x), static_cast<Coord>(plot.y)), m_Notice);
            SocietyEvent("farm_help", m_PlayerPersonId, owner->id, m_Notice, plot.x, plot.y);
            m_Player.Clamp();
        }
        m_NoticeSeconds = 5;
        return;
    }
    ResourceSite* closest = nullptr;
    for (auto& site : m_Sites)
    {
        if (std::hypot(site.x - m_PlayerX, site.y - m_PlayerY) < 2.5 &&
            ClearShot(m_PlayerX, m_PlayerY, site.x, site.y))
        {
            closest = &site;
            break;
        }
    }
    if (closest)
    {
        if (closest->stock < 1 || m_Player.stamina < 8)
        {
            m_Notice = L"자원이 회복될 때까지 기다리거나 기력을 회복하세요.";
            m_NoticeSeconds = 4;
            return;
        }
        --closest->stock;
        m_Player.stamina -= 8;
        m_ActionCooldown = 3;
        if (closest->kind == 2)
        {
            ++m_Player.studies;
            m_Player.emotion = L"알 수 없는 삶의 이치를 향한 호기심";
            m_Player.growth[1].Add(2);
            m_Player.hope += 1;
        }
        else
        {
            m_Player.emotion = L"스스로 양식을 마련한 안도";
            m_Player.food += closest->kind == 0 ? 3 : 2;
            m_Player.growth[0].Add(1);
            if (closest->kind == 0)
            {
                ++m_Player.farms;
            }
            if (closest->kind == 1)
            {
                ++m_Player.hunts;
                ++m_Player.goods;
                HurtPlayer(3);
                AddExperience(3);
            }
        }
        Record(Key(static_cast<Coord>(closest->x), static_cast<Coord>(closest->y)),
               closest->name + L"에서 활동했다. 같은 자원을 NPC와 함께 사용한다.");
    }
    else if (m_Player.food > 0)
    {
        --m_Player.food;
        m_Player.health += 22;
        m_Player.stamina += 25;
        m_ActionCooldown = 3;
        m_Notice = L"식량을 먹고 체력과 기력을 회복했다.";
        m_NoticeSeconds = 4;
    }
    else
    {
        m_Notice = L"식량이 없습니다. 공동 밭·사냥터·유적 표식 가까이에서 V를 누르세요.";
        m_NoticeSeconds = 5;
    }
    m_Player.Clamp();
}

void World::CreateHeir()
{
    if (!m_HeirPending)
    {
        return;
    }
    m_HeirPending = false;
    SocietyNpc heir;
    heir.id = m_NextPersonId++;
    heir.name = m_Player.name;
    heir.inherited = true;
    heir.home = NearestTown(m_PlayerX, m_PlayerY);
    heir.appearanceTown = heir.home;
    heir.destinationTown = heir.home;
    heir.x = m_Towns[heir.home].x;
    heir.y = m_Towns[heir.home].y + 1;
    heir.destinationX = heir.x;
    heir.destinationY = heir.y;
    const float observations = static_cast<float>(m_Player.raids + m_Player.gifts + m_Player.trades +
                                                  m_Player.studies + m_Player.hunts + m_Player.farms + 5);
    const float predation = (std::max)(0.f, m_Player.raids - m_Player.desperateThefts * .7f) / observations;
    heir.personality.aggression = (std::min)(1.f, .2f + predation * 1.7f);
    heir.personality.greed = (std::min)(1.f, .35f + predation + m_Player.trades / observations * .3f);
    heir.personality.empathy = (std::max)(.05f, .45f + m_Player.gifts / observations - predation);
    heir.personality.curiosity = (std::min)(1.f, .35f + m_Player.studies / observations);
    heir.personality.loyalty = (std::min)(1.f, .4f + m_Player.gifts / observations);
    heir.morality = m_Player.morality;
    heir.profession =
        predation > .25f
            ? Profession::Bandit
            : (m_Player.studies > m_Player.trades
                   ? Profession::Scholar
                   : (m_Player.gifts > m_Player.hunts
                          ? Profession::Guard
                          : (m_Player.trades > m_Player.hunts ? Profession::Merchant : Profession::Hunter)));
    if (predation <= .25f &&
        m_Player.farms > m_Player.studies + m_Player.trades + m_Player.gifts + m_Player.hunts)
    {
        heir.profession = Profession::Farmer;
    }
    for (int i = 0; i < 3; ++i)
    {
        heir.learning[i] = (std::clamp)(.6f + m_Player.growth[i].experience /
                                                  static_cast<float>((std::max)(60.0, m_Player.livedSeconds)),
                                        .6f,
                                        2.f);
    }
    heir.strength = (m_Player.MaxHealth() - 70) * .5f;
    heir.agility = static_cast<float>(m_Player.growth[2].Level() + 4);
    heir.intelligence = static_cast<float>(m_Player.growth[1].Level() + 4);
    heir.maxHealth = heir.HealthCapacity();
    heir.health = heir.maxHealth * .45f;
    heir.emotion = m_Player.emotion;
    heir.life = m_Player.events;
    heir.relations = m_PlayerRelations;
    heir.promiseTarget = m_Player.promiseTarget;
    heir.gold = m_Player.gold;
    heir.food = m_Player.food;
    heir.goods = m_Player.goods;
    heir.wood = m_Player.wood;
    heir.stone = m_Player.stone;
    m_Player.gold = m_Player.food = m_Player.goods = m_Player.wood = m_Player.stone = 0;
    Remember(heir,
             {m_SocietyTime,
              m_PlayerPersonId,
              KnowledgeSource::Inherited,
              1,
              m_PlayerX,
              m_PlayerY,
              false,
              L"이전 삶의 감정: " + m_Player.emotion});
    size_t active = 0;
    for (auto& npc : m_Npcs)
    {
        if (npc.inherited && !npc.retired && npc.alive)
        {
            ++active;
        }
    }
    if (active >= 24)
    {
        for (auto& npc : m_Npcs)
        {
            if (npc.inherited && !npc.retired && npc.alive)
            {
                npc.retired = true;
                npc.decisionIn = 0;
                SocietyEvent("retire",
                             npc.id,
                             0,
                             npc.name + L"이(가) 고향에서 쉬기로 했다. 기록과 소유품은 남는다.",
                             npc.x,
                             npc.y,
                             true);
                break;
            }
        }
    }
    m_SelectedNpc = heir.id;
    m_Npcs.push_back(std::move(heir));
    EnsureHome(m_Npcs.back());
    EnsureFarm(m_Npcs.back());
    UpdateTownPolitics(0);
    SocietyEvent(
        "inheritance",
        m_SelectedNpc,
        m_PlayerPersonId,
        m_Player.name +
            L"이라는 이름의 새로운 NPC가 마을에서 태어났다. 이전 인물의 범죄 책임은 자동 승계되지 않는다.",
        m_PlayerX,
        m_PlayerY,
        true);
    m_Notice =
        L"당신의 이름과 삶은 NPC에게 남았다. R로 새로운 여행자를 시작하면 같은 세계에서 재회할 수 있다.";
    m_NoticeSeconds = 100;
}

void World::NewLife()
{
    if (!m_Defeated)
    {
        return;
    }
    CreateHeir();
    ++m_LifeNumber;
    m_PlayerPersonId = m_NextPersonId++;
    m_Player = PlayerState{};
    m_Player.name = L"여행자 " + std::to_wstring(m_LifeNumber);
    m_Player.gold = m_Player.food = 0;
    m_PlayerRelations.clear();
    m_PlayerX = m_CameraX = 4.5;
    m_PlayerY = m_CameraY = 3.5;
    m_Defeated = false;
    m_PK = false;
    m_TalkingNpc = 0;
    m_PanelOpen = m_JournalOpen = m_SocietyPanel = false;
    m_Invulnerability = 5;
    m_Projectiles.clear();
    m_Notice =
        L"새 삶이 시작되었다. 밭에서 식량을 얻고 이전 삶의 이름을 찾아보세요. 세계는 초기화되지 않았습니다.";
    m_NoticeSeconds = 12;
}
