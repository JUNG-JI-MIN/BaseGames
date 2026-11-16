#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <cmath>

void World::UpdateRegionalLife(float seconds)
{
    (void)seconds;
    for (auto& npc : m_Npcs)
    {
        if (!npc.alive || npc.retired)
        {
            continue;
        }
        if (npc.regionalIntent != RegionalIntent::None)
        {
            if (m_SocietyTime > npc.regionalDeadline && npc.regionalStage != 2)
            {
                npc.regionalStage = 2;
                npc.route.clear();
                npc.decisionIn = 0;
                npc.emotion = L"원정을 중단하고 짐을 지켜 귀환하는 중";
                SocietyEvent("expedition_recall", npc.id, 0,
                             npc.name + L"이(가) 운반 중인 짐을 가지고 귀환한다.", npc.x, npc.y, true);
            }
            continue;
        }
        if (npc.regionalReadyAt == 0)
        {
            npc.regionalReadyAt = m_SocietyTime + 12 + npc.id % 20;
        }
        if (m_SocietyTime < npc.regionalReadyAt || npc.migrationTown >= 0 || npc.assignmentTown >= 0 ||
            npc.threatTime > 0 || npc.health < npc.maxHealth * .65f || npc.fatigue > 65)
        {
            continue;
        }
        npc.regionalReadyAt = m_SocietyTime + 20 + npc.id % 17;
        if (std::any_of(m_Messages.begin(), m_Messages.end(), [&](const TownMessage& message)
            {
                return !message.delivered && message.carrier == npc.id;
            }))
        {
            continue;
        }
        const int active = static_cast<int>(std::count_if(m_Npcs.begin(), m_Npcs.end(), [&](const SocietyNpc& other)
            {
                return other.alive && other.home == npc.home && other.regionalIntent != RegionalIntent::None;
            }));
        if (active >= 2)
        {
            continue;
        }
        const auto& home = m_Towns[npc.home];
        RegionalIntent intent = RegionalIntent::None;
        int destination = -1;
        bool importing = false;
        float best = 0;
        for (int town = 0; town < TownCount; ++town)
        {
            const auto& report = npc.knownTowns[town];
            if (town == npc.home || !report.known)
            {
                continue;
            }
            auto consider = [&](RegionalIntent candidate, float score, bool importGoods = false)
            {
                if (score > best)
                {
                    best = score;
                    intent = candidate;
                    destination = town;
                    importing = importGoods;
                }
            };
            // Decisions use information carried by letters, rather than remote live inventory.
            if (npc.profession == Profession::Merchant && home.food > 120 && npc.gold >= home.Price() * 4 &&
                report.price > home.Price() && home.relations[town] > -30)
            {
                consider(RegionalIntent::Commerce, 35 + (report.price - home.Price()) * 12.f +
                         npc.personality.greed * 10);
            }
            if (npc.profession == Profession::Merchant && report.food > 120 &&
                report.price < home.Price() && npc.gold >= report.price * 4 && home.relations[town] > -30)
            {
                consider(RegionalIntent::Commerce, 40 + (home.Price() - report.price) * 12.f +
                         npc.personality.greed * 10, true);
            }
            if ((npc.profession == Profession::Farmer || npc.profession == Profession::Merchant) &&
                home.architectureMorality > 25 && npc.personality.empathy > .6f &&
                home.food > 150 && report.food < 120 && home.relations[town] > -30)
            {
                consider(RegionalIntent::Relief, 50 + (120 - report.food) * .2f + npc.personality.empathy * 15);
            }
            if (npc.profession == Profession::Bandit && home.architectureMorality < -25 &&
                npc.morality < -25 && report.food > 80)
            {
                consider(RegionalIntent::Plunder, 40 + report.food * .1f - report.strength * 2 +
                         npc.personality.greed * 15);
            }
        }
        if (destination < 0)
        {
            continue;
        }
        npc.regionalIntent = intent;
        npc.regionalTown = destination;
        npc.regionalImport = intent == RegionalIntent::Commerce && importing;
        npc.regionalStage = intent == RegionalIntent::Plunder || npc.regionalImport ? 1 : 0;
        npc.regionalDeadline = m_SocietyTime + 300;
        npc.regionalSucceeded = false;
        npc.route.clear();
        npc.decisionIn = 0;
        const wchar_t* purpose = intent == RegionalIntent::Commerce ? L"시세 차익을 위한 교역" :
                                 (intent == RegionalIntent::Relief ? L"식량 원조" : L"시장 약탈");
        npc.emotion = purpose;
        SocietyEvent("expedition_start", npc.id, 0,
                     home.name + L"의 " + npc.name + L"이(가) " + m_Towns[destination].name +
                         L"에 " + purpose + L"을 계획했다. 출발 전 예산과 재고를 확인한다.",
                     npc.x, npc.y, true);
    }
}

void World::OfferExpeditionGoal(SocietyNpc& npc,
    const std::function<void(NpcGoal, float, double, double, int)>& offer)
{
    if (npc.regionalIntent != RegionalIntent::None)
    {
        const auto market = Workplace(npc.regionalStage == 1 ? npc.regionalTown : npc.home, Profession::Merchant);
        offer(NpcGoal::Expedition, 102, market.first, market.second, 0);
        return;
    }
    if (npc.profession == Profession::Guard && npc.id % 3 == 0 && npc.assignmentTown < 0)
    {
        for (const auto& carrier : m_Npcs)
        {
            if (carrier.alive && carrier.home == npc.home && carrier.regionalFood > 0 &&
                carrier.regionalIntent != RegionalIntent::Plunder &&
                std::hypot(carrier.x - npc.x, carrier.y - npc.y) < 8 &&
                ClearShot(npc.x, npc.y, carrier.x, carrier.y))
            {
                offer(NpcGoal::Patrol, 97, carrier.x, carrier.y, carrier.id);
                break;
            }
        }
    }
}

bool World::ExecuteExpedition(SocietyNpc& npc)
{
    if (npc.regionalIntent == RegionalIntent::None || npc.regionalTown < 0)
    {
        npc.decisionIn = 0;
        return true;
    }
    auto& home = m_Towns[npc.home];
    auto& destination = m_Towns[npc.regionalTown];
    auto finish = [&]()
    {
        npc.regionalIntent = RegionalIntent::None;
        npc.regionalTown = -1;
        npc.regionalStage = 0;
        npc.regionalImport = false;
        npc.regionalReadyAt = m_SocietyTime + 60 + npc.id % 45;
        npc.goal = NpcGoal::Rest;
        npc.decisionIn = 0;
        npc.route.clear();
    };
    if (npc.regionalStage == 0)
    {
        const bool commerce = npc.regionalIntent == RegionalIntent::Commerce;
        const int surplus = (std::max)(0, home.food - (commerce ? 100 : 150));
        const int amount = commerce ? (std::min)({8, surplus, npc.gold / home.Price()}) : (std::min)(12, surplus);
        if (amount <= 0)
        {
            SocietyEvent("expedition_cancel", npc.id, 0, npc.name + L"의 출발이 실제 재고·예산 부족으로 취소됐다.",
                         npc.x, npc.y);
            finish();
            return true;
        }
        npc.regionalPrice = home.Price();
        home.food -= amount;
        npc.regionalFood = amount;
        if (commerce)
        {
            npc.gold -= amount * npc.regionalPrice;
            home.treasury += amount * npc.regionalPrice;
        }
        npc.regionalStage = 1;
        npc.route.clear();
        npc.decisionIn = 0;
        npc.emotion = commerce ? L"매입한 식량을 싣고 이웃 시장으로" : L"굶주린 이웃에게 식량을 전하러";
        SocietyEvent("expedition_loaded", npc.id, 0,
                     npc.name + L"이(가) 식량 " + std::to_wstring(amount) + L"개를 실제로 싣고 " +
                         destination.name + L"로 출발했다.", npc.x, npc.y, true);
        return true;
    }
    if (npc.regionalStage == 2)
    {
        int returned = npc.regionalFood;
        if (npc.regionalIntent == RegionalIntent::Commerce)
        {
            const int price = npc.regionalImport ? home.Price() : npc.regionalPrice;
            returned = (std::min)(returned, home.treasury / price);
            home.treasury -= returned * price;
            npc.gold += returned * price;
        }
        home.food += returned;
        npc.regionalFood -= returned;
        if (npc.regionalFood > 0)
        {
            return true;
        }
        // The home council only learns the outcome when its carrier physically returns.
        const float change = npc.regionalIntent == RegionalIntent::Plunder ? -15.f :
                             (npc.regionalSucceeded ? (npc.regionalIntent == RegionalIntent::Relief ? 8.f : 4.f) : 0.f);
        home.relations[npc.regionalTown] = (std::clamp)(home.relations[npc.regionalTown] + change, -100.f, 100.f);
        SocietyEvent("expedition_return", npc.id, 0, npc.name + L"이(가) " + home.name + L"로 귀환했다.",
                     npc.x, npc.y, true);
        finish();
        return true;
    }
    if (npc.regionalIntent == RegionalIntent::Commerce)
    {
        const bool embargo = destination.embargoUntil[npc.home] > m_SocietyTime;
        const int price = destination.Price();
        const int amount = embargo ? 0 : (npc.regionalImport ?
            (std::min)({8, (std::max)(0, destination.food - 100), npc.gold / price}) :
            (std::min)(npc.regionalFood, destination.treasury / price));
        if (amount > 0)
        {
            if (npc.regionalImport)
            {
                npc.regionalFood += amount;
                destination.food -= amount;
                destination.treasury += amount * price;
                npc.gold -= amount * price;
                npc.regionalPrice = price;
            }
            else
            {
                npc.regionalFood -= amount;
                destination.food += amount;
                destination.treasury -= amount * price;
                npc.gold += amount * price;
            }
            ++home.tradeVisits;
            npc.regionalSucceeded = true;
            npc.intelligence += .15f * npc.learning[1];
            destination.relations[npc.home] = (std::min)(100.f, destination.relations[npc.home] + 4);
        }
        SocietyEvent(embargo ? "trade_embargo" : "regional_trade", npc.id, 0,
                     npc.name + (embargo ? L"의 교역이 보복 금수 조치로 거절됐다. 짐을 가지고 돌아간다." :
                         L"이(가) " + destination.name + L"에서 식량 " + std::to_wstring(amount) +
                         (npc.regionalImport ? L"개를 사서 자기 마을로 운반한다." : L"개를 팔았다. 이웃 시장의 재고와 시세가 바뀌었다.")),
                     npc.x, npc.y, true);
    }
    else if (npc.regionalIntent == RegionalIntent::Relief)
    {
        const int amount = npc.regionalFood;
        destination.food += amount;
        npc.regionalFood = 0;
        ++home.aidDeliveries;
        npc.regionalSucceeded = true;
        destination.relations[npc.home] = (std::min)(100.f, destination.relations[npc.home] + 14);
        npc.insight += 1;
        npc.morality = (std::min)(100, npc.morality + 1);
        npc.emotion = L"이웃의 굶주림을 덜어 준 보람";
        SocietyEvent("regional_relief", npc.id, 0,
                     home.name + L"의 " + npc.name + L"이(가) " + destination.name + L"에 식량 " +
                         std::to_wstring(amount) + L"개를 무상 전달했다. 지원받은 마을의 신뢰가 높아졌다.",
                     npc.x, npc.y, true);
    }
    else
    {
        int guards = 0;
        bool witnessed = false;
        for (auto& witness : m_Npcs)
        {
            if (!witness.alive || witness.home != npc.regionalTown ||
                std::hypot(witness.x - npc.x, witness.y - npc.y) > 7 ||
                !ClearShot(witness.x, witness.y, npc.x, npc.y))
            {
                continue;
            }
            witnessed = true;
            guards += witness.profession == Profession::Guard ? 1 : 0;
            Remember(witness, {m_SocietyTime, npc.id, KnowledgeSource::Witness, 1, npc.x, npc.y, true,
                              npc.name + L"이(가) 마을 시장을 약탈하려는 것을 보았다."});
            witness.decisionIn = 0;
        }
        const int stolenFood = guards >= 2 ? 0 : (std::min)(10, destination.food);
        const int stolenGold = guards >= 2 ? 0 : (std::min)(24, destination.treasury);
        destination.food -= stolenFood;
        destination.treasury -= stolenGold;
        npc.regionalFood += stolenFood;
        npc.gold += stolenGold;
        ++destination.raids;
        npc.morality = (std::max)(-100, npc.morality - 5);
        npc.emotion = guards >= 2 ? L"경비를 피해 후퇴하는 두려움" : L"빼앗은 재물에 대한 만족과 경계";
        if (witnessed)
        {
            destination.relations[npc.home] = (std::max)(-100.f, destination.relations[npc.home] - 35);
            destination.embargoUntil[npc.home] = m_SocietyTime + 180;
            ++destination.alerts;
            destination.alertTime = 30;
            QueueTownMessage(npc.regionalTown, npc.home, 1, npc.id, destination.leader, m_SocietyTime);
        }
        SocietyEvent("regional_raid", npc.id, 0,
                     home.name + L"의 " + npc.name + L"이(가) " + destination.name +
                         (guards >= 2 ? L" 경비에 막혀 약탈에 실패했다." : L"에서 식량 " +
                          std::to_wstring(stolenFood) + L"개와 금화 " + std::to_wstring(stolenGold) + L"개를 약탈했다.") +
                         (witnessed ? L" 주민이 목격해 수배와 교역 금지가 시작됐다." : L" 목격자는 없었다."),
                     npc.x, npc.y, true);
    }
    npc.regionalStage = 2;
    Remember(npc, {m_SocietyTime, 0, KnowledgeSource::Witness, 1, npc.x, npc.y,
                   npc.regionalIntent == RegionalIntent::Plunder,
                   destination.name + (npc.regionalIntent == RegionalIntent::Relief ? L"에 식량 원조를 전달했다." :
                       (npc.regionalIntent == RegionalIntent::Commerce ? L"에서 교역 조건을 직접 확인했다." : L"의 시장을 약탈하려 했다."))});
    npc.knownTowns[npc.regionalTown].food = destination.food;
    npc.knownTowns[npc.regionalTown].price = destination.Price();
    npc.route.clear();
    npc.decisionIn = 0;
    return true;
}
