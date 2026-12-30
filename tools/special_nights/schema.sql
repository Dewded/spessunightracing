-- Special Nights stats database (special_nights.db, in the game's base folder).
--
-- The game runs this whole script, as one transaction, when it first opens the
-- database and again whenever that has changed or a result is missing, so every
-- statement must be safe to repeat. CMake embeds it into the game as a C string.
-- Views are dropped and recreated each time, so changing one here updates
-- existing databases too. Bump user_version (and migrate in
-- game/SpecialNightsStats.c) when tables change.

PRAGMA foreign_keys = ON;

CREATE TABLE IF NOT EXISTS players (
    name TEXT PRIMARY KEY
);

-- One row per cup played with every human named. completed = 1 once the last
-- race is scored; unfinished cups keep their races but every view skips them.
CREATE TABLE IF NOT EXISTS cup_runs (
    cup_run TEXT PRIMARY KEY,
    started_at TEXT,
    ended_at TEXT,
    mode TEXT,
    cup_id INTEGER,
    cup_name TEXT,
    difficulty INTEGER,
    humans INTEGER,
    drivers_in_cup INTEGER,
    completed INTEGER NOT NULL DEFAULT 0
);

CREATE TABLE IF NOT EXISTS races (
    race_id INTEGER PRIMARY KEY,
    cup_run TEXT NOT NULL REFERENCES cup_runs(cup_run) ON DELETE CASCADE,
    track_index INTEGER NOT NULL,
    level_id INTEGER,
    track_name TEXT,
    laps INTEGER,
    recorded_at TEXT,
    UNIQUE (cup_run, track_index)
);

-- One row per racer (AI included, player NULL) per race. Times in milliseconds,
-- speeds in the game's internal speed units.
CREATE TABLE IF NOT EXISTS race_results (
    race_id INTEGER NOT NULL REFERENCES races(race_id) ON DELETE CASCADE,
    slot INTEGER NOT NULL,
    human INTEGER NOT NULL,
    player TEXT REFERENCES players(name),
    character TEXT,
    character_id INTEGER,
    engine TEXT,
    place INTEGER,
    points INTEGER,
    cup_points INTEGER,
    finished INTEGER,
    race_time_ms INTEGER,
    best_lap_ms INTEGER,
    turbo_ms INTEGER,
    avg_speed INTEGER,
    top_speed INTEGER,
    turbos INTEGER,
    PRIMARY KEY (race_id, slot)
);

CREATE TABLE IF NOT EXISTS cup_results (
    cup_run TEXT NOT NULL REFERENCES cup_runs(cup_run) ON DELETE CASCADE,
    slot INTEGER NOT NULL,
    human INTEGER NOT NULL,
    player TEXT REFERENCES players(name),
    character TEXT,
    engine TEXT,
    final_place INTEGER,
    points INTEGER,
    PRIMARY KEY (cup_run, slot)
);

-- What else a race was like, one row per racer. Times in milliseconds.
-- Columns the game only counts for humans are 0 for the AI racers.
CREATE TABLE IF NOT EXISTS race_details (
    race_id INTEGER NOT NULL,
    slot INTEGER NOT NULL,
    worst_place INTEGER,
    lead_ms INTEGER,
    air_ms INTEGER,
    drift_ms INTEGER,
    longest_shot_ms INTEGER,
    crates INTEGER,
    wumpa INTEGER,
    falls INTEGER,
    PRIMARY KEY (race_id, slot),
    FOREIGN KEY (race_id, slot) REFERENCES race_results(race_id, slot) ON DELETE CASCADE
);

-- Who hit whom with what, by racer slot: a corrected name is right here too.
-- attacker_slot is NULL when it was the track (a seal, a flame, a barrel),
-- and the same as victim_slot when somebody ran into a thing of their own.
CREATE TABLE IF NOT EXISTS race_hits (
    race_id INTEGER NOT NULL REFERENCES races(race_id) ON DELETE CASCADE,
    attacker_slot INTEGER,
    victim_slot INTEGER NOT NULL,
    weapon TEXT NOT NULL,
    hits INTEGER NOT NULL
);
CREATE INDEX IF NOT EXISTS race_hits_by_race ON race_hits(race_id);

-- How well a racer kept the turbo fire lit. combo: most turbos in a row before it went out,
-- and how long that fire burnt. longest_ms: the longest fire, with however many turbos.
-- slide_turbos are the presses that worked, perfect_turbos those in the last 3 frames.
CREATE TABLE IF NOT EXISTS race_fires (
    race_id INTEGER NOT NULL,
    slot INTEGER NOT NULL,
    combo INTEGER NOT NULL,
    combo_ms INTEGER NOT NULL,
    longest_ms INTEGER NOT NULL,
    slide_turbos INTEGER NOT NULL,
    perfect_turbos INTEGER NOT NULL,
    PRIMARY KEY (race_id, slot),
    FOREIGN KEY (race_id, slot) REFERENCES race_results(race_id, slot) ON DELETE CASCADE
);

-- A Spessu Night: one evening run by the game. Open until ended_at is set.
-- drawn_after says how many cups were finished when the present line-up
-- (night_players.driving) was drawn; -1 asks for a new draw.
CREATE TABLE IF NOT EXISTS nights (
    night INTEGER PRIMARY KEY,
    started_at TEXT NOT NULL,
    updated_at TEXT NOT NULL,
    ended_at TEXT,
    seats INTEGER NOT NULL,
    opponents INTEGER NOT NULL,
    next_cup INTEGER NOT NULL,
    round INTEGER NOT NULL DEFAULT 1,
    drawn_after INTEGER NOT NULL DEFAULT -1
);

CREATE TABLE IF NOT EXISTS night_players (
    night INTEGER NOT NULL REFERENCES nights(night) ON DELETE CASCADE,
    player TEXT NOT NULL REFERENCES players(name),
    present INTEGER NOT NULL,
    driving INTEGER NOT NULL DEFAULT 0,
    PRIMARY KEY (night, player)
);

CREATE TABLE IF NOT EXISTS night_cups (
    cup_run TEXT PRIMARY KEY REFERENCES cup_runs(cup_run) ON DELETE CASCADE,
    night INTEGER NOT NULL REFERENCES nights(night) ON DELETE CASCADE,
    round INTEGER NOT NULL
);

-- Cups that were driven to the end but have no result. The original game could mix
-- up the drivers when a cup ended in a tie for the win, and then it could not be
-- saved. The last race knows it all: the points, and of those who share the most
-- points the one who came in first there wins.
INSERT INTO cup_results (cup_run, slot, human, player, character, engine, final_place, points)
SELECT cup_run, slot, human, player, character, engine,
       ROW_NUMBER() OVER (PARTITION BY cup_run ORDER BY cup_points DESC, CASE WHEN cup_points = most THEN place ELSE slot END, slot),
       cup_points
FROM (SELECT r.cup_run, rr.slot, rr.human, rr.player, rr.character, rr.engine, rr.place, rr.cup_points,
             MAX(rr.cup_points) OVER (PARTITION BY r.cup_run) AS most
      FROM races r
      JOIN race_results rr ON rr.race_id = r.race_id
      JOIN cup_runs c ON c.cup_run = r.cup_run
      WHERE r.track_index = 3 AND c.completed = 0
        AND (SELECT COUNT(*) FROM races x WHERE x.cup_run = c.cup_run) = 4
        AND NOT EXISTS (SELECT 1 FROM cup_results cr WHERE cr.cup_run = c.cup_run))
WHERE most > 0;
UPDATE cup_runs
SET completed = 1, ended_at = (SELECT recorded_at FROM races r WHERE r.cup_run = cup_runs.cup_run AND r.track_index = 3)
WHERE completed = 0 AND cup_run IN (SELECT cup_run FROM cup_results);

-- Points for a cup by overall finishing place (AI racers included).
-- Edit the rows to change the scoring; places without a row score 0.
CREATE TABLE IF NOT EXISTS placement_points (
    place INTEGER PRIMARY KEY,
    points INTEGER NOT NULL
);
INSERT OR IGNORE INTO placement_points (place, points) VALUES (1, 10), (2, 6), (3, 3), (4, 1);

-- Everything below only looks at completed cups.

DROP VIEW IF EXISTS counted_race_results;
DROP VIEW IF EXISTS counted_cup_results;
DROP VIEW IF EXISTS counted_race_places;
DROP VIEW IF EXISTS counted_player_cup_places;
DROP VIEW IF EXISTS player_cup_summary;
DROP VIEW IF EXISTS player_track_summary;
DROP VIEW IF EXISTS head_to_head_races;
DROP VIEW IF EXISTS head_to_head_cups;
DROP VIEW IF EXISTS track_records;
DROP VIEW IF EXISTS counted_hits;
DROP VIEW IF EXISTS hit_pairs;
DROP VIEW IF EXISTS hit_summary;
DROP VIEW IF EXISTS night_scores;
DROP VIEW IF EXISTS counted_fires;
DROP VIEW IF EXISTS fire_summary;
DROP VIEW IF EXISTS player_track_fires;
DROP VIEW IF EXISTS fire_records;

CREATE VIEW IF NOT EXISTS counted_race_results AS
SELECT rr.*, r.cup_run, r.track_index, r.level_id, r.track_name, r.recorded_at,
       c.mode, c.cup_name, c.difficulty
FROM race_results rr
JOIN races r ON r.race_id = rr.race_id
JOIN cup_runs c ON c.cup_run = r.cup_run
WHERE c.completed = 1;

CREATE VIEW IF NOT EXISTS counted_cup_results AS
SELECT cr.*, c.mode, c.cup_name, c.difficulty, c.started_at, c.humans
FROM cup_results cr
JOIN cup_runs c ON c.cup_run = cr.cup_run
WHERE c.completed = 1;

-- The AI racers count as one competitor, "AI": in each race and cup it takes
-- the result of its best-placed racer. Places are overall (1-8).

-- One row per competitor (each human, plus AI) per race.
CREATE VIEW IF NOT EXISTS counted_race_places AS
SELECT race_id, cup_run, track_index, level_id, track_name, recorded_at, mode, cup_name, difficulty,
       human, player, character, place, points, finished, race_time_ms, best_lap_ms, turbo_ms, avg_speed, top_speed, turbos
FROM counted_race_results
WHERE human = 1
UNION ALL
SELECT race_id, cup_run, track_index, level_id, track_name, recorded_at, mode, cup_name, difficulty,
       0, 'AI', character, place, points, finished, race_time_ms, best_lap_ms, turbo_ms, avg_speed, top_speed, turbos
FROM (SELECT *, ROW_NUMBER() OVER (PARTITION BY race_id ORDER BY place) AS ai_rank
      FROM counted_race_results WHERE human = 0)
WHERE ai_rank = 1;

-- One row per competitor (each human, plus AI) per cup, with the points its place scores.
CREATE VIEW IF NOT EXISTS counted_player_cup_places AS
SELECT ranked.*, COALESCE(pp.points, 0) AS place_points
FROM (SELECT cup_run, started_at, human, player, character, final_place AS player_place, points AS cup_points
      FROM counted_cup_results
      WHERE human = 1
      UNION ALL
      SELECT cup_run, started_at, 0, 'AI', character, final_place, points
      FROM (SELECT *, ROW_NUMBER() OVER (PARTITION BY cup_run ORDER BY final_place) AS ai_rank
            FROM counted_cup_results WHERE human = 0)
      WHERE ai_rank = 1) ranked
LEFT JOIN placement_points pp ON pp.place = ranked.player_place;

-- Wins, podiums and average place are overall places; total_points are
-- placement points, total_cup_points the game's own cup score.
CREATE VIEW IF NOT EXISTS player_cup_summary AS
SELECT player,
       COUNT(*) AS cups,
       SUM(player_place = 1) AS cup_wins,
       SUM(player_place <= 3) AS cup_podiums,
       ROUND(AVG(player_place), 2) AS avg_final_place,
       SUM(place_points) AS total_points,
       ROUND(AVG(place_points), 1) AS avg_points,
       SUM(cup_points) AS total_cup_points
FROM counted_player_cup_places
GROUP BY player;

CREATE VIEW IF NOT EXISTS player_track_summary AS
SELECT player, level_id, track_name,
       COUNT(*) AS races,
       SUM(place = 1) AS wins,
       ROUND(AVG(place), 2) AS avg_place,
       MIN(place) AS best_place,
       SUM(points) AS points,
       MIN(best_lap_ms) AS best_lap_ms,
       MIN(race_time_ms) AS best_race_ms,
       MAX(top_speed) AS top_speed,
       ROUND(AVG(avg_speed)) AS avg_speed,
       ROUND(AVG(turbo_ms)) AS avg_turbo_ms
FROM counted_race_places
GROUP BY player, level_id;

-- One row per (player, opponent) pair of competitors (AI included) who raced each other.
CREATE VIEW IF NOT EXISTS head_to_head_races AS
SELECT a.player AS player, b.player AS opponent,
       COUNT(*) AS races,
       SUM(a.place < b.place) AS ahead,
       SUM(a.place > b.place) AS behind
FROM counted_race_places a
JOIN counted_race_places b ON b.race_id = a.race_id AND b.player <> a.player
GROUP BY a.player, b.player;

CREATE VIEW IF NOT EXISTS head_to_head_cups AS
SELECT a.player AS player, b.player AS opponent,
       COUNT(*) AS cups,
       SUM(a.player_place < b.player_place) AS ahead,
       SUM(a.player_place > b.player_place) AS behind
FROM counted_player_cup_places a
JOIN counted_player_cup_places b ON b.cup_run = a.cup_run AND b.player <> a.player
GROUP BY a.player, b.player;

CREATE VIEW IF NOT EXISTS track_records AS
SELECT level_id, track_name,
       (SELECT player FROM counted_race_results x
         WHERE x.level_id = t.level_id AND x.human = 1 AND x.best_lap_ms IS NOT NULL
         ORDER BY x.best_lap_ms LIMIT 1) AS best_lap_player,
       MIN(CASE WHEN human = 1 THEN best_lap_ms END) AS best_lap_ms,
       (SELECT player FROM counted_race_results x
         WHERE x.level_id = t.level_id AND x.human = 1
         ORDER BY x.top_speed DESC LIMIT 1) AS top_speed_player,
       MAX(CASE WHEN human = 1 THEN top_speed END) AS top_speed
FROM counted_race_results t
GROUP BY level_id;

-- Hits with names on them. Here every AI racer is "AI", whoever it was, and the
-- track itself is "THE TRACK".
CREATE VIEW IF NOT EXISTS counted_hits AS
SELECT h.race_id, r.cup_run, h.weapon, h.hits,
       CASE WHEN h.attacker_slot IS NULL THEN 'THE TRACK' ELSE COALESCE(a.player, 'AI') END AS attacker,
       COALESCE(v.player, 'AI') AS victim,
       COALESCE(a.human, 0) AS attacker_human,
       v.human AS victim_human,
       h.attacker_slot IS NOT NULL AND h.attacker_slot = h.victim_slot AS own
FROM race_hits h
JOIN races r ON r.race_id = h.race_id
JOIN cup_runs c ON c.cup_run = r.cup_run
JOIN race_results v ON v.race_id = h.race_id AND v.slot = h.victim_slot
LEFT JOIN race_results a ON a.race_id = h.race_id AND a.slot = h.attacker_slot
WHERE c.completed = 1;

-- One row per (attacker, victim) with at least one human, and the weapon used most.
-- The clock is no part of this: one of them is a "hit" on everybody else at once.
CREATE VIEW IF NOT EXISTS hit_pairs AS
SELECT attacker, victim, SUM(weapon_hits) AS hits, weapon AS favourite, MAX(weapon_hits) AS favourite_hits
FROM (SELECT attacker, victim, weapon, SUM(hits) AS weapon_hits
      FROM counted_hits
      WHERE own = 0 AND weapon <> 'CLOCK' AND (attacker_human = 1 OR victim_human = 1)
      GROUP BY attacker, victim, weapon)
GROUP BY attacker, victim;

-- One row per human who has raced since hits are counted.
CREATE VIEW IF NOT EXISTS hit_summary AS
SELECT p.player, p.races,
       COALESCE((SELECT SUM(hits) FROM counted_hits WHERE attacker = p.player AND own = 0 AND weapon <> 'CLOCK'), 0) AS hits,
       COALESCE((SELECT SUM(hits) FROM counted_hits WHERE victim = p.player AND own = 0 AND weapon <> 'CLOCK' AND attacker <> 'THE TRACK'), 0) AS taken,
       COALESCE((SELECT SUM(hits) FROM counted_hits WHERE attacker = p.player AND own = 1), 0) AS own_goals,
       (SELECT weapon FROM counted_hits WHERE attacker = p.player AND own = 0 AND weapon <> 'CLOCK' GROUP BY weapon ORDER BY SUM(hits) DESC, weapon LIMIT 1) AS favourite
FROM (SELECT rr.player, COUNT(*) AS races
      FROM counted_race_results rr
      JOIN race_details d ON d.race_id = rr.race_id AND d.slot = rr.slot
      WHERE rr.human = 1
      GROUP BY rr.player) p;

-- Turbo fires of the humans, since they are counted.
CREATE VIEW IF NOT EXISTS counted_fires AS
SELECT f.*, rr.player, rr.cup_run, rr.level_id, rr.track_name
FROM race_fires f
JOIN counted_race_results rr ON rr.race_id = f.race_id AND rr.slot = f.slot
WHERE rr.human = 1;

CREATE VIEW IF NOT EXISTS fire_summary AS
SELECT player,
       COUNT(*) AS races,
       MAX(combo) AS best_combo,
       (SELECT x.track_name FROM counted_fires x WHERE x.player = f.player ORDER BY x.combo DESC, x.combo_ms DESC, x.race_id LIMIT 1) AS best_combo_track,
       ROUND(AVG(combo), 1) AS avg_combo,
       MAX(longest_ms) AS longest_ms,
       SUM(slide_turbos) AS slide_turbos,
       SUM(perfect_turbos) AS perfect_turbos
FROM counted_fires f
GROUP BY player;

CREATE VIEW IF NOT EXISTS player_track_fires AS
SELECT player, level_id, track_name,
       COUNT(*) AS races,
       MAX(combo) AS best_combo,
       MAX(longest_ms) AS longest_ms,
       SUM(slide_turbos) AS slide_turbos,
       SUM(perfect_turbos) AS perfect_turbos
FROM counted_fires
GROUP BY player, level_id;

-- The best combo on each track. Who had it first keeps it.
CREATE VIEW IF NOT EXISTS fire_records AS
SELECT level_id, track_name, player, combo, combo_ms
FROM (SELECT *, ROW_NUMBER() OVER (PARTITION BY level_id ORDER BY combo DESC, combo_ms DESC, race_id) AS n FROM counted_fires WHERE combo > 0)
WHERE n = 1;

-- The scores of each night: placement points, as on the leaderboard.
CREATE VIEW IF NOT EXISTS night_scores AS
SELECT nc.night, p.player,
       COUNT(*) AS cups,
       SUM(p.player_place = 1) AS cup_wins,
       ROUND(AVG(p.player_place), 2) AS avg_final_place,
       SUM(p.place_points) AS total_points,
       SUM(p.cup_points) AS total_cup_points
FROM night_cups nc
JOIN counted_player_cup_places p ON p.cup_run = nc.cup_run
GROUP BY nc.night, p.player;

PRAGMA user_version = 5;
