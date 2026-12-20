-- Omastudy: esquema 1.0 (19/12/2026). Idêntico ao da seção 2 de arquitetura.md.
-- *_at: segundos Unix em UTC. *_on: dia de estudo local, AAAA-MM-DD (vira às 04:00).
-- *_secs: segundos. *_min: minutos. JSON em TEXT validado. Toda tabela tem rowid,
-- exigência do desfazer.

-- ===== Etapa 1 (migração 1) =====

CREATE TABLE documents (               -- PDF ou texto colado; imutável
  id            INTEGER PRIMARY KEY,
  sha256        TEXT NOT NULL UNIQUE CHECK (length(sha256) = 64),
  original_name TEXT NOT NULL,
  stored_path   TEXT,                  -- relativo à pasta de dados; NULL em texto colado
  source_url    TEXT,                  -- página baixada; a data é added_at
  page_count    INTEGER NOT NULL CHECK (page_count > 0),
  text_raw      TEXT NOT NULL DEFAULT '',   -- pdftotext, páginas separadas por \f
  text_layout   TEXT NOT NULL DEFAULT '',   -- pdftotext -layout
  last_page     INTEGER NOT NULL DEFAULT 0 CHECK (last_page >= 0),
  added_at      INTEGER NOT NULL
) STRICT;

CREATE TABLE plans (
  id                INTEGER PRIMARY KEY,
  name              TEXT NOT NULL CHECK (trim(name) <> ''),
  role_name         TEXT,
  organization_name TEXT,              -- órgão
  board_name        TEXT,              -- banca
  start_on          TEXT NOT NULL CHECK (date(start_on) IS start_on),
  exam_on           TEXT CHECK (exam_on IS NULL OR date(exam_on) IS exam_on),
  exam_is_tentative INTEGER NOT NULL DEFAULT 0 CHECK (exam_is_tentative IN (0,1)),
  exam_minutes      INTEGER CHECK (exam_minutes > 0),  -- duração das objetivas, no conjunto
  min_total_points  REAL,
  min_essay_points  REAL,              -- mínimo do conjunto das discursivas
  overview          TEXT CHECK (overview IS NULL OR json_valid(overview)),  -- vagas, taxa, remuneração...
  material_language TEXT NOT NULL DEFAULT 'pt-BR',
  is_active         INTEGER NOT NULL DEFAULT 0 CHECK (is_active IN (0,1)),
  archived_at       INTEGER,
  created_at        INTEGER NOT NULL,
  CHECK (exam_on IS NULL OR exam_on >= start_on),
  CHECK (is_active = 0 OR archived_at IS NULL)
) STRICT;
CREATE UNIQUE INDEX plans_one_active ON plans(is_active) WHERE is_active = 1;

CREATE TABLE plan_documents (
  id           INTEGER PRIMARY KEY,
  plan_id      INTEGER NOT NULL REFERENCES plans(id) ON DELETE CASCADE,
  document_id  INTEGER NOT NULL REFERENCES documents(id) ON DELETE RESTRICT,
  kind         TEXT NOT NULL CHECK (kind IN ('syllabus','amendment')),
  number_label TEXT,
  added_at     INTEGER NOT NULL,
  UNIQUE (plan_id, document_id)
) STRICT;
CREATE INDEX plan_documents_document ON plan_documents(document_id);

CREATE TABLE plan_dates (              -- cronograma do edital; a data da prova vale por plans.exam_on
  id           INTEGER PRIMARY KEY,
  plan_id      INTEGER NOT NULL REFERENCES plans(id) ON DELETE CASCADE,
  document_id  INTEGER REFERENCES documents(id) ON DELETE RESTRICT,
  kind         TEXT NOT NULL CHECK (kind IN ('registration','payment','exam','essay','phase','result','other')),
  name         TEXT NOT NULL CHECK (trim(name) <> ''),
  starts_on    TEXT NOT NULL CHECK (date(starts_on) IS starts_on),
  ends_on      TEXT CHECK (ends_on IS NULL OR (date(ends_on) IS ends_on AND ends_on >= starts_on)),
  is_tentative INTEGER NOT NULL DEFAULT 0 CHECK (is_tentative IN (0,1)),
  quote        TEXT,
  page         INTEGER CHECK (page > 0),
  remind       INTEGER NOT NULL DEFAULT 0 CHECK (remind IN (0,1))
) STRICT;
CREATE INDEX plan_dates_plan ON plan_dates(plan_id, starts_on);

CREATE TABLE exam_parts (              -- prova ou bloco com regra própria; nota = soma simples
  id             INTEGER PRIMARY KEY,
  plan_id        INTEGER NOT NULL REFERENCES plans(id) ON DELETE CASCADE,
  position       INTEGER NOT NULL,
  name           TEXT NOT NULL CHECK (trim(name) <> ''),
  kind           TEXT NOT NULL CHECK (kind IN ('objective','essay','other')),
  question_count INTEGER CHECK (question_count > 0),
  option_count   INTEGER,              -- 2 = certo ou errado; obrigatório em objetiva
  points_right   REAL NOT NULL DEFAULT 1 CHECK (points_right > 0),
  points_wrong   REAL NOT NULL DEFAULT 0 CHECK (points_wrong <= 0),
  points_blank   REAL NOT NULL DEFAULT 0,
  min_points     REAL,
  essay_rule     TEXT CHECK (essay_rule IS NULL OR json_valid(essay_rule)),  -- gênero, linhas, pontos,
                                       -- duração, critérios e desconto por erro, com trecho e página
  CHECK (essay_rule IS NULL OR kind = 'essay'),
  CHECK (option_count IS NULL OR option_count BETWEEN 2 AND 10),
  CHECK (kind <> 'objective' OR option_count IS NOT NULL)
) STRICT;
CREATE INDEX exam_parts_plan ON exam_parts(plan_id, position);

CREATE TABLE subjects (                -- disciplinas do catálogo
  id            INTEGER PRIMARY KEY,
  name          TEXT NOT NULL CHECK (trim(name) <> ''),
  name_key      TEXT NOT NULL UNIQUE,  -- minúsculas, sem acento, espaços colapsados (em C++)
  initial_level INTEGER NOT NULL DEFAULT 0 CHECK (initial_level BETWEEN 0 AND 5),
  level_set_at  INTEGER,               -- último ajuste; reinicia o domínio a partir dali
  archived_at   INTEGER
) STRICT;

CREATE TABLE topics (                  -- catálogo único; aula de base também é assunto
  id             INTEGER PRIMARY KEY,
  subject_id     INTEGER NOT NULL REFERENCES subjects(id) ON DELETE RESTRICT,
  name           TEXT NOT NULL CHECK (trim(name) <> ''),
  name_key       TEXT NOT NULL,
  size           TEXT NOT NULL DEFAULT 'normal' CHECK (size IN ('short','normal','long')),
  initial_level  INTEGER CHECK (initial_level BETWEEN 0 AND 5),  -- NULL herda da disciplina
  level_set_at   INTEGER,
  requires_norm  INTEGER NOT NULL DEFAULT 0 CHECK (requires_norm IN (0,1)),
  theory_done_on TEXT CHECK (theory_done_on IS NULL OR date(theory_done_on) IS theory_done_on),
  archived_at    INTEGER,
  UNIQUE (subject_id, name_key)
) STRICT;
CREATE INDEX topics_name ON topics(name_key);

CREATE TABLE topic_aliases (           -- nomes já confirmados; religam editais sem IA
  id       INTEGER PRIMARY KEY,
  topic_id INTEGER NOT NULL REFERENCES topics(id) ON DELETE CASCADE,
  name_key TEXT NOT NULL,
  UNIQUE (topic_id, name_key)
) STRICT;
CREATE INDEX topic_aliases_name ON topic_aliases(name_key);

CREATE TABLE topic_prerequisites (
  id          INTEGER PRIMARY KEY,
  topic_id    INTEGER NOT NULL REFERENCES topics(id) ON DELETE CASCADE,
  requires_id INTEGER NOT NULL REFERENCES topics(id) ON DELETE CASCADE,
  UNIQUE (topic_id, requires_id),
  CHECK (topic_id <> requires_id)      -- ciclos maiores são recusados em C++
) STRICT;
CREATE INDEX topic_prerequisites_requires ON topic_prerequisites(requires_id);

CREATE TABLE plan_subjects (
  id             INTEGER PRIMARY KEY,
  plan_id        INTEGER NOT NULL REFERENCES plans(id) ON DELETE CASCADE,
  subject_id     INTEGER NOT NULL REFERENCES subjects(id) ON DELETE RESTRICT,
  exam_part_id   INTEGER REFERENCES exam_parts(id) ON DELETE SET NULL,
  position       INTEGER NOT NULL,
  label          TEXT NOT NULL,        -- nome literal no edital
  scope          TEXT NOT NULL DEFAULT 'objective' CHECK (scope IN ('objective','essay','both')),
  question_count INTEGER CHECK (question_count > 0),
  points_right   REAL CHECK (points_right > 0),  -- NULL herda da prova
  min_points     REAL,
  is_estimated   INTEGER NOT NULL DEFAULT 0 CHECK (is_estimated IN (0,1)),
  UNIQUE (plan_id, subject_id)
) STRICT;
CREATE INDEX plan_subjects_subject ON plan_subjects(subject_id);
CREATE INDEX plan_subjects_part ON plan_subjects(exam_part_id);

CREATE TABLE syllabus_items (
  id              INTEGER PRIMARY KEY,
  plan_subject_id INTEGER NOT NULL REFERENCES plan_subjects(id) ON DELETE CASCADE,
  parent_id       INTEGER REFERENCES syllabus_items(id) ON DELETE CASCADE,
  position        INTEGER NOT NULL,
  number_label    TEXT,                -- "2.1", como no edital
  text            TEXT NOT NULL CHECK (trim(text) <> ''),
  quote           TEXT,                -- trecho original, se text foi editado
  document_id     INTEGER REFERENCES documents(id) ON DELETE RESTRICT,
  page_start      INTEGER CHECK (page_start > 0),
  page_end        INTEGER,
  check_status    TEXT NOT NULL CHECK (check_status IN ('verified','accepted','edited','manual')),
  removed_at      INTEGER,             -- saiu em retificação; o histórico fica
  CHECK (page_end IS NULL OR page_end >= page_start)
) STRICT;
CREATE INDEX syllabus_items_subject ON syllabus_items(plan_subject_id, position);
CREATE INDEX syllabus_items_parent ON syllabus_items(parent_id);

CREATE TABLE syllabus_item_topics (
  id       INTEGER PRIMARY KEY,
  item_id  INTEGER NOT NULL REFERENCES syllabus_items(id) ON DELETE CASCADE,
  topic_id INTEGER NOT NULL REFERENCES topics(id) ON DELETE RESTRICT,
  UNIQUE (item_id, topic_id)
) STRICT;
CREATE INDEX syllabus_item_topics_topic ON syllabus_item_topics(topic_id);

CREATE TABLE base_tracks (
  id         INTEGER PRIMARY KEY,
  name       TEXT NOT NULL CHECK (trim(name) <> ''),
  position   INTEGER NOT NULL,
  weekly_min INTEGER CHECK (weekly_min >= 0),  -- NULL usa a cota padrão
  is_enabled INTEGER NOT NULL DEFAULT 1 CHECK (is_enabled IN (0,1))
) STRICT;

CREATE TABLE lessons (                 -- concluir a aula preenche topics.theory_done_on
  id       INTEGER PRIMARY KEY,
  track_id INTEGER NOT NULL REFERENCES base_tracks(id) ON DELETE CASCADE,
  topic_id INTEGER NOT NULL UNIQUE REFERENCES topics(id) ON DELETE RESTRICT,
  position INTEGER NOT NULL,
  url      TEXT
) STRICT;
CREATE INDEX lessons_track ON lessons(track_id, position);

CREATE TABLE day_overrides (           -- horas de uma data; 0 = folga planejada
  id      INTEGER PRIMARY KEY,
  day_on  TEXT NOT NULL UNIQUE CHECK (date(day_on) IS day_on),
  minutes INTEGER NOT NULL CHECK (minutes BETWEEN 0 AND 1440)
) STRICT;

CREATE TABLE study_days (              -- retrato gravado na virada; base da sequência
  id                  INTEGER PRIMARY KEY,
  day_on              TEXT NOT NULL UNIQUE CHECK (date(day_on) IS day_on),
  kind                TEXT NOT NULL CHECK (kind IN ('normal','mock','light','off')),
  planned_focus_count INTEGER NOT NULL CHECK (planned_focus_count >= 0)
) STRICT;

CREATE TABLE cycles (                  -- uma volta do ciclo de estudos
  id          INTEGER PRIMARY KEY,
  plan_id     INTEGER NOT NULL REFERENCES plans(id) ON DELETE CASCADE,
  number      INTEGER NOT NULL CHECK (number > 0),
  started_on  TEXT NOT NULL CHECK (date(started_on) IS started_on),
  phase       TEXT NOT NULL CHECK (phase IN ('normal','final','last','eve')),
  reason_code TEXT NOT NULL,           -- 'first', 'queue_low', 'level_changed', 'exam_changed'...
  closed_on   TEXT CHECK (closed_on IS NULL OR date(closed_on) IS closed_on),
  UNIQUE (plan_id, number)
) STRICT;

CREATE TABLE cycle_turns (             -- a fila do plano é waiting em ordem de position,
  id          INTEGER PRIMARY KEY,     -- que cresce através das voltas; pode ser negativa
  cycle_id    INTEGER NOT NULL REFERENCES cycles(id) ON DELETE CASCADE,
  position    INTEGER NOT NULL,
  subject_id  INTEGER NOT NULL REFERENCES subjects(id) ON DELETE RESTRICT,
  focus_count INTEGER NOT NULL CHECK (focus_count > 0),
  done_count  INTEGER NOT NULL DEFAULT 0 CHECK (done_count >= 0),
  status      TEXT NOT NULL DEFAULT 'waiting'
              CHECK (status IN ('waiting','done','skipped','dropped'))
) STRICT;
CREATE INDEX cycle_turns_queue ON cycle_turns(cycle_id, status, position);
CREATE INDEX cycle_turns_subject ON cycle_turns(subject_id);

CREATE TABLE cycle_topics (            -- só exceções; ausente = completo
  id       INTEGER PRIMARY KEY,
  cycle_id INTEGER NOT NULL REFERENCES cycles(id) ON DELETE CASCADE,
  topic_id INTEGER NOT NULL REFERENCES topics(id) ON DELETE CASCADE,
  depth    TEXT NOT NULL CHECK (depth IN ('essential','out')),
  UNIQUE (cycle_id, topic_id)
) STRICT;
CREATE INDEX cycle_topics_topic ON cycle_topics(topic_id);

CREATE TABLE mock_exams (              -- taken_on NULL = rascunho, fora de todo cálculo
  id             INTEGER PRIMARY KEY,
  plan_id        INTEGER NOT NULL REFERENCES plans(id) ON DELETE CASCADE,
  scope          TEXT NOT NULL CHECK (scope IN ('partial','full')),
  question_count INTEGER CHECK (question_count > 0),
  taken_on       TEXT CHECK (taken_on IS NULL OR date(taken_on) IS taken_on),
  score_points   REAL,                 -- calculada ao lançar, com a regra daquele dia
  max_points     REAL,
  note           TEXT
) STRICT;
CREATE INDEX mock_exams_plan ON mock_exams(plan_id, taken_on);

CREATE TABLE mock_exam_topics (
  id           INTEGER PRIMARY KEY,
  mock_exam_id INTEGER NOT NULL REFERENCES mock_exams(id) ON DELETE CASCADE,
  topic_id     INTEGER NOT NULL REFERENCES topics(id) ON DELETE RESTRICT,
  is_weak      INTEGER NOT NULL DEFAULT 0 CHECK (is_weak IN (0,1)),  -- até 3 por disciplina, em C++
  UNIQUE (mock_exam_id, topic_id)
) STRICT;
CREATE INDEX mock_exam_topics_topic ON mock_exam_topics(topic_id);

CREATE TABLE tasks (
  id                  INTEGER PRIMARY KEY,
  plan_id             INTEGER REFERENCES plans(id) ON DELETE CASCADE,  -- NULL em aula e prática
  topic_id            INTEGER REFERENCES topics(id) ON DELETE RESTRICT,
  mock_exam_id        INTEGER REFERENCES mock_exams(id) ON DELETE SET NULL,  -- NULL na previsão
  turn_id             INTEGER REFERENCES cycle_turns(id) ON DELETE SET NULL,
  kind                TEXT NOT NULL CHECK (kind IN
                      ('theory','questions','review','lesson','mock','mock_fix','practice','essay')),
  planned_on          TEXT NOT NULL CHECK (date(planned_on) IS planned_on),
  position            INTEGER NOT NULL,
  planned_min         INTEGER NOT NULL CHECK (planned_min > 0),
  planned_focus_count INTEGER NOT NULL CHECK (planned_focus_count >= 0),  -- 0 em revisão do bloco
  status              TEXT NOT NULL DEFAULT 'planned'
                      CHECK (status IN ('planned','done','skipped','missed')),
  is_pinned           INTEGER NOT NULL DEFAULT 0 CHECK (is_pinned IN (0,1)),
  origin              TEXT NOT NULL DEFAULT 'planner' CHECK (origin IN ('planner','user')),
  reason_code         TEXT NOT NULL,   -- traduzido só ao exibir
  reason_args         TEXT NOT NULL DEFAULT '{}' CHECK (json_valid(reason_args)),
  closed_at           INTEGER,
  CHECK (topic_id IS NOT NULL OR kind IN ('mock','mock_fix','practice','essay')),
  CHECK (mock_exam_id IS NULL OR kind IN ('mock','mock_fix')),
  CHECK (turn_id IS NULL OR kind IN ('theory','questions')),
  CHECK ((status = 'planned') = (closed_at IS NULL))
) STRICT;
CREATE INDEX tasks_day ON tasks(planned_on, position);
CREATE INDEX tasks_topic ON tasks(topic_id);
CREATE INDEX tasks_turn ON tasks(turn_id);
CREATE INDEX tasks_mock ON tasks(mock_exam_id);

CREATE TABLE sessions (
  id         INTEGER PRIMARY KEY,
  task_id    INTEGER REFERENCES tasks(id) ON DELETE SET NULL,
  plan_id    INTEGER REFERENCES plans(id) ON DELETE SET NULL,
  topic_id   INTEGER REFERENCES topics(id) ON DELETE RESTRICT,
  kind       TEXT NOT NULL CHECK (kind IN
             ('theory','questions','review','lesson','mock','mock_fix','practice','essay')),
  study_on   TEXT NOT NULL CHECK (date(study_on) IS study_on),
  started_at INTEGER NOT NULL,
  ended_at   INTEGER NOT NULL,
  focus_secs INTEGER NOT NULL CHECK (focus_secs >= 0),  -- sem pausas; o único tempo guardado
  timer_mode TEXT NOT NULL CHECK (timer_mode IN ('free','pomodoro','manual')),
  note       TEXT,
  CHECK (topic_id IS NOT NULL OR kind IN ('mock','mock_fix','practice','essay'))
) STRICT;
CREATE INDEX sessions_day ON sessions(study_on, focus_secs);
CREATE INDEX sessions_topic ON sessions(topic_id, study_on);
CREATE INDEX sessions_task ON sessions(task_id);

CREATE TABLE question_results (
  id            INTEGER PRIMARY KEY,
  session_id    INTEGER REFERENCES sessions(id) ON DELETE CASCADE,
  mock_exam_id  INTEGER REFERENCES mock_exams(id) ON DELETE CASCADE,
  subject_id    INTEGER NOT NULL REFERENCES subjects(id) ON DELETE RESTRICT,
  topic_id      INTEGER REFERENCES topics(id) ON DELETE RESTRICT,  -- NULL só em simulado
  answered_on   TEXT NOT NULL CHECK (date(answered_on) IS answered_on),
  option_count  INTEGER NOT NULL CHECK (option_count BETWEEN 2 AND 10),
  correct_count INTEGER NOT NULL CHECK (correct_count >= 0),
  wrong_count   INTEGER NOT NULL CHECK (wrong_count >= 0),
  blank_count   INTEGER NOT NULL DEFAULT 0 CHECK (blank_count >= 0),
  CHECK ((session_id IS NULL) <> (mock_exam_id IS NULL)),
  CHECK (session_id IS NULL OR topic_id IS NOT NULL),
  CHECK (correct_count + wrong_count + blank_count > 0)
) STRICT;
CREATE INDEX question_results_topic ON question_results(topic_id, answered_on);
CREATE INDEX question_results_subject ON question_results(subject_id, answered_on);
CREATE INDEX question_results_session ON question_results(session_id);
CREATE INDEX question_results_mock ON question_results(mock_exam_id);

CREATE TABLE reviews (                 -- avaliações FSRS; no máximo uma por assunto e dia
  id              INTEGER PRIMARY KEY,
  topic_id        INTEGER NOT NULL REFERENCES topics(id) ON DELETE CASCADE,
  session_id      INTEGER NOT NULL REFERENCES sessions(id) ON DELETE CASCADE,
  reviewed_on     TEXT NOT NULL CHECK (date(reviewed_on) IS reviewed_on),
  user_rating     INTEGER NOT NULL CHECK (user_rating BETWEEN 1 AND 4),
  question_rating INTEGER CHECK (question_rating BETWEEN 1 AND 4),  -- NULL com menos de 5
  rating          INTEGER NOT NULL CHECK (rating BETWEEN 1 AND 4),
  stability       REAL NOT NULL CHECK (stability > 0),
  difficulty      REAL NOT NULL CHECK (difficulty BETWEEN 1 AND 10),
  created_at      INTEGER NOT NULL,
  UNIQUE (topic_id, reviewed_on)
) STRICT;
CREATE INDEX reviews_session ON reviews(session_id);

CREATE TABLE topic_memory (            -- cache: refeito dos eventos, em ordem de dia e horário
  topic_id            INTEGER PRIMARY KEY REFERENCES topics(id) ON DELETE CASCADE,
  mastery_a           REAL NOT NULL CHECK (mastery_a >= 0),
  mastery_n           REAL NOT NULL CHECK (mastery_n > 0),
  real_question_count INTEGER NOT NULL DEFAULT 0 CHECK (real_question_count >= 0),
  last_contact_on     TEXT,
  theory_budget_min   INTEGER NOT NULL DEFAULT 0,  -- congelado ao abrir o assunto
  theory_done_min     INTEGER NOT NULL DEFAULT 0,
  practice_budget_min INTEGER NOT NULL DEFAULT 0,
  practice_done_min   INTEGER NOT NULL DEFAULT 0,
  stability           REAL CHECK (stability > 0),
  difficulty          REAL CHECK (difficulty BETWEEN 1 AND 10),
  last_reviewed_on    TEXT,
  due_on              TEXT CHECK (due_on IS NULL OR date(due_on) IS due_on),
  fail_streak         INTEGER NOT NULL DEFAULT 0 CHECK (fail_streak >= 0),
  reinforce_min       INTEGER NOT NULL DEFAULT 0 CHECK (reinforce_min >= 0),
  CHECK ((stability IS NULL) = (difficulty IS NULL)),
  CHECK ((stability IS NULL) = (last_reviewed_on IS NULL)),
  CHECK (due_on IS NULL OR stability IS NOT NULL)
) STRICT;
CREATE INDEX topic_memory_due ON topic_memory(due_on);

CREATE TABLE settings (                -- só o que difere do padrão em C++
  key   TEXT PRIMARY KEY,
  value TEXT NOT NULL CHECK (json_valid(value))
) STRICT;

CREATE TABLE app_state (               -- fora do desfazer: última virada, passo da abertura...
  key   TEXT PRIMARY KEY,
  value TEXT NOT NULL CHECK (json_valid(value))
) STRICT;

CREATE TABLE active_session (          -- no máximo uma linha; fora do desfazer
  id             INTEGER PRIMARY KEY CHECK (id = 1),
  task_id        INTEGER REFERENCES tasks(id) ON DELETE SET NULL,
  topic_id       INTEGER REFERENCES topics(id) ON DELETE CASCADE,
  kind           TEXT NOT NULL CHECK (kind IN
                 ('theory','questions','review','lesson','mock','mock_fix','practice','essay')),
  study_on       TEXT NOT NULL CHECK (date(study_on) IS study_on),
  started_at     INTEGER NOT NULL,
  saved_at       INTEGER NOT NULL,
  focus_secs     INTEGER NOT NULL DEFAULT 0 CHECK (focus_secs >= 0),
  timer_mode     TEXT NOT NULL CHECK (timer_mode IN ('free','pomodoro')),
  phase          TEXT NOT NULL CHECK (phase IN ('focus','break','long_break','waiting')),
  phase_secs     INTEGER NOT NULL DEFAULT 0 CHECK (phase_secs >= 0),
  phase_len_secs INTEGER CHECK (phase_len_secs > 0),  -- NULL no modo livre
  focus_number   INTEGER NOT NULL DEFAULT 1 CHECK (focus_number > 0),
  is_paused      INTEGER NOT NULL DEFAULT 0 CHECK (is_paused IN (0,1))
) STRICT;

CREATE TABLE imports (                 -- proposta e edições; a confirmada é conservada
  id          INTEGER PRIMARY KEY,
  kind        TEXT NOT NULL CHECK (kind IN ('new','amendment')),
  document_id INTEGER NOT NULL REFERENCES documents(id) ON DELETE RESTRICT,
  plan_id     INTEGER REFERENCES plans(id) ON DELETE SET NULL,
  overview    TEXT CHECK (overview IS NULL OR json_valid(overview)),  -- resposta da identificação
  role_query  TEXT NOT NULL DEFAULT '',   -- cargo confirmado por você
  proposal    TEXT CHECK (proposal IS NULL OR json_valid(proposal)),
  status      TEXT NOT NULL CHECK (status IN
              ('extracting','identifying','needs_role','reading','draft','failed','confirmed','discarded')),
  error_code  TEXT,
  created_at  INTEGER NOT NULL
) STRICT;
CREATE UNIQUE INDEX imports_one_open ON imports((1))
  WHERE status IN ('extracting','identifying','needs_role','reading','draft','failed');
CREATE INDEX imports_document ON imports(document_id);

CREATE TABLE agent_jobs (              -- fora do desfazer
  id             INTEGER PRIMARY KEY,
  kind           TEXT NOT NULL,        -- 'overview', 'triage', 'syllabus', 'amendment', 'match_topics';
                                       -- etapa 1d: 'essay_prompts', 'essay_grade';
                                       -- etapa 2: 'sources', 'material', 'block', 'explain'...
  provider       TEXT NOT NULL CHECK (provider IN ('claude','codex','manual')),
  model          TEXT,
  status         TEXT NOT NULL CHECK (status IN ('queued','running','paused_limit',
                 'needs_action','awaiting_reply','failed','done','cancelled')),
  import_id      INTEGER REFERENCES imports(id) ON DELETE CASCADE,
  input          TEXT NOT NULL CHECK (json_valid(input)),  -- referências para remontar o pedido
  input_hash     TEXT NOT NULL,
  prompt_version INTEGER NOT NULL,
  prompt         TEXT,                 -- texto enviado; apagado após 30 dias
  response       TEXT CHECK (response IS NULL OR json_valid(response)),
  error_code     TEXT,
  error_detail   TEXT,
  attempts       INTEGER NOT NULL DEFAULT 0,
  resume_at      INTEGER,
  created_at     INTEGER NOT NULL,
  started_at     INTEGER,
  finished_at    INTEGER
) STRICT;
CREATE INDEX agent_jobs_queue ON agent_jobs(status, created_at);
CREATE INDEX agent_jobs_hash ON agent_jobs(input_hash, status);
CREATE INDEX agent_jobs_import ON agent_jobs(import_id);

CREATE TABLE essay_prompts (           -- tema de discursiva; a grade fica fixa após a 1ª correção
  id           INTEGER PRIMARY KEY,
  plan_id      INTEGER REFERENCES plans(id) ON DELETE SET NULL,
  exam_part_id INTEGER REFERENCES exam_parts(id) ON DELETE SET NULL,
  subject_id   INTEGER REFERENCES subjects(id) ON DELETE SET NULL,
  origin       TEXT NOT NULL CHECK (origin IN ('user','agent')),
  title        TEXT NOT NULL CHECK (trim(title) <> ''),
  statement    TEXT NOT NULL CHECK (trim(statement) <> ''),
  support_text TEXT NOT NULL DEFAULT '',
  answer_key   TEXT NOT NULL DEFAULT '',   -- padrão de resposta da banca, se você colar
  rubric       TEXT NOT NULL CHECK (json_valid(rubric)),  -- aspectos com pontos e regra copiada do edital
  sources      TEXT NOT NULL DEFAULT '[]' CHECK (json_valid(sources)),
  archived_at  INTEGER,
  created_at   INTEGER NOT NULL
) STRICT;
CREATE INDEX essay_prompts_plan ON essay_prompts(plan_id, created_at);

CREATE TABLE essays (                  -- uma linha por versão escrita
  id           INTEGER PRIMARY KEY,
  prompt_id    INTEGER NOT NULL REFERENCES essay_prompts(id) ON DELETE CASCADE,
  task_id      INTEGER REFERENCES tasks(id) ON DELETE SET NULL,
  version      INTEGER NOT NULL CHECK (version > 0),
  body         TEXT NOT NULL DEFAULT '',
  line_count   INTEGER CHECK (line_count > 0),  -- informado por você ou estimado
  finished_at  INTEGER,                -- NULL = rascunho
  job_id       INTEGER REFERENCES agent_jobs(id) ON DELETE SET NULL,
  feedback     TEXT CHECK (feedback IS NULL OR json_valid(feedback)),  -- correção conferida
  score_points REAL CHECK (score_points >= 0),  -- calculada pelo app
  max_points   REAL CHECK (max_points > 0),
  graded_at    INTEGER,
  created_at   INTEGER NOT NULL,
  UNIQUE (prompt_id, version),
  CHECK (graded_at IS NULL OR (finished_at IS NOT NULL AND feedback IS NOT NULL))
) STRICT;

-- ===== Etapa 2 (migração a numerar: a 2 já foi usada por plans.notice_out) =====

CREATE TABLE sources (                 -- arquivo, texto, link e data estão em documents
  id          INTEGER PRIMARY KEY,
  topic_id    INTEGER NOT NULL REFERENCES topics(id) ON DELETE CASCADE,
  document_id INTEGER NOT NULL REFERENCES documents(id) ON DELETE RESTRICT,
  kind        TEXT NOT NULL CHECK (kind IN ('norm','doc','book','own')),
  title       TEXT NOT NULL,
  UNIQUE (topic_id, document_id)
) STRICT;
CREATE INDEX sources_document ON sources(document_id);

CREATE TABLE materials (               -- uma linha por versão; content é o original
  id              INTEGER PRIMARY KEY,
  topic_id        INTEGER NOT NULL REFERENCES topics(id) ON DELETE CASCADE,
  version         INTEGER NOT NULL CHECK (version > 0),
  language        TEXT NOT NULL,
  content         TEXT NOT NULL CHECK (json_valid(content)),  -- blocos, citações e verificação
  claim_blocks    INTEGER NOT NULL DEFAULT 0 CHECK (claim_blocks >= 0),
  verified_blocks INTEGER NOT NULL DEFAULT 0 CHECK (verified_blocks >= 0),
  pdf_path        TEXT,                -- cache recriável; NULL = ainda não gerado
  block_map       TEXT CHECK (block_map IS NULL OR json_valid(block_map)),  -- bloco: página, altura
  last_page       INTEGER NOT NULL DEFAULT 0 CHECK (last_page >= 0),
  job_id          INTEGER REFERENCES agent_jobs(id) ON DELETE SET NULL,
  created_at      INTEGER NOT NULL,
  UNIQUE (topic_id, version),
  CHECK (verified_blocks <= claim_blocks)
) STRICT;

CREATE TABLE annotations (
  id          INTEGER PRIMARY KEY,
  material_id INTEGER REFERENCES materials(id) ON DELETE CASCADE,
  document_id INTEGER REFERENCES documents(id) ON DELETE CASCADE,
  kind        TEXT NOT NULL CHECK (kind IN ('highlight','note','error','answer')),
  block_id    TEXT,                    -- bloco do material, quando identificado
  page        INTEGER CHECK (page >= 0),  -- base 0; NULL = sem posição
  start_index INTEGER,                 -- índices do QPdfSelection na página
  end_index   INTEGER,
  rects       TEXT CHECK (rects IS NULL OR json_valid(rects)),  -- pontos PDF, origem no topo
  quote       TEXT NOT NULL,
  prefix      TEXT NOT NULL DEFAULT '',
  suffix      TEXT NOT NULL DEFAULT '',
  body        TEXT,
  response    TEXT CHECK (response IS NULL OR json_valid(response)),  -- resposta da IA e citações
  created_at  INTEGER NOT NULL,
  CHECK ((material_id IS NULL) <> (document_id IS NULL)),
  CHECK ((page IS NULL) = (rects IS NULL))
) STRICT;
CREATE INDEX annotations_material ON annotations(material_id, page);
CREATE INDEX annotations_document ON annotations(document_id, page);

CREATE TABLE flashcards (
  id               INTEGER PRIMARY KEY,
  topic_id         INTEGER NOT NULL REFERENCES topics(id) ON DELETE CASCADE,
  annotation_id    INTEGER REFERENCES annotations(id) ON DELETE SET NULL,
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

CREATE TABLE flashcard_reviews (
  id           INTEGER PRIMARY KEY,
  flashcard_id INTEGER NOT NULL REFERENCES flashcards(id) ON DELETE CASCADE,
  reviewed_on  TEXT NOT NULL CHECK (date(reviewed_on) IS reviewed_on),
  rating       INTEGER NOT NULL CHECK (rating BETWEEN 1 AND 4),
  UNIQUE (flashcard_id, reviewed_on)
) STRICT;

CREATE TABLE mistakes (
  id         INTEGER PRIMARY KEY,
  topic_id   INTEGER NOT NULL REFERENCES topics(id) ON DELETE CASCADE,
  question   TEXT,                     -- enunciado e alternativas, como colados
  answer     TEXT,                     -- a certa, se informada
  chosen     TEXT,                     -- a marcada
  reasoning  TEXT,                     -- a lógica que levou ao erro
  reference  TEXT,                     -- link ou código da questão
  reason     TEXT CHECK (reason IN ('unknown','confused','misread','careless')),
  session_id INTEGER REFERENCES sessions(id) ON DELETE SET NULL,      -- onde foi errada
  mock_exam_id INTEGER REFERENCES mock_exams(id) ON DELETE SET NULL,
  due_on     TEXT CHECK (due_on IS NULL OR date(due_on) IS due_on),  -- NULL = resolvida
  created_at INTEGER NOT NULL,
  CHECK (trim(COALESCE(question, '')) <> '' OR trim(COALESCE(reference, '')) <> '')
) STRICT;
CREATE INDEX mistakes_due ON mistakes(due_on);
CREATE INDEX mistakes_topic ON mistakes(topic_id);

CREATE TABLE mistake_attempts (        -- 3 acertos seguidos, em dias diferentes, resolvem
  id          INTEGER PRIMARY KEY,
  mistake_id  INTEGER NOT NULL REFERENCES mistakes(id) ON DELETE CASCADE,
  answered_on TEXT NOT NULL CHECK (date(answered_on) IS answered_on),
  is_correct  INTEGER NOT NULL CHECK (is_correct IN (0,1)),
  UNIQUE (mistake_id, answered_on)
) STRICT;
