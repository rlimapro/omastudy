-- A word for the topic's next time, kept with the topic so it can be edited,
-- and theory asked for again after the topic moved on (focus minutes, from
-- the moment it was asked).
ALTER TABLE topics ADD COLUMN note TEXT;
ALTER TABLE topics ADD COLUMN note_on TEXT CHECK (note_on IS NULL OR date(note_on) IS note_on);
ALTER TABLE topics ADD COLUMN theory_ask_min INTEGER CHECK (theory_ask_min IS NULL OR theory_ask_min > 0);
ALTER TABLE topics ADD COLUMN theory_ask_at INTEGER;
UPDATE topics SET note = (SELECT s.note FROM sessions s WHERE s.topic_id = topics.id AND s.note IS NOT NULL ORDER BY s.study_on DESC, s.started_at DESC LIMIT 1),
                  note_on = (SELECT s.study_on FROM sessions s WHERE s.topic_id = topics.id AND s.note IS NOT NULL ORDER BY s.study_on DESC, s.started_at DESC LIMIT 1);
UPDATE topics SET note_on = NULL WHERE note IS NULL;
