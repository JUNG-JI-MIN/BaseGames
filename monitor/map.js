"use strict";

(() =>
{
    const get = (id) => document.getElementById(id);
    const canvas = get("world-map");
    const ctx = canvas.getContext("2d");
    if (!ctx)
    {
        get("map-status").textContent = "이 브라우저에서는 지도 그리기를 지원하지 않습니다.";
        return;
    }
    const view = { x: 0, y: 0, scale: 1 };
    let worlds = [], world = null, identity = "", width = 800, height = 450;
    let hits = [], picked = null, drag = null, frame = 0;
    const clamp = (value, low, high) => Math.max(low, Math.min(high, value));
    const format = (value) => Number.isFinite(value)
        ? value.toLocaleString("ko-KR", { maximumFractionDigits: 1 }) : "—";
    const iso = () => get("map-projection").value === "iso";
    const project = (x, y) => iso() ? { x: x - y, y: (x + y) * .5 } : { x, y };
    const pixel = (x, y) =>
    {
        const p = project(x, y);
        return { x: width * .5 + (p.x - view.x) * view.scale,
            y: height * .5 + (p.y - view.y) * view.scale };
    };
    function requestDraw()
    {
        if (frame) return;
        frame = requestAnimationFrame(() => { frame = 0; draw(); });
    }
    function options(select, rows)
    {
        const previous = select.value;
        const keys = rows.map((row) => row[0]);
        if (JSON.stringify([...select.options].map((option) => [option.value, option.textContent])) !== JSON.stringify(rows))
        {
            select.replaceChildren();
            for (const [value, label] of rows)
            {
                const option = document.createElement("option");
                option.value = value;
                option.textContent = label;
                select.append(option);
            }
        }
        select.value = keys.includes(previous) ? previous : (keys[0] || "");
    }
    function update(nextWorlds)
    {
        worlds = nextWorlds;
        options(get("map-world"), worlds.map((entry) => [entry.world_id, entry.world_id]));
        world = worlds.find((entry) => entry.world_id === get("map-world").value) || null;
        options(get("map-village"), [["", "전체 지역"],
            ...(world?.snapshot.villages || []).map((town) => [town.id, town.name])]);
        get("map-world").disabled = !world;
        get("map-village").disabled = !world;
        const nextIdentity = world ? world.world_id + "/" + world.snapshot.session_id : "";
        if (nextIdentity !== identity)
        {
            identity = nextIdentity;
            picked = null;
            get("map-inspect").textContent = "드래그로 이동 · 휠로 확대 · 주민이나 집을 클릭해 상세 확인";
            fit();
        }
        requestDraw();
    }
    function fit()
    {
        if (!world) return;
        const snapshot = world.snapshot;
        const villageId = get("map-village").value;
        const town = snapshot.villages.find((entry) => entry.id === villageId);
        let left = Infinity, right = -Infinity, top = Infinity, bottom = -Infinity;
        function include(x, y)
        {
            const p = project(x, y);
            left = Math.min(left, p.x); right = Math.max(right, p.x);
            top = Math.min(top, p.y); bottom = Math.max(bottom, p.y);
        }
        for (const village of snapshot.villages)
        {
            if (town && village.id !== town.id) continue;
            const radius = village.radius || 6;
            for (const [dx, dy] of [[-1, -1], [1, -1], [1, 1], [-1, 1]])
                include(village.x + dx * radius, village.y + dy * radius);
        }
        for (const farm of snapshot.farms || [])
        {
            if (!town || farm.home_village_id === town.id)
            {
                include(farm.x - 2, farm.y - 2);
                include(farm.x + 2, farm.y + 2);
            }
        }
        for (const site of snapshot.resources)
            if (!town || Math.hypot(site.x - town.x, site.y - town.y) < 40) include(site.x, site.y);
        if (!town)
        {
            include(snapshot.player.x, snapshot.player.y);
            for (const npc of snapshot.npcs) if (npc.alive) include(npc.x, npc.y);
        }
        if (!Number.isFinite(left)) include(snapshot.player.x, snapshot.player.y);
        view.x = (left + right) * .5;
        view.y = (top + bottom) * .5;
        view.scale = clamp(Math.min((width - 72) / Math.max(12, right - left),
            (height - 90) / Math.max(12, bottom - top)), 1e-12, 160);
        requestDraw();
    }
    function polygon(points, fill, stroke, lineWidth = 1)
    {
        const vertices = points.map(([x, y]) => pixel(x, y));
        if (vertices.every((p) => p.x < -40) || vertices.every((p) => p.x > width + 40) ||
            vertices.every((p) => p.y < -40) || vertices.every((p) => p.y > height + 40)) return vertices;
        ctx.beginPath();
        vertices.forEach((p, i) => i ? ctx.lineTo(p.x, p.y) : ctx.moveTo(p.x, p.y));
        ctx.closePath();
        if (fill) { ctx.fillStyle = fill; ctx.fill(); }
        if (stroke) { ctx.strokeStyle = stroke; ctx.lineWidth = lineWidth; ctx.stroke(); }
        return vertices;
    }
    function box(x, y, w, d, fill, stroke)
    {
        return polygon([[x - w / 2, y - d / 2], [x + w / 2, y - d / 2],
            [x + w / 2, y + d / 2], [x - w / 2, y + d / 2]], fill, stroke);
    }
    function dot(x, y, radius, color, ring = false)
    {
        const p = pixel(x, y);
        if (p.x < -20 || p.y < -20 || p.x > width + 20 || p.y > height + 20) return null;
        ctx.beginPath(); ctx.arc(p.x, p.y, radius, 0, Math.PI * 2);
        ctx.fillStyle = color; ctx.fill();
        if (ring)
        {
            ctx.strokeStyle = "#fff7cf"; ctx.lineWidth = 2;
            ctx.beginPath(); ctx.arc(p.x, p.y, radius + 3, 0, Math.PI * 2); ctx.stroke();
        }
        return p;
    }
    function draw()
    {
        hits = [];
        ctx.clearRect(0, 0, width, height);
        ctx.fillStyle = "#101c19"; ctx.fillRect(0, 0, width, height);
        const target = Math.max(1e-10, 65 / view.scale);
        const grid = Math.pow(10, Math.floor(Math.log10(target))) * 5;
        const screenGrid = grid * view.scale;
        ctx.strokeStyle = "#1b2b24"; ctx.lineWidth = 1;
        for (let x = ((width * .5 - view.x * view.scale) % screenGrid + screenGrid) % screenGrid; x < width; x += screenGrid)
        {
            ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x, height); ctx.stroke();
        }
        for (let y = ((height * .5 - view.y * view.scale) % screenGrid + screenGrid) % screenGrid; y < height; y += screenGrid)
        {
            ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(width, y); ctx.stroke();
        }
        if (!world)
        {
            ctx.fillStyle = "#9baea2"; ctx.font = '14px "Malgun Gothic", sans-serif';
            ctx.textAlign = "center"; ctx.fillText("수신된 월드를 기다리고 있습니다.", width * .5, height * .5);
            get("map-status").textContent = "현재 필터에 표시할 월드가 없습니다.";
            return;
        }
        const snapshot = world.snapshot;
        const towns = new Map(snapshot.villages.map((town) => [town.id, town]));
        const leaders = new Set(snapshot.villages.map((town) => town.leader_id).filter(Boolean));
        const townColors = (town) => (town?.architecture_morality || 0) > 25 ? "#b8ac77" :
            ((town?.architecture_morality || 0) < -25 ? "#83505e" : "#7c9aad");
        for (const town of snapshot.villages)
            box(town.x, town.y, (town.radius || 6) * 2, (town.radius || 6) * 2, "#213529", "#456348");
        for (const river of snapshot.waterways || [])
        {
            const length = Math.hypot(river.x2 - river.x1, river.y2 - river.y1);
            if (!length) continue;
            const dx = (river.x2 - river.x1) / length, dy = (river.y2 - river.y1) / length;
            const half = river.width / 2;
            polygon([[river.x1 - dy * half, river.y1 + dx * half],
                [river.x2 - dy * half, river.y2 + dx * half],
                [river.x2 + dy * half, river.y2 - dx * half],
                [river.x1 + dy * half, river.y1 - dx * half]], "#235467", null);
        }
        for (const road of snapshot.roads || [])
        {
            const a = towns.get(road.from_village_id), b = towns.get(road.to_village_id);
            if (!a || !b) continue;
            const distance = Math.hypot(b.x - a.x, b.y - a.y);
            const dx = (b.x - a.x) / distance, dy = (b.y - a.y) / distance;
            const ax = a.x + dx * (a.radius || 6), ay = a.y + dy * (a.radius || 6);
            const bx = b.x - dx * (b.radius || 6), by = b.y - dy * (b.radius || 6);
            polygon([[ax - dy * 1.5, ay + dx * 1.5], [bx - dy * 1.5, by + dx * 1.5],
                [bx + dy * 1.5, by - dx * 1.5], [ax + dy * 1.5, ay - dx * 1.5]], "#67583e", null);
        }
        for (const path of snapshot.village_paths || [])
            box((path.x1 + path.x2) / 2, path.y1, path.x2 - path.x1 + path.width, path.width, "#776348", null);
        for (const bridge of snapshot.bridges || [])
            box(bridge.x, bridge.y, 1, 1, "#bd965f", null);
        for (const town of snapshot.villages)
        {
            if (!town.boundary_radius) continue;
            const r = town.boundary_radius, x = Math.floor(town.x) + .5, y = Math.floor(town.y) + .5;
            const color = ["", "#775439", "#8d9393", "#bec4be"][town.technology || 1];
            for (const sign of [-1, 1])
            {
                // Leave the same five-tile gates as the playable world.
                for (const side of [-1, 1])
                {
                    const center = side * (r + 3) / 2;
                    box(x + sign * r, y + center, 1, r - 2, color, null);
                    box(x + center, y + sign * r, r - 2, 1, color, null);
                }
            }
        }
        if (get("map-houses").checked)
        {
            for (const farm of snapshot.farms || [])
                box(farm.x, farm.y, 3, 3, farm.phase_code === 4 ? "#aa924d" : "#527348", "#82945b");
            for (const house of snapshot.houses || [])
            {
                const selected = picked?.kind === "house" && picked.id === house.id;
                const colors = ["#8d7961", "#797c74", "#9c795b", "#b29a78", "#8d8e81", "#a18467"];
                const vertices = box(house.x, house.y, house.width || 1, house.depth || 1,
                    towns.get(house.home_village_id)?.architecture_morality !== undefined
                        ? townColors(towns.get(house.home_village_id)) : colors[house.style || 0],
                    selected ? "#fff1ae" : "#3c3026");
                const p = pixel(house.x, house.y);
                if (p.x > -20 && p.y > -20 && p.x < width + 20 && p.y < height + 20)
                {
                    const xs = vertices.map((vertex) => vertex.x), ys = vertices.map((vertex) => vertex.y);
                    hits.push({ kind: "house", id: house.id, x: p.x, y: p.y,
                        rx: Math.max(4, (Math.max(...xs) - Math.min(...xs)) / 2),
                        ry: Math.max(4, (Math.max(...ys) - Math.min(...ys)) / 2), priority: 2 });
                }
                if (view.scale > 6 && Number.isFinite(house.door_x) && Number.isFinite(house.door_y))
                    dot(house.door_x, house.door_y, 1.5, "#f0cf83");
            }
            for (const site of snapshot.resources)
                dot(site.x, site.y, 2.5, ["#9aba6e", "#bd8e70", "#a19bc6"][site.kind]);
        }
        if (get("map-monsters").checked)
        {
            for (const mob of snapshot.monsters)
            {
                if (!mob.alive) continue;
                const p = dot(mob.x, mob.y, mob.boss ? 5 : 3,
                    mob.hostile === false ? "#a7bc82" : "#ec8c7a",
                    picked?.kind === "monster" && picked.id === mob.id);
                if (p) hits.push({ kind: "monster", id: mob.id, x: p.x, y: p.y, rx: 7, ry: 7, priority: 1 });
            }
        }
        if (get("map-npcs").checked)
        {
            for (const npc of snapshot.npcs)
            {
                if (!npc.alive) continue;
                const selected = selectedNpc?.world === world.world_id &&
                    selectedNpc.session === snapshot.session_id && selectedNpc.id === npc.id;
                const p = dot(npc.x, npc.y, leaders.has(npc.id) ? 4 : 2.7,
                    leaders.has(npc.id) ? "#f0cd7e" : "#9bd4b1", selected);
                if (p) hits.push({ kind: "npc", id: npc.id, x: p.x, y: p.y, rx: 7, ry: 7, priority: 1 });
            }
        }
        const player = pixel(snapshot.player.x, snapshot.player.y);
        ctx.fillStyle = "#e8f6f7";
        ctx.beginPath(); ctx.moveTo(player.x, player.y - 7); ctx.lineTo(player.x + 5, player.y);
        ctx.lineTo(player.x, player.y + 7); ctx.lineTo(player.x - 5, player.y); ctx.closePath(); ctx.fill();
        ctx.font = '12px "Malgun Gothic", sans-serif'; ctx.textAlign = "center";
        for (const town of snapshot.villages)
        {
            const p = pixel(town.x, town.y - (town.radius || 6) - 2);
            if (p.x < -100 || p.x > width + 100 || p.y < -30 || p.y > height + 30) continue;
            ctx.fillStyle = "#0d1713"; ctx.fillRect(p.x - 70, p.y - 16, 140, 23);
            ctx.fillStyle = "#e6d7ab"; ctx.fillText(town.name, p.x, p.y);
        }
        get("map-status").textContent = world.world_id + " · " + (world.active && connected ? "수신 중" : "이전 수신 상태") +
            " · 메시지 #" + snapshot.sequence + " · 주민 " + snapshot.npcs.filter((npc) => npc.alive).length +
            "명 · " + (iso() ? "등각 지도" : "평면 지도") +
            (!(snapshot.village_paths) ? " · 구버전 메시지: 골목 정보 없음" : "");
        describe();
    }
    function describe()
    {
        if (!picked || !world) return;
        const data = world.snapshot;
        let npc = picked.kind === "npc" ? data.npcs.find((entry) => entry.id === picked.id) : null;
        if (picked.kind === "house")
        {
            const house = (data.houses || []).find((entry) => entry.id === picked.id);
            if (!house) { get("map-inspect").textContent = "선택한 집이 최신 상태에 없습니다."; return; }
            npc = data.npcs.find((entry) => entry.id === house.owner_id);
            get("map-inspect").textContent = "집 #" + house.id + " · " + (npc ? npc.name + "의 집" : "빈집") +
                " · " + (house.width || 1) + "×" + (house.depth || 1) + "타일" +
                (house.shared_walls ? " · 이웃집과 벽을 맞댐" : "") +
                " · 좌표 " + format(house.x) + ", " + format(house.y);
        }
        else if (picked.kind === "monster")
        {
            const mob = data.monsters.find((entry) => entry.id === picked.id);
            const behavior = { idle: "대기", wander: "배회", chase: "추격", flee: "도주" };
            get("map-inspect").textContent = mob
                ? (mob.name || (mob.boss ? "보스" : "몬스터")) + " #" + mob.id +
                    (mob.behavior ? " · " + (behavior[mob.behavior] || mob.behavior) : "") +
                    " · 체력 " + format(mob.health) + "/" + format(mob.max_health) +
                    " · 좌표 " + format(mob.x) + ", " + format(mob.y)
                : "선택한 동물이 최신 상태에 없습니다.";
        }
        else
        {
            get("map-inspect").textContent = npc
                ? npc.name + " · " + npc.profession + " · " + npc.goal + " · 체력 " + format(npc.health) +
                    " · 좌표 " + format(npc.x) + ", " + format(npc.y)
                : "선택한 주민이 최신 상태에 없습니다.";
        }
    }
    function inspect(x, y)
    {
        const found = hits.filter((hit) => Math.abs(hit.x - x) <= hit.rx && Math.abs(hit.y - y) <= hit.ry)
            .sort((a, b) => a.priority - b.priority ||
                Math.hypot(a.x - x, a.y - y) - Math.hypot(b.x - x, b.y - y))[0];
        if (!found || !world) return;
        picked = { kind: found.kind, id: found.id };
        const npc = found.kind === "npc" ? world.snapshot.npcs.find((entry) => entry.id === found.id)
            : found.kind === "house" ? world.snapshot.npcs.find((entry) => entry.id ===
                (world.snapshot.houses || []).find((house) => house.id === found.id)?.owner_id) : null;
        if (npc)
        {
            selectedNpc = { world: world.world_id, session: world.snapshot.session_id, id: npc.id };
            renderDetail(selectedWorlds());
        }
        requestDraw();
    }
    function zoom(factor, x = width / 2, y = height / 2)
    {
        const px = view.x + (x - width / 2) / view.scale;
        const py = view.y + (y - height / 2) / view.scale;
        view.scale = clamp(view.scale * factor, 1e-12, 160);
        view.x = px - (x - width / 2) / view.scale;
        view.y = py - (y - height / 2) / view.scale;
        requestDraw();
    }
    function position(event)
    {
        const rect = canvas.getBoundingClientRect();
        return { x: event.clientX - rect.left, y: event.clientY - rect.top };
    }
    canvas.addEventListener("wheel", (event) =>
    {
        event.preventDefault();
        const p = position(event); zoom(Math.exp(-clamp(event.deltaY, -120, 120) * .0025), p.x, p.y);
    }, { passive: false });
    canvas.addEventListener("pointerdown", (event) =>
    {
        if (event.button !== 0 || drag) return;
        canvas.focus({ preventScroll: true });
        const p = position(event);
        drag = { id: event.pointerId, x: p.x, y: p.y, startX: p.x, startY: p.y, moved: false };
        canvas.setPointerCapture(event.pointerId); canvas.classList.add("dragging");
    });
    canvas.addEventListener("pointermove", (event) =>
    {
        if (!drag || drag.id !== event.pointerId) return;
        const p = position(event);
        drag.moved ||= Math.hypot(p.x - drag.startX, p.y - drag.startY) > 4;
        view.x -= (p.x - drag.x) / view.scale; view.y -= (p.y - drag.y) / view.scale;
        drag.x = p.x; drag.y = p.y; requestDraw();
    });
    canvas.addEventListener("pointerup", (event) =>
    {
        if (!drag || drag.id !== event.pointerId) return;
        const moved = drag.moved, p = position(event);
        drag = null; canvas.classList.remove("dragging"); canvas.releasePointerCapture(event.pointerId);
        if (!moved) inspect(p.x, p.y);
    });
    for (const type of ["pointercancel", "lostpointercapture"])
        canvas.addEventListener(type, () => { drag = null; canvas.classList.remove("dragging"); });
    canvas.addEventListener("keydown", (event) =>
    {
        const directions = { ArrowLeft: [-1, 0], ArrowRight: [1, 0], ArrowUp: [0, -1], ArrowDown: [0, 1] };
        if (directions[event.key])
        {
            event.preventDefault(); view.x += directions[event.key][0] * 45 / view.scale;
            view.y += directions[event.key][1] * 45 / view.scale; requestDraw();
        }
        else if (["+", "=", "-", "0"].includes(event.key))
        {
            event.preventDefault();
            if (event.key === "0") fit(); else zoom(event.key === "-" ? .8 : 1.25);
        }
    });
    get("map-world").addEventListener("change", () => update(worlds));
    for (const id of ["map-village", "map-projection"])
        get(id).addEventListener("change", fit);
    for (const id of ["map-houses", "map-npcs", "map-monsters"])
        get(id).addEventListener("change", requestDraw);
    get("map-fit").addEventListener("click", fit);
    get("map-zoom-in").addEventListener("click", () => zoom(1.3));
    get("map-zoom-out").addEventListener("click", () => zoom(1 / 1.3));
    const resize = () =>
    {
        const first = canvas.width === 300;
        width = Math.max(200, canvas.clientWidth); height = Math.max(200, canvas.clientHeight);
        const ratio = Math.min(2, window.devicePixelRatio || 1);
        canvas.width = Math.round(width * ratio); canvas.height = Math.round(height * ratio);
        ctx.setTransform(ratio, 0, 0, ratio, 0, 0);
        if (first) fit(); requestDraw();
    };
    new ResizeObserver(resize).observe(canvas);
    window.worldMap = { update };
    resize();
    update(selectedWorlds());
})();
