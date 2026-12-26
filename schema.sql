CREATE TABLE IF NOT EXISTS notes (
  id TEXT PRIMARY KEY,               -- made by the phone, so a retried upload can't duplicate
  person TEXT NOT NULL,
  recorded_at TEXT NOT NULL,         -- local time, YYYY-MM-DDTHH:MM
  audio_key TEXT, audio_type TEXT,   -- where the recording is in R2; empty for typed notes
  transcript TEXT,                   -- the first transcription, or the typed text. Never changed
  status TEXT NOT NULL DEFAULT 'new',-- new, ready, failed
  error TEXT,
  reviewed INTEGER NOT NULL DEFAULT 0,-- 1 = a parent saved the entries; the AI can't replace them
  current_run TEXT,                  -- which row of runs the page and the exports show
  audio_exported INTEGER NOT NULL DEFAULT 0
);
CREATE INDEX IF NOT EXISTS notes_time ON notes(recorded_at);
CREATE TABLE IF NOT EXISTS runs (    -- every time a note was sorted, by the AI or a parent. Rows are added, never changed
  id TEXT PRIMARY KEY,
  note_id TEXT NOT NULL REFERENCES notes(id) ON DELETE CASCADE,
  made_at TEXT NOT NULL,             -- UTC
  source TEXT NOT NULL,              -- ai, parent
  method TEXT NOT NULL,              -- model and instructions version, or the parent's name
  transcript TEXT NOT NULL           -- the text this run worked from
);
CREATE INDEX IF NOT EXISTS runs_note ON runs(note_id);
CREATE TABLE IF NOT EXISTS entries (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  run_id TEXT NOT NULL REFERENCES runs(id) ON DELETE CASCADE,
  note_id TEXT NOT NULL REFERENCES notes(id) ON DELETE CASCADE,
  kind TEXT NOT NULL,                -- food, symptom, environment, treatment, sleep, illness, other
  item TEXT NOT NULL,                -- "strawberry"
  detail TEXT NOT NULL DEFAULT '',   -- amount, body area, brand
  basis TEXT NOT NULL,               -- observed, suspected (a parent's theory), inferred (the AI's reading)
  quote TEXT NOT NULL DEFAULT '',    -- the exact words in the transcript this came from
  when_said TEXT NOT NULL DEFAULT '',-- rough timing in the parent's words: "around lunch", "a few weeks ago"
  day TEXT,                          -- YYYY-MM-DD; empty = nobody knows
  time TEXT,                         -- HH:MM; empty = nobody said. Never filled in with the recording time
  day_stated INTEGER NOT NULL        -- 1 = the note said which day, 0 = assumed to be the day it was recorded
);
CREATE INDEX IF NOT EXISTS entries_day ON entries(day);
CREATE INDEX IF NOT EXISTS entries_run ON entries(run_id);
CREATE TABLE IF NOT EXISTS days (    -- an empty score = not scored, which is not the same as 0
  date TEXT PRIMARY KEY,
  skin INTEGER CHECK (skin BETWEEN 0 AND 3), itch INTEGER CHECK (itch BETWEEN 0 AND 3), sleep INTEGER CHECK (sleep BETWEEN 0 AND 3),
  food_complete INTEGER NOT NULL DEFAULT 0,  -- 1 = a parent confirmed every food that day was logged
  other_complete INTEGER NOT NULL DEFAULT 0, -- 1 = the same for treatment, illness, clothing, surroundings and sleep
  person TEXT NOT NULL
);
CREATE TABLE IF NOT EXISTS weather (
  date TEXT PRIMARY KEY, temp_max_c REAL, temp_min_c REAL, humidity_pct REAL, dew_point_c REAL,
  pm2_5 REAL, us_aqi_max REAL, pollen_tree REAL, pollen_grass REAL, pollen_weed REAL
);
CREATE TABLE IF NOT EXISTS exports (ran_at TEXT PRIMARY KEY, ok INTEGER NOT NULL, message TEXT NOT NULL);
