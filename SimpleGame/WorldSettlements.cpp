#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <cmath>
#include <queue>

void World::InitializeSettlements()
{
    const wchar_t* names[] = {
        L"잔등 마을", L"귀환로 쉼터", L"붉은 성채", L"잉크골", L"검은 장터", L"사슴숲", L"새벽 들판"};
    const wchar_t* characters[] = {L"협동과 농경",
                                   L"상업과 교류",
                                   L"무력과 규율",
                                   L"연구와 교육",
                                   L"힘과 약탈",
                                   L"사냥과 기민함",
                                   L"연대와 재건"};
    const int offsets[][2] = {{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, -1}};
    const float morality[] = {55, 15, 5, 45, -55, 0, 65};
    const int specialty[] = {0, 1, 0, 1, 0, 2, 1};
    m_Roads = {{0, 1}, {0, 2}, {0, 3}, {0, 4}, {1, 5}, {3, 5}, {2, 6}, {4, 6}};
    for (int i = 0; i < TownCount; ++i)
    {
        auto& town = m_Towns[i];
        town = Settlement{};
        town.name = names[i];
        town.character = characters[i];
        town.x = 4.5 + offsets[i][0] * 96;
        town.y = 3.5 + offsets[i][1] * 96;
        const int food[] = {240, 100, 85, 110, 75, 180, 70};
        town.food = food[i];
        town.treasury = 900;
        town.goods = 15;
        const float knowledge[] = {0, 10, 8, 24, 2, 4, 12};
        town.knowledge = knowledge[i];
        town.specialty = specialty[i];
        town.idealMorality = town.averageMorality = morality[i];
        town.fieldSite = static_cast<int>(m_Sites.size());
        m_Sites.push_back({town.name + L" 공동 밭", town.x - 20, town.y + 12, 0, 60, 60});
        town.huntSite = static_cast<int>(m_Sites.size());
        m_Sites.push_back({town.name + L" 사냥터", town.x + 23, town.y - 13, 1, 30, 30});
        town.ruinSite = static_cast<int>(m_Sites.size());
        m_Sites.push_back({town.name + L" 유적", town.x - 22, town.y - 21, 2, 30, 30});
        GenerateVillageLayout(i);
    }
}

int World::NearestTown(double x, double y) const
{
    int result = 0;
    double best = 1e30;
    for (int i = 0; i < TownCount; ++i)
    {
        const double distance = std::hypot(x - m_Towns[i].x, y - m_Towns[i].y);
        if (distance < best)
        {
            best = distance;
            result = i;
        }
    }
    return result;
}

int World::ActivitySite(const SocietyNpc& npc, int kind) const
{
    const int town = kind == 1 && npc.assignmentTown >= 0 ? npc.assignmentTown : npc.home;
    return kind == 0 ? m_Towns[town].fieldSite
                     : (kind == 1 ? m_Towns[town].huntSite : m_Towns[town].ruinSite);
}

int World::VacantHouse(int town, int person) const
{
    for (size_t i = 0; i < m_Houses.size(); ++i)
    {
        const auto& house = m_Houses[i];
        if (house.town == town && house.owner == 0 && (house.reservedFor == 0 || house.reservedFor == person))
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void World::EnsureHome(SocietyNpc& npc)
{
    if (npc.house >= 0 || !npc.alive)
    {
        return;
    }
    int house = VacantHouse(npc.home, npc.id);
    if (house < 0)
    {
        for (int town = 0; town < TownCount && house < 0; ++town)
        {
            house = VacantHouse(town, npc.id);
            if (house >= 0)
            {
                if (town != npc.home)
                {
                    if (m_Towns[npc.home].leader == npc.id)
                    {
                        m_Towns[npc.home].leader = 0;
                    }
                    if (npc.farm >= 0)
                    {
                        m_Farms[npc.farm].owner = 0;
                        npc.farm = -1;
                    }
                }
                npc.home = npc.destinationTown = town;
            }
        }
    }
    if (house >= 0)
    {
        npc.house = house;
        m_Houses[house].owner = npc.id;
        m_Houses[house].reservedFor = 0;
    }
}

bool World::OnIntertownRoad(double x, double y) const
{
    for (const auto& road : m_Roads)
    {
        const auto& a = m_Towns[road.first];
        const auto& b = m_Towns[road.second];
        if (x >= (std::min)(a.x, b.x) - 1.5 && x <= (std::max)(a.x, b.x) + 1.5 &&
            y >= (std::min)(a.y, b.y) - 1.5 && y <= (std::max)(a.y, b.y) + 1.5)
        {
            return true;
        }
    }
    return false;
}

std::vector<int> World::TownRoute(int start, int finish) const
{
    std::array<int, TownCount> previous;
    previous.fill(-1);
    std::queue<int> open;
    previous[start] = start;
    open.push(start);
    while (!open.empty() && previous[finish] < 0)
    {
        const int at = open.front();
        open.pop();
        for (const auto& road : m_Roads)
        {
            const int next = road.first == at ? road.second : (road.second == at ? road.first : -1);
            if (next >= 0 && previous[next] < 0)
            {
                previous[next] = at;
                open.push(next);
            }
        }
    }
    std::vector<int> result;
    if (previous[finish] < 0)
    {
        return result;
    }
    for (int at = finish; at != start; at = previous[at])
    {
        result.push_back(at);
    }
    result.push_back(start);
    std::reverse(result.begin(), result.end());
    return result;
}

float World::TownAffinity(const SocietyNpc& npc, int town) const
{
    const auto& village = npc.knownTowns[town];
    if (!village.known)
    {
        return -1e20f;
    }
    const float alignment = -std::abs(npc.morality - village.morality) * .5f;
    const float ambition = village.strength * (.2f + npc.personality.aggression) +
                           village.intelligence * (.2f + npc.personality.curiosity) +
                           village.agility * (.2f + npc.personality.caution);
    const float security = m_Towns[npc.home].relations[town] * .12f;
    const float foodSecurity = (std::min)(180, village.food) * .08f;
    return alignment + ambition * .7f + village.maintenance * .04f + security + foodSecurity;
}

void World::UpdateTownPolitics(float seconds)
{
    for (int townIndex = 0; townIndex < TownCount; ++townIndex)
    {
        auto& town = m_Towns[townIndex];
        town.residents = 0;
        town.averageMorality = town.averageStrength = town.averageIntelligence = town.averageAgility = 0;
        SocietyNpc* leader = nullptr;
        float best = -1e20f;
        for (auto& npc : m_Npcs)
        {
            if (!npc.alive || npc.retired || npc.home != townIndex)
            {
                continue;
            }
            ++town.residents;
            town.averageMorality += npc.morality;
            town.averageStrength += npc.strength;
            town.averageIntelligence += npc.intelligence;
            town.averageAgility += npc.agility;
            if (npc.migrationTown >= 0)
            {
                continue;
            }
            const float stats[] = {npc.strength, npc.intelligence, npc.agility};
            const float score = stats[town.specialty] * 2 + npc.intelligence + npc.personality.loyalty * 8 +
                                npc.personality.empathy * 4 -
                                std::abs(npc.morality - town.idealMorality) * .15f;
            if (score > best || (score == best && leader && npc.id < leader->id))
            {
                leader = &npc;
                best = score;
            }
        }
        if (town.residents > 0)
        {
            town.averageMorality /= town.residents;
            town.averageStrength /= town.residents;
            town.averageIntelligence /= town.residents;
            town.averageAgility /= town.residents;
        }
        for (auto& resident : m_Npcs)
        {
            if (resident.alive && TownAt(resident.x, resident.y) == townIndex)
            {
                resident.knownTowns[townIndex] = {true,
                                                  town.averageMorality,
                                                  town.averageStrength,
                                                  town.averageIntelligence,
                                                  town.averageAgility,
                                                  town.maintenance,
                                                  town.food, town.Price()};
            }
        }
        const int nextLeader = leader ? leader->id : 0;
        const int oldPalette = town.architectureMorality > 25 ? 1 : (town.architectureMorality < -25 ? -1 : 0);
        town.architectureMorality = leader ? town.averageMorality * .4f + leader->morality * .6f
                                           : town.averageMorality;
        const int palette = town.architectureMorality > 25 ? 1 : (town.architectureMorality < -25 ? -1 : 0);
        if (palette != oldPalette)
        {
            PerformanceLog::Get().Event("society/architecture",
                "town=" + std::to_string(townIndex) + " leader=" + std::to_string(nextLeader) +
                " morality=" + std::to_string(town.architectureMorality) + " palette=" + std::to_string(palette));
        }
        const float technology = town.averageIntelligence + town.knowledge * .15f + town.maintenance * .02f;
        // Construction upgrades persist; knowledge decay does not repeatedly rebuild the boundary.
        const int nextTechnology = technology >= 15 ? 3 : (technology >= 8 ? 2 : 1);
        if (nextTechnology > town.technology)
        {
            town.technology = nextTechnology;
            PerformanceLog::Get().Event("society/technology",
                "town=" + std::to_string(townIndex) + " tier=" + std::to_string(town.technology) +
                " score=" + std::to_string(technology));
        }
        if (town.leader != nextLeader)
        {
            town.leader = nextLeader;
            SocietyEvent("leader",
                         nextLeader,
                         0,
                         town.name + L" 이장: " + (leader ? leader->name : L"공석"),
                         town.x,
                         town.y,
                         true);
        }
        if (!leader)
        {
            continue;
        }
        const Personality example = leader->personality;
        const float blend = (std::min)(.08f, seconds / 600.f);
        for (auto& npc : m_Npcs)
        {
            if (!npc.alive || npc.retired || npc.home != townIndex || npc.id == nextLeader ||
                TownAt(npc.x, npc.y) != townIndex)
            {
                continue;
            }
            npc.personality.aggression += (example.aggression - npc.personality.aggression) * blend;
            npc.personality.empathy += (example.empathy - npc.personality.empathy) * blend;
            npc.personality.greed += (example.greed - npc.personality.greed) * blend;
            npc.personality.loyalty += (example.loyalty - npc.personality.loyalty) * blend;
            npc.personality.curiosity += (example.curiosity - npc.personality.curiosity) * blend;
            npc.personality.caution += (example.caution - npc.personality.caution) * blend;
            if (seconds > 0 && npc.morality != leader->morality)
            {
                npc.morality += npc.morality < leader->morality ? 1 : -1;
            }
        }
    }
}

void World::ReleaseMigration(SocietyNpc& npc)
{
    if (npc.reservedHouse >= 0 && m_Houses[npc.reservedHouse].reservedFor == npc.id)
    {
        m_Houses[npc.reservedHouse].reservedFor = 0;
    }
    npc.migrationTown = npc.reservedHouse = -1;
}

void World::OfferRegionalGoals(SocietyNpc& npc,
                               const std::function<void(NpcGoal, float, double, double, int)>& offer)
{
    OfferExpeditionGoal(npc, offer);
    if (npc.migrationTown >= 0)
    {
        const auto& house = m_Houses[npc.reservedHouse];
        offer(NpcGoal::Migrate, 115, house.doorX, house.doorY, 0);
    }
    for (const auto& message : m_Messages)
    {
        if (message.carrier == npc.id && !message.delivered)
        {
            const auto board = Workplace(message.destination, Profession::Merchant);
            offer(NpcGoal::Courier, 110, board.first, board.second, 0);
            break;
        }
    }
}

void World::QueueTownMessage(
    int origin, int destination, int kind, int subject, int author, double evidenceTime)
{
    if (origin == destination || m_Messages.size() >= 256 || m_Towns[origin].treasury < 2)
    {
        return;
    }
    for (const auto& pending : m_Messages)
    {
        if (pending.origin == origin && pending.destination == destination && pending.kind == kind &&
            pending.subject == subject && pending.expires > m_SocietyTime)
        {
            return;
        }
    }
    const auto board = Workplace(origin, Profession::Merchant);
    TownMessage message;
    message.id = m_NextMessageId++;
    message.origin = origin;
    message.destination = destination;
    message.author = author;
    message.subject = subject;
    message.kind = kind;
    message.evidenceTime = evidenceTime;
    message.created = m_SocietyTime;
    message.expires = m_SocietyTime + 600;
    message.fee = 2;
    const auto& source = m_Towns[origin];
    message.information = {true,
                           source.averageMorality,
                           source.averageStrength,
                           source.averageIntelligence,
                           source.averageAgility,
                           source.maintenance,
                           source.food, source.Price()};
    message.x = board.first;
    message.y = board.second;
    m_Towns[origin].treasury -= message.fee;
    m_Messages.push_back(message);
    SocietyEvent(
        "letter_post",
        author,
        subject,
        L"#" + std::to_wstring(message.id) + L" " + m_Towns[origin].name + L" → " +
            m_Towns[destination].name +
            (kind == 1 ? L" 현상 수배서 접수" : (kind == 2 ? L" 사냥 지원 의뢰 접수" : L" 편지 접수")),
        message.x,
        message.y);
}

void World::SendLetter()
{
    const int town = TownAt(m_PlayerX, m_PlayerY);
    if (town < 0 || m_Defeated || m_ActionCooldown > 0)
    {
        return;
    }
    const auto board = Workplace(town, Profession::Merchant);
    if (std::hypot(m_PlayerX - board.first, m_PlayerY - board.second) > 3)
    {
        m_Notice = L"마을 시장의 우편 게시판 가까이에서 B를 누르세요.";
    }
    else
    {
        int destination = -1;
        for (const auto& road : m_Roads)
        {
            if (road.first == town || road.second == town)
            {
                destination = road.first == town ? road.second : road.first;
                break;
            }
        }
        const unsigned int before = m_NextMessageId;
        if (destination >= 0)
        {
            QueueTownMessage(town, destination, 0, 0, m_PlayerPersonId);
        }
        m_Notice = m_NextMessageId != before
                       ? L"편지를 맡겼습니다. 상인이 우편함에서 받아 이웃 마을에 직접 전달합니다."
                       : L"이미 같은 목적지 편지가 있거나 마을의 우편 예산이 부족합니다.";
        m_ActionCooldown = 2;
    }
    m_NoticeSeconds = 6;
}

void World::UpdateRegion(float seconds)
{
    m_RegionAccumulator += seconds;
    if (m_RegionAccumulator < 1)
    {
        return;
    }
    const float elapsed = m_RegionAccumulator;
    m_RegionAccumulator = 0;
    m_PoliticsIn -= elapsed;
    m_DispatchIn -= elapsed;
    UpdateRegionalLife(elapsed);
    if (m_PoliticsIn <= 0)
    {
        UpdateTownPolitics(30);
        m_PoliticsIn = 30;
    }
    for (auto it = m_Messages.begin(); it != m_Messages.end();)
    {
        if (it->expires <= m_SocietyTime)
        {
            m_Towns[it->origin].treasury += it->fee;
            SocietyEvent("letter_expired",
                         it->carrier,
                         it->subject,
                         L"전달 기한이 끝나 우편 예산을 환급했다.",
                         it->x,
                         it->y);
            it = m_Messages.erase(it);
        }
        else
        {
            ++it;
        }
    }
    if (m_DispatchIn <= 0)
    {
        m_DispatchIn = 60;
        for (const auto& road : m_Roads)
        {
            for (int side = 0; side < 2; ++side)
            {
                const int from = side ? road.second : road.first;
                const int to = side ? road.first : road.second;
                QueueTownMessage(from, to, m_Towns[from].food < 130 ? 2 : 0);
            }
        }
    }
    for (auto& npc : m_Npcs)
    {
        if (!npc.alive || npc.retired)
        {
            continue;
        }
        npc.migrationIn -= elapsed;
        if (npc.migrationIn <= 0 && npc.migrationTown < 0 && npc.threatTime <= 0 &&
            m_Towns[npc.home].leader != npc.id && npc.assignmentTown < 0 &&
            npc.regionalIntent == RegionalIntent::None &&
            std::none_of(
                m_Messages.begin(),
                m_Messages.end(),
                [&](const TownMessage& message)
                {
                    return !message.delivered && message.carrier == npc.id;
                }))
        {
            npc.migrationIn = 180 + npc.id % 60;
            int preferred = npc.home;
            float best = TownAffinity(npc, npc.home) + 12;
            for (int town = 0; town < TownCount; ++town)
            {
                const float score = TownAffinity(npc, town);
                if (score > best && VacantHouse(town) >= 0)
                {
                    best = score;
                    preferred = town;
                }
            }
            if (preferred != npc.home)
            {
                npc.migrationTown = preferred;
                npc.reservedHouse = VacantHouse(preferred);
                m_Houses[npc.reservedHouse].reservedFor = npc.id;
                npc.decisionIn = 0;
                SocietyEvent("migration_start",
                             npc.id,
                             0,
                             npc.name + L"이(가) " + m_Towns[preferred].name +
                                 L"의 평균 성향과 능력을 보고 이주를 시작했다.",
                             npc.x,
                             npc.y);
            }
        }
        int carried = 0, deliveryTown = -1;
        for (const auto& message : m_Messages)
        {
            if (!message.delivered && message.carrier == npc.id)
            {
                ++carried;
                deliveryTown = message.destination;
            }
        }
        for (auto& message : m_Messages)
        {
            if (!message.delivered && message.carrier == 0 && npc.profession == Profession::Merchant &&
                npc.migrationTown < 0 && npc.regionalIntent == RegionalIntent::None &&
                npc.threatTime <= 0 && carried < 3 &&
                (deliveryTown < 0 || deliveryTown == message.destination) &&
                std::hypot(npc.x - message.x, npc.y - message.y) < 3 &&
                ClearShot(npc.x, npc.y, message.x, message.y))
            {
                message.carrier = npc.id;
                ++carried;
                deliveryTown = message.destination;
                npc.decisionIn = 0;
                SocietyEvent("letter_pickup",
                             npc.id,
                             message.subject,
                             npc.name + L"이(가) 우편 #" + std::to_wstring(message.id) +
                                 L" 운송 의뢰를 맡았다.",
                             npc.x,
                             npc.y);
            }
            const auto board = Workplace(message.destination, Profession::Merchant);
            if (!message.delivered ||
                std::find(npc.readMessages.begin(), npc.readMessages.end(), message.id) !=
                    npc.readMessages.end() ||
                std::hypot(npc.x - board.first, npc.y - board.second) > 4 ||
                !ClearShot(npc.x, npc.y, board.first, board.second))
            {
                continue;
            }
            npc.readMessages.push_back(message.id);
            npc.knownTowns[message.origin] = message.information;
            Remember(npc,
                     {m_SocietyTime,
                      message.author,
                      KnowledgeSource::Report,
                      .8f,
                      board.first,
                      board.second,
                      false,
                      m_Towns[message.origin].name + L"에서 온 편지와 의뢰를 읽었다."});
            if (npc.readMessages.size() > 256)
            {
                npc.readMessages.pop_front();
            }
            if (message.kind == 1 && npc.profession == Profession::Guard &&
                m_SocietyTime - message.evidenceTime < 600)
            {
                Remember(npc,
                         {message.evidenceTime,
                          message.subject,
                          KnowledgeSource::Report,
                          .85f,
                          board.first,
                          board.second,
                          true,
                          L"상인이 전달한 현상 수배서를 읽었다."});
                npc.decisionIn = 0;
            }
            if (message.kind == 2 && npc.profession == Profession::Hunter && npc.assignmentTown < 0 &&
                npc.migrationTown < 0 && message.workers < 2)
            {
                ++message.workers;
                npc.assignmentTown = message.origin;
                npc.assignmentHunted = false;
                npc.decisionIn = 0;
                SocietyEvent("hunt_commission",
                             npc.id,
                             0,
                             npc.name + L"이(가) " + m_Towns[message.origin].name +
                                 L"의 사냥 지원 의뢰를 수락했다.",
                             npc.x,
                             npc.y);
            }
        }
    }
}

bool World::ExecuteRegionalActivity(SocietyNpc& npc)
{
    if (npc.goal == NpcGoal::Expedition)
    {
        return ExecuteExpedition(npc);
    }
    if (npc.goal == NpcGoal::Courier)
    {
        for (auto& message : m_Messages)
        {
            const auto board = Workplace(message.destination, Profession::Merchant);
            if (message.carrier != npc.id || message.delivered ||
                std::hypot(npc.x - board.first, npc.y - board.second) > 1)
            {
                continue;
            }
            message.delivered = true;
            const auto* accused = Npc(message.subject);
            if (message.kind == 1 && accused && accused->home == message.destination &&
                accused->profession == Profession::Bandit &&
                m_Towns[message.destination].architectureMorality < -25)
            {
                auto& receiver = m_Towns[message.destination];
                receiver.relations[message.origin] = (std::max)(-100.f, receiver.relations[message.origin] - 10);
            }
            message.x = board.first;
            message.y = board.second;
            npc.gold += message.fee;
            message.fee = 0;
            npc.intelligence += .1f * npc.learning[1];
            SocietyEvent("letter_delivered",
                         npc.id,
                         message.subject,
                         L"#" + std::to_wstring(message.id) + L" " + npc.name + L"이(가) " +
                             m_Towns[message.destination].name + L" 우편함에 정보를 전달했다.",
                         npc.x,
                         npc.y,
                         true);
        }
        npc.decisionIn = 0;
        return true;
    }
    if (npc.goal != NpcGoal::Migrate)
    {
        return false;
    }
    if (npc.reservedHouse < 0)
    {
        ReleaseMigration(npc);
        npc.decisionIn = 0;
        return true;
    }
    if (npc.house >= 0)
    {
        m_Houses[npc.house].owner = 0;
    }
    npc.house = npc.reservedHouse;
    npc.home = npc.destinationTown = npc.migrationTown;
    m_Houses[npc.house].owner = npc.id;
    ReleaseMigration(npc);
    if (npc.farm >= 0)
    {
        // Land remains at its physical origin. Release its title before establishing a new farm.
        m_Farms[npc.farm].owner = 0;
        npc.farm = -1;
    }
    npc.assignmentTown = -1;
    npc.assignmentHunted = false;
    npc.returningToMarket = false;
    npc.decisionIn = 0;
    EnsureFarm(npc);
    SocietyEvent("migration_arrive",
                 npc.id,
                 0,
                 npc.name + L"이(가) " + m_Towns[npc.home].name +
                     L"의 새 집에 입주했다. 소지품과 관계는 유지된다.",
                 npc.x,
                 npc.y,
                 true);
    return true;
}
