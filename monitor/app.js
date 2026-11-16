"use strict";

const $ = (id) => document.getElementById(id);
let state = { worlds: [], events: [], accepted: 0, rejected: 0 };
let connected = false;
let selectedNpc = null;
let page = 0;
const pageSize = 40;
const fmt = (value, digits = 0) => Number.isFinite(value)
    ? value.toLocaleString("ko-KR", { maximumFractionDigits: digits }) : "—";
const when = (value) => new Date(value).toLocaleTimeString("ko-KR", { hour12: false });

function node(tag, value = "", className = "")
{
    const result = document.createElement(tag);
    result.textContent = value;
    if (className) result.className = className;
    return result;
}

function cell(row, primary, secondary)
{
    const result = node("td");
    result.append(node("strong", primary));
    if (secondary !== undefined) result.append(node("small", secondary));
    row.append(result);
    return result;
}

function nothing(body, span, message)
{
    const row = node("tr");
    const entry = node("td", message, "muted");
    entry.colSpan = span;
    row.append(entry);
    body.append(row);
}

function selectedWorlds()
{
    const id = $("world-filter").value;
    return state.worlds.filter((world) =>
        (!id || world.world_id === id) &&
        ($("include-stale").checked || (connected && world.active)));
}

function status(npc)
{
    if (!npc.alive) return npc.essential ? "치료 중" : "사망";
    if (npc.retired) return "은퇴";
    return npc.health / npc.max_health <= .4 ? "부상" : "생존";
}

function syncWorldFilter()
{
    const select = $("world-filter");
    const previous = select.value;
    const wanted = ["", ...state.worlds.map((world) => world.world_id)];
    if (JSON.stringify([...select.options].map((option) => option.value)) === JSON.stringify(wanted)) return;
    select.replaceChildren();
    for (const value of wanted)
    {
        const option = node("option", value || "전체 월드");
        option.value = value;
        select.append(option);
    }
    select.value = wanted.includes(previous) ? previous : "";
}

function renderMetrics(worlds)
{
    const total = (key) => worlds.reduce((sum, world) => sum + world.summary[key], 0);
    const villages = worlds.reduce((sum, world) => sum + world.summary.villages.length, 0);
    const metrics = [
        ["관찰 월드", worlds.length, "서로 다른 월드 ID"],
        ["마을", villages, "최신 스냅샷의 거점"],
        ["살아 있는 NPC", total("alive_npcs"), "전체 " + fmt(total("npcs")) + " · 쓰러짐 " + fmt(total("down_npcs"))],
        ["계승 NPC", total("inherited_npcs"), "살아 있는 계승 인물"],
        ["로딩된 몬스터", total("monsters"), "보스 " + fmt(total("bosses")) + " 포함"],
        ["전체 금화", total("gold"), "플레이어 + 주민 + 마을 금고 + 우편 운임"],
    ];
    $("metrics").replaceChildren();
    for (const [label, value, note] of metrics)
    {
        const card = node("div", "", "metric");
        card.append(node("div", label, "label"), node("div", fmt(value), "value"), node("small", note));
        $("metrics").append(card);
    }
}

function renderWorlds()
{
    const host = $("worlds");
    host.replaceChildren();
    if (!state.worlds.length) host.append(node("p", "연결된 월드가 없습니다.", "muted"));
    for (const world of state.worlds)
    {
        const active = connected && world.active;
        const message = world.snapshot;
        const card = node("article", "", "world-card" + (active ? "" : " stale"));
        card.append(node("span", active ? "수신 중" : "연결 끊김", "badge" + (active ? "" : " offline")));
        card.append(node("h3", world.world_id));
        card.append(node("div", "NPC " + fmt(world.summary.alive_npcs) + " · 몬스터 " + fmt(world.summary.monsters)));
        card.append(node("p", "게임 시간 " + fmt(message.world.simulation_seconds / 60, 1) + "분 · 청크 " + fmt(message.world.loaded_chunks), "muted"));
        card.append(node("p", "세션 " + message.session_id, "muted"));
        card.append(node("p", "메시지 #" + fmt(message.sequence) + " · 마지막 수신 " + when(world.received_at_ms), "muted"));
        const inspect = node("button", "이 월드 보기");
        inspect.addEventListener("click", () =>
        {
            $("world-filter").value = world.world_id;
            if (!active) $("include-stale").checked = true;
            page = 0;
            render();
        });
        card.append(inspect);
        host.append(card);
    }
}

function renderVillages(worlds)
{
    const body = $("villages");
    body.replaceChildren();
    let count = 0;
    for (const world of worlds)
    {
        for (const village of world.summary.villages)
        {
            count++;
            const row = node("tr");
            cell(row, village.name, world.world_id + " / #" + village.id +
                " · (" + fmt(village.x, 1) + ", " + fmt(village.y, 1) + ")");
            const leader = world.snapshot.npcs.find((npc) => npc.id === village.leader_id);
            const embargoes = (village.diplomacy || []).filter((entry) => entry.embargo_seconds > 0)
                .map((entry) => world.snapshot.villages.find((town) => town.id === entry.village_id)?.name || entry.village_id);
            cell(row, village.character || "—", (leader ? "이장 " + leader.name : "이장 정보 없음") +
                " · 교역 " + fmt(village.trade_visits || 0) + " · 원조 " + fmt(village.aid_deliveries || 0) +
                " · 침입 " + fmt(village.raids || 0) + (embargoes.length ? " · 교역 금지: " + embargoes.join(", ") : ""));
            cell(row, fmt(village.average_morality, 1),
                [village.average_strength, village.average_intelligence, village.average_agility]
                    .map((value) => fmt(value, 1)).join(" / "));
            cell(row, fmt(village.occupied_houses) + " / " + fmt(village.houses),
                "이주 중 " + fmt(village.migrating_residents));
            cell(row, fmt(village.living_residents) + " / " + fmt(village.residents));
            cell(row, fmt(village.present_npcs));
            cell(row, village.average_health_percent === null ? "—" : fmt(village.average_health_percent) + "%");
            cell(row, fmt(village.treasury) + " / " + fmt(village.resident_gold));
            cell(row, fmt(village.food) + " / " + fmt(village.goods));
            cell(row, fmt(village.maintenance, 1) + " / " + fmt(village.knowledge, 1));
            cell(row, fmt(village.farms) + " / " + fmt(village.farm_food),
                "수확 가능 " + fmt(village.ripe_farms));
            cell(row, fmt(village.food_price) + " 금");
            const danger = cell(row, fmt(village.alerts) + " / " + fmt(village.nearby_monsters));
            if (village.alerts || village.nearby_monsters) danger.classList.add("warn");
            body.append(row);
        }
    }
    if (!count) nothing(body, 13, "표시할 마을 상태가 없습니다.");
}

function renderLetters(worlds)
{
    const body = $("letters");
    body.replaceChildren();
    let count = 0;
    for (const world of worlds)
    {
        const villages = new Map(world.snapshot.villages.map((town) => [town.id, town.name]));
        const people = new Map(world.snapshot.npcs.map((npc) => [npc.id, npc.name]));
        for (const letter of (world.snapshot.letters || []).slice(-40).reverse())
        {
            count++;
            const row = node("tr");
            cell(row, world.world_id, "#" + letter.id);
            cell(row, villages.get(letter.origin_village_id) + " → " +
                villages.get(letter.destination_village_id));
            cell(row, ["편지", "현상 수배", "사냥 지원"][letter.kind],
                letter.subject_id ? "대상 #" + letter.subject_id : "");
            cell(row, people.get(letter.carrier_id) || "배정 대기");
            cell(row, letter.delivered ? "도착" : (letter.carrier_id ? "운반 중" : "현장 보관"),
                fmt(letter.x, 1) + ", " + fmt(letter.y, 1));
            cell(row, fmt(letter.fee));
            body.append(row);
        }
    }
    if (!count) nothing(body, 6, "수신된 우편·의뢰가 없습니다.");
}

function renderFarms(worlds)
{
    const body = $("farms");
    body.replaceChildren();
    let count = 0;
    for (const world of worlds)
    {
        const owners = new Map(world.snapshot.npcs.map((npc) => [npc.id, npc]));
        const villages = new Map(world.snapshot.villages.map((town) => [town.id, town.name]));
        for (const farm of world.snapshot.farms || [])
        {
            count++;
            const owner = owners.get(farm.owner_id);
            const row = node("tr");
            cell(row, farm.name, world.world_id + " / #" + farm.id);
            cell(row, (owner?.name || farm.owner_id || "이주 후 빈 밭") + (owner ? " · " + status(owner) : ""),
                villages.get(farm.home_village_id));
            cell(row, fmt(farm.chunk_x) + ", " + fmt(farm.chunk_y),
                fmt(farm.x, 1) + ", " + fmt(farm.y, 1));
            cell(row, farm.phase);
            cell(row, fmt(farm.growth * 100) + "% / " + fmt(farm.care * 100) + "%");
            cell(row, fmt(farm.stored_food) + " / " + fmt(farm.capacity));
            cell(row, fmt(farm.harvests));
            body.append(row);
        }
    }
    if (!count) nothing(body, 7, "수신된 밭이 없습니다. 이전 버전 월드는 밭 정보를 보내지 않습니다.");
}

function renderNpcs(worlds)
{
    const search = $("npc-search").value.trim().toLocaleLowerCase();
    const filter = $("npc-filter").value;
    const rows = [];
    for (const world of worlds)
    {
        for (const npc of world.snapshot.npcs)
        {
            const haystack = [npc.id, npc.name, npc.profession, npc.goal, world.world_id].join(" ").toLocaleLowerCase();
            if (search && !haystack.includes(search)) continue;
            if (filter === "alive" && !npc.alive) continue;
            if (filter === "down" && npc.alive) continue;
            if (filter === "inherited" && !npc.inherited) continue;
            if (filter === "danger" && (!npc.alive || (npc.health / npc.max_health > .4 && npc.hunger < 80))) continue;
            rows.push({ world, npc });
        }
    }
    const pages = Math.max(1, Math.ceil(rows.length / pageSize));
    page = Math.min(page, pages - 1);
    const body = $("npcs");
    body.replaceChildren();
    for (const { world, npc } of rows.slice(page * pageSize, (page + 1) * pageSize))
    {
        const home = world.snapshot.villages.find((town) => town.id === npc.home_village_id);
        const row = node("tr");
        cell(row, npc.name + (npc.inherited ? " ◆" : ""), "#" + npc.id);
        cell(row, world.world_id, home ? home.name : npc.home_village_id);
        cell(row, npc.profession, npc.goal);
        const health = cell(row, status(npc), fmt(npc.health) + " / " + fmt(npc.max_health));
        const meter = document.createElement("progress");
        meter.max = npc.max_health;
        meter.value = Math.max(0, npc.health);
        meter.setAttribute("aria-label", npc.name + " 체력");
        health.append(meter);
        cell(row, fmt(npc.gold) + " / " + fmt(npc.food));
        cell(row, [npc.strength, npc.intelligence, npc.agility].map((value) => fmt(value, 1)).join(" / "));
        cell(row, fmt(npc.insight, 1) + " / " + fmt(npc.morality));
        cell(row, fmt(npc.x, 1) + ", " + fmt(npc.y, 1));
        const detailCell = node("td");
        const button = node("button", "보기");
        button.setAttribute("aria-label", world.world_id + " " + npc.name + " 상세");
        button.addEventListener("click", () =>
        {
            selectedNpc = { world: world.world_id, session: world.snapshot.session_id, id: npc.id };
            renderDetail(worlds);
        });
        detailCell.append(button);
        row.append(detailCell);
        body.append(row);
    }
    if (!rows.length) nothing(body, 9, "조건에 맞는 NPC가 없습니다.");
    $("npc-count").textContent = "검색 결과 " + fmt(rows.length) + "명 · ◆ 계승 NPC";
    $("page").textContent = (page + 1) + " / " + pages;
    $("previous").disabled = page === 0;
    $("next").disabled = page + 1 >= pages;
    renderDetail(worlds);
}

function renderDetail(worlds)
{
    const host = $("npc-detail");
    host.replaceChildren();
    host.hidden = !selectedNpc;
    if (!selectedNpc) return;
    const world = worlds.find((item) => item.world_id === selectedNpc.world && item.snapshot.session_id === selectedNpc.session);
    const npc = world?.snapshot.npcs.find((item) => item.id === selectedNpc.id);
    if (!npc)
    {
        host.append(node("p", "선택한 NPC가 현재 표시 범위 또는 최신 스냅샷에 없습니다."));
        return;
    }
    host.append(node("h3", npc.name + " · " + world.world_id + " / " + npc.id));
    const data = node("dl");
    const home = (world.snapshot.houses || []).find((house) => house.id === npc.house_id);
    const villageName = (id) => world.snapshot.villages.find((town) => town.id === id)?.name || "없음";
    const fields = [
        ["감정", npc.emotion], ["현재 상태", status(npc) + " · " + npc.goal],
        ["허기 / 피로", fmt(npc.hunger, 1) + " / " + fmt(npc.fatigue, 1)],
        ["자산", "금 " + fmt(npc.gold) + " · 식량 " + fmt(npc.food) + " · 전리품 " + fmt(npc.goods) + " · 목재 " + fmt(npc.wood) + " · 돌 " + fmt(npc.stone)],
        ["성장 배율", Array.isArray(npc.learning) ? npc.learning.map((value) => fmt(value, 2)).join(" / ") : "—"],
        ["기억 / 관계", fmt(npc.memory_count) + " / " + fmt(npc.relationship_count) + " · 생애 기록 " + fmt(npc.life_event_count)],
        ["대상 / 약속", (npc.target_id || "없음") + " / " + (npc.promise_target_id || "없음")],
        ["소유 밭", npc.farm_id || "없음"],
        ["개인 주택", home ? "#" + home.id + " · (" + fmt(home.x, 1) + ", " + fmt(home.y, 1) + ")" : "없음"],
        ["이주 목적지 / 사냥 의뢰", villageName(npc.migration_village_id) + " / " +
            villageName(npc.assignment_village_id)],
        ["알고 있는 마을", Array.isArray(npc.known_village_ids)
            ? npc.known_village_ids.map(villageName).join(" · ") : "—"],
        ["연구 자료 / 미손질 전리품", fmt(npc.knowledge_cargo) + " / " + fmt(npc.unprocessed_goods)],
        ["시장 운반", npc.returning_to_market === undefined ? "—" : (npc.returning_to_market ? "운반 중" : "대기")],
        ["마을 간 활동", ["없음", "교역", "식량 원조", "약탈 원정"][npc.regional_intent || 0] +
            (npc.regional_intent ? " · " + villageName(npc.regional_village_id) + " · " +
             ["출발 준비", "방문 중", "귀환 중"][npc.regional_stage || 0] +
             " · 운반 식량 " + fmt(npc.regional_food || 0) : "")],
        ["치료 남은 시간", fmt(npc.recovery_seconds, 1) + "초"],
        ["성향", npc.personality && typeof npc.personality === "object"
            ? Object.entries(npc.personality).map(([key, value]) => key + " " + fmt(value, 2)).join(" · ") : "—"],
        ["실행 세션", world.snapshot.session_id],
    ];
    for (const [key, value] of fields) data.append(node("dt", key), node("dd", value));
    host.append(data);
}

function renderFeeds(worlds)
{
    $("news").replaceChildren();
    let newsCount = 0;
    for (const world of worlds)
    {
        const news = [...new Set([...(world.snapshot.regional_news || []), ...world.snapshot.news])];
        for (const message of news.slice(0, 6))
        {
            const item = node("li");
            item.append(node("small", world.world_id), node("span", message));
            $("news").append(item);
            newsCount++;
        }
    }
    if (!newsCount) $("news").append(node("li", "아직 표시할 소식이 없습니다.", "muted"));
    $("events").replaceChildren();
    for (const event of state.events.slice(0, 15))
    {
        const item = node("li");
        item.append(node("small", when(event.time_ms) + " · " + event.kind), node("span", event.message));
        $("events").append(item);
    }
    if (!state.events.length) $("events").append(node("li", "첫 메시지를 기다립니다.", "muted"));
}

function render()
{
    syncWorldFilter();
    const worlds = selectedWorlds();
    window.worldMap?.update(worlds);
    $("empty").hidden = worlds.length > 0;
    $("receiver-count").textContent = "수신 " + fmt(state.accepted) + " · 거절 " + fmt(state.rejected);
    renderMetrics(worlds);
    renderWorlds();
    renderVillages(worlds);
    renderFarms(worlds);
    renderLetters(worlds);
    renderNpcs(worlds);
    renderFeeds(worlds);
}

async function poll()
{
    const controller = new AbortController();
    const timeout = setTimeout(() => controller.abort(), 4000);
    try
    {
        const response = await fetch("/api/state", { cache: "no-store", signal: controller.signal });
        if (!response.ok) throw new Error("HTTP " + response.status);
        state = await response.json();
        connected = true;
        $("connection").className = "badge";
        $("connection").textContent = "수신 서버 연결됨";
        $("updated").textContent = "화면 갱신 " + when(state.server_time_ms);
    }
    catch
    {
        connected = false;
        $("connection").className = "badge offline";
        $("connection").textContent = "수신 서버 연결 끊김";
        $("updated").textContent = "server.py 실행과 접속 주소를 확인하세요.";
    }
    finally
    {
        clearTimeout(timeout);
        render();
        setTimeout(poll, 1000);
    }
}

for (const id of ["world-filter", "include-stale", "npc-filter", "npc-search"])
{
    $(id).addEventListener(id === "npc-search" ? "input" : "change", () => { page = 0; render(); });
}
$("previous").addEventListener("click", () => { page = Math.max(0, page - 1); render(); });
$("next").addEventListener("click", () => { page++; render(); });
$("load-example").addEventListener("click", async () =>
{
    try
    {
        const response = await fetch("/example.json");
        if (!response.ok) throw new Error("예제 파일을 읽을 수 없습니다.");
        const example = await response.json();
        example.sequence = Date.now();
        example.sent_at_ms = Date.now();
        $("json-message").value = JSON.stringify(example, null, 2);
        $("import-result").textContent = "예제는 아직 수신되지 않았습니다. 수신 버튼으로 적용하세요.";
    }
    catch (error) { $("import-result").textContent = error.message; }
});
$("json-file").addEventListener("change", async (event) =>
{
    const file = event.target.files[0];
    if (!file) return;
    if (file.size > 2 * 1024 * 1024)
    {
        $("import-result").textContent = "파일은 최대 2 MiB입니다.";
        return;
    }
    try { $("json-message").value = await file.text(); }
    catch (error) { $("import-result").textContent = error.message; }
});
$("send-json").addEventListener("click", async () =>
{
    const controller = new AbortController();
    const timeout = setTimeout(() => controller.abort(), 5000);
    $("send-json").disabled = true;
    try
    {
        const body = $("json-message").value;
        if (new TextEncoder().encode(body).byteLength > 2 * 1024 * 1024) throw new Error("최대 2 MiB까지 수신합니다.");
        JSON.parse(body);
        const response = await fetch("/api/messages", {
            method: "POST", headers: { "Content-Type": "application/json" }, body, signal: controller.signal,
        });
        const result = await response.json();
        $("import-result").textContent = response.ok ? "수신 완료 · 다음 갱신에 반영됩니다." : "수신 거절: " + (result.error || result.status);
    }
    catch (error) { $("import-result").textContent = "수신 실패: " + error.message; }
    finally { clearTimeout(timeout); $("send-json").disabled = false; }
});
$("export").addEventListener("click", () =>
{
    const worlds = selectedWorlds();
    if (worlds.length !== 1)
    {
        $("import-result").textContent = "상단에서 저장할 월드 하나를 선택하세요.";
        return;
    }
    const world = worlds[0];
    const blob = new Blob([JSON.stringify(world.snapshot, null, 2)], { type: "application/json" });
    const url = URL.createObjectURL(blob);
    const link = document.createElement("a");
    link.href = url;
    link.download = world.world_id + "-snapshot.json";
    link.click();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
});
poll();
