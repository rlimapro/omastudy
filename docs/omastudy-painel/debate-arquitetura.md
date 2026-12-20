# Contestação: arquitetura contra trilha, IA e UX

Lidos `trilha.md`, `ia.md` e `ux.md` na versão de 19/12/2026, 18:15. Só há conflitos, lacunas e decisões caras. **[T]** = testado agora, em `qt-teste/debate/`.

## 1. Conflitos e resoluções

### Material, fila e ciclo de vida

| Nº | IDs | Conflito ou furo | Resolução única | Quem cede |
|---|---|---|---|---|
| D1 | A30, A11, I22 | Eu guardava Markdown; a IA guarda blocos JSON, em arquivo `material/…/v<n>.json`. | **Blocos JSON são o original, dentro do banco** (`materials.content`). Texto de cada bloco é Markdown; fórmula é LaTeX. O modelo Typst lê o JSON com `json()` e desenha bloco a bloco, com a marca de verificação. Markdown só para exportar. Não há arquivo JSON solto: ele ficaria fora do backup. | Arquitetura no formato; IA no local |
| D2 | I23, `material_citations` | As citações já estão no JSON; a tabela repetiria `quote`, `block_id` e `source_id`. | Sem tabela. Depois de conferir, o app grava `encontrada` e `posicao` em cada citação do JSON. | IA |
| D3 | A28, I22, U41 | Bloco alterado: a IA marca a anotação como "texto alterado"; arquitetura e UX tentam religar pelo trecho. | Religar pelo trecho exato. Só vira "Sem posição" se ele não existir mais. `block_id` é guardado quando o app o encontra. | IA |
| D4 | U39, I1, I10, A14 | Fechar a janela: UX termina o trabalho atual; IA diz "com o app aberto"; eu dizia que o app sai. | Fechar **pausa a sessão de estudo** e esconde a janela. Com trabalho de IA rodando, o processo continua sem janela até ele acabar, grava, avisa e sai. Não começa outro da fila. Sem trabalho, sai na hora. `PR_SET_PDEATHSIG` continua valendo para queda do app. | IA e arquitetura |
| D5 | U5, guia, D4 | `Qt.quit()` encerra mesmo com trabalho pendente. **[T]** `QEventLoopLocker` segurou o processo até a tarefa acabar quando a janela foi fechada, mas `quit()` o ignorou e saiu aos 200 ms. | `Q` e `Ctrl+Q` chamam `window.close()`, nunca `Qt.quit()`. O app não encerra a fila por atalho; para parar, cancela-se na Fila. | Arquitetura |
| D6 | A17, U39 | Segunda abertura enquanto o processo está sem janela. | O nome no D-Bus continua ocupado, e `Activate` **mostra a mesma janela**, recalcula o dia e mantém a sessão pausada. **[T]** Janela reaberta antes do fim da tarefa permaneceu viva depois dele. | Ninguém: lacuna |
| D7 | U38, I1, I10 | UX: 2 processos; IA: 1. | **Dois no máximo, só na etapa 2:** uma via para Explicar e Perguntar, outra para todo o resto. Na 1c há uma única via. Cada via roda um por vez. Passar à frente na fila não basta: a explicação ainda esperaria até 15 min por um material. Limite atingido pausa as duas vias daquele provedor. | IA |
| D8 | U25, I22, A13 | Um trabalho que termina sozinho pode gravar em tabelas cobertas pelo desfazer e invalidar a pilha. | Resultado da IA grava só em tabelas fora do desfazer. Religar marcações ocorre depois, ao abrir a versão nova, como um grupo próprio. | Ninguém: lacuna |

### Desfazer, dia e sessão

| Nº | IDs | Conflito ou furo | Resolução única | Quem cede |
|---|---|---|---|---|
| D9 | A13, U25, T34 | UX restaura as entradas e **roda o planejador de novo**; eu restauro as linhas exatas. | Restaurar as linhas exatas. O quadro da semana (T34) vem das tarefas gravadas, logo rodar de novo depois de mudá-las não garante a trilha anterior. O mecanismo já foi testado. | UX |
| D10 | A13, U25 | UX devolve a tarefa pausada com o tempo; eu apagava a sessão inteira. | Vale a UX. Registrar e Descartar incluem `active_session` no grupo; a gravação de 15 s não. Se já houver outra sessão, o app recusa: "Conclua ou descarte a sessão atual". | Arquitetura |
| D11 | U54, T35, U25 | Cada campo salva na hora, mas a trilha só é refeita ao sair da tela. Desfazer depois disso deixaria configuração e trilha desencontradas. | Dentro da tela, cada mudança é um grupo. Ao sair, o replanejamento e os grupos da visita **viram um só**. O aviso diz quantas mudanças foram desfeitas, e refazer está disponível. | UX, em parte |
| D12 | U26, A13 | UX não desfaz exclusão de plano; eu desfazia. | Vale a UX: confirmação e backup antes. Excluir plano, restaurar backup e virar o dia limpam a pilha. | Arquitetura no primeiro; UX na virada |
| D13 | A20, T34, T35, U21 | Eu replanejava de hoje em diante. | Hoje fica congelado; replanejar muda de amanhã em diante. Exceções são as de T35. | Arquitetura |
| D14 | U19, A5, T38 | UX só vira o dia depois que a sessão termina. Uma sessão pausada na sexta prenderia "Hoje" na sexta. | Só **foco em andamento** segura a virada. Sessão pausada, inclusive a deixada ao fechar, é encerrada na virada: os minutos ficam no dia em que começou, a tarefa volta à fila, e a faixa avisa. Dentro do mesmo dia, retoma normalmente. Não há mais divisão de sessão entre dias. | UX e arquitetura |
| D15 | U13, T8, T38 | "Continuar em outro dia" e "Teoria concluída" dizem a mesma coisa. | Fica só **"Teoria concluída"**, na teoria. Em questões, o que falta volta à fila pelo orçamento. Sem sessão `parcial`. | UX |
| D16 | T4, A14, U18 | Na revisão em bloco, o foco atravessa tarefas, mas a sessão é por tarefa. | Ao registrar uma revisão do bloco, a próxima recebe uma nova linha em `active_session` que **herda** fase, tempo decorrido e número do foco. O relógio para com o painel Registrar aberto. | Arquitetura |
| D17 | A14, U5 | Eu saía sem perguntar no `Q`. | Pergunta só com foco rodando; fechar pelo Hyprland não pergunta. | Arquitetura |
| D18 | U14, A14 | Tempo medido e tempo informado. | `focus_secs` é o que conta; `measured_secs` guarda o medido, ou vazio se não houve cronômetro. | Arquitetura |

### Interface

| Nº | IDs | Conflito ou furo | Resolução única | Quem cede |
|---|---|---|---|---|
| D19 | A24, U3 | Eu tirava o foco dos botões; a UX exige `Tab` e `Space` no controle focado. | Vale a UX. Botões com `focusPolicy: Qt.TabFocus`, e o atalho desligado quando `activeFocusItem.visualFocus` é verdadeiro. **[T]** Após clique, `Space` controlou a sessão; após `Tab`, acionou o botão. | Arquitetura |
| D20 | A25, U46, UX 6 | Duas tabelas de papéis de cor. | Vale a **seção 6 da UX**. Os papéis ficam em uma classe à parte, exposta como `roles`, com nomes em inglês (`text`, `textMuted`). O nome `palette` colide com a propriedade `palette` do Qt Quick. `Theme` segue como no guia. | Arquitetura na regra; UX no lugar |
| D21 | A23, UX 7 | `pt` e `pt-PT` devem usar o catálogo brasileiro, mas o `Translator` compartilhado procura `pt-PT`, depois `pt`. | O catálogo se chama **`pt.json`**, e não `pt-BR.json`. **[T]** Com o `Translator` intacto, `pt-BR`, `pt` e `pt-PT` mostraram português; `es` mostrou inglês. | UX e arquitetura |
| D22 | U45, U51 | O `Theme` do scaffold não tem `textSize`. | Acrescentar `textSize` ao `Theme`, lido de `shell.toml`, como o guia diz que o Plain faz. | Ninguém: lacuna |
| D23 | U40, A27 | UX pedia teste da geometria por índice. | Já comprovado: `getSelectionAtIndex` devolve texto e polígonos. As linhas são montadas em C++. Deixa de ser risco da etapa 2; falta medir páginas com colunas. | UX |
| D24 | U42, A1 | Eu previa quatro cores de destaque. | Uma só, sem coluna `color`. | Arquitetura |
| D25 | A2 a A35, UX 2 | Nomes das páginas QML. | Ver a seção 3. | Arquitetura |

### Edital e trilha

| Nº | IDs | Conflito ou furo | Resolução única | Quem cede |
|---|---|---|---|---|
| D26 | A3, T45, `exam_parts` | Meu `plan_blocks` e `exam_parts` são o mesmo conceito. Percentuais mínimos não servem: o BACEN usa pontos. | Uma tabela, **`exam_parts`**, com pontos por acerto, erro e branco e mínimo em pontos. Erro é gravado **negativo ou zero**, como na IA: nota = C×acerto + E×erro + B×branco. Bloco sem divisão por disciplina existe só na importação, onde vira estimativa. | Arquitetura; trilha no sinal |
| D27 | T14, T45, esquema `edital` | A trilha precisa do número de alternativas por prova. A IA devolve só `formato`, para o edital todo. | `exam_parts.option_count`. No esquema da IA, `formato` sai da raiz e cada prova ganha `alternativas` (2 para certo/errado, 0 se ausente). Ausente: a conferência pede, com 5 pré-marcado. Em Registrar, o valor vem da prova da disciplina e é editável. | IA e UX |
| D28 | I16, T16, `plan_subjects` | Colunas diferentes para a mesma tabela. | Fica a minha, com `scope`, `label` (nome literal do edital) e `points_right` opcional, que herda da prova. Sem coluna `weight`: é calculado. | IA |
| D29 | T16, A1 | Eu tinha peso por item; a trilha usa relevância por assunto. | `plan_topics(plan_id, topic_id, relevance)`, só para valores diferentes de 1. Sai `syllabus_items.weight`. | Arquitetura |
| D30 | I19, `plan_documents` | Minha `plans.document_id` aceita um só documento. | `documents` guarda arquivo, hash e textos; **`plan_documents`** liga plano, tipo e número. Texto colado é documento sem arquivo. Cópias de fontes também usam `documents`. | Arquitetura na ligação; IA na duplicação |
| D31 | `plan_facts` | Repete valores de `plans` e `exam_parts`. | Não criar. Trecho, página e certeza da data ficam na proposta confirmada, em `imports`, que é mantida. | IA |
| D32 | U35, `imports` | Nome e estados diferentes de `plan_imports`. | Tabela `imports`, com `kind` (novo, retificação). Cada `agent_jobs` aponta para `import_id`, pois uma importação usa vários trabalhos. | Arquitetura |
| D33 | U32, T46, `mock_exam_weak_topics` | Nova tabela para assuntos já ligados ao simulado. | Coluna `is_weak` em `mock_exam_topics`. | UX |
| D34 | T47, U22 | `day_overrides` e resumo diário parecem iguais. | São dois fatos. `day_overrides` é o que você definiu; **`study_days`** é o retrato gravado na virada. Dias sem abrir o app são preenchidos com a rotina vigente. | Ninguém |
| D35 | T30, U22 | Dar 4h a um domingo "leve" não traz conteúdo novo, pois o tipo leve só aceita revisões. | O painel Horas do dia também mostra o **tipo do dia**, já preenchido. `day_overrides.kind` é opcional. | UX e trilha |
| D36 | T31, T40, U43 | Tipos de tarefa fora do meu `CHECK`, que o SQLite não altera sem recriar a tabela. | Incluir já na migração 1: `express`, `lesson`, `cards`, `mistakes`. Os dois últimos não têm assunto. Na tela, expresso e aula usam a forma de teoria. | Arquitetura |
| D37 | T42, A1 | Meu DDL exige um simulado gravado para cada tarefa; a previsão de quatro semanas criaria simulados fictícios. | `tasks.mock_exam_id` fica vazio na previsão e é preenchido ao abrir o simulado. | Arquitetura |
| D38 | T7, T13, T46, A1 | `topic_memory` exige FSRS preenchido e não guarda A, N, falhas e reforço. O reajuste de nível e a antecipação se perderiam ao refazer o cache. | Ampliar `topic_memory`. O último ajuste de nível grava data e hora no assunto ou na disciplina, e `is_weak` permite refazer a antecipação. | Arquitetura |
| D39 | T37, U17, A1 | Adiar e pular precisam durar além da tarefa. | `topics.snoozed_until_on`: amanhã em Adiar, próxima segunda em Pular. Adiar e Trocar removem a tarefa; Pular a marca `skipped`. | Arquitetura |
| D40 | I17, T32 | Data passada: a IA trata como sem data; a trilha para o plano. | Importada já passada: `exam_on` vazio e aviso, com a data na proposta. A regra de T32 vale só para prova que passou com o plano em uso. | Ninguém: casos distintos |
| D41 | U27, I21 | Os dois ligam sozinhos nomes iguais em todo o catálogo. "Conceitos básicos" de duas disciplinas viraria um assunto só, misturando o progresso. | Ligação automática só **dentro da mesma disciplina**. Nome igual em outra disciplina é dúvida. Na 1a, a prévia de colar pergunta. | UX e IA |
| D42 | I21, A3 | Falta ligar **disciplinas** entre editais: nomes mudam, e o esquema de equivalências só trata assuntos. | Nome normalizado igual liga sozinho. Nos demais, a conferência sugere a disciplina com mais assuntos já ligados, ou "Nova", e você confirma. Sem IA. | IA e UX |
| D43 | U34, I14, I15 | UX bloqueia só por dúvida e conflito; IA também por trecho não localizado e não atribuído. | Os quatro são pendências. Trechos não atribuídos têm "Ignorar todos", desfazível. Campo ausente não bloqueia. | UX |
| D44 | I28, U43 | Intervalos do caderno: 1, 4 e 10 dias contra 2, 7 e 21. | **2, 7 e 21**, já integrados a Hoje e ao teto de revisões. Erro zera. Link ou código é opcional. | IA |
| D45 | I20, `merged_into` | Coluna permanente para algo que ocorre uma vez. | Juntar move as linhas para o assunto que fica, grava o nome antigo como apelido, recalcula a memória e apaga o outro. Desfazer cobre. Apelidos ficam em `topic_aliases`. | IA |

## 2. Mudanças no DDL, para a rodada de fechamento

| Tabela | Mudança |
|---|---|
| `documents` | `stored_path` opcional; mais `text_raw`, `text_layout`, `source_url`, `last_page` |
| `plans` | Sai `wrong_penalty`, `min_total_pct`, `document_id`; entra `min_total_points`, `exam_minutes` |
| `plan_blocks` | Vira `exam_parts`: `name`, `kind`, `question_count`, `option_count`, `points_right`, `points_wrong` (≤ 0), `points_blank`, `min_points` |
| `plan_subjects` | `block_id` vira `exam_part_id`; `points_per_question` vira `points_right`; `min_pct` vira `min_points`; entram `label`, `scope` |
| `plan_documents`, `plan_topics` | Novas (D30, D29) |
| `syllabus_items` | Sai `weight`, `source_excerpt`, `source_page`; entram `document_id`, `quote`, `page_start`, `page_end`, `check_status` |
| `subjects`, `topics` | `level_set_at` |
| `topics` | `theory_min` vira `size` (`short`, `normal`, `long`); entram `snoozed_until_on`, `requires_norm` |
| `topic_memory` | Entram `mastery_a`, `mastery_n`, `real_question_count`, `last_contact_on`, `theory_budget_min`, `theory_min_done`, `practice_min_done`, `fail_streak`, `reinforce_min`; FSRS e `due_on` passam a opcionais |
| `day_overrides` | `kind` opcional |
| `study_days` | Nova: `day_on`, `kind`, `planned_focus_count` |
| `tasks`, `sessions` | Tipos de D36; `mock_exam_id` opcional |
| `sessions` | `measured_secs` |
| `question_results` | `option_count`, de 2 a 10. Simulado sem `taken_on` é rascunho e não entra em cálculo |
| `mock_exam_topics` | `is_weak` |
| `plan_imports` | Vira `imports`, com `kind`; sai `job_id` |
| `agent_jobs` | Estados da IA (`paused_limit`, `needs_action`); `not_before_at` vira `resume_at`; `output` vira `response`; entram `import_id`, `prompt`, `prompt_version`, `input_hash`. Prioridade vem do tipo, sem coluna |
| `materials` | `markdown` vira `content` (JSON); entram `claim_blocks`, `verified_blocks`, `last_page` no lugar de `unverified_count` |
| `sources` | `kind`: `norm`, `doc`, `book`, `own`; arquivo, texto e link vêm de `documents`, obrigatório |
| `annotations` | Sai `color`; entra `block_id`; `kind` aceita `answer` |
| `mistakes` | `reference` opcional |

Não criar: `plan_facts`, `material_citations`, `mock_exam_weak_topics`, tabela do quadro semanal.

## 3. Arquivos QML

Seguem o mapa e o glossário da UX; a versão em inglês vale no código.

- **Telas:** `WelcomePage`, `TodayPage`, `SchedulePage`, `SyllabusPage` (inclui trilhas de base), `ProgressPage`, `TopicPage`, `SettingsPage`, `DatabaseErrorPage` (1a); `MockExamPage` (1b); `ImportPage`, `ImportCheckPage` (1c); `LibraryPage`, `ReaderPage`, `PracticePage`, com cartões e erros (2); `ComparePage` (3).
- **Painéis:** `LogDialog`, `TaskDialog`, `SwapDialog`, `DayHoursDialog`, `PlansDialog`, `PlanSetupDialog`, `ItemDialog`, `PasteSyllabusDialog`, `ConfirmDialog`, `ShortcutsDialog` (1a); `JobsDialog`, `SendPreviewDialog`, `AgentHelpDialog` (1c); `MistakeDialog` (2).
- **Componentes:** `TopBar`, `FooterBar`, `SessionCard`, `NoticeBar`, `UndoToast`, `TaskRow`, `KindMark`.

Substituem `TrailPage`, `PerformancePage`, `SessionBar`, `FinishDialog` e `StudyReader`.

## 4. O que continua sem prova

- O modelo Typst lendo blocos JSON com `cmarker` e `mitex`: só documentação.
- Fusão dos grupos de desfazer ao sair da tela (D11) e retorno da sessão ativa (D10): usam o mecanismo já testado, mas estes dois casos não foram exercitados.
- Reabertura da janela no Hyprland real: testei só offscreen.
