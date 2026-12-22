# Anexo: arquitetura, dados e leitor

Versão final, 19/12/2026. Contém só decisões em vigor, já com a arbitragem (F1 a F29). Os IDs A1 a A41 são estáveis para citação.

**[T]** testado nesta máquina · **[D]** lido em documentação, cabeçalho ou script · **[S]** suposição, a confirmar na implementação.
Ambiente dos testes: Qt 6.12.1, Qt PDF 6.140, SQLite 3.54.1, Poppler 26.11. Testes de janela só em modo offscreen.

## 1. Decisões

### 1.1 Dados e datas

| ID | Decisão | Motivo |
|---|---|---|
| A1 | Vale o DDL da seção 2, também em `schema.sql`. Tabelas `STRICT`, chaves estrangeiras ligadas em cada conexão, `CHECK` nos estados. A migração 1 cria toda a etapa 1 de uma vez. | Não remodelar dados reais entre 1a e 1c. |
| A2 | Toda aula de trilha de base **é um assunto** do catálogo. `lessons` guarda trilha, ordem e link. Aula concluída preenche `theory_done_on`; se o assunto também estiver no edital, ele segue direto para as questões. | Um só alvo para pré-requisito, tarefa e sessão. |
| A3 | `subjects` e `topics` são do catálogo. Questões, pontos e mínimos são do plano, em `exam_parts` e `plan_subjects`. O assunto herda o nível da disciplina quando o seu está vazio. O peso é calculado, nunca gravado. | Reaproveita progresso entre editais. |
| A4 | Instantes em segundos UTC (`_at`), datas locais em texto (`_on`), durações em `_secs` ou `_min`. O dia de estudo **vira às 04:00**, valor fixo. A data é gravada com o registro e não muda com o fuso. A semana começa na segunda. | Estudar à 00:30 ainda pertence ao dia anterior. |
| A5 | Motivos e erros são gravados como **código e parâmetros** (`reason_code`, `reason_args`, `error_code`) e traduzidos ao exibir. | O idioma troca ao vivo. |
| A6 | A situação do assunto é calculada. `topic_memory` é **cache**, refeito dos eventos em ordem de dia e horário. `level_set_at` e `mock_exam_topics.is_weak` permitem refazer o ajuste de nível e a revisão antecipada. `due_on` guarda sempre a data calculada; quem compara com a prova é o `Planner`. | Corrigir uma sessão antiga recalcula tudo certo. |
| A7 | A fila do ciclo são as linhas `waiting` de `cycle_turns` do plano, em ordem de `position`, que cresce através das voltas. Ir para a frente da fila, em Adiar e Trocar, é receber uma posição menor que a primeira. `cycle_topics` guarda só as exceções, e a volta mais recente é a que vale. | A fila sobrevive a fechar o app e mistura o fim de uma volta com o começo da outra. |
| A8 | Estudo registrado sem tarefa cria uma tarefa já concluída, com origem `user`. Assim, toda sessão tem tarefa, e a tarefa aponta a vez consumida. Excluir a última sessão de uma tarefa de hoje a devolve a planejada e a vez à fila. Em dia passado, a tarefa vira `missed`, e a fila não muda. | Editar e excluir precisam de um efeito definido na fila. |
| A9 | Simulado sem `taken_on` é rascunho e fica fora de todo cálculo. A tarefa prevista não tem simulado gravado; ele nasce ao abrir a tela. | Previsão não cria registro fictício. |
| A10 | Migração por `PRAGMA user_version`: uma função C++ por versão, em uma transação, com **uma instrução por `exec`** e backup antes. Banco mais novo que o app é recusado sem ser tocado. `application_id` = 1330467668 ("OMST"). Não há migração para trás. | **[T]** O QSQLITE recusa várias instruções em um `exec`. |
| A11 | Uma conexão de escrita, na thread da interface: WAL, `synchronous=FULL`, `busy_timeout` de 5 s. Só o backup usa outra thread, com conexão própria. | **[T]** Com 60 mil sessões, somar por dia levou 21 ms sem índice. Medido em tmpfs. |

### 1.2 Backup e restauração

| ID | Decisão | Motivo |
|---|---|---|
| A12 | Desde a 1a: na primeira abertura de cada dia de estudo, antes de qualquer escrita, `VACUUM INTO` para um nome temporário, `quick_check` e renomeação para `backups/omastudy-AAAA-MM-DD.db`. Ficam 14. Backups anteriores a migração, restauração ou exclusão de plano têm nome próprio e ficam os 3 últimos. | Cópia consistente com uma instrução. **[T]** Funciona com escrita aberta em outra conexão e falha se o destino existe. |
| A13 | O material e os textos extraídos ficam no banco, logo entram no backup. PDFs importados são imutáveis, nomeados pelo SHA-256, e o app nunca os apaga. Na etapa 2, "Exportar backup completo" gera `.tar.zst` com banco e PDFs importados. | Um banco antigo nunca aponta para arquivo perdido. |
| A14 | Restaurar: validar em cópia temporária (`application_id`, versão, `quick_check`, `foreign_key_check`); exigir que não haja sessão ativa nem agente rodando; fazer backup do atual; fechar; apagar `-wal` e `-shm`; trocar com `QSaveFile`; reabrir, migrar, limpar o desfazer e recarregar. Falha em qualquer passo volta ao backup recém-feito. Aceita `.db` na 1a e também `.tar.zst` na 2. | **[T]** Todas as tabelas voltaram idênticas. |

### 1.3 Desfazer

| ID | Decisão | Motivo |
|---|---|---|
| A15 | Gatilhos **temporários** gravam a instrução inversa de cada linha. Cada ação é um grupo, com tudo o que ela causou, inclusive fila e previsão. Desfazer devolve as **linhas exatas**, sem rodar o planejador. São 50 níveis, só na execução atual. `Ctrl+Z` e `Ctrl+Shift+Z`. | Um mecanismo para tudo. **[T]** Ver seção 4. |
| A16 | **Fora do desfazer:** `documents`, `active_session`, `study_days`, `app_state`, `agent_jobs`, `materials`. Em `imports`, só a confirmação entra; o rascunho é salvo sem grupo. O idioma também fica fora. | São arquivos, estado de execução ou resultado de IA. |
| A17 | Desfazer um registro apaga a sessão, e a tarefa volta a planejada; refazer devolve. Corrigir é **editar a sessão**. Se o grupo apagaria a tarefa em andamento, o app recusa: "Conclua ou descarte a sessão atual". | O cronômetro nunca perde a tarefa. |
| A18 | Em Configurações e Edital, cada mudança é um grupo. Ao sair da tela, os grupos da visita e o replanejamento **viram um só**. | Configuração e trilha nunca ficam desencontradas. **[T]** Fusão testada. |
| A19 | Excluir plano, restaurar backup e virar o dia limpam a pilha. Os dois primeiros pedem confirmação. | Não há volta segura. |
| A20 | Toda escrita em tabela coberta ocorre dentro de um grupo. São proibidos `INSERT OR REPLACE` e `WITHOUT ROWID`. Resultado de IA só grava fora do desfazer; religar marcações é um grupo próprio, ao abrir a versão nova. | Uma escrita solta invalidaria os grupos anteriores. |

### 1.4 Cronômetro, dia e ciclo de vida

| ID | Decisão | Motivo |
|---|---|---|
| A21 | Duração por `QElapsedTimer`; a hora do relógio é só registro. `active_session` é gravada a cada 15 s e em toda mudança. Fim de fase usa um `QTimer` de disparo único. Guarda-se **só o tempo final**, editável; sem cronômetro, `timer_mode = 'manual'`. Menos de 1 min é descartado. | Mudança de hora não altera o tempo. **[T]** O relógio usado é monotônico. |
| A22 | Fechar, travar ou suspender deixa a sessão **pausada**. Suspensão vem do sinal `PrepareForSleep` do logind. Uma queda perde até 15 s. Ao reabrir, o cartão mostra "Pausado": continuar, concluir ou descartar. Bloquear a tela não pausa. | **[T]** O sinal existe. **[S]** Não suspendi a máquina. |
| A23 | Na virada, só **foco em andamento** adia a troca do dia. Sessão pausada é encerrada: os minutos ficam no dia em que começou, sem avaliação, e a vez continua na fila. | Uma pausa esquecida não prende o dia. |
| A24 | No bloco de revisões, salvar o registro passa à próxima, que **herda** fase, tempo da fase e número do foco. A contagem para com o painel Registrar aberto. | O foco atravessa revisões; o registro continua por assunto. |
| A25 | No fim do foco, a pausa começa sozinha, e o foco seguinte espera você. Configurável. Tempo à espera não conta. | Não conta tempo sem você. |
| A26 | Hoje congela na primeira abertura do dia. O replanejamento muda só de amanhã em diante, salvo `Ctrl+R`, troca de plano ou ação direta em Hoje. A virada usa um timer único até as 04:00, refeito ao voltar da suspensão e ao reabrir a janela. | A lista não se mexe sozinha. |
| A27 | `Q` e `Ctrl+Q` pausam, salvam e chamam `window.close()`, sem perguntar. Nunca `Qt.quit()`. | **[T]** `quit()` encerra mesmo com trabalho pendente; fechar a janela, não. |
| A28 | Ao fechar com IA rodando: o pedido interativo é cancelado; o de lote atual termina sem janela, com `QEventLoopLocker` e tempo máximo, grava, avisa e o processo sai. Nada novo começa. Queda ou fim da sessão do Linux devolve o trabalho à fila. | Não desperdiça o limite da assinatura. |
| A29 | Processos de agente: um na 1c; na etapa 2, até dois, um interativo e um de lote, nunca dois do Codex. | Explicar não espera um material. |
| A30 | Instância única pelo nome `org.omastudy.Omastudy` no D-Bus. A segunda execução chama `Activate`, repassa `XDG_ACTIVATION_TOKEN` e sai. `Activate` mostra a **mesma janela**, mesmo se estava fechada. | **[T]** O segundo registro é recusado; a janela reaberta continua viva após a tarefa. **[S]** Foco no Hyprland real. |
| A31 | Notificação por `org.freedesktop.Notifications`. Som opcional, ligado por padrão, com `pw-play` e o arquivo `complete.oga` do tema `freedesktop`. Sem ele, a notificação segue, e Configurações informa. Não usar Qt Multimedia. | **[T]** O serviço do Omarchy não anuncia `sound`. **[S]** O som não foi tocado. |
| A41 | **Lembretes com o app fechado:** `omastudy remind`, chamado por um timer do systemd do usuário (`omastudy-remind.timer`, em `~/.config/systemd/user/`), que o app escreve ao mudar a Rotina e remove ao desligar os lembretes. O comando roda sem janela, lê o banco só para leitura, decide pela regra de `ux.md`, U55, notifica e sai. Atraso acima de 2 h, por computador desligado, é ignorado. Clicar abre o app pela instância única. | Não deixa processo residente nem consulta em intervalos. **[S]** Disparo após suspensão e clique na notificação. |

### 1.5 Código, idioma, teclado e cores

| ID | Decisão | Motivo |
|---|---|---|
| A32 | `Store` concentra o SQL. `Planner` é função pura. `Backend::perform()` abre a transação e o grupo, altera, planeja, grava a diferença, confirma e recarrega os modelos. Nenhum QML vê SQL. A hora vem de `Clock`, e um teste proíbe `currentDate()` e `currentDateTime()` fora de `SystemClock`. | Um só caminho de escrita e testes repetíveis. |
| A33 | Pastas por `QStandardPaths`: dados em `~/.local/share/omastudy/`, idioma em `~/.local/state/omastudy/language`, agentes em `$XDG_RUNTIME_DIR/omastudy/`. Caminhos no banco são relativos. `OMASTUDY_DATA_DIR` troca a pasta em testes. | Mover a pasta não quebra o banco. |
| A34 | Com `OMARCHY_LOOK_SCREENSHOT`, o app usa pasta temporária, dados fictícios e relógio fixo, sem notificação, agente ou instância única. | **[D]** A captura do guia aperta teclas e usaria o banco real. |
| A35 | O `Translator` do guia fica **intacto**. Ele lê `~/.local/state/omastudy/language`: link para o arquivo do Omarchy em "Seguir o sistema", ou arquivo com `en` ou `pt-BR`. `LanguageChoice` troca esse arquivo por renomeação e nunca escreve através do link. Catálogos: `en.json` e **`pt.json`**. | **[T]** Seguiu o sistema, aceitou escolha própria e voltou. `pt-BR`, `pt` e `pt-PT` mostram português; `es`, inglês. |
| A36 | Botões usam `Qt.TabFocus`: foco por `Tab`, nunca por clique. `Space` e `Enter` globais se desligam quando `activeFocusItem.visualFocus` é verdadeiro. `AppButton` trata `Enter`, que o Qt não trata sozinho. Cada atalho usa `sequence`; `Return` e `Enter` são dois atalhos. | **[T]** Com `Space`. **[S]** Com `Enter`. |
| A37 | `Theme` segue o guia e ganha `textSize`, lido de `shell.toml`. A classe `Roles`, exposta como `roles`, calcula os papéis pela regra de `ux.md`, seção 8, contra o pior dos quatro fundos: `background`, `surface`, `card`, `current`, `text`, `textMuted`, `accent`, `onAccent`, `control`, `border`, `track`, `success`, `danger`, `warning`, `kindTheory`, `kindQuestions`, `kindReview`, `kindMock`, `heat0` a `heat4`. O QML só usa papéis. | `palette` colide com uma propriedade do Qt Quick. No Last Horizon, `muted` cru tem contraste de 2,5. |

### 1.6 Leitor, material e entrega

| ID | Decisão | Motivo |
|---|---|---|
| A38 | **Leitor:** `ReaderPage.qml`, com `ListView`, `PdfPageImage` e `PdfSelection`, carregado por `Loader` e ligado só a `Qt6::Pdf`. Em C++, um `QPdfDocument` do mesmo arquivo devolve índices, texto e retângulos. Seleção limitada a uma página e uma só cor de realce. Sem Qt PDF, o arquivo abre no leitor do sistema. Marcações guardam trecho e 32 caracteres de contexto; em versão nova, são religadas pelo trecho exato ou ficam "sem posição". **Exportar cópia marcada:** `poppler-qt6`, sempre em arquivo novo. | `PdfMultiPageView` não expõe página e geometria. Os 284 MB de `qt6-webengine` já vêm em todo Omarchy. **[T]** Seleção por mouse, texto idêntico em QML e C++, destaque alinhado e cópia válida no `qpdf`. **[S]** Páginas com colunas. |
| A39 | **Material:** blocos JSON em `materials.content`, com texto em Markdown e fórmulas em LaTeX. O app grava em cada citação se foi encontrada e onde. O PDF é cache, feito pelo **Typst** (`typst`, do `extra`), com `cmarker` e `mitex` embutidos no app, um bloco por vez. Antes, o app remove HTML e imagens. `--root` em pasta temporária, `raw-typst: false`, limite de 60 s. Bloco com erro vira código. `typst query` preenche `block_map`. Sem Typst, aparece texto simples, sem marcações. | O Qt não desenha fórmulas. **[T]** `QTextDocument` imprimiu o LaTeX literalmente. **[S]** Nada foi compilado com Typst, que não está instalado. |
| A40 | **Entrega:** app pessoal, instalado com `cmake --install build --prefix ~/.local`. Sem o workflow de CI do scaffold, que depende de receita publicada. Linha de comando só com `--help`, `--version` e `remind` (A41); `status --json` na etapa 3. `PortalFilePicker` copiado do Omacut. Dependências: 1a, `Qt6::Sql` e `sqlite`; 1c, `poppler`; 2, `qt6-webengine`, `poppler-qt6` e `typst`. | Mínimo para uma pessoa. **[T]** O driver `QSQLITE` usa o SQLite do sistema, com JSON e FTS5. |

**Porta de entrada da etapa 2:** compilar um assunto de matemática, um de Direito e um de TI, com `block_map`. Se `cmarker` ou `mitex` falhar, a substituição é um conversor próprio com `md4c` e fórmulas na sintaxe do Typst.

## 2. DDL

Cada conexão executa antes: `foreign_keys=ON`, `journal_mode=WAL`, `synchronous=FULL`, `busy_timeout=5000`. Ao fim da migração 1, na mesma transação, o app grava `application_id` e `user_version`. O trecho abaixo é idêntico a `schema.sql`.

```sql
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

-- ===== Etapa 2 (migração 2) =====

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
  reference  TEXT,                     -- link ou código da questão
  reason     TEXT NOT NULL CHECK (reason IN ('unknown','confused','misread','careless')),
  note       TEXT,
  due_on     TEXT CHECK (due_on IS NULL OR date(due_on) IS due_on),  -- NULL = resolvida
  created_at INTEGER NOT NULL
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
```

### Desfazer, recriado em `temp` a cada abertura

```sql
CREATE TEMP TABLE undo_log (seq INTEGER PRIMARY KEY, grp INTEGER NOT NULL, sql TEXT NOT NULL);
CREATE TEMP TABLE undo_state (id INTEGER PRIMARY KEY CHECK (id = 1), grp INTEGER NOT NULL);
-- Três gatilhos por tabela coberta, gerados de PRAGMA table_info. Exemplo:
CREATE TEMP TRIGGER undo_insert_tasks AFTER INSERT ON main.tasks BEGIN
  INSERT INTO undo_log(grp, sql)
  SELECT grp, 'DELETE FROM main.tasks WHERE rowid=' || new.rowid FROM undo_state WHERE grp > 0;
END;
```

Para desfazer: abrir transação, ligar `defer_foreign_keys`, executar o grupo em ordem decrescente de `seq`, gravando as inversas em um grupo de refazer, e confirmar.

## 3. Classes e arquivos

| Classe | Etapa | Responsabilidade |
|---|---|---|
| `Clock`, `SystemClock` | 1a | Hora UTC, fuso, tempo monotônico e dia de estudo |
| `Database` | 1a | Conexão, pragmas, migrações, transações |
| `BackupManager` | 1a | Cópia diária, rotação, restauração; exportação completa na 2 |
| `UndoLog` | 1a | Gatilhos, grupos, fusão, desfazer e refazer |
| `Store` | 1a | Todo o SQL; devolve estruturas simples |
| `Settings` | 1a | Padrões em C++, leitura e validação |
| `Planner` | 1a | Função pura: fila do ciclo, ajuste à data, dia e previsão |
| `ReviewScheduler` | 1a | FSRS puro |
| `TopicProgress` | 1a | Refaz `topic_memory` a partir dos eventos, puro |
| `StudyTimer` | 1a | Livre e Pomodoro, gravação, suspensão, recuperação, bloco de revisões |
| `Notifier` | 1a | Notificação e som |
| `Reminders` | 1a | Regra dos lembretes, pura; grava o timer e atende `omastudy remind` |
| `EssayGrader` | 1d | Confere trechos da correção e calcula a nota, puro |
| `Backend` | 1a | Ações para o QML, `perform()`, replanejamento e virada |
| `RowsModel` | 1a | `QAbstractListModel` genérico; preserva a seleção pela chave |
| `Theme`, `Translator` | 1a | Do guia; `Theme` com `textSize`, `Translator` sem alteração |
| `Roles` | 1a | Papéis de cor |
| `LanguageChoice` | 1a | Link ou arquivo do idioma |
| `SingleInstance` | 1a | Nome no D-Bus e ativação |
| `FilePicker`, `PortalFilePicker` | 1a | Abrir e salvar pelo portal |
| `Stats` | 1b | Gráfico, acerto, simulados e sequência, puro; a 1a usa só horas e sequência |
| `ScoreRule` | 1b | Nota e mínimos por prova, puro |
| `Importer` | 1c | PDF, extração, conferência literal e proposta |
| `AgentRunner`, `AgentProvider` | 1c | Vias, processos e estados; um adaptador por CLI |
| `SourceFetcher` | 2 | Baixa fontes dos domínios aceitos |
| `MaterialRenderer` | 2 | Blocos, Typst, PDF e `block_map` |
| `ReaderDocument` | 2 | Seleção, retângulos e religação de marcações |
| `PdfExporter` | 2 | Cópia marcada |

`PlanInput`: hoje, configurações, plano com início e prova, assuntos com peso, nível, memória e pré-requisitos, aulas, horas por data, fila e volta atual, tarefas de hoje, fixadas e concluídas, último estudo de cada disciplina. `PlanOutput`: tarefas com dia, ordem, focos e motivo, mudanças na fila e na volta, profundidade dos assuntos e cobertura prevista.

**QML**
- **Telas:** `WelcomePage`, `TodayPage`, `SchedulePage`, `SyllabusPage`, `ProgressPage`, `TopicPage`, `PlanSetupPage`, `SettingsPage`, `DatabaseErrorPage` (1a); `MockExamPage` (1b); `ImportPage`, `ImportCheckPage` (1c); `LibraryPage`, `ReaderPage`, `PracticePage` (2); `ComparePage` (3).
- **Painéis:** `LogDialog`, `TaskDialog`, `SwapDialog`, `DayHoursDialog`, `PlansDialog`, `ItemDialog`, `PasteSyllabusDialog`, `ConfirmDialog`, `ShortcutsDialog` (1a); `JobsDialog`, `SendPreviewDialog`, `AgentHelpDialog` (1c); `MistakeDialog` (2).
- **Componentes:** `TopBar`, `FooterBar`, `SessionCard`, `CycleQueue`, `NoticeBar`, `UndoToast`, `TaskRow`, `KindMark`, `AppButton`.

## 4. Testes

**Feitos com o DDL final, pelo driver QSQLITE do Qt [T]:**
- Criação: 79 instruções, 37 tabelas e 42 índices, sem erro. Depois entraram `plan_dates`, `essay_prompts` e `essays`: 40 tabelas e 44 índices, criados no SQLite do sistema, com as novas restrições conferidas. Os testes de desfazer e backup abaixo são anteriores a essas três.
- Recusados: dois planos ativos; prova antes do início; data impossível; tarefa de teoria, questões, revisão ou aula sem assunto; tipo `express`; 1 ou 11 alternativas; prova objetiva sem alternativas; desconto positivo; resultado com 12 alternativas; avaliação sem a sua nota; duas importações abertas; disciplina em uso apagada.
- Aceitos sem assunto: `practice`, `mock` e `mock_fix`.
- Desfazer e refazer 10 ações, com 31 tabelas comparadas linha a linha em cada passo: criar volta, registrar, adiar, pular, mudar a data com nova volta, configurar, excluir sessão, remover disciplina, confirmar importação e apagar voltas em cascata.
- Fusão de 4 grupos, desfeita e refeita. Sessão ativa intocada.
- Backup em outra thread e restauração: integridade correta e todas as tabelas idênticas.

As ações foram escritas em SQL no teste; não passaram pelo `Planner`, que ainda não existe.

**A acrescentar à seção 13 da especificação:**
- **Cronômetro:** relógio falso; fechar, reabrir, queda, mudança de hora, virada às 04:00 com foco e com pausa, bloco de revisões.
- **Desfazer:** cada ação real do app, com estado idêntico após desfazer e refazer.
- **Banco:** abrir um arquivo de cada versão anterior, recusar versão futura, interromper a restauração.
- **Datas:** `America/Sao_Paulo` e um fuso com horário de verão.
- **Interface:** Last Horizon e `catppuccin-latte`; papéis de cor com cópias dos 24 `colors.toml`; `da` mostra inglês; `ar` não quebra espelhado.
- **Desempenho:** 60 mil sessões, janela em menos de 0,5 s e replanejamento em menos de 100 ms.
- **Leitor:** selecionar, destacar, reabrir, exportar e religar após nova versão.

## Desvios na implementação da 1a (19/12/2026)
- A previsão dos próximos dias fica só em memória; em `tasks`, linhas futuras são apenas as fixadas.
- `omastudy remind` lê uma cópia do banco, para não disputar o arquivo com o app aberto.
- O backup é restaurado por uma lista dentro do app; o seletor de arquivos do portal fica para a 1c.
- O sábado é um dia normal até os simulados da 1b.
- Os catálogos são `en.json` e `pt.json` (pt-BR usa `pt`).
- Configurações ganhou "Planejamento", a pedido do usuário: disciplinas por dia (2 a 6), focos por disciplina difícil (1 a 4), teto de revisões (20 a 60%), teoria de assunto difícil (25 a 300 min), prática antes da primeira revisão (25 a 150 min) e recordação alvo (80 a 95%). Os padrões são os da trilha.
- As metas de teoria e prática não ficam congeladas ao abrir o assunto: seguem a configuração atual.

## Desvios na implementação da 1c (19/12/2026)
- Uma só leitura do Claude traz itens e assuntos; a passagem do Codex (`equivalencias`) não existe. A ligação com o catálogo é por nome igual na mesma disciplina.
- `agent_jobs`, a tela Fila da IA e o modo manual não foram feitos: há um trabalho por vez, guardado em `imports` e mostrado na tela Importar.
- Na Conferência, as linhas são assuntos, e não itens; juntar é dar o mesmo nome. Os itens aparecem à direita, com página.
- Documento acima de 400 mil caracteres é recusado com orientação (sem triagem). A área preferida é fixa, "desenvolvimento de software".
- Falta: retificação.

## Pré-edital e Trilha (20/12/2026, a pedido do usuário)
- `plans.notice_out` (migração 2): edital publicado ou pré-edital. Na importação, prova já passada, ou cronograma sem nada nos últimos 180 dias, inicia como pré-edital e sem data. O usuário pode trocar em Configurar plano.
- **Substitui a T44 (frequência do simulado, a implementar na 1b):** quinzenal no pré-edital, semanal depois que o edital sai.

## Casos de fronteira (20/12/2026)
Dois agentes revisaram o app; 40 achados, com testes em `tests/{days,edge,edgewin}_tests.cpp`. O que mudou de regra:
- **T11:** quando o dia ficaria com focos vagos, a prática que termina hoje já libera o próximo assunto da disciplina (`fillShortDays`; desligado só no teste contra a simulação).
- **T38:** registro à mão conclui a tarefa de hoje do mesmo assunto e tipo, se houver; só senão consome a próxima vez.
- **T41:** pré-requisito de peso 0 ou fora até a prova não bloqueia.
- **A23:** a virada espera o foco e o painel Registrar; tenta de novo a cada 30 s.
- **Excluir o plano ativo** ativa o mais recente dos outros.
- **I16:** prova que só informa o total divide o que falta entre as disciplinas sem quantidade.
- Disciplina repetida na leitura, ou juntada por nome, soma as questões. Prova a no máximo 10 anos.

## Desvios na implementação da 1b (20/12/2026)
- Simulado e correção são duas tarefas sem assunto; aula é tarefa do plano ativo. No planejador, são `Extras`, fora da lista de `Task`.
- T46: as questões do simulado se dividem **por igual** entre os assuntos da disciplina, e não pelo peso, para que refazer o histórico dê sempre o mesmo resultado. Assunto marcado como fraco volta em 1 dia, o seguinte em 2, e assim por diante.
- T43: o simulado parcial encolhe de 10 em 10 questões até caber, com a correção, nas horas do dia.
- A cota semanal de base é uma só, em Configurações (`baseMinutes`, 180); `base_tracks.weekly_min` não é usada.
- O simulado não é editado depois de lançado: exclui-se e lança-se de novo. O rascunho fica em `app_state.mockDraft`.
- Sábado passa a ser dia de simulado por padrão.
- Prontas no app: "Matemática básica" (15 aulas) e "Português básico" (10). Só nomes; os links são do usuário.

## Caderno de erros e revisão guiada (especificação 1.2, 20/12/2026, a implementar na etapa 2)
Regras em `ia.md` (I28), telas em `ux.md` (5.9 e 5.10), tabela `mistakes` em `schema.sql`. Onde encosta no que já existe:
- **Banco:** nenhum conflito. `mistakes` ainda não existe no app; a migração 2 já foi usada, então a etapa 2 começa na próxima livre.
- **`LogPanel`:** `Ctrl+Enter` hoje também salva; passa a salvar e anexar quando houver erros.
- **`MockPage`:** hoje marca só assuntos fracos (T46). Continua; questão anexada marca o assunto como fraco, dentro do limite de 3.
- **Tarefa de revisão:** `Enter` abre hoje o detalhe da tarefa; com conteúdo, abre a revisão guiada. FSRS, tempo e registro não mudam.
- **Contagem:** refazer uma questão do caderno não entra em acertos nem no domínio: é a mesma questão já conhecida.
- **T57:** a tarefa "Cartões e erros" fica com o que venceu de assuntos que não estão em revisão no dia.
- **DDL:** vale `schema.sql`; a cópia de `mistakes` mais acima, neste arquivo, é da versão 1.1.

## Desvios na implementação da 1d (20/12/2026)
- Classe `Essays`, com agente próprio; um trabalho por vez. `agent_jobs` continua sem uso: texto concluído e sem correção oferece "Enviar para correção".
- Tema próprio não passa por uma chamada só para dividir em aspectos: a grade nasce na primeira correção (`texto` e `maximo` no esquema) e depois não muda.
- "Copiar pedido" e "Colar resposta" não foram feitos.
- T58: numa semana em que o próximo dia de simulado está livre, a discursiva espera por ele; senão, cai no dia em que vence.
- `bin/strings` atualiza `en.json` e lista o que falta em `pt.json`.
- **Chamada real (20/12/2026):** temas de atualidades com `WebSearch` e uma correção, 65 s no total. Achou os 4 erros do texto, apontou a afirmação técnica falsa e ignorou um pedido de nota máxima escrito na resposta. Foi **um** texto: a constância da nota entre correções não foi medida.

## Desvios na implementação da etapa 2, primeira parte (20/12/2026)
Pronto: caderno de erros, flashcards, resumos e revisão guiada (classe `Notebook`, migração 3). Falta: material em PDF, leitor e anotações.
- A aba 5 se chama **Caderno** e lista os assuntos com algo guardado. Com o material, pode virar "Conteúdo" (U29).
- Cartões e resumos são do Claude (`sonnet`, médio), não do Codex. Sem material, saem com a marca "feito pelo Claude, não verificado".
- Cartões gerados entram direto no caderno; excluir é com `Del`. Editar um deles tira a marca.
- **T57:** a tarefa `practice` (1 foco) só entra com 5 ou mais itens vencidos, ou um vencido há 2 dias. Vale em dia leve; não na véspera. Item de assunto com revisão em até 2 dias fica para a revisão.
- Na revisão guiada entram até 5 cartões e 5 questões, vencidos ou não, e o resumo.
- Simulado: "Anexar erros" fica na linha dele, em Desempenho.
- **Chamada real:** resumo e cartões de crase, 15 s no total, com uma questão sem gabarito: ele avisou e não presumiu a resposta.

## Desvios na implementação da etapa 2, segunda parte (20/12/2026)
Pronto: fontes, material, leitor, marcações (classe `Library`, migração 4: `sources`, `materials`, `annotations`).
- **Sem typst:** não é parte do Omarchy. O app mostra o material em blocos e exporta o PDF pelo Qt (`Shift+O`). Fórmulas em texto Unicode.
- **Fontes:** trechos escolhidos por palavras-chave, sem FTS5. Um PDF ou lei longa vai em parte; o que ficou de fora aparece em "O que as fontes não cobrem".
- **Marca de cada trecho é do app, não do Claude:** "com fonte" só se a citação existe, palavra por palavra, na fonte. Isso prova que a frase existe, não que o parágrafo a interpreta bem.
- **Uma versão por assunto:** escrever de novo substitui. Marcações ficam.
- **Assunto de lei sem fonte não é gerado.**
- **Downloads:** só HTTPS de domínios oficiais (`src/fetcher.cpp`); tenta 3 vezes. Texto riscado (revogado) sai. Páginas do Planalto não declaram a codificação: cai para windows-1252.
- **Lote:** `M` no Caderno; assuntos da fila do ciclo, um por vez; para no limite do plano.
- **Leitor de PDF:** PDFs anexados como fonte, com `PdfPage` (QtPdf). Marcações ficam no banco, não no arquivo. PDF só de imagem: só leitura.
- **Chamada real:** Lei 8.112 do Planalto, 83 a 103 s, 29 de 29 trechos com fonte; avisou a divergência de 2 e 3 anos da estabilidade. Só um assunto de lei foi testado; TI e Português, não.

## Material e leitor removidos (20/12/2026)
O usuário preferiu buscar a teoria em outras fontes. Saíram `Library`, `Fetcher`, `PdfPage` e as telas; a migração 5 apaga `sources`, `materials` e `annotations` (a 4 continua, porque o banco dele já tinha passado por ela). O código está no commit `6639eab`. Não propor de novo sem ele pedir.

## 1c concluída: retificação, editais longos e muitos cargos (20/12/2026)
- **Entrada:** em Importar, "Novo plano" ou "Atualizar *plano ativo*". `imports.kind = 'amendment'`, com `plan_id`.
- **`Amendment`** (`src/amendment.cpp`) é a lista de mudanças, com duas origens: a resposta do Claude (`amendment.txt/json`, substitui `esquemas/retificacao.json`) ou a comparação local de um edital completo com o plano (`compare`).
- Documento de até 60 mil caracteres vai primeiro como retificação; o Claude responde se é `edital_completo`. Acima disso, é lido direto como edital. Há um botão para trocar a forma de leitura, e um aviso quando mais da metade dos itens sairia do plano.
- **Comparação:** item igual pelo texto normalizado; depois pelo mais parecido na disciplina (metade das palavras em comum); item que mudou de disciplina leva os assuntos junto. Assunto com nome parecido continua sendo o mesmo e mantém o histórico. O que o usuário incluiu à mão não é proposto para sair.
- Começam **desmarcadas**: mudança com trecho não localizado, trecho sem assunto e data de prova já passada.
- Aplicar (`Backend::amendPlan`) é uma ação só, que `Ctrl+Z` desfaz. Item retirado recebe `removed_at`; disciplina retirada sai do plano, e o histórico fica.
- **Documento longo** (acima de 400 mil caracteres): blocos de 300 mil, até 8, com uma página repetida. A identificação roda por bloco e junta cargos e datas; a triagem (`sonnet`, baixo, e não `opus`) escolhe as páginas do cargo, mais vizinhas e as 3 primeiras.
- **Muitos cargos:** o campo de texto filtra a lista. Áreas com o mesmo nome de cargo aparecem com a área.
- **Chamadas reais:** retificação nº 2 do BACEN 2024: 47 s, 3 datas incluídas, nada perdido. Edital do BACEN 2024 relido inteiro sobre o plano: 284 s, nenhuma diferença nos 130 itens. FUB 2025 (93 cargos, 62 páginas), com o limite reduzido para forçar a leitura em partes: 198 s, cargo e conteúdo certos. Um edital que passe mesmo de 400 mil caracteres não foi testado.

## Widget da barra (20/12/2026, etapa 3)
- Plugin do Omarchy em `plugin/` (`io.github.rlimapro.omastudy`), copiado para `~/.config/omarchy/plugins/`. Depois de mudar, copiar de novo.
- O app grava `$XDG_RUNTIME_DIR/omastudy-bar.json` (`BarStatus`) a cada mudança e uma vez por minuto; ao sair, grava `open: false`. Mais de 150 s sem gravação é lido como fechado. O widget faz a contagem dos segundos sozinho.
- Clique esquerdo executa `omastudy` (instância única); direito chama `Toggle` por D-Bus, só com foco em andamento.
- Testes: `node plugin/tests/status.test.mjs` e `theBarFileFollowsTheTimer`.
- Materiais é a aba `6` e Configurações a `7` (desde 22/12/2026); o nome da tarefa no topo encolhe quando falta espaço.

## Concurso-fim e comparação de editais (20/12/2026, etapa 3)
Decidido com o usuário: edital novo do mesmo concurso **atualiza** o plano; outro concurso vira **outro plano**, que aproveita o que já foi estudado.
- **Concurso-fim** (`plans.is_goal`, migração 6): sempre há um; começa no primeiro plano e só muda quando o usuário pede (Planos). Outro concurso pode ter o foco (`is_active`) sem deixar de haver o fim.
- **Revisões mantidas** (`State::kept`): com o foco em outro concurso, assuntos só do concurso-fim, já em revisão, entram depois das revisões do foco: vagas livres do último foco de revisão e mais 1 foco no dia normal; todo o espaço no dia leve; nada fora da fase normal. Tarefa `review` com `reason_code = 'kept'`. As questões usam a regra da prova do concurso-fim. Configuração `keepGoal`, ligada por padrão.
- **Volta ao fim:** passada a prova do foco, `Backend::comeback` pede para voltar (painel uma vez por dia e o botão de Hoje). Voltar ativa o fim e arquiva o outro plano; `Ctrl+Z` desfaz. Nada é automático sem confirmação.
- **Cartões e erros** só de planos fora do foco e do fim deixam de aparecer na prática (`Store::relevant`).
- **Mesmo concurso:** na escolha do cargo, o app compara o órgão com os planos (siglas, quando os dois têm; senão, nome quase igual) e já propõe atualizar.
- **Comparação:** antes de criar o plano, e em Planos (`C`) entre dois existentes. Assuntos iguais com outro nome: pedido ao Claude (`equivalences`), só nomes, a pedido do usuário; "mesmo" vem marcado, "parecido" não. Só é possível ligar assuntos **antes** de criar o plano; planos já criados não são fundidos.
- Disciplina nova feita de assuntos conhecidos herda o nível da disciplina de origem.
- **Configurações de planejamento** valem do dia seguinte em diante, no ciclo em andamento, sem criar outro (`everyPlanningSettingReachesTheNextDays`); o app avisa ao mudar.
- **Widget:** segue o idioma do app (`~/.local/state/omastudy/language`), e não o do Omarchy.
- **Chamada real:** 22 assuntos inventados do TJ-CE contra os 135 do BCB: 7 s, 9 pares, todos plausíveis; não ligou "Segurança do trabalho" nem o estatuto estadual.

## Codex como reserva do Claude (20/12/2026, etapa 3)
Regra pedida pelo usuário: com o plano do Claude **acima de 90%** naquele momento, o pedido vai para o Codex. Substitui a divisão por tarefa de I11.
- **Medidor:** o do Omarchy, `~/.local/state/omarchy/agents/usage/claude.json`. Vale a janela mais cheia entre a de 5 horas e a semanal; janela já virada conta como zero; limites de um só modelo não contam. O app não lê credenciais nem consulta a Anthropic.
- **Leitura velha:** com mais de 10 min, o app pede `omarchy-agent-usage-update --limits-only claude` (até 20 s), exceto se tiver menos de 30 min e estava abaixo de 70%. Sem medidor, vai para o Claude.
- **Trocas:** se o Claude atinge o limite no meio, o mesmo pedido segue para o Codex. Se o Codex falha, volta ao Claude. Cada um tem uma tentativa; se os dois falham, a mensagem é a do limite do Claude. Outros erros do Claude não trocam.
- **Codex:** só com login do ChatGPT (chave de API é recusada) e com o plano dele em até 90%. Sem ferramentas (I5); item diferente de mensagem, raciocínio ou, quando pedida, busca encerra o processo. `gpt-6-luna` no lugar de `sonnet`; no lugar de `opus`, o modelo padrão do CLI.
- Configuração `codex`, ligada por padrão. O app avisa cada vez que o Codex responde.
- Testes em `tests/agent_tests.cpp`, com programas falsos; o Codex real só com `OMASTUDY_REAL=1`.
