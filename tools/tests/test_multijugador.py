"""S72: what tools/multijugador.py decides without opening the game."""

import json
import sqlite3
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import multijugador as multi  # noqa: E402
import partida_botin  # noqa: E402


class Mosaic(unittest.TestCase):
    def overlap(self, one, other):
        return (one.x < other.x + other.width and other.x < one.x + one.width
                and one.y < other.y + other.height and other.y < one.y + one.height)

    def test_three_windows_fit_side_by_side(self):
        for area in [(0, 0, 2560, 1440), (0, 0, 3840, 2080), (100, 40, 2100, 1300)]:
            windows = multi.mosaic(*area)
            self.assertEqual(len(windows), 3)
            for i, w in enumerate(windows):
                self.assertGreaterEqual((w.width, w.height), multi.SMALLEST)
                self.assertGreaterEqual(w.x, area[0] + multi.FRAME_SIDE)
                self.assertGreaterEqual(w.y, area[1] + multi.FRAME_TOP)
                self.assertLessEqual(w.x + w.width + multi.FRAME_SIDE, area[0] + area[2])
                self.assertLessEqual(w.y + w.height + multi.FRAME_SIDE, area[1] + area[3])
                for other in windows[:i]:
                    self.assertFalse(self.overlap(w, other), area)

    def test_they_show_what_a_window_of_the_normal_game_shows(self):
        for w in multi.mosaic(0, 0, 2560, 1440):
            self.assertAlmostEqual(w.width / w.height, 16 / 9, places=2)

    def test_on_a_small_screen_they_overlap_but_do_not_shrink(self):
        for w in multi.mosaic(0, 0, 1366, 728):
            self.assertEqual((w.width, w.height), multi.SMALLEST)


class Memory(unittest.TestCase):
    def test_b_has_no_window_if_there_is_no_room(self):
        self.assertEqual(multi.without_window(free_mb=4000), set())
        self.assertEqual(multi.without_window(free_mb=1200), {"B"})

    def test_without_windows_nobody_has_one(self):
        self.assertEqual(multi.without_window(free_mb=9000, none=True), {"A", "B", "C"})


class Tones(unittest.TestCase):
    def test_what_each_creature_is_for_each_faction(self):
        tones = multi.creature_tones([
            {"entry": 1, "faction": "HOSTILE"},
            {"entry": 2, "faction": "NEUTRAL_DEFENSIVE"},
            {"entry": 3, "faction": "NEUTRAL_PASSIVE"},
            {"entry": 4, "faction": "NEUTRAL_PASSIVE", "npc_flags": ["VENDOR"]},
            {"entry": 5, "faction": "SEAL", "npc_flags": ["GUARD"]},
            {"entry": 6, "faction": "VEIL"}])
        self.assertEqual({k: (v["1"], v["2"]) for k, v in tones.items()}, {
            "1": ("red", "red"), "2": ("yellow", "yellow"), "3": ("yellow", "yellow"), "4": ("green", "green"),
            "5": ("green", "red"), "6": ("red", "green")})

    def test_the_real_templates_are_understood(self):
        tones = multi.creature_tones(multi.read_templates())
        self.assertGreater(len(tones), 20)


class Preparation(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.path = Path(self.folder.name) / "characters.db"
        sql = ROOT / "server/sql/characters"
        self.db = sqlite3.connect(self.path)
        for name in ["00_001_core", "02_001_characters", "03_001_stats", "11_001_economy", "20_001_progression"]:
            self.db.executescript((sql / f"{name}.sql").read_text(encoding="utf-8"))
        for guid, name in enumerate(["Ana", "Blas", "Ciro"], 1):
            self.db.execute("INSERT INTO characters (guid, account_id, name, race_id, class_id, position_x, position_y, created_at)"
                            " VALUES (?, ?, ?, 1, 1, ?, 50, 0)", (guid, guid, name, guid * 100))
            self.db.execute("INSERT INTO character_stats VALUES (?, 10, 0, 0, 0)", (guid,))
        self.db.commit()
        self.names = {"A": "Ana", "B": "Blas", "C": "Ciro"}

    def tearDown(self):
        self.db.close()
        self.folder.cleanup()

    def row(self, name):
        return self.db.execute("SELECT level, position_x, position_y FROM characters WHERE name = ?", (name,)).fetchone()

    def test_safe_puts_the_three_where_a_was(self):
        multi.prepare(self.path, self.names, "safe")
        for name in self.names.values():
            level, x, y = self.row(name)
            self.assertEqual(level, multi.LEVEL)
            self.assertLess(abs(x - 100) + abs(y - 50), 12)

    def test_contested_keeps_their_dots_apart(self):
        multi.prepare(self.path, self.names, "contested")
        places = [self.row(n)[1:] for n in self.names.values()]
        for i, (x, y) in enumerate(places):
            for ox, oy in places[:i]:
                self.assertGreaterEqual(((x - ox) ** 2 + (y - oy) ** 2) ** 0.5, 5)

    def test_novice_only_changes_the_level_of_b(self):
        before = self.row("Ana"), self.row("Blas"), self.row("Ciro")
        multi.prepare(self.path, self.names, "novice")
        self.assertEqual(self.row("Blas"), (9,) + before[1][1:])
        self.assertEqual((self.row("Ana"), self.row("Ciro")), (before[0], before[2]))

    def test_social_gives_money_to_both_and_titles_to_a(self):
        multi.prepare(self.path, self.names, "social")
        self.assertEqual(self.db.execute("SELECT character_guid, money FROM character_money").fetchall(), [(1, multi.MONEY), (2, multi.MONEY)])
        self.assertEqual(self.db.execute("SELECT character_guid, title_id FROM character_title").fetchall(), [(1, 1), (1, 2)])
        self.assertEqual([self.row(n)[0] for n in self.names.values()], [multi.LEVEL, multi.LEVEL, 1])

    def test_they_start_with_full_health(self):
        multi.prepare(self.path, self.names, "contested")
        self.assertEqual(self.db.execute("SELECT COUNT(*) FROM character_stats").fetchone()[0], 0)

    def test_nobody_is_touched_while_in_the_world(self):
        self.db.execute("UPDATE characters SET online = 1 WHERE name = 'Blas'")
        self.db.commit()
        with self.assertRaises(multi.StillOnline):
            multi.prepare(self.path, self.names, "contested", patience=0.2)
        self.assertEqual(self.row("Ana")[0], 1)
        multi.prepare(self.path, self.names, "contested", who=["A", "C"], patience=0.2)
        self.assertEqual((self.row("Ana")[0], self.row("Blas")[0]), (multi.LEVEL, 1))


class Loot(unittest.TestCase):
    def test_every_creature_drops_both_and_the_data_of_the_game_does_not_change(self):
        with tempfile.TemporaryDirectory() as folder:
            data = Path(folder) / "data"
            partida_botin.write_data(data)
            added = json.loads((data / "s12_loot/partida.json").read_text(encoding="utf-8"))["additions"]
            self.assertGreater(len(added), 50)
            self.assertEqual([e["item"] for e in added[0]["entries"]], [partida_botin.GOOD, partida_botin.COMMON])
            self.assertFalse((ROOT / "server/data/s12_loot/partida.json").exists())

    def test_what_dropped_is_counted_in_bags_and_mail(self):
        with tempfile.TemporaryDirectory() as folder:
            path, log = Path(folder) / "characters.db", Path(folder) / "worldserver.log"
            db = sqlite3.connect(path)
            db.execute("CREATE TABLE item_instance (entry INTEGER, location INTEGER)")
            db.executemany("INSERT INTO item_instance VALUES (?, ?)", [(partida_botin.GOOD, 1), (partida_botin.COMMON, 1)])
            db.execute("CREATE TABLE mail_items (item_entry INTEGER, count INTEGER)")
            db.executemany("INSERT INTO mail_items VALUES (?, ?)", [(partida_botin.GOOD, 1), (partida_botin.COMMON, 1)])
            db.commit()
            db.close()
            log.write_text('{"event":"loot.generated","entries":2}\n{"event":"loot.generated","entries":3}\n{"event":"loot.taken"}\n', encoding="utf-8")
            self.assertEqual(partida_botin.count(path, log), {"dropped": 2, "in_bags": 1, "in_mail": 1, "all": 2})


class Posts(unittest.TestCase):
    def test_what_one_writes_the_other_reads(self):
        with tempfile.TemporaryDirectory() as folder:
            sync = multi.Sync(Path(folder))
            self.assertFalse(sync.has("out_safe", "A"))
            sync.post("out_safe", "A", {"x": 1})
            self.assertTrue(sync.has("out_safe", "A"))
            self.assertEqual(json.loads((Path(folder) / "out_safe.A.json").read_text(encoding="utf-8")), {"x": 1})

    def test_the_place_is_prepared_when_everybody_is_out(self):
        with tempfile.TemporaryDirectory() as folder:
            sync = multi.Sync(Path(folder))
            self.assertIsNone(multi.next_place(sync))
            for role in "AB":
                sync.post("out_safe", role)
            self.assertIsNone(multi.next_place(sync))
            sync.post("gone", "C")  # its process has ended
            self.assertEqual(multi.next_place(sync), "safe")
            sync.post("placed_safe", "P")
            self.assertIsNone(multi.next_place(sync))
            sync.post("out_novice", "B")  # only B leaves for that one
            self.assertEqual(multi.next_place(sync), "novice")


class Report(unittest.TestCase):
    def check(self, step, what, ok):
        return {"step": step, "spec": "S70", "check": what, "ok": ok, "role": "A", "seen": {}}

    def test_the_report_joins_the_three_in_order(self):
        joined = multi.join_reports({"A": {"checks": [self.check(1, "a", True), self.check(5, "b", False)], "result": "done"},
                                     "C": {"checks": [self.check(2, "c", None)], "result": "done"}, "B": None}, memory={})
        self.assertEqual([c["check"] for c in joined["checks"]], ["a", "c", "b"])
        self.assertEqual(joined["totals"], {"yes": 1, "no": 1, "not_checked": 1})
        self.assertEqual(joined["results"], {"A": "done", "B": "no_report", "C": "done"})

    def test_it_says_who_did_not_finish(self):
        self.assertEqual(multi.unfinished({"results": {"A": "somebody_missing", "B": "done", "C": "enter_failed"}}),
                         ["FALLO: el cliente A no ha terminado (somebody_missing)", "FALLO: el cliente C no ha terminado (enter_failed)"])


if __name__ == "__main__":
    unittest.main()
