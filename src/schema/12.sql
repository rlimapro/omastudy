-- Points seen of a topic: optional, the user's own words, only to remember
-- what was seen on which day. Questions, right answers and reviews stay with
-- the topic. Only adds tables: nothing that exists changes.
CREATE TABLE topic_points (            -- um ponto visto de um assunto
  id          INTEGER PRIMARY KEY,
  topic_id    INTEGER NOT NULL REFERENCES topics(id) ON DELETE CASCADE,
  name        TEXT NOT NULL CHECK (trim(name) <> ''),
  name_key    TEXT NOT NULL,
  created_on  TEXT NOT NULL CHECK (date(created_on) IS created_on),
  UNIQUE (topic_id, name_key)
) STRICT;

CREATE TABLE session_points (          -- os pontos vistos numa sessão
  session_id  INTEGER NOT NULL REFERENCES sessions(id) ON DELETE CASCADE,
  point_id    INTEGER NOT NULL REFERENCES topic_points(id) ON DELETE CASCADE,
  PRIMARY KEY (session_id, point_id)
) STRICT;
CREATE INDEX session_points_point ON session_points(point_id);
