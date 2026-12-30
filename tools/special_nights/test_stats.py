import sqlite3
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import stats  # noqa: E402

ZAMIZA = (0, "Zamiza", "crash")
FROTTIS = (1, "Fröttis", "oxide")
AI_A = (2, None, "coco")
AI_B = (3, None, "tiny")
POINTS = [10, 8, 6, 4]


class FakeGame:
    """Writes rows the way game/SpecialNightsStats.c does."""

    def __init__(self, path: Path):
        self.db = sqlite3.connect(path)
        self.db.executescript(stats.SCHEMA_PATH.read_text(encoding="utf-8"))

    def _cup_run(self, run):
        for name in ("Zamiza", "Fröttis"):
            self.db.execute("INSERT OR IGNORE INTO players (name) VALUES (?)", (name,))
        self.db.execute(
            "INSERT OR IGNORE INTO cup_runs (cup_run, started_at, mode, cup_id, cup_name, difficulty, humans, drivers_in_cup) "
            "VALUES (?, '2026-11-02T20:00:00', 'arcade', 0, 'Wumpa Cup', 160, 2, 4)",
            (run,),
        )

    def race(self, run, track_index, level_id, track_name, order, cup_points=(0, 0, 0, 0)):
        self._cup_run(run)
        self.db.execute("DELETE FROM races WHERE cup_run = ? AND track_index = ?", (run, track_index))
        race_id = self.db.execute(
            "INSERT INTO races (cup_run, track_index, level_id, track_name, laps, recorded_at) VALUES (?, ?, ?, ?, 3, 'x')",
            (run, track_index, level_id, track_name),
        ).lastrowid
        for place, (slot, player, character) in enumerate(order, 1):
            self.db.execute(
                "INSERT INTO race_results (race_id, slot, human, player, character, character_id, engine, place, points, cup_points, "
                "finished, race_time_ms, best_lap_ms, turbo_ms, avg_speed, top_speed, turbos) "
                "VALUES (?, ?, ?, ?, ?, ?, 'BALANCED', ?, ?, ?, 1, ?, ?, ?, ?, ?, 10)",
                (
                    race_id,
                    slot,
                    player is not None,
                    player,
                    character,
                    slot,
                    place,
                    POINTS[place - 1],
                    cup_points[place - 1],
                    120000 + place * 1000,
                    38000 + place * 500,
                    9000 - place * 100,
                    9000 - place * 10,
                    12000 - place * 10,
                ),
            )
        self.db.commit()
        return race_id

    def hit(self, race_id, attacker, victim, weapon, hits):
        self.db.execute("INSERT INTO race_hits VALUES (?, ?, ?, ?, ?)", (race_id, attacker, victim, weapon, hits))
        self.db.commit()

    def fire(self, race_id, slot, combo, combo_ms, longest_ms, turbos=0, perfect=0):
        self.db.execute("INSERT INTO race_fires VALUES (?, ?, ?, ?, ?, ?, ?)", (race_id, slot, combo, combo_ms, longest_ms, turbos, perfect))
        self.db.commit()

    def night(self, night, runs):
        self.db.execute(
            "INSERT INTO nights (night, seats, opponents, next_cup, round, drawn_after, updated_at, started_at) "
            "VALUES (?, 2, 1, 0, 1, 0, '2026-11-02T23:00:00', '2026-11-02T19:00:00')",
            (night,),
        )
        self.db.executemany("INSERT INTO night_cups (cup_run, night, round) VALUES (?, ?, 1)", [(run, night) for run in runs])
        self.db.commit()

    def cup_end(self, run, standings):
        self._cup_run(run)
        self.db.execute("DELETE FROM cup_results WHERE cup_run = ?", (run,))
        for place, ((slot, player, character), points) in enumerate(standings, 1):
            self.db.execute(
                "INSERT INTO cup_results (cup_run, slot, human, player, character, engine, final_place, points) "
                "VALUES (?, ?, ?, ?, ?, 'BALANCED', ?, ?)",
                (run, slot, player is not None, player, character, place, points),
            )
        self.db.execute("UPDATE cup_runs SET completed = 1, ended_at = 'y' WHERE cup_run = ?", (run,))
        self.db.commit()


class SpecialNightsStatsTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.path = Path(self.tmp.name) / "special_nights.db"
        self.game = FakeGame(self.path)

    def tearDown(self):
        self.game.db.close()
        self.tmp.cleanup()

    def test_schema_can_be_rerun(self):
        # The game runs the schema again and again.
        self.game.db.executescript(stats.SCHEMA_PATH.read_text(encoding="utf-8"))
        self.assertEqual(self.game.db.execute("PRAGMA user_version").fetchone()[0], 5)

    def test_only_completed_cups_count(self):
        g = self.game
        g.race("run-1", 0, 3, "Crash Cove", [ZAMIZA, FROTTIS, AI_A, AI_B])
        g.race("run-1", 1, 6, "Roo's Tubes", [FROTTIS, ZAMIZA, AI_B, AI_A])
        g.race("run-1", 2, 0, "Dingo Canyon", [ZAMIZA, AI_A, FROTTIS, AI_B])
        g.race("run-1", 3, 4, "Mystery Caves", [ZAMIZA, FROTTIS, AI_A, AI_B])
        g.cup_end("run-1", [(ZAMIZA, 38), (FROTTIS, 32), (AI_A, 20), (AI_B, 14)])
        # Quit after one race: stored, never counted.
        g.race("run-2", 0, 3, "Crash Cove", [FROTTIS, ZAMIZA, AI_A, AI_B])

        db = stats.open_database(self.path)
        self.assertEqual(db.execute("SELECT COUNT(*) FROM races").fetchone()[0], 5)

        summary = {
            row[0]: row[1:]
            for row in db.execute("SELECT player, cups, cup_wins, avg_final_place, total_points, total_cup_points FROM player_cup_summary")
        }
        self.assertEqual(summary["Zamiza"], (1, 1, 1.0, 10, 38))  # 1st: 10 placement points
        self.assertEqual(summary["Fröttis"], (1, 0, 2.0, 6, 32))
        self.assertEqual(summary["AI"], (1, 0, 3.0, 3, 20))  # best AI racer was 3rd

        h2h = {(p, o): (n, a, b) for p, o, n, a, b in db.execute("SELECT * FROM head_to_head_races")}
        self.assertEqual(h2h[("Zamiza", "Fröttis")], (4, 3, 1))
        self.assertEqual(h2h[("Fröttis", "Zamiza")], (4, 1, 3))
        # AI's best racer per race: 3rd, 3rd, 2nd, 3rd.
        self.assertEqual(h2h[("Zamiza", "AI")], (4, 4, 0))
        self.assertEqual(h2h[("Fröttis", "AI")], (4, 3, 1))
        self.assertEqual(h2h[("AI", "Fröttis")], (4, 1, 3))

        cove = db.execute("SELECT races, wins, best_lap_ms FROM player_track_summary WHERE player = 'Fröttis' AND level_id = 3").fetchone()
        self.assertEqual(cove, (1, 0, 39000))  # run-2's Crash Cove win does not count

        text = stats.report(db)
        self.assertIn("1 counted cups (1 unfinished, not counted)", text)
        self.assertIn("Zamiza", text)
        self.assertEqual(db.execute("SELECT COUNT(*) FROM races").fetchone()[0], 5)  # opening never touches data
        db.close()

    def test_places_are_overall_with_ai_as_one_competitor(self):
        # Arcade cup: AI racers finish 1st and 3rd, the players 2nd and 4th.
        self.game.cup_end("run-1", [(AI_A, 40), (FROTTIS, 30), (AI_B, 20), (ZAMIZA, 10)])
        db = stats.open_database(self.path)
        places = dict(db.execute("SELECT player, player_place FROM counted_player_cup_places").fetchall())
        self.assertEqual(places, {"Fröttis": 2, "Zamiza": 4, "AI": 1})
        summary = dict(db.execute("SELECT player, total_points FROM player_cup_summary").fetchall())
        self.assertEqual(summary, {"Fröttis": 6, "Zamiza": 1, "AI": 10})
        cups = {(p, o): (a, b) for p, o, _, a, b in db.execute("SELECT * FROM head_to_head_cups")}
        self.assertEqual(cups[("AI", "Fröttis")], (1, 0))
        db.close()

    def test_placement_points_are_editable(self):
        self.game.cup_end("run-1", [(ZAMIZA, 38), (FROTTIS, 32)])
        self.game.db.execute("UPDATE placement_points SET points = 25 WHERE place = 1")
        self.game.db.commit()
        db = stats.open_database(self.path)  # re-running the schema keeps the edit
        summary = dict(db.execute("SELECT player, total_points FROM player_cup_summary").fetchall())
        self.assertEqual(summary, {"Zamiza": 25, "Fröttis": 6})
        db.close()

    def test_old_database_gets_new_views(self):
        self.game.cup_end("run-1", [(ZAMIZA, 38), (FROTTIS, 32)])
        # A version 1 database: old summary view, no placement scoring.
        self.game.db.executescript(
            "DROP VIEW player_cup_summary; DROP VIEW counted_player_cup_places; DROP TABLE placement_points;"
            "CREATE VIEW player_cup_summary AS SELECT player, COUNT(*) AS cups FROM counted_cup_results GROUP BY player;"
            "PRAGMA user_version = 1;"
        )
        db = stats.open_database(self.path)
        self.assertEqual(db.execute("SELECT total_points FROM player_cup_summary WHERE player = 'Zamiza'").fetchone()[0], 10)
        self.assertEqual(db.execute("PRAGMA user_version").fetchone()[0], 5)
        db.close()

    def test_repeated_race_replaces_earlier(self):
        self.game.race("run-1", 0, 3, "Crash Cove", [ZAMIZA, FROTTIS, AI_A, AI_B])
        self.game.race("run-1", 0, 3, "Crash Cove", [FROTTIS, ZAMIZA, AI_A, AI_B])
        db = self.game.db
        self.assertEqual(db.execute("SELECT COUNT(*) FROM races").fetchone()[0], 1)
        self.assertEqual(db.execute("SELECT COUNT(*) FROM race_results").fetchone()[0], 4)  # old results cascaded away
        self.assertEqual(db.execute("SELECT player FROM race_results WHERE place = 1").fetchone()[0], "Fröttis")

    def test_cup_lost_to_a_tie_comes_back(self):
        # Fröttis and Zamiza share the most points; Fröttis was ahead in the last race. The AI racers tie as well: lower slot first.
        g = self.game
        for track in range(3):
            g.race("run-1", track, track, "T", [ZAMIZA, FROTTIS, AI_A, AI_B])
        db = stats.open_database(self.path)
        self.assertEqual(db.execute("SELECT COUNT(*) FROM cup_results").fetchone()[0], 0)  # not over yet
        db.close()  # Windows can't delete a file that is still open
        g.race("run-1", 3, 3, "T", [FROTTIS, ZAMIZA, AI_B, AI_A], cup_points=(20, 20, 9, 9))
        db = stats.open_database(self.path)
        self.assertEqual(
            db.execute("SELECT slot, player, final_place, points FROM cup_results ORDER BY final_place").fetchall(),
            [(1, "Fröttis", 1, 20), (0, "Zamiza", 2, 20), (2, None, 3, 9), (3, None, 4, 9)],
        )
        self.assertEqual(db.execute("SELECT completed, ended_at FROM cup_runs").fetchall(), [(1, "x")])
        db.close()

    def test_elo(self):
        self.game.race("run-1", 0, 3, "Crash Cove", [ZAMIZA, FROTTIS])
        self.assertEqual(stats.elo_ratings(self.game.db), [])  # the cup is not over
        self.game.cup_end("run-1", [(ZAMIZA, 10), (FROTTIS, 8)])
        self.assertEqual(stats.elo_ratings(self.game.db), [("Zamiza", 1012.0, 1012.0, 1), ("Fröttis", 988.0, 1000.0, 1)])
        # An upset is worth more than the expected result, and nothing is made out of thin air.
        self.game.race("run-2", 0, 3, "Crash Cove", [FROTTIS, AI_A, ZAMIZA, AI_B])
        self.game.cup_end("run-2", [(FROTTIS, 10), (AI_A, 8), (ZAMIZA, 6), (AI_B, 4)])
        ratings = {player: rating for player, rating, _, _ in stats.elo_ratings(self.game.db)}
        self.assertEqual(set(ratings), {"Zamiza", "Fröttis", "AI"})
        self.assertAlmostEqual(sum(ratings.values()), 3000)
        self.assertGreater(ratings["Fröttis"], 1000)
        self.assertLess(ratings["Zamiza"], 1000)

    def test_hits(self):
        race = self.game.race("run-1", 0, 3, "Crash Cove", [ZAMIZA, FROTTIS, AI_A, AI_B])
        self.game.db.execute("INSERT INTO race_details (race_id, slot) VALUES (?, 0), (?, 1)", (race, race))
        self.game.hit(race, 0, 1, "ROCKET", 3)
        self.game.hit(race, 0, 1, "BOMB", 1)
        self.game.hit(race, 0, 2, "BOMB", 1)
        self.game.hit(race, 0, 3, "BOMB", 1)  # the same "AI"
        self.game.hit(race, 1, 1, "TNT", 2)  # Fröttis' own
        self.game.hit(race, None, 1, "TRACK", 1)
        self.game.hit(race, 2, 3, "BOMB", 9)  # nobody's business
        self.game.hit(race, 1, 0, "CLOCK", 5)  # slows everybody, so no hit on anyone
        self.game.cup_end("run-1", [(ZAMIZA, 10), (FROTTIS, 8), (AI_A, 6), (AI_B, 4)])
        db = stats.open_database(self.path)
        self.assertEqual(
            db.execute("SELECT player, races, hits, taken, own_goals, favourite FROM hit_summary ORDER BY player").fetchall(),
            [("Fröttis", 1, 0, 4, 2, None), ("Zamiza", 1, 6, 0, 0, "BOMB")],
        )
        self.assertEqual(
            db.execute("SELECT attacker, victim, hits, favourite FROM hit_pairs ORDER BY hits DESC").fetchall(),
            [("Zamiza", "Fröttis", 4, "ROCKET"), ("Zamiza", "AI", 2, "BOMB"), ("THE TRACK", "Fröttis", 1, "TRACK")],
        )
        # The wrong name was picked: correcting it moves the hits as well.
        db.execute("UPDATE race_results SET player = 'Fröttis' WHERE slot = 0")
        db.execute("UPDATE race_results SET player = 'Zamiza' WHERE slot = 1")
        self.assertEqual(db.execute("SELECT hits FROM hit_pairs WHERE attacker = 'Fröttis' AND victim = 'Zamiza'").fetchone()[0], 4)
        db.close()

    def test_fires(self):
        first = self.game.race("run-1", 0, 3, "Crash Cove", [ZAMIZA, FROTTIS, AI_A, AI_B])
        second = self.game.race("run-1", 1, 6, "Tiger Temple", [FROTTIS, ZAMIZA, AI_A, AI_B])
        self.game.fire(first, 0, 12, 21000, 21000, 20, 5)
        self.game.fire(first, 1, 12, 25500, 30000, 10, 0)
        self.game.fire(first, 2, 99, 90000, 90000)  # the AI is no part of this
        self.game.fire(second, 0, 67, 84200, 84200, 60, 15)
        unfinished = self.game.race("run-2", 0, 3, "Crash Cove", [ZAMIZA, FROTTIS, AI_A, AI_B])
        self.game.fire(unfinished, 0, 80, 90000, 90000)
        self.game.cup_end("run-1", [(ZAMIZA, 10), (FROTTIS, 8), (AI_A, 6), (AI_B, 4)])
        db = stats.open_database(self.path)
        self.assertEqual(
            db.execute("SELECT player, races, best_combo, best_combo_track, longest_ms, slide_turbos, perfect_turbos FROM fire_summary ORDER BY player").fetchall(),
            [("Fröttis", 1, 12, "Crash Cove", 30000, 10, 0), ("Zamiza", 2, 67, "Tiger Temple", 84200, 80, 20)],
        )
        self.assertEqual(
            db.execute("SELECT track_name, player, combo, combo_ms FROM fire_records ORDER BY level_id").fetchall(),
            [("Crash Cove", "Fröttis", 12, 25500), ("Tiger Temple", "Zamiza", 67, 84200)],
        )
        self.assertEqual(
            db.execute("SELECT track_name, best_combo FROM player_track_fires WHERE player = 'Zamiza' ORDER BY level_id").fetchall(),
            [("Crash Cove", 12), ("Tiger Temple", 67)],
        )
        text = stats.report(db)
        self.assertIn("x67", text)
        self.assertIn("25 %", text)
        # The same race again takes its fires with it.
        self.game.db.execute("PRAGMA foreign_keys = ON")
        self.game.race("run-1", 1, 6, "Tiger Temple", [FROTTIS, ZAMIZA, AI_A, AI_B])
        self.assertEqual(db.execute("SELECT best_combo FROM fire_summary WHERE player = 'Zamiza'").fetchone()[0], 12)
        db.close()

    def test_nights(self):
        self.game.cup_end("run-1", [(ZAMIZA, 38), (AI_A, 32), (FROTTIS, 20), (AI_B, 14)])
        self.game.cup_end("run-2", [(FROTTIS, 38), (ZAMIZA, 32)])
        self.game.cup_end("run-3", [(FROTTIS, 38), (ZAMIZA, 32)])  # another day
        self.game.night(1, ["run-1", "run-2"])
        db = stats.open_database(self.path)
        self.assertEqual(
            db.execute("SELECT player, cups, cup_wins, total_points FROM night_scores ORDER BY total_points DESC").fetchall(),
            [("Zamiza", 2, 1, 16), ("Fröttis", 2, 1, 13), ("AI", 1, 0, 6)],
        )
        text = stats.report(db)
        self.assertIn("Spessu Nights", text)
        self.assertIn("2026-11-02", text)
        db.close()


if __name__ == "__main__":
    unittest.main()
