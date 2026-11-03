"""Protocol regression cases. No game, graphics context or network required."""

import copy
import json
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import server


class ProtocolTests(unittest.TestCase):
    def setUp(self):
        self.message = json.loads((server.ROOT / "example.json").read_text(encoding="utf-8"))
        self.store = server.Store()
        self.clock = patch.object(server.time, "monotonic", return_value=100.0)
        self.now = self.clock.start()
        self.addCleanup(self.clock.stop)

    def ingest(self, message=None):
        return self.store.ingest(server.validate(copy.deepcopy(message or self.message)))[0]

    def test_unicode_snapshot_and_counts(self):
        self.assertEqual(self.ingest(), 202)
        world = self.store.snapshot()["worlds"][0]
        self.assertEqual(world["snapshot"]["npcs"][0]["name"], "에다")
        self.assertEqual(world["summary"]["alive_npcs"], 2)
        self.assertEqual(world["summary"]["inherited_npcs"], 1)
        self.assertEqual(world["summary"]["monsters"], 2)
        self.assertEqual(world["summary"]["gold"], 261)

    def test_replay_does_not_refresh_liveness(self):
        self.ingest()
        self.now.return_value = 111.0
        self.assertEqual(self.ingest(), 409)
        self.assertFalse(self.store.snapshot()["worlds"][0]["active"])

    def test_animal_fields_are_optional_and_preserved(self):
        server.validate(copy.deepcopy(self.message))
        animal = self.message["monsters"][0]
        animal.update(species_index=5, species_id="Rabbit", name="토끼",
                      model_id="embers_animals_v2/MOB_Rabbit_01", behavior="flee", hostile=False)
        self.assertEqual(self.ingest(), 202)
        snapshot = self.store.snapshot()["worlds"][0]["snapshot"]
        self.assertEqual(snapshot["monsters"][0]["name"], "토끼")
        self.assertFalse(snapshot["monsters"][0]["hostile"])
        self.assertEqual(self.store.snapshot()["worlds"][0]["summary"]["monsters"], 2)

    def test_animal_fields_reject_invalid_types_and_states(self):
        for key, value in (("species_index", -1), ("species_index", True),
                           ("species_index", 1.5), ("name", 123), ("model_id", []),
                           ("hostile", "false"), ("behavior", "teleport")):
            with self.subTest(field=key, value=value):
                message = copy.deepcopy(self.message)
                message["monsters"][0][key] = value
                with self.assertRaises(ValueError):
                    server.validate(message)

    def add_farm(self):
        npc = self.message["npcs"][0]
        npc["farm_id"] = "field-a"
        self.message["farms"] = [{
            "id": "field-a", "name": "에다의 밭", "owner_id": npc["id"],
            "home_village_id": npc["home_village_id"], "x": 11.5, "y": 11.5,
            "chunk_x": 1, "chunk_y": 1, "phase": "수확 가능", "phase_code": 4,
            "growth": 1, "care": .7, "stored_food": 9, "capacity": 36, "harvests": 2,
        }]

    def test_farm_stock_is_separate_from_market_and_gold(self):
        baseline = server.summarize(self.message)
        self.add_farm()
        self.assertEqual(self.ingest(), 202)
        summary = self.store.snapshot()["worlds"][0]["summary"]
        self.assertEqual(summary["gold"], baseline["gold"])
        village = summary["villages"][0]
        self.assertEqual(village["food"], baseline["villages"][0]["food"])
        self.assertEqual((village["farms"], village["ripe_farms"], village["farm_food"]), (1, 1, 9))

    def test_farm_rejects_invalid_ownership_and_stock(self):
        self.add_farm()
        for key, value in (("owner_id", "missing"), ("home_village_id", "missing"),
                           ("stored_food", 37), ("stored_food", -1), ("growth", 1.01),
                           ("phase_code", 5), ("chunk_x", 1.5)):
            with self.subTest(field=key, value=value):
                message = copy.deepcopy(self.message)
                message["farms"][0][key] = value
                with self.assertRaises(ValueError):
                    server.validate(message)

    def test_dangling_npc_farm_reference_is_rejected(self):
        self.message["npcs"][0]["farm_id"] = "missing"
        with self.assertRaises(ValueError):
            server.validate(self.message)

    def test_new_goals_and_old_snapshot_are_supported(self):
        server.validate(copy.deepcopy(self.message))
        for goal in range(10, 17):
            message = copy.deepcopy(self.message)
            message["npcs"][0]["goal_code"] = goal
            server.validate(message)
        self.message["npcs"][0]["goal_code"] = 17
        with self.assertRaises(ValueError):
            server.validate(self.message)

    def test_house_and_leader_references(self):
        person = self.message["npcs"][0]
        person["house_id"] = "home-a"
        self.message["villages"][0]["leader_id"] = person["id"]
        self.message["houses"] = [{
            "id": "home-a", "home_village_id": "0", "owner_id": person["id"],
            "reserved_for_id": "", "x": 8.5, "y": 8.5,
        }]
        server.validate(copy.deepcopy(self.message))
        self.message["houses"][0]["owner_id"] = self.message["npcs"][1]["id"]
        with self.assertRaises(ValueError):
            server.validate(self.message)

    def test_expanded_village_presence_and_mail_escrow(self):
        self.message["villages"][0]["radius"] = 16
        self.message["npcs"][0]["x"] = 18.5
        destination = copy.deepcopy(self.message["villages"][0])
        destination.update(id="1", name="이웃", x=100, treasury=0)
        self.message["villages"].append(destination)
        self.message["letters"] = [{
            "id": "letter-a", "origin_village_id": "0", "destination_village_id": "1",
            "carrier_id": "", "subject_id": "", "kind": 0, "fee": 2, "delivered": False,
            "created_seconds": 0, "expires_seconds": 600, "x": 4.5, "y": 3.5,
        }]
        self.message["villages"][0]["treasury"] -= 2
        self.assertEqual(self.ingest(), 202)
        summary = self.store.snapshot()["worlds"][0]["summary"]
        self.assertEqual(summary["gold"], 261)
        self.assertEqual(summary["villages"][0]["present_npcs"], 2)

    def test_abandoned_farm_preserves_stock(self):
        self.add_farm()
        self.message["farms"][0]["owner_id"] = ""
        self.message["npcs"][0]["farm_id"] = ""
        self.assertEqual(self.ingest(), 202)
        self.assertEqual(self.store.snapshot()["worlds"][0]["summary"]["villages"][0]["farm_food"], 9)

    def test_optional_house_geometry_and_street_runs(self):
        person = self.message["npcs"][0]
        person["house_id"] = "home-a"
        self.message["houses"] = [{
            "id": "home-a", "home_village_id": "0", "owner_id": person["id"],
            "reserved_for_id": "", "x": 8, "y": 8.5, "width": 2, "depth": 1,
            "facing": 1, "style": 4, "shared_walls": 1, "door_x": 8.5, "door_y": 9.5,
        }]
        self.message["village_paths"] = [{
            "home_village_id": "0", "x1": 7.5, "y1": 9.5, "x2": 12.5, "y2": 9.5, "width": 1,
        }]
        self.assertEqual(self.ingest(), 202)
        for field, value in (("width", 0), ("depth", True), ("facing", 4),
                             ("style", 6), ("shared_walls", 16), ("door_x", float("nan"))):
            with self.subTest(field=field):
                invalid = copy.deepcopy(self.message)
                invalid["houses"][0][field] = value
                with self.assertRaises(ValueError):
                    server.validate(invalid)
        for field, value in (("home_village_id", "missing"), ("x2", 1000), ("y2", 10.5)):
            with self.subTest(path=field):
                invalid = copy.deepcopy(self.message)
                invalid["village_paths"][0][field] = value
                with self.assertRaises(ValueError):
                    server.validate(invalid)

    def test_snapshot_replaces_removed_entities(self):
        self.ingest()
        self.message["sequence"] = 2
        self.message["npcs"] = []
        self.message["monsters"] = []
        self.assertEqual(self.ingest(), 202)
        summary = self.store.snapshot()["worlds"][0]["summary"]
        self.assertEqual(summary["npcs"], 0)
        self.assertEqual(summary["monsters"], 0)

    def test_distinct_worlds_preserve_same_local_entity_ids(self):
        self.ingest()
        self.message["world_id"] = "player-b"
        self.assertEqual(self.ingest(), 202)
        worlds = self.store.snapshot()["worlds"]
        self.assertEqual(len(worlds), 2)
        self.assertEqual(sum(world["summary"]["alive_npcs"] for world in worlds), 4)

    def test_live_session_conflict_and_restart(self):
        old = copy.deepcopy(self.message)
        self.ingest()
        self.message["session_id"] = "new-session"
        self.assertEqual(self.ingest(), 409)
        self.now.return_value = 111.0
        self.assertEqual(self.ingest(), 202)
        old["sequence"] = 100
        self.assertEqual(self.ingest(old), 409)
        self.assertEqual(self.store.snapshot()["worlds"][0]["snapshot"]["session_id"], "new-session")

    def test_expired_world_is_removed(self):
        self.ingest()
        self.now.return_value = 701.0
        self.assertEqual(self.store.snapshot()["worlds"], [])

    def test_duplicate_ids_are_rejected(self):
        self.message["npcs"].append(copy.deepcopy(self.message["npcs"][0]))
        with self.assertRaises(ValueError):
            server.validate(self.message)

    def test_unknown_village_is_rejected(self):
        self.message["npcs"][0]["home_village_id"] = "missing"
        with self.assertRaises(ValueError):
            server.validate(self.message)

    def test_invalid_optional_field_is_rejected(self):
        self.message["npcs"][0]["target_id"] = {"toString": 3}
        with self.assertRaises(ValueError):
            server.validate(self.message)

    def test_nonfinite_and_boolean_sequence_are_rejected(self):
        for value in (True, float("nan"), float("inf"), 0, -1):
            with self.subTest(sequence=value):
                message = copy.deepcopy(self.message)
                message["sequence"] = value
                with self.assertRaises(ValueError):
                    server.validate(message)

    def test_malformed_utf8_string_is_rejected(self):
        self.message["npcs"][0]["name"] = "\ud800"
        with self.assertRaises(ValueError):
            server.validate(self.message)

    def test_duplicate_keys_are_rejected(self):
        with self.assertRaises(ValueError):
            json.loads('{"sequence":1,"sequence":2}', object_pairs_hook=server.no_duplicates)


if __name__ == "__main__":
    unittest.main()
