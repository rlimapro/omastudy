-- The user's own course materials, in a folder of their choosing (M1 to M16
-- in docs/omastudy-painel/materiais.md). Files and sections are what the
-- folder held when it was last read, out of undo; the links are the user's.
CREATE TABLE material_files (          -- fora do desfazer: refeito ao ler a pasta
  id          INTEGER PRIMARY KEY,
  path        TEXT NOT NULL UNIQUE,    -- relativo à pasta de materiais
  package     TEXT NOT NULL,           -- a primeira pasta: o curso de onde veio
  folder      TEXT NOT NULL,           -- a pasta do arquivo, relativa
  title       TEXT NOT NULL,
  kind        TEXT NOT NULL CHECK (kind IN ('book','slides','summary','map','questions','other')),
  copy_of     TEXT,                    -- outra versão da mesma aula (grifada, simplificada, repetida)
  review      INTEGER NOT NULL DEFAULT 0 CHECK (review IN (0,1)),  -- feito para revisar
  pages       INTEGER NOT NULL DEFAULT 0,
  size        INTEGER NOT NULL,
  modified    INTEGER NOT NULL,
  digest      TEXT,                    -- do texto, para achar cópias
  excerpt     TEXT,                    -- o começo, quando não há sumário
  trouble     TEXT,                    -- unreadable, scanned
  read_at     INTEGER NOT NULL
) STRICT;
CREATE INDEX material_files_folder ON material_files(folder);

CREATE TABLE material_sections (       -- fora do desfazer
  id         INTEGER PRIMARY KEY,
  file_id    INTEGER NOT NULL REFERENCES material_files(id) ON DELETE CASCADE,
  position   INTEGER NOT NULL,
  title      TEXT NOT NULL,
  page_start INTEGER,
  page_end   INTEGER,
  kind       TEXT NOT NULL CHECK (kind IN ('theory','questions','summary'))
) STRICT;
CREATE INDEX material_sections_file ON material_sections(file_id, position);

CREATE TABLE material_folders (        -- fora do desfazer: o que o Claude disse de cada pasta
  id       INTEGER PRIMARY KEY,
  plan_id  INTEGER NOT NULL REFERENCES plans(id) ON DELETE CASCADE,
  folder   TEXT NOT NULL,
  subjects TEXT NOT NULL CHECK (json_valid(subjects)),  -- ids de plan_subjects; [] = sem relação
  asked_at INTEGER NOT NULL,
  UNIQUE (plan_id, folder)
) STRICT;

CREATE TABLE material_checks (         -- fora do desfazer: assuntos já procurados
  topic_id INTEGER PRIMARY KEY REFERENCES topics(id) ON DELETE CASCADE,
  asked_at INTEGER NOT NULL            -- arquivos lidos depois disso ainda não foram vistos para ele
) STRICT;

CREATE TABLE material_links (          -- onde estudar e revisar cada assunto
  id         INTEGER PRIMARY KEY,
  topic_id   INTEGER NOT NULL REFERENCES topics(id) ON DELETE CASCADE,
  path       TEXT NOT NULL,            -- pelo caminho: vale depois de ler a pasta de novo
  section    TEXT,                     -- o título da parte, para mostrar
  page_start INTEGER,
  page_end   INTEGER,
  role       TEXT NOT NULL CHECK (role IN ('study','review')),
  partial    INTEGER NOT NULL DEFAULT 0 CHECK (partial IN (0,1)),
  doubt      INTEGER NOT NULL DEFAULT 0 CHECK (doubt IN (0,1)),  -- a conferir
  origin     TEXT NOT NULL CHECK (origin IN ('agent','user')),
  removed_at INTEGER                   -- tirado pelo usuário: a leitura não o devolve
) STRICT;
CREATE INDEX material_links_topic ON material_links(topic_id);
CREATE UNIQUE INDEX material_links_place ON material_links(topic_id, path, COALESCE(page_start, 0), role);

ALTER TABLE plans ADD COLUMN material_package TEXT;  -- o curso principal; NULL = o que mais cobre
