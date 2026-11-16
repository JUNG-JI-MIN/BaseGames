"""Local JSON snapshot collector. Python 3.9+, standard library only."""

import argparse
from collections import deque
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import math
from pathlib import Path
import re
import threading
import time
from urllib.parse import urlsplit


ROOT = Path(__file__).resolve().parent
MAX_BODY = 2 * 1024 * 1024
STALE_SECONDS = 10
RETENTION_SECONDS = 600
MAX_WORLDS = 64
SAFE_INTEGER = 9007199254740991
ID_PATTERN = re.compile(r"[A-Za-z0-9_.-]{1,96}\Z")
STATIC = {
    "/": ("index.html", "text/html; charset=utf-8"),
    "/index.html": ("index.html", "text/html; charset=utf-8"),
    "/app.js": ("app.js", "text/javascript; charset=utf-8"),
    "/map.js": ("map.js", "text/javascript; charset=utf-8"),
    "/style.css": ("style.css", "text/css; charset=utf-8"),
    "/example.json": ("example.json", "application/json; charset=utf-8"),
}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def number(obj, key, minimum=0, maximum=1e15, integer=False):
    value = obj.get(key)
    require(type(value) in (int, float) and math.isfinite(value),
            f"{key}: finite number required")
    require(minimum <= value <= maximum, f"{key}: out of range")
    if integer:
        require(type(value) is int, f"{key}: integer required")
    return value


def text(obj, key, limit=512, identifier=False):
    value = obj.get(key)
    require(isinstance(value, str) and len(value) <= limit, f"{key}: invalid string")
    if identifier:
        require(ID_PATTERN.fullmatch(value) is not None, f"{key}: invalid ID")
    return value


def boolean(obj, key):
    require(type(obj.get(key)) is bool, f"{key}: boolean required")


def safe_tree(value, depth=0):
    require(depth <= 12, "JSON nesting exceeds 12 levels")
    if isinstance(value, str):
        require(len(value) <= 4096, "string too long")
        value.encode("utf-8", errors="strict")
    elif isinstance(value, float):
        require(math.isfinite(value), "non-finite JSON number")
    elif isinstance(value, dict):
        require(len(value) <= 100, "too many object fields")
        for key, item in value.items():
            safe_tree(key, depth + 1)
            safe_tree(item, depth + 1)
    elif isinstance(value, list):
        require(len(value) <= 5000, "array too long")
        for item in value:
            safe_tree(item, depth + 1)


def entities(message, key, maximum):
    rows = message.get(key)
    require(isinstance(rows, list) and len(rows) <= maximum, f"{key}: invalid array")
    seen = set()
    for row in rows:
        require(isinstance(row, dict), f"{key}: object required")
        identity = text(row, "id", identifier=True)
        require(identity not in seen, f"{key}: duplicate ID {identity}")
        seen.add(identity)
        number(row, "x", -1e12, 1e12)
        number(row, "y", -1e12, 1e12)
    return rows


def validate(message):
    require(isinstance(message, dict), "message must be an object")
    safe_tree(message)
    require(type(message.get("schema_version")) is int and message["schema_version"] == 1,
            "unsupported schema_version")
    require(message.get("type") == "world.snapshot", "unsupported message type")
    text(message, "world_id", identifier=True)
    text(message, "session_id", identifier=True)
    number(message, "sequence", 1, SAFE_INTEGER, integer=True)
    number(message, "sent_at_ms", 0, SAFE_INTEGER, integer=True)
    world = message.get("world")
    require(isinstance(world, dict), "world object required")
    text(world, "seed", limit=96)
    number(world, "simulation_seconds")
    number(world, "loaded_chunks", 0, SAFE_INTEGER, integer=True)
    if "chunk_size" in world:
        number(world, "chunk_size", 1, 1024, integer=True)
    require(world.get("monster_scope") == "loaded_near_player", "unsupported monster_scope")

    villages = entities(message, "villages", 128)
    homes = {row["id"] for row in villages}
    for village in villages:
        text(village, "name")
        for field in ("food", "goods", "treasury", "alerts", "food_price"):
            number(village, field, 0, SAFE_INTEGER, integer=True)
        for field in ("knowledge", "maintenance"):
            if field in village:
                number(village, field, 0, 100)
        if "repair_count" in village:
            number(village, "repair_count", 0, SAFE_INTEGER, integer=True)
        if "radius" in village:
            number(village, "radius", 1, 1024)
        if "character" in village:
            text(village, "character")
        if "average_morality" in village:
            number(village, "average_morality", -100, 100)
        if "architecture_morality" in village:
            number(village, "architecture_morality", -100, 100)
        if "technology" in village:
            number(village, "technology", 1, 3, integer=True)
        if "boundary_radius" in village:
            number(village, "boundary_radius", 1, 1024)
        for field in ("average_strength", "average_intelligence", "average_agility"):
            if field in village:
                number(village, field)

    npcs = entities(message, "npcs", 2000)
    for npc in npcs:
        for field in ("name", "profession", "goal", "emotion"):
            text(npc, field)
        require(text(npc, "home_village_id", identifier=True) in homes, "unknown home village")
        for field in ("alive", "inherited", "retired", "essential"):
            boolean(npc, field)
        number(npc, "health", -1e9, 1e9)
        number(npc, "max_health", 0.001, 1e9)
        for field in ("gold", "food", "goods"):
            number(npc, field, 0, SAFE_INTEGER, integer=True)
        for field in ("hunger", "fatigue", "strength", "intelligence", "agility", "insight"):
            number(npc, field)
        number(npc, "morality", -100, 100)
        if "profession_code" in npc:
            number(npc, "profession_code", 0, 5, integer=True)
        if "goal_code" in npc:
            number(npc, "goal_code", 0, 17, integer=True)
        if "regional_intent" in npc:
            number(npc, "regional_intent", 0, 3, integer=True)
        if "regional_stage" in npc:
            number(npc, "regional_stage", 0, 2, integer=True)
        if "regional_food" in npc:
            number(npc, "regional_food", 0, SAFE_INTEGER, integer=True)
        if "regional_import" in npc:
            boolean(npc, "regional_import")
        if "regional_village_id" in npc:
            destination = text(npc, "regional_village_id", limit=96)
            require(not destination or destination in homes, "unknown regional destination")
        for field in ("target_id", "promise_target_id", "farm_id", "house_id",
                      "migration_village_id", "assignment_village_id"):
            if field in npc:
                identity = text(npc, field, limit=96)
                require(not identity or ID_PATTERN.fullmatch(identity), f"{field}: invalid ID")
        for field in ("wood", "stone", "memory_count", "life_event_count", "relationship_count",
                      "knowledge_cargo", "unprocessed_goods"):
            if field in npc:
                number(npc, field, 0, SAFE_INTEGER, integer=True)
        if "returning_to_market" in npc:
            boolean(npc, "returning_to_market")
        if "recovery_seconds" in npc:
            number(npc, "recovery_seconds")
        if "learning" in npc:
            require(isinstance(npc["learning"], list) and len(npc["learning"]) == 3,
                    "learning: three numeric values required")
            for value in npc["learning"]:
                number({"value": value}, "value")
        if "personality" in npc:
            require(isinstance(npc["personality"], dict), "personality: object required")
            for key in ("aggression", "empathy", "greed", "caution", "loyalty", "curiosity"):
                number(npc["personality"], key)

    farms = entities(message, "farms", 2000) if "farms" in message else []
    people = {npc["id"]: npc for npc in npcs}
    plots = {farm["id"]: farm for farm in farms}
    owners = set()
    for farm in farms:
        text(farm, "name")
        text(farm, "phase")
        owner = text(farm, "owner_id", limit=96)
        home = text(farm, "home_village_id", identifier=True)
        require(home in homes and (not owner or owner in people), "unknown farm owner or village")
        if owner:
            require(people[owner]["home_village_id"] == home, "farm owner village mismatch")
            require(owner not in owners, "duplicate farm owner")
            owners.add(owner)
        for field in ("chunk_x", "chunk_y"):
            number(farm, field, -1e12, 1e12, integer=True)
        number(farm, "phase_code", 0, 4, integer=True)
        for field in ("growth", "care"):
            number(farm, field, 0, 1)
        capacity = number(farm, "capacity", 1, SAFE_INTEGER, integer=True)
        number(farm, "stored_food", 0, capacity, integer=True)
        number(farm, "harvests", 0, SAFE_INTEGER, integer=True)
    for npc in npcs:
        farm_id = npc.get("farm_id")
        if farm_id:
            require(farm_id in plots and plots[farm_id]["owner_id"] == npc["id"],
                    "unknown or mismatched NPC farm")
        for key in ("migration_village_id", "assignment_village_id"):
            if npc.get(key):
                require(npc[key] in homes, f"{key}: unknown village")
        if "known_village_ids" in npc:
            known = npc["known_village_ids"]
            require(isinstance(known, list) and len(known) <= 128, "invalid known villages")
            require(all(isinstance(identity, str) and identity in homes for identity in known),
                    "unknown known village")

    houses = entities(message, "houses", 2000) if "houses" in message else []
    dwellings = {house["id"]: house for house in houses}
    housed = set()
    for house in houses:
        home = text(house, "home_village_id", identifier=True)
        owner = text(house, "owner_id", limit=96)
        reserved = text(house, "reserved_for_id", limit=96)
        require(home in homes, "unknown house village")
        require(not owner or owner in people, "unknown house owner")
        require(not reserved or reserved in people, "unknown house reservation")
        require(not owner or not reserved, "occupied house cannot be reserved")
        for field in ("width", "depth"):
            if field in house:
                number(house, field, 1, 8, integer=True)
        for field, maximum in (("facing", 3), ("style", 5), ("shared_walls", 15)):
            if field in house:
                number(house, field, 0, maximum, integer=True)
        for field in ("door_x", "door_y"):
            if field in house:
                number(house, field, -1e12, 1e12)
        if owner:
            require(owner not in housed and people[owner]["home_village_id"] == home,
                    "duplicate or mismatched house ownership")
            housed.add(owner)
    for npc in npcs:
        if npc.get("house_id"):
            require(npc["house_id"] in dwellings and dwellings[npc["house_id"]]["owner_id"] == npc["id"],
                    "unknown or mismatched NPC house")
    for village in villages:
        for field in ("trade_visits", "aid_deliveries", "raids"):
            if field in village:
                number(village, field, 0, SAFE_INTEGER, integer=True)
        diplomacy = village.get("diplomacy", [])
        require(isinstance(diplomacy, list) and len(diplomacy) <= 128, "invalid diplomacy")
        for relation in diplomacy:
            require(isinstance(relation, dict), "relation object required")
            require(text(relation, "village_id", identifier=True) in homes, "unknown diplomatic village")
            number(relation, "relation", -100, 100)
            number(relation, "embargo_seconds", 0, 1e9)
        if "leader_id" in village:
            leader = text(village, "leader_id", limit=96)
            require(not leader or (leader in people and people[leader]["home_village_id"] == village["id"]),
                    "unknown or mismatched village leader")

    waterways = message.get("waterways", [])
    bridges = message.get("bridges", [])
    require(isinstance(waterways, list) and len(waterways) <= 2048, "invalid waterways")
    require(isinstance(bridges, list) and len(bridges) <= 4096, "invalid bridges")
    for water in waterways:
        require(isinstance(water, dict), "waterway object required")
        for field in ("x1", "y1", "x2", "y2"):
            number(water, field, -1e12, 1e12)
        number(water, "width", .1, 64)
    for bridge in bridges:
        require(isinstance(bridge, dict), "bridge object required")
        for field in ("x", "y"):
            number(bridge, field, -1e12, 1e12)

    roads = message.get("roads", [])
    paths = message.get("village_paths", [])
    require(isinstance(paths, list) and len(paths) <= 4096, "invalid village paths")
    for path in paths:
        require(isinstance(path, dict), "path object required")
        require(text(path, "home_village_id", identifier=True) in homes, "unknown path village")
        for field in ("x1", "y1", "x2", "y2"):
            number(path, field, -1e12, 1e12)
        number(path, "width", .1, 8)
        require(path["y1"] == path["y2"] and 0 <= path["x2"] - path["x1"] <= 64,
                "path must be a bounded horizontal tile run")
    require(isinstance(roads, list) and len(roads) <= 512, "invalid roads")
    for road in roads:
        require(isinstance(road, dict), "road object required")
        a = text(road, "from_village_id", identifier=True)
        b = text(road, "to_village_id", identifier=True)
        require(a in homes and b in homes and a != b, "invalid road endpoints")
    letters = entities(message, "letters", 256) if "letters" in message else []
    for letter in letters:
        for key in ("origin_village_id", "destination_village_id"):
            require(text(letter, key, identifier=True) in homes, "unknown letter village")
        require(letter["origin_village_id"] != letter["destination_village_id"], "same letter endpoints")
        carrier = text(letter, "carrier_id", limit=96)
        require(not carrier or carrier in people, "unknown letter carrier")
        subject = text(letter, "subject_id", limit=96)
        require(not subject or ID_PATTERN.fullmatch(subject), "invalid letter subject")
        number(letter, "kind", 0, 2, integer=True)
        number(letter, "fee", 0, SAFE_INTEGER, integer=True)
        number(letter, "created_seconds")
        number(letter, "expires_seconds", letter["created_seconds"])
        boolean(letter, "delivered")
        require(not letter["delivered"] or letter["fee"] == 0, "delivered letter holds unpaid fee")

    for monster in entities(message, "monsters", 5000):
        boolean(monster, "alive")
        boolean(monster, "boss")
        number(monster, "health", -1e9, 1e9)
        number(monster, "max_health", 0.001, 1e9)
        if "species_index" in monster:
            number(monster, "species_index", 0, 65535, integer=True)
        for key in ("species_id", "name", "model_id"):
            if key in monster:
                text(monster, key, 256)
        if "behavior" in monster:
            require(text(monster, "behavior", 32) in ("idle", "wander", "chase", "flee"),
                    "unknown animal behavior")
        if "hostile" in monster:
            boolean(monster, "hostile")

    for site in entities(message, "resources", 512):
        text(site, "name")
        number(site, "kind", 0, 2, integer=True)
        number(site, "stock")
        number(site, "capacity", 0.001)

    player = message.get("player")
    require(isinstance(player, dict), "player object required")
    text(player, "id", identifier=True)
    text(player, "name")
    boolean(player, "alive")
    number(player, "x", -1e12, 1e12)
    number(player, "y", -1e12, 1e12)
    number(player, "health", -1e9, 1e9)
    number(player, "max_health", 0.001, 1e9)
    number(player, "gold", 0, SAFE_INTEGER, integer=True)
    news = message.get("news")
    regional_news = message.get("regional_news", [])
    require(isinstance(regional_news, list) and len(regional_news) <= 8, "invalid regional news")
    require(all(isinstance(item, str) and len(item) <= 2048 for item in regional_news), "invalid regional news text")
    require(isinstance(news, list) and len(news) <= 40, "news: up to 40 strings required")
    require(all(isinstance(item, str) and len(item) <= 2048 for item in news), "invalid news")
    return message


def no_duplicates(pairs):
    result = {}
    for key, value in pairs:
        require(key not in result, f"duplicate JSON field: {key}")
        result[key] = value
    return result


def reject_constant(value):
    raise ValueError(f"invalid JSON constant: {value}")


def summarize(message):
    npcs = message["npcs"]
    living = [npc for npc in npcs if npc["alive"]]
    monsters = [mob for mob in message["monsters"] if mob["alive"]]
    villages = []
    for village in message["villages"]:
        residents = [npc for npc in npcs if npc["home_village_id"] == village["id"]]
        alive = [npc for npc in residents if npc["alive"]]
        radius = village.get("radius", 6)
        present = [npc for npc in living if abs(npc["x"] - village["x"]) <= radius
                   and abs(npc["y"] - village["y"]) <= radius]
        nearby_mobs = [mob for mob in monsters if abs(mob["x"] - village["x"]) <= radius
                       and abs(mob["y"] - village["y"]) <= radius]
        houses = [house for house in message.get("houses", [])
                  if house["home_village_id"] == village["id"]]
        farms = [farm for farm in message.get("farms", [])
                 if farm["home_village_id"] == village["id"]]
        villages.append({
            **village,
            "residents": len(residents),
            "living_residents": len(alive),
            "present_npcs": len(present),
            "nearby_monsters": len(nearby_mobs),
            "resident_gold": sum(npc["gold"] for npc in residents),
            "houses": len(houses),
            "occupied_houses": sum(bool(house["owner_id"]) for house in houses),
            "migrating_residents": sum(bool(npc.get("migration_village_id")) for npc in alive),
            "farms": len(farms),
            "ripe_farms": sum(farm["phase_code"] == 4 for farm in farms),
            "farm_food": sum(farm["stored_food"] for farm in farms),
            "average_health_percent": (
                sum(max(0, min(100, npc["health"] / npc["max_health"] * 100))
                    for npc in alive) / len(alive) if alive else None
            ),
        })
    return {
        "npcs": len(npcs), "alive_npcs": len(living), "down_npcs": len(npcs) - len(living),
        "inherited_npcs": sum(npc["inherited"] for npc in living),
        "monsters": len(monsters), "bosses": sum(mob["boss"] for mob in monsters),
        "gold": (message["player"]["gold"] + sum(npc["gold"] for npc in npcs)
                 + sum(village["treasury"] for village in message["villages"])
                 + sum(letter["fee"] for letter in message.get("letters", []))),
        "villages": villages,
    }


class Store:
    def __init__(self):
        self.lock = threading.Lock()
        self.worlds = {}
        self.events = deque(maxlen=60)
        self.accepted = 0
        self.rejected = 0

    def prune(self, now):
        expired = [key for key, entry in self.worlds.items()
                   if now - entry["received_monotonic"] > RETENTION_SECONDS]
        for key in expired:
            del self.worlds[key]

    def reject(self, reason):
        with self.lock:
            self.rejected += 1
            self.events.appendleft({"time_ms": int(time.time() * 1000),
                                    "kind": "rejected", "message": reason[:240]})

    def ingest(self, message):
        world_id = message["world_id"]
        now = time.monotonic()
        summary = summarize(message)
        with self.lock:
            self.prune(now)
            old = self.worlds.get(world_id)
            retired = deque(maxlen=32) if old is None else deque(old["retired_sessions"], maxlen=32)
            if old:
                old_message = old["message"]
                if message["session_id"] in retired:
                    return 409, "retired session"
                if old_message["session_id"] == message["session_id"]:
                    if message["sequence"] <= old_message["sequence"]:
                        return 409, "duplicate or out-of-order sequence"
                else:
                    if now - old["received_monotonic"] <= STALE_SECONDS:
                        return 409, "world ID already has an active session; use a different world_id"
                    retired.append(old_message["session_id"])
            elif len(self.worlds) >= MAX_WORLDS:
                return 429, "world capacity reached; idle worlds expire after 10 minutes"
            if old is None or old["message"]["session_id"] != message["session_id"]:
                self.events.appendleft({"time_ms": int(time.time() * 1000), "kind": "session",
                                        "message": f"{world_id} / {message['session_id']} connected"})
            self.worlds[world_id] = {
                "message": message, "summary": summary, "received_monotonic": now,
                "received_at_ms": int(time.time() * 1000), "retired_sessions": retired,
            }
            self.accepted += 1
        return 202, "accepted"

    def snapshot(self):
        now = time.monotonic()
        with self.lock:
            self.prune(now)
            worlds = []
            for world_id, entry in sorted(self.worlds.items()):
                age = now - entry["received_monotonic"]
                worlds.append({
                    "world_id": world_id, "active": age <= STALE_SECONDS,
                    "age_seconds": round(age, 2), "received_at_ms": entry["received_at_ms"],
                    "snapshot": entry["message"], "summary": entry["summary"],
                })
            return {
                "schema_version": 1, "server_time_ms": int(time.time() * 1000),
                "stale_seconds": STALE_SECONDS, "accepted": self.accepted,
                "rejected": self.rejected, "worlds": worlds, "events": list(self.events),
            }


STORE = Store()


class Handler(BaseHTTPRequestHandler):
    server_version = "BaseGamesMonitor/1"

    def setup(self):
        super().setup()
        self.connection.settimeout(5)

    def log_message(self, format_string, *args):
        # Polling does not flood the console. Rejections are visible in the dashboard.
        pass

    def local_request(self):
        port = self.server.server_port
        allowed = {f"127.0.0.1:{port}", f"localhost:{port}"}
        if port == 80:
            allowed.update({"127.0.0.1", "localhost"})
        if self.headers.get("Host", "") not in allowed:
            return False
        origin = self.headers.get("Origin")
        return origin is None or origin in {f"http://{host}" for host in allowed}

    def respond(self, status, body, content_type="application/json; charset=utf-8"):
        if isinstance(body, (dict, list)):
            body = json.dumps(body, ensure_ascii=True, allow_nan=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Content-Security-Policy",
                         "default-src 'self'; script-src 'self'; style-src 'self'; "
                         "connect-src 'self'; img-src 'self' data:; frame-ancestors 'none'")
        self.end_headers()
        try:
            self.wfile.write(body)
        except (BrokenPipeError, ConnectionResetError, TimeoutError):
            pass

    def do_GET(self):
        if not self.local_request():
            self.respond(403, {"error": "local origin required"})
            return
        path = urlsplit(self.path).path
        if path == "/api/state":
            self.respond(200, STORE.snapshot())
        elif path in STATIC:
            filename, content_type = STATIC[path]
            try:
                self.respond(200, (ROOT / filename).read_bytes(), content_type)
            except OSError:
                self.respond(404, {"error": "asset missing"})
        else:
            self.respond(404, {"error": "not found"})

    def do_POST(self):
        if not self.local_request():
            self.respond(403, {"error": "local origin required"})
            return
        if urlsplit(self.path).path != "/api/messages":
            self.respond(404, {"error": "not found"})
            return
        try:
            require(self.headers.get_content_type() == "application/json",
                    "Content-Type must be application/json")
            require("Transfer-Encoding" not in self.headers, "chunked requests are unsupported")
            length = int(self.headers.get("Content-Length", "0"))
            require(0 < length <= MAX_BODY, "body must be 1 byte to 2 MiB")
            raw = self.rfile.read(length)
            require(len(raw) == length, "incomplete body")
            message = validate(json.loads(raw.decode("utf-8"), object_pairs_hook=no_duplicates,
                                          parse_constant=reject_constant))
        except (ValueError, TypeError, KeyError, RecursionError, OverflowError, TimeoutError, OSError) as error:
            reason = str(error)[:240]
            STORE.reject(reason)
            self.respond(400, {"error": reason})
            return
        status, reason = STORE.ingest(message)
        if status != 202:
            STORE.reject(reason)
        self.respond(status, {"status": reason, "world_id": message["world_id"],
                              "sequence": message["sequence"]})


class LocalServer(ThreadingHTTPServer):
    daemon_threads = True
    block_on_close = False

    def __init__(self, address, handler):
        self.slots = threading.BoundedSemaphore(16)
        super().__init__(address, handler)

    def process_request(self, request, client_address):
        if not self.slots.acquire(blocking=False):
            self.shutdown_request(request)
            return
        try:
            super().process_request(request, client_address)
        except Exception:
            self.slots.release()
            raise

    def process_request_thread(self, request, client_address):
        try:
            super().process_request_thread(request, client_address)
        finally:
            self.slots.release()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=8765)
    args = parser.parse_args()
    if not 1 <= args.port <= 65535:
        parser.error("port must be 1-65535")
    try:
        server = LocalServer(("127.0.0.1", args.port), Handler)
    except OSError as error:
        parser.exit(1, f"Cannot start local monitor: {error}\n")
    print(f"BaseGames monitor: http://127.0.0.1:{args.port}", flush=True)
    print("POST JSON to /api/messages. Ctrl+C stops the collector. State is in memory only.", flush=True)
    try:
        server.serve_forever(poll_interval=0.5)
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
