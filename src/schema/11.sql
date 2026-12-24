-- Materials are the user's own folders now (docs/omastudy-painel/materiais.md,
-- version 2): one for each subject of a plan, or one for the whole plan. What
-- linked PDFs to topics by itself goes away; the user links by hand, and Claude
-- only says how well what is in the folders covers each topic.
DROP TABLE IF EXISTS material_terms;
DROP TABLE IF EXISTS material_links;
DROP TABLE IF EXISTS material_checks;
DROP TABLE IF EXISTS material_folders;
DROP TABLE IF EXISTS material_sections;
DROP TABLE IF EXISTS material_files;
DELETE FROM app_state WHERE key LIKE 'materials%' OR key LIKE 'linkOffer%';

CREATE TABLE shelf_folders (           -- a pasta de uma disciplina, ou do plano todo
  id              INTEGER PRIMARY KEY,
  plan_id         INTEGER NOT NULL REFERENCES plans(id) ON DELETE CASCADE,
  plan_subject_id INTEGER REFERENCES plan_subjects(id) ON DELETE CASCADE,  -- NULL: o plano todo
  path            TEXT NOT NULL CHECK (trim(path) <> '')
) STRICT;
CREATE UNIQUE INDEX shelf_folders_one ON shelf_folders(plan_id, COALESCE(plan_subject_id, 0));

CREATE TABLE shelf_files (             -- fora do desfazer: o que as pastas têm, lido e conferido
  id               INTEGER PRIMARY KEY,
  plan_id          INTEGER NOT NULL REFERENCES plans(id) ON DELETE CASCADE,
  path             TEXT NOT NULL,      -- absoluto
  size             INTEGER NOT NULL,
  modified         INTEGER NOT NULL,
  pages            INTEGER NOT NULL DEFAULT 0,
  outline          TEXT,               -- títulos e páginas, para o Claude; NULL antes de ler
  checked_size     INTEGER,            -- o arquivo como estava quando o Claude o viu
  checked_modified INTEGER,
  checked_at       INTEGER,
  checked_topics   TEXT,               -- ids dos assuntos contra os quais foi visto: um assunto novo do edital ainda falta
  UNIQUE (plan_id, path)
) STRICT;

CREATE TABLE topic_files (             -- o PDF de um assunto: ligado pelo usuário, ou visto pelo Claude
  id         INTEGER PRIMARY KEY,
  topic_id   INTEGER NOT NULL REFERENCES topics(id) ON DELETE CASCADE,
  path       TEXT NOT NULL,
  page       INTEGER,
  coverage   TEXT CHECK (coverage IN ('good','partial')),  -- do Claude; NULL no que o usuário ligou
  origin     TEXT NOT NULL CHECK (origin IN ('ai','user')),
  created_at INTEGER NOT NULL,
  removed_at INTEGER                   -- tirado pelo usuário: a verificação não o devolve
) STRICT;
CREATE INDEX topic_files_topic ON topic_files(topic_id);
CREATE INDEX topic_files_path ON topic_files(path);
