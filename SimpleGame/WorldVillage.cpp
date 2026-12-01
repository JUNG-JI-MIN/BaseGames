#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <cmath>

const wchar_t* World::CropName(CropPhase phase)
{
    static const wchar_t* names[] = {L"밭 조성", L"파종 준비", L"파종", L"성장 중", L"수확 가능"};
    return names[static_cast<int>(phase)];
}

std::pair<double, double> World::Workplace(int town, Profession job) const
{
    const auto& home = m_Towns[town];
    if (job == Profession::Merchant)
    {
        return {home.x, home.y - 4};
    }
    if (job == Profession::Hunter)
    {
        return {home.x, home.y + 4};
    }
    if (job == Profession::Scholar)
    {
        return {home.x + 4, home.y};
    }
    return {home.x - 4, home.y};
}

void World::OfferVillageGoals(SocietyNpc& npc,
                              const std::function<void(NpcGoal, float, double, double, int)>& offer)
{
    const auto& home = m_Towns[npc.home];
    const int marketTown =
        npc.profession == Profession::Hunter && npc.assignmentTown >= 0 ? npc.assignmentTown : npc.home;
    const auto market = Workplace(marketTown, Profession::Merchant);
    const auto homeMarket = Workplace(npc.home, Profession::Merchant);
    if (npc.food == 0 && npc.hunger > 60 && home.food > 0 && npc.gold >= home.Price() && npc.threatTime <= 0)
    {
        offer(NpcGoal::Trade, 155, homeMarket.first, homeMarket.second, 0);
    }

    if (npc.profession == Profession::Merchant)
    {
        if (npc.returningToMarket || npc.food > 3 || npc.goods > 0)
        {
            offer(NpcGoal::Supply, 105, market.first, market.second, 0);
        }
        else if (const auto* supplier = SupplierFor(npc))
        {
            const auto location = supplier->farm >= 0
                                      ? std::make_pair(m_Farms[supplier->farm].x, m_Farms[supplier->farm].y)
                                      : Workplace(npc.home, Profession::Hunter);
            offer(NpcGoal::Procure, 85, location.first, location.second, supplier->id);
        }
    }
    if ((npc.profession == Profession::Farmer && npc.returningToMarket) ||
        (npc.profession != Profession::Merchant && npc.profession != Profession::Hunter && npc.goods > 0))
    {
        offer(NpcGoal::Supply, 105, market.first, market.second, 0);
    }
    if (npc.profession == Profession::Hunter && (npc.goods > 0 || npc.food > 3))
    {
        if (npc.returningToMarket)
        {
            offer(NpcGoal::Supply, 105, market.first, market.second, 0);
        }
        else
        {
            const auto lodge = Workplace(marketTown, Profession::Hunter);
            offer(NpcGoal::Process, 100, lodge.first, lodge.second, 0);
        }
    }
    if (npc.profession == Profession::Hunter && npc.assignmentTown >= 0 && npc.goods == 0 && npc.food <= 3)
    {
        const auto& hunt = m_Sites[ActivitySite(npc, 1)];
        offer(NpcGoal::Hunt, 96, hunt.x, hunt.y, 0);
    }
    if (npc.profession == Profession::Scholar &&
        (npc.knowledgeCargo >= 3 || (npc.goal == NpcGoal::Teach && npc.knowledgeCargo > 0)))
    {
        const auto library = Workplace(npc.home, Profession::Scholar);
        offer(NpcGoal::Teach, 100, library.first, library.second, 0);
    }
    if (npc.profession != Profession::Guard)
    {
        return;
    }

    std::vector<std::pair<double, double>> stops = {
        market, Workplace(npc.home, Profession::Hunter), Workplace(npc.home, Profession::Guard)};
    for (const auto& plot : m_Farms)
    {
        if (plot.town == npc.home)
        {
            stops.push_back({plot.x, plot.y});
        }
    }
    const auto stop = stops[npc.patrolCursor % stops.size()];
    offer(NpcGoal::Patrol, 60 + npc.personality.loyalty * 15, stop.first, stop.second, 0);
    if (home.maintenance < 70 && home.goods > 0)
    {
        int repair = -1;
        double best = 1e30;
        for (size_t i = 0; i < m_Houses.size(); ++i)
        {
            const int index = static_cast<int>(i);
            const auto& dwelling = m_Houses[index];
            if (dwelling.town != npc.home || dwelling.owner == 0)
            {
                continue;
            }
            const Key house(static_cast<Coord>(std::floor(dwelling.x - dwelling.width * .5)),
                            static_cast<Coord>(std::floor(dwelling.y - dwelling.depth * .5)));
            const auto state = m_ObjectStates.find(house);
            if (state != m_ObjectStates.end() && state->second.repaired && home.maintenance >= 50)
            {
                continue;
            }
            int workers = 0;
            for (const auto& other : m_Npcs)
            {
                if (other.alive && other.id != npc.id && other.goal == NpcGoal::Maintain &&
                    other.repairCorner == index)
                {
                    ++workers;
                }
            }
            double score = std::hypot(npc.x - dwelling.doorX, npc.y - dwelling.doorY) + workers * 8;
            score += static_cast<double>(Hash(npc.id, index) % 11) * .5;
            if (npc.goal == NpcGoal::Maintain && npc.repairCorner == index)
            {
                score -= 4;
            }
            if (score < best)
            {
                best = score;
                repair = index;
            }
        }
        if (repair >= 0)
        {
            npc.repairCorner = repair;
            const auto& dwelling = m_Houses[repair];
            offer(NpcGoal::Maintain, 95, dwelling.doorX, dwelling.doorY, 0);
        }
    }
}

void World::EnsureFarm(SocietyNpc& npc)
{
    if (npc.profession != Profession::Farmer || npc.farm >= 0 || npc.retired || !npc.alive)
    {
        return;
    }
    int slot = 0;
    for (size_t i = 0; i < m_Farms.size(); ++i)
    {
        auto& plot = m_Farms[i];
        if (plot.town == npc.home)
        {
            if (plot.owner == 0)
            {
                plot.owner = npc.id;
                plot.name = npc.name + L"의 밭";
                npc.farm = static_cast<int>(i);
                return;
            }
            ++slot;
        }
    }
    const auto& town = m_Towns[npc.home];
    // Keep farm spacing in world tiles, independently of streaming chunk dimensions.
    const int columns[] = {-2, -1, 1, 2};
    const Coord cx = static_cast<Coord>(std::floor(town.x / 8)) + columns[slot % 4];
    const Coord cy = static_cast<Coord>(std::floor(town.y / 8)) + 3 + slot / 4;
    FarmPlot plot;
    plot.owner = npc.id;
    plot.town = npc.home;
    plot.name = npc.name + L"의 밭";
    plot.x = cx * 8 + 3.5;
    plot.y = cy * 8 + 3.5;
    npc.farm = static_cast<int>(m_Farms.size());
    m_Farms.push_back(plot);
    for (Coord y = ChunkAt(plot.y - 2); y <= ChunkAt(plot.y + 2); ++y)
    {
        for (Coord x = ChunkAt(plot.x - 2); x <= ChunkAt(plot.x + 2); ++x)
        {
            m_FarmChunks.emplace(Key(x, y), npc.farm);
            m_Chunks.erase(Key(x, y));
        }
    }
    SocietyEvent("farm_plan", npc.id, 0, plot.name + L"의 터를 정했다.", plot.x, plot.y);
}

std::string World::FarmTerrainKey(const Key& chunk) const
{
    // A 64-bit tile mask cannot represent 400 tiles. Encode plot coordinates instead.
    std::string key = "farms";
    const auto fields = m_FarmChunks.equal_range(chunk);
    for (auto field = fields.first; field != fields.second; ++field)
    {
        const auto& plot = m_Farms[field->second];
        key += "/" + std::to_string(plot.x) + "," + std::to_string(plot.y);
    }
    return key;
}

void World::UpdateVillageLife(float seconds)
{
    for (auto& npc : m_Npcs)
    {
        EnsureFarm(npc);
    }
    for (auto& plot : m_Farms)
    {
        if (plot.phase != CropPhase::Sown && plot.phase != CropPhase::Growing)
        {
            continue;
        }
        plot.care = (std::max)(0.f, plot.care - seconds * .004f);
        plot.growth = (std::min)(1.f, plot.growth + seconds / 40.f * (.25f + plot.care * .75f));
        if (plot.growth >= 1)
        {
            plot.phase = CropPhase::Ripe;
            SocietyEvent("farm_ripe", plot.owner, 0, plot.name + L"의 작물이 익었다.", plot.x, plot.y);
        }
        else if (plot.growth >= .15f)
        {
            plot.phase = CropPhase::Growing;
        }
    }
    for (auto& town : m_Towns)
    {
        town.knowledge = (std::max)(0.f, town.knowledge - seconds * .0025f);
        town.maintenance = (std::max)(0.f, town.maintenance - seconds * .02f);
    }
}

SocietyNpc* World::SupplierFor(const SocietyNpc& merchant)
{
    SocietyNpc* best = nullptr;
    double bestScore = -1e30;
    for (auto& supplier : m_Npcs)
    {
        if (!supplier.alive || supplier.retired || supplier.home != merchant.home ||
            supplier.assignmentTown >= 0)
        {
            continue;
        }
        if ((supplier.profession == Profession::Farmer && supplier.farm >= 0 &&
             m_Farms[supplier.farm].phase != CropPhase::Planned) ||
            supplier.profession == Profession::Hunter)
        {
            const auto location = supplier.farm >= 0
                                      ? std::make_pair(m_Farms[supplier.farm].x, m_Farms[supplier.farm].y)
                                      : Workplace(merchant.home, Profession::Hunter);
            const int food =
                supplier.farm >= 0 ? m_Farms[supplier.farm].storedFood : (std::max)(0, supplier.food - 2);
            const int goods = supplier.unprocessedGoods == 0 ? supplier.goods : 0;
            const int available = food + goods;
            const auto relationship = supplier.relations.find(merchant.id);
            if (supplier.threatTime > 0 || supplier.goal == NpcGoal::Flee || supplier.goal == NpcGoal::Raid ||
                (relationship != supplier.relations.end() && relationship->second.grievance > 20))
            {
                continue;
            }
            const bool present = std::hypot(supplier.x - location.first, supplier.y - location.second) < 2;
            int visitors = 0;
            for (const auto& other : m_Npcs)
            {
                if (other.alive && other.id != merchant.id && other.goal == NpcGoal::Procure &&
                    other.target == supplier.id)
                {
                    ++visitors;
                }
            }
            double score = (available > 0 ? 40.0 : 0.0) + (present ? 15.0 : 0.0) +
                           (std::min)(6, available) * 2 - visitors * 8 -
                           std::hypot(merchant.x - location.first, merchant.y - location.second) * .5;
            score += static_cast<double>(Hash(merchant.id, supplier.id + merchant.supplierCursor) % 11);
            if (merchant.goal == NpcGoal::Procure && merchant.target == supplier.id)
            {
                score += 12;
            }
            if (score > bestScore)
            {
                bestScore = score;
                best = &supplier;
            }
        }
    }
    return best;
}

void World::WorkFarm(SocietyNpc& npc)
{
    auto& plot = m_Farms[npc.farm];
    if (npc.food < 3 && plot.storedFood > 0)
    {
        const int amount = (std::min)(3 - npc.food, plot.storedFood);
        plot.storedFood -= amount;
        npc.food += amount;
    }
    if (plot.storedFood >= 24)
    {
        const int load = (std::min)(8, plot.storedFood);
        plot.storedFood -= load;
        npc.food += load;
        npc.returningToMarket = true;
        npc.destinationTown = npc.home;
        npc.decisionIn = 0;
        MarkNpcWork(npc);
        SocietyEvent(
            "farm_load", npc.id, 0, npc.name + L"이(가) 남은 수확물을 직접 시장으로 운반한다.", npc.x, npc.y);
        return;
    }
    if (plot.phase == CropPhase::Planned)
    {
        ++plot.buildWork;
        npc.emotion = L"내 밭을 마련하는 기대";
        if (plot.buildWork >= 3)
        {
            plot.phase = CropPhase::Tilled;
            SocietyEvent(
                "farm_create", npc.id, 0, npc.name + L"이(가) 청크에 밭을 일구었다.", plot.x, plot.y);
        }
    }
    else if (plot.phase == CropPhase::Tilled)
    {
        plot.phase = CropPhase::Sown;
        plot.growth = 0;
        plot.care = .2f;
        SocietyEvent("farm_sow", npc.id, 0, npc.name + L"이(가) 씨를 뿌렸다.", plot.x, plot.y);
    }
    else if (plot.phase == CropPhase::Ripe)
    {
        const int knowledgeBonus = (std::min)(2, static_cast<int>(m_Towns[npc.home].knowledge / 10));
        const int yield = 6 + static_cast<int>(plot.care * 4) + knowledgeBonus;
        if (FarmPlot::Capacity - plot.storedFood < yield)
        {
            npc.decisionIn = 0;
            return;
        }
        plot.storedFood += yield;
        ++plot.harvests;
        plot.phase = CropPhase::Tilled;
        plot.growth = 0;
        plot.care = 0;
        npc.emotion = L"거둔 곡식이 누군가의 식탁에 오를 기쁨";
        Remember(npc,
                 {m_SocietyTime,
                  0,
                  KnowledgeSource::Witness,
                  1,
                  plot.x,
                  plot.y,
                  false,
                  L"자기 밭에서 식량 " + std::to_wstring(yield) + L"개를 수확했다."});
        SocietyEvent("farm_harvest",
                     npc.id,
                     0,
                     npc.name + L"이(가) 식량 " + std::to_wstring(yield) + L"개를 수확해 밭 창고에 보관했다.",
                     plot.x,
                     plot.y);
    }
    else
    {
        plot.care = (std::min)(1.f, plot.care + .15f);
        npc.emotion = L"싹을 돌보는 인내";
    }
    npc.fatigue = (std::min)(100.f, npc.fatigue + 2);
    MarkNpcWork(npc);
    npc.strength += .06f * npc.learning[0];
    npc.agility += .03f * npc.learning[2];
}

void World::TradeAtProducer(SocietyNpc& merchant)
{
    auto* supplier = Npc(merchant.target);
    auto skip = [&]()
    {
        ++merchant.supplierCursor;
        merchant.supplierWait = 0;
        merchant.decisionIn = 0;
        merchant.route.clear();
        SocietyEvent("supplier_retry",
                     merchant.id,
                     merchant.target,
                     merchant.name + L"이(가) 매입할 수 없어 다음 생산지를 찾는다.",
                     merchant.x,
                     merchant.y);
    };
    if (!supplier || !supplier->alive || supplier->retired || supplier->home != merchant.home ||
        supplier->assignmentTown >= 0)
    {
        skip();
        return;
    }
    const bool present = std::hypot(merchant.x - supplier->x, merchant.y - supplier->y) < 2.5 &&
                         ClearShot(merchant.x, merchant.y, supplier->x, supplier->y);
    FarmPlot* plot = supplier->farm >= 0 ? &m_Farms[supplier->farm] : nullptr;
    const int availableFood = plot ? plot->storedFood : (std::max)(0, supplier->food - 2);
    const bool buysGoods = !plot && supplier->goods > 0 && supplier->unprocessedGoods == 0;
    const int price = (std::max)(1, m_Towns[merchant.home].Price() - 1);
    const int available = buysGoods ? supplier->goods : availableFood;
    const int amount = (std::min)({3, available, merchant.gold / price});
    const auto relation = supplier->relations.find(merchant.id);
    const bool refused = relation != supplier->relations.end() && relation->second.grievance > 20;
    if (!present || amount <= 0 || refused || supplier->threatTime > 0 || supplier->goal == NpcGoal::Raid ||
        supplier->goal == NpcGoal::Flee)
    {
        merchant.supplierWait += 5;
        if (merchant.supplierWait >= 15 || refused || merchant.gold < price)
        {
            skip();
        }
        return;
    }
    if (buysGoods)
    {
        supplier->goods -= amount;
        merchant.goods += amount;
    }
    else
    {
        if (plot)
        {
            plot->storedFood -= amount;
        }
        else
        {
            supplier->food -= amount;
        }
        merchant.food += amount;
    }
    merchant.gold -= price * amount;
    MarkNpcWork(merchant);
    supplier->gold += price * amount;
    merchant.relations[supplier->id].trust += 1;
    supplier->relations[merchant.id].trust += 1;
    merchant.intelligence += .15f * merchant.learning[1];
    merchant.returningToMarket = true;
    merchant.destinationTown = merchant.home;
    merchant.supplierWait = 0;
    ++merchant.supplierCursor;
    merchant.decisionIn = 0;
    merchant.emotion = L"생산자와 맺은 거래의 만족";
    Remember(*supplier,
             {m_SocietyTime,
              merchant.id,
              KnowledgeSource::Witness,
              1,
              merchant.x,
              merchant.y,
              false,
              merchant.name + L"에게 생산물을 팔았다."});
    SocietyEvent("producer_trade",
                 merchant.id,
                 supplier->id,
                 merchant.name + L"이(가) " + supplier->name + L"에게 " +
                     (buysGoods ? L"전리품 " : L"식량 ") + std::to_wstring(amount) + L"개를 사고 금화 " +
                     std::to_wstring(price * amount) + L"개를 지급했다.",
                 merchant.x,
                 merchant.y);
}

void World::SupplyMarket(SocietyNpc& npc)
{
    auto& town = m_Towns[npc.destinationTown];
    const int price = town.Price();
    bool traded = false;
    // Local residents buy from the arriving carrier before the market takes the remainder.
    if (npc.food > 2)
    {
        for (auto& buyer : m_Npcs)
        {
            if (buyer.id == npc.id || !buyer.alive || buyer.food >= 2 || buyer.gold < price ||
                buyer.threatTime > 0 || buyer.goal == NpcGoal::Raid || buyer.goal == NpcGoal::Flee ||
                std::hypot(buyer.x - npc.x, buyer.y - npc.y) > 3 ||
                !ClearShot(npc.x, npc.y, buyer.x, buyer.y))
            {
                continue;
            }
            --npc.food;
            ++buyer.food;
            npc.gold += price;
            buyer.gold -= price;
            buyer.relations[npc.id].trust += 1;
            traded = true;
            SocietyEvent("carrier_trade",
                         npc.id,
                         buyer.id,
                         npc.name + L"이(가) 운반한 식량을 " + buyer.name + L"에게 팔았다.",
                         npc.x,
                         npc.y);
            break;
        }
    }
    if (npc.profession != Profession::Merchant && npc.goods > 0 && npc.unprocessedGoods == 0)
    {
        const int offerPrice = (std::max)(1, price - 1);
        for (auto& merchant : m_Npcs)
        {
            if (!merchant.alive || merchant.retired || merchant.profession != Profession::Merchant ||
                merchant.home != npc.destinationTown || merchant.gold < offerPrice ||
                merchant.threatTime > 0 || merchant.goal == NpcGoal::Flee || merchant.goal == NpcGoal::Raid ||
                std::hypot(merchant.x - npc.x, merchant.y - npc.y) > 2 ||
                !ClearShot(npc.x, npc.y, merchant.x, merchant.y))
            {
                continue;
            }
            const int amount = (std::min)({3, npc.goods, merchant.gold / offerPrice});
            npc.goods -= amount;
            merchant.goods += amount;
            merchant.gold -= amount * offerPrice;
            npc.gold += amount * offerPrice;
            merchant.returningToMarket = true;
            merchant.decisionIn = 0;
            traded = true;
            SocietyEvent("hunt_merchant_sale",
                         npc.id,
                         merchant.id,
                         npc.name + L"이(가) 상인 " + merchant.name + L"에게 전리품 " +
                             std::to_wstring(amount) + L"개를 팔았다.",
                         npc.x,
                         npc.y);
            break;
        }
    }
    const bool goods = npc.goods > 0;
    const int stock = goods ? npc.goods : (std::max)(0, npc.food - 2);
    const int amount = (std::min)({4, stock, town.treasury / price});
    if (amount > 0)
    {
        if (goods)
        {
            npc.goods -= amount;
            town.goods += amount;
        }
        else
        {
            npc.food -= amount;
            town.food += amount;
        }
        town.treasury -= amount * price;
        npc.gold += amount * price;
        traded = true;
        SocietyEvent("market_supply",
                     npc.id,
                     0,
                     npc.name + L"이(가) " + town.name + L"에 " + (goods ? L"전리품 " : L"식량 ") +
                         std::to_wstring(amount) + L"개를 납품했다.",
                     npc.x,
                     npc.y);
    }
    npc.returningToMarket = npc.food > 3 || npc.goods > 0;
    if (traded)
    {
        MarkNpcWork(npc);
    }
    npc.unprocessedGoods = (std::min)(npc.unprocessedGoods, npc.goods);
    if (traded && npc.assignmentHunted && npc.assignmentTown == npc.destinationTown && npc.goods == 0)
    {
        SocietyEvent("hunt_commission_complete",
                     npc.id,
                     0,
                     npc.name + L"이(가) 의뢰 마을에 사냥 생산물을 납품했다.",
                     npc.x,
                     npc.y);
        npc.assignmentTown = -1;
        npc.assignmentHunted = false;
    }
    npc.decisionIn = 0;
    if (!traded && npc.returningToMarket)
    {
        npc.blockedGoal = NpcGoal::Supply;
        npc.blockedUntil = 15;
        npc.returningToMarket = false;
        SocietyEvent("market_supply_refused",
                     npc.id,
                     0,
                     npc.name + L"의 납품이 금고 부족으로 미뤄졌다.",
                     npc.x,
                     npc.y);
    }
}

bool World::ExecuteVillageActivity(SocietyNpc& npc)
{
    if (npc.goal == NpcGoal::Farm && npc.farm >= 0)
    {
        WorkFarm(npc);
        return true;
    }
    if (npc.goal == NpcGoal::Procure)
    {
        TradeAtProducer(npc);
        return true;
    }
    if (npc.goal == NpcGoal::Supply)
    {
        SupplyMarket(npc);
        return true;
    }
    if (npc.goal == NpcGoal::Process)
    {
        if (npc.goods == 0 && npc.food <= 3)
        {
            npc.lodgeWait = 0;
            npc.returningToMarket = false;
            npc.decisionIn = 0;
            return true;
        }
        if (npc.unprocessedGoods > 0)
        {
            MarkNpcWork(npc);
            npc.unprocessedGoods = 0;
            npc.lodgeWait = 0;
            npc.emotion = L"손질한 전리품으로 생활을 이어갈 기대";
            SocietyEvent("hunter_process",
                         npc.id,
                         0,
                         npc.name + L"이(가) 마을 작업장에서 전리품을 손질하고 상인을 기다린다.",
                         npc.x,
                         npc.y);
        }
        npc.lodgeWait += 5;
        if (npc.lodgeWait >= 20)
        {
            npc.returningToMarket = true;
            npc.destinationTown = npc.home;
            npc.lodgeWait = 0;
            npc.decisionIn = 0;
        }
        return true;
    }
    auto& town = m_Towns[npc.home];
    if (npc.goal == NpcGoal::Teach)
    {
        if (npc.knowledgeCargo <= 0)
        {
            npc.decisionIn = 0;
            return true;
        }
        --npc.knowledgeCargo;
        MarkNpcWork(npc);
        const bool material = town.goods > 0;
        if (material)
        {
            --town.goods;
        }
        town.knowledge = (std::min)(100.f, town.knowledge + (material ? 2.f : 1.f));
        int pupils = 0;
        for (auto& pupil : m_Npcs)
        {
            if (!pupil.alive || pupil.id == npc.id || pupil.profession == Profession::Bandit ||
                std::hypot(pupil.x - npc.x, pupil.y - npc.y) > 3.5 ||
                !ClearShot(npc.x, npc.y, pupil.x, pupil.y))
            {
                continue;
            }
            pupil.intelligence += .1f * pupil.learning[1];
            pupil.relations[npc.id].trust += .5f;
            ++pupils;
        }
        npc.emotion = L"배운 것을 이웃과 나누는 보람";
        if (npc.knowledgeCargo <= 0)
        {
            npc.decisionIn = 0;
        }
        SocietyEvent("lesson",
                     npc.id,
                     0,
                     npc.name + L"이(가) 연구를 발표했다. 주민 " + std::to_wstring(pupils) + L"명이 배웠다.",
                     npc.x,
                     npc.y);
        return true;
    }
    if (npc.goal == NpcGoal::Maintain)
    {
        const auto& dwelling = m_Houses[npc.repairCorner];
        const Key house(static_cast<Coord>(std::floor(dwelling.x - dwelling.width * .5)),
                        static_cast<Coord>(std::floor(dwelling.y - dwelling.depth * .5)));
        auto& state = m_ObjectStates[house];
        if (town.goods <= 0 || (state.repaired && town.maintenance >= 50))
        {
            npc.blockedGoal = NpcGoal::Maintain;
            npc.blockedUntil = 10;
            npc.decisionIn = 0;
            return true;
        }
        --town.goods;
        MarkNpcWork(npc);
        town.maintenance = (std::min)(100.f, town.maintenance + 15);
        ++town.repairCount;
        state.repaired = true;
        npc.strength += .1f * npc.learning[0];
        npc.emotion = L"이웃의 생활을 지켰다는 안도";
        npc.decisionIn = 0;
        ++npc.patrolCursor;
        SocietyEvent(
            "maintenance", npc.id, 0, npc.name + L"이(가) 납품된 자재로 마을 집을 보수했다.", npc.x, npc.y);
        return true;
    }
    if (npc.goal == NpcGoal::Patrol)
    {
        ++npc.patrolCursor;
        npc.decisionIn = 0;
        npc.fatigue = (std::max)(0.f, npc.fatigue - 3);
        const auto barracks = Workplace(npc.home, Profession::Guard);
        if (town.treasury > 0 && std::hypot(npc.x - barracks.first, npc.y - barracks.second) < 1)
        {
            --town.treasury;
            ++npc.gold;
        }
        return true;
    }
    return false;
}
