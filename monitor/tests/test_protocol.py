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
