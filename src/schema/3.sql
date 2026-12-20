-- The notebook: questions got wrong, cards and summaries of each topic.
CREATE TABLE mistakes (
  id           INTEGER PRIMARY KEY,
  topic_id     INTEGER NOT NULL REFERENCES topics(id) ON DELETE CASCADE,
  question     TEXT,                     -- statement and choices, as pasted
  answer       TEXT,                     -- the right one, if told
  chosen       TEXT,                     -- the one marked
  reasoning    TEXT,                     -- what led to the mistake
  reference    TEXT,                     -- link or code of the question
  reason       TEXT CHECK (reason IN ('unknown','confused','misread','careless')),
  session_id   INTEGER REFERENCES sessions(id) ON DELETE SET NULL,
  mock_exam_id INTEGER REFERENCES mock_exams(id) ON DELETE SET NULL,
  due_on       TEXT CHECK (due_on IS NULL OR date(due_on) IS due_on),  -- NULL: settled
  created_at   INTEGER NOT NULL,
  CHECK (trim(COALESCE(question, '')) <> '' OR trim(COALESCE(reference, '')) <> '')
) STRICT;
CREATE INDEX mistakes_due ON mistakes(due_on);
CREATE INDEX mistakes_topic ON mistakes(topic_id);

CREATE TABLE mistake_attempts (          -- three right in a row, on different days, settle it
  id          INTEGER PRIMARY KEY,
  mistake_id  INTEGER NOT NULL REFERENCES mistakes(id) ON DELETE CASCADE,
  answered_on TEXT NOT NULL CHECK (date(answered_on) IS answered_on),
  is_correct  INTEGER NOT NULL CHECK (is_correct IN (0,1)),
  UNIQUE (mistake_id, answered_on)
) STRICT;

CREATE TABLE flashcards (
  id               INTEGER PRIMARY KEY,
  topic_id         INTEGER NOT NULL REFERENCES topics(id) ON DELETE CASCADE,
  origin           TEXT NOT NULL CHECK (origin IN ('user','agent')),
  front            TEXT NOT NULL CHECK (trim(front) <> ''),
  back             TEXT NOT NULL CHECK (trim(back) <> ''),
  stability        REAL CHECK (stability > 0),
  difficulty       REAL CHECK (difficulty BETWEEN 1 AND 10),
  last_reviewed_on TEXT,
  due_on           TEXT NOT NULL CHECK (date(due_on) IS due_on),
  created_at       INTEGER NOT NULL
) STRICT;
CREATE INDEX flashcards_due ON flashcards(due_on);
CREATE INDEX flashcards_topic ON flashcards(topic_id);

CREATE TABLE summaries (                 -- one for each topic; a new one takes its place
  id         INTEGER PRIMARY KEY,
  topic_id   INTEGER NOT NULL UNIQUE REFERENCES topics(id) ON DELETE CASCADE,
  origin     TEXT NOT NULL CHECK (origin IN ('user','agent')),
  body       TEXT NOT NULL CHECK (trim(body) <> ''),
  mistakes   TEXT NOT NULL DEFAULT '[]' CHECK (json_valid(mistakes)),  -- the ones it was made from
  created_at INTEGER NOT NULL
) STRICT;
