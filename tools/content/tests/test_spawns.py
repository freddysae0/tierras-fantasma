import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import spawns


def creature(entry, low, high, rank=0):
    return {"entry": entry, "level_min": low, "level_max": high, "rank": rank}


CREATURES = {c["entry"]: c for c in [
    creature(1, 1, 3), creature(2, 7, 9), creature(3, 9, 10, 1), creature(4, 8, 8, 4),
    creature(10, 9, 12), creature(11, 10, 13), creature(12, 15, 18), creature(13, 17, 18, 1), creature(14, 16, 16, 4)]}
ZONE_SPAWNS = {
    "spawns": [{"entry": e, "zone": 1 if e < 10 else 20, "respawn_s": 180} for e in CREATURES],
    "npcs": [{"entry": 90, "place": "town_20", "mark": "vendor"}]}
REGIONS = [{"id": 5, "zone": 1, "level": 1}, {"id": 6, "zone": 11, "level": 5}, {"id": 7, "zone": 20, "level": 9}, {"id": 8, "zone": 20, "level": 15}]
PLACES = [{"key": "start_human", "zone": 1, "region": 5}, {"key": "poi_20_low", "zone": 20, "region": 7},
          {"key": "poi_20_high", "zone": 20, "region": 8}, {"key": "poi_20_mid", "zone": 20, "region": 7}]


class SpawnsTest(unittest.TestCase):
    def rules(self, chosen=None, hosts=()):
        return spawns.build(ZONE_SPAWNS, CREATURES, REGIONS, PLACES, chosen or {}, hosts)["rules"]

    def entries(self, rules, **anchor):
        return [e["entry"] for r in rules if r["anchor"] == anchor for e in r["entries"]]

    def test_weak_creatures_live_closer_to_the_start(self):
        ring = {r["entries"][0]["entry"]: r["radius"] for r in self.rules() if r["anchor"] == {"place": "start_human"}}
        self.assertLess(ring[1], ring[2])

    def test_the_creatures_of_a_start_stay_on_its_ground(self):
        self.assertTrue(all(r.get("own_ground") for r in self.rules() if r["anchor"] == {"place": "start_human"}))

    def test_the_creatures_of_a_region_leave_the_starts_alone(self):
        clearance = {r["anchor"]["zone"]: r.get("start_clearance") for r in self.rules() if "zone" in r["anchor"]}
        self.assertEqual(clearance, {1: 175, 20: 175, 11: 115})  # the rest of its province too; by the capitals live the creatures of the last ring

    def test_only_the_lairs_have_packs(self):  # alone in the open, two at once kill whoever is of their level
        packs = [r["anchor"] for r in self.rules() if r.get("pack_max", 1) > 1]
        self.assertTrue(packs)
        self.assertTrue(all(a.get("place", "").startswith("poi_") for a in packs), packs)

    def test_a_lair_with_someone_to_talk_to_leaves_a_clearing_around_them(self):
        nearest = {p["key"]: min(r["min_distance"] for r in self.rules(hosts={"poi_20_high"}) if r["anchor"] == {"place": p["key"]}) for p in PLACES[1:3]}
        self.assertGreaterEqual(nearest["poi_20_high"], 14)
        self.assertLess(nearest["poi_20_low"], 14)

    def test_a_region_only_has_creatures_of_its_level(self):
        self.assertEqual(self.entries(self.rules(), zone=20, regions=[7]), [10, 11])
        self.assertIn(12, self.entries(self.rules(), zone=20, regions=[8]))

    def test_the_region_of_a_capital_has_the_creatures_of_its_race(self):
        self.assertEqual(self.entries(self.rules(), zone=11, regions=[6]), [1, 2])

    def test_every_creature_is_somewhere_and_rule_ids_are_unique(self):
        rules = self.rules()
        self.assertEqual(spawns.missing({"rules": rules}, ZONE_SPAWNS), [])
        self.assertEqual(len({r["rule_id"] for r in rules}), len(rules))

    def test_the_sites_file_chooses_who_lives_in_a_site(self):
        rules = self.rules({"poi_20_low": [11, 13]})
        self.assertEqual(sorted(self.entries(rules, place="poi_20_low")), [11, 13])
        self.assertEqual(sum(13 in [e["entry"] for e in r["entries"]] for r in rules), 1)

    def test_merchants_go_to_a_mark_that_exists(self):
        fixed = spawns.build(ZONE_SPAWNS, CREATURES, REGIONS, PLACES, {})["fixed"]
        self.assertEqual(fixed[0]["anchor"], {"place": "town_20", "mark": "vendor_2"})


if __name__ == "__main__":
    unittest.main()
