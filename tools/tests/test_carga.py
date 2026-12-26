"""Reglas de la prueba de carga (tools/carga.py). No abre servidores.

    py -m unittest discover -s tools/tests
"""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import carga


def step(bots, p95=10.0, lost=0, playing=None, move=60.0):
    found = {"bots": bots, "playing": bots - lost if playing is None else playing, "lost": lost, "tick": {"p95": p95}, "move_ms": {"p95": move}}
    found["problems"] = carga.problems_of(found)
    return found


class Rules(unittest.TestCase):
    def test_percentile_is_the_nearest_rank(self):
        self.assertEqual(carga.percentile([], 95), 0)
        self.assertEqual(carga.percentile(list(range(100, 0, -1)), 95), 95)
        self.assertEqual(carga.percentile([7], 50), 7)

    def test_the_ticks_of_a_step(self):
        phases = {"poll_us": 1000, "sessions_us": 1000, "systems_us": 5000, "db_us": 0, "flush_us": 3000}
        rows = [{"at_us": i * 50_000, "work_us": 10_000, **phases} for i in range(99)]
        rows.append({"at_us": 99 * 50_000, "work_us": 80_000, **phases})
        summary = carga.tick_summary(rows)
        self.assertEqual((summary["p50"], summary["p99"], summary["max"]), (10, 10, 80))
        self.assertAlmostEqual(summary["over_budget_pct"], 1)
        self.assertAlmostEqual(summary["ticks_per_second"], 20)
        self.assertGreater(summary["share_pct"]["systems"], summary["share_pct"]["flush"])

    def test_no_ticks_is_not_an_error(self):
        self.assertEqual(carga.tick_summary([])["ticks"], 0)

    def test_the_limit_is_the_last_step_without_problems(self):
        self.assertEqual(carga.limit_of([step(10), step(50), step(100, p95=61)]), (50, 100))
        self.assertEqual(carga.limit_of([step(10), step(50, lost=1)]), (10, 50))
        self.assertEqual(carga.limit_of([step(10), step(50, playing=40)]), (10, 50))
        self.assertEqual(carga.limit_of([step(10), step(50, move=500)]), (10, 50))
        self.assertEqual(carga.limit_of([step(10), step(50)]), (50, None))
        self.assertEqual(carga.limit_of([]), (0, None))

    def test_a_busy_computer_spoils_the_measurement(self):
        quiet = {"bot_round_p95_ms": 5, "foreign_cpu_pct": 5}
        self.assertTrue(carga.is_reliable(quiet))
        self.assertFalse(carga.is_reliable({**quiet, "bot_round_p95_ms": 40}))
        self.assertFalse(carga.is_reliable({**quiet, "foreign_cpu_pct": 60}))

    def test_scattered_bots_use_every_place_before_repeating(self):
        places = [(0, 0), (1, 1), (2, 2)]
        self.assertEqual(set(carga.scatter(places, 3)), set(places))
        self.assertEqual(len(carga.scatter(places, 7)), 7)
        with self.assertRaises(ValueError):
            carga.scatter([], 1)

    def test_the_crowd_fits_in_its_place_without_piling_up(self):
        spots = [carga.crowd_spot(i) for i in range(200)]
        self.assertEqual(len(set(spots)), 200)
        for x, y in spots:
            self.assertLessEqual(abs(complex(x - carga.CROWD[0], y - carga.CROWD[1])), carga.CROWD_RADIUS)

    def test_the_bell_rings_when_asked(self):
        for now in (0, 95, 1439):
            local = now + carga.bell_offset(now, 3)
            self.assertEqual((local + 3) % 360, 0)

    def test_its_ports_are_not_those_of_a_real_game(self):
        self.assertFalse({carga.AUTH_PORT, carga.WORLD_PORT} & {7400, 7401, 7500, 7501})


if __name__ == "__main__":
    unittest.main()
