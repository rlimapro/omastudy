-- The study material of a topic, its sources, and what is marked in them.
CREATE TABLE sources (                   -- the file or text itself is in documents
  id          INTEGER PRIMARY KEY,
  topic_id    INTEGER NOT NULL REFERENCES topics(id) ON DELETE CASCADE,
  document_id INTEGER NOT NULL REFERENCES documents(id) ON DELETE RESTRICT,
  kind        TEXT NOT NULL CHECK (kind IN ('official','own')),
  title       TEXT NOT NULL CHECK (trim(title) <> ''),
  UNIQUE (topic_id, document_id)
) STRICT;
CREATE INDEX sources_document ON sources(document_id);

CREATE TABLE materials (                 -- one for each topic; content has the blocks and what was checked
  id              INTEGER PRIMARY KEY,
  topic_id        INTEGER NOT NULL UNIQUE REFERENCES topics(id) ON DELETE CASCADE,
  content         TEXT NOT NULL CHECK (json_valid(content)),
  last_block      TEXT NOT NULL DEFAULT '',
  created_at      INTEGER NOT NULL
) STRICT;

CREATE TABLE annotations (
  id          INTEGER PRIMARY KEY,
  topic_id    INTEGER REFERENCES topics(id) ON DELETE CASCADE,       -- in the topic's material
  document_id INTEGER REFERENCES documents(id) ON DELETE CASCADE,    -- or in a PDF
  kind        TEXT NOT NULL CHECK (kind IN ('highlight','note','answer')),
  block_id    TEXT,
  page        INTEGER CHECK (page >= 0),
  start_index INTEGER,                   -- characters of the page
  end_index   INTEGER,
  quote       TEXT NOT NULL,
  body        TEXT NOT NULL DEFAULT '',
  created_at  INTEGER NOT NULL,
  CHECK ((topic_id IS NULL) <> (document_id IS NULL))
) STRICT;
CREATE INDEX annotations_topic ON annotations(topic_id);
CREATE INDEX annotations_document ON annotations(document_id, page);
