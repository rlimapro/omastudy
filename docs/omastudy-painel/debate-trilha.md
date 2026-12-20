# Contestação da trilha aos pareceres de arquitetura, IA e UX

T = trilha, A = arquitetura, I = IA, U = UX. Li também `debate-arquitetura.md` (D) e `debate-ux.md` (X); onde já há resolução boa, só aceito. Considera a **revisão 2** de `trilha.md`: ciclo de estudos no lugar do déficit e do quadro semanal.

## 1. O que o ciclo muda nos outros pareceres

| # | IDs | Conflito ou furo | Resolução única | Quem cede |
|---|---|---|---|---|
| R1 | T34, X19, D9 | X19 diz "Disciplinas definidas; os assuntos podem mudar" para a semana atual. Isso vinha do quadro semanal, que saiu. | Estáveis são **hoje** e a **ordem da fila**. A Trilha mostra "Volta 4 · 17 de 31 focos" e as vezes em ordem. Todo dia futuro é "Previsão", inclusive os desta semana. | UX |
| R2 | T37, U17, D39 | Pular "some desta semana" e `snoozed_until_on` pressupõem calendário. | Pular consome a vez; Adiar deixa a vez na frente da fila. A coluna `topics.snoozed_until_on` **não é criada**. | UX e arquitetura |
| R3 | T37, X17 | Trocar listava alternativas por prioridade. | Até 3 **próximas vezes da fila**, de outras disciplinas. | Trilha e UX |
| R4 | X9, T6 | "Estudar mais" não dizia o que traz. | A próxima vez da fila, mesmo em folga e dia leve. Consome a vez. | UX acrescenta |
| R5 | D36, X16, T31 | `kind = 'express'` em tarefas e sessões. | **Não criar.** "Essencial" é profundidade do assunto naquela volta, com teoria e questões comuns. Resolve também o furo que X16 achou em `registra`. | Arquitetura e UX |
| R6 | U 2.2, C em Edital; T52, T54 | "Configurar plano" só tem data da prova. Mudar a data recomeça a volta e pode cortar conteúdo. | Dois campos: início (padrão hoje) e prova (opcional). Antes de confirmar: "Cabem 232 de 456 focos: 28 assuntos completos, 66 essenciais, 0 fora." Desfazer devolve a fila anterior. | UX |
| R7 | A (DDL), T50 a T54 | Não há onde guardar a volta, a fila e a data de início. | `cycles`, `cycle_turns`, `cycle_topics`, `plans.start_on`, `tasks.turn_id`, `tasks.planned_focus_count`. As três tabelas entram no desfazer. | Arquitetura |
| R8 | D36, X38 | Tarefa única "Cartões e erros", ou dois tipos, `cards` e `mistakes`? E onde entra no tempo? | Uma só, `kind = 'practice'`, sem assunto, até 1 foco por dia, **antes das revisões e dentro do mesmo teto**. Não consome vez do ciclo. | Arquitetura e IA |

## 2. Conflitos que seguem abertos entre os três

| # | IDs | Conflito ou furo | Resolução única | Quem cede |
|---|---|---|---|---|
| R9 | D35, X10 | O painel Horas do dia também troca o tipo da data, ou não? | **Não troca** (X10). "Estudar mais" traz conteúdo novo em dia leve, que era o motivo de D35. `day_overrides.kind` não é criado. | Arquitetura |
| R10 | D14, X23 | Sessão pausada ontem: D14 encerra na virada; X23 mostra o cartão pausado para continuar. | As duas valem por prazo: no mesmo dia de estudo, cartão pausado; passada a virada, os minutos vão para o dia em que começou, sem avaliação, e a **vez continua na fila**. | UX, no segundo caso |
| R11 | D26, debate da IA, T45 | Desconto por erro: negativo (arquitetura) ou positivo e subtraído (IA e eu)? | **Negativo ou zero**, e a nota é uma soma simples: C × acerto + E × erro + B × branco. É como o edital escreve: "0,50 ponto negativo". | Trilha e IA |
| R12 | I16 (ausente = 5), X39, D27 | Nº de alternativas ausente. O erro não é neutro: com 80% de acerto, q = 0,60 se for certo/errado e 0,75 se forem 5. | Pergunta **obrigatória** na conferência e no plano manual, sem valor presumido. É a única exceção a "campo ausente não bloqueia". | IA, arquitetura e UX |
| R13 | T16, D29, X44, debate da IA | Relevância por assunto: em `plan_topics`, em `syllabus_item_topics` ou nenhuma? | **Nenhuma** (X44). Saem as colunas e `plan_topics`. | Trilha, arquitetura e IA |
| R14 | I20, D45, T13, T22 | Juntar assuntos "soma o histórico", mas A, N, S e D não se somam. | Juntar move sessões, resultados e revisões, e a memória é **refeita** em ordem de data. Dividir: os novos recebem o domínio do original como ajuste de nota e começam sem FSRS. Com X43, isso só vale antes de haver histórico; a regra fica para quando a função voltar. | IA |

## 3. Decisões alheias que considero erradas

| # | IDs | Problema | Resolução única | Quem cede |
|---|---|---|---|---|
| R15 | I20 | "Assunto = até 4 horas" contraria o orçamento de T8: 2h30 no pior caso normal. Um assunto de 4h trava a disciplina por cerca de 2 voltas, pois só um fica aberto por vez. | Alvo de **1 a 2h30**. Acima disso, marcar "longo" (até 4h10) ou dividir. O limite de 4 partes e a faixa de 60 a 150 assuntos ficam. | IA |
| R16 | I29 | "Gerar material da próxima semana", mas a previsão acerta só 34% das disciplinas em 6 dias. | O lote sai da **fila**: os próximos assuntos com teoria nas vezes que restam da volta e na seguinte, até 10. Botão: "Gerar material dos próximos assuntos (n)". | IA e UX |
| R17 | `reviews` (DDL) | `user_rating` aceita vazio. Para assuntos, a nota é sempre informada. | `NOT NULL`; `question_rating` continua opcional, para menos de 5 questões. | Arquitetura |
| R18 | `topic_memory.due_on` | Se a prova anulasse o vencimento, remover a data perderia revisões. | `due_on` guarda sempre a data calculada. O filtro pela prova é do `Planner`. Vazio só em reforço ou sem FSRS. | Trilha corrigida; arquitetura mantém |
| R19 | U 2.3, 4.6 | Faixa: "4 revisões vencidas foram distribuídas até sexta". O algoritmo não distribui: elas concorrem todo dia até o teto. | "Você ficou 3 dias sem estudar. O ciclo continua de onde parou. Há 4 revisões vencidas." | UX |
| R20 | X14 | Aviso permanente de previsão e "% do peso até a prova" supõem data. | Sem data, o Edital mostra só "42% do peso em revisão". Com data, vale X14, com "se cumprir o plano". | UX |

## 4. No que cedo

| # | IDs | Aceito |
|---|---|---|
| R21 | X2, X3 | Nada pré-marcado com menos de 5 questões. O painel só pede nota quando há avaliação FSRS. |
| R22 | X13 | 15 minutos contam na sequência em qualquer tipo de dia. |
| R23 | X46 | Retenção vira constante. |
| R24 | X50 | Sem reordenar à mão: as fixadas vêm primeiro, e `Space` inicia qualquer uma. |
| R25 | D40 | Data já passada na importação fica vazia; T32 vale só para prova que passou com o plano em uso. |

## 5. DDL

A lista completa está em `trilha.md`, seção 5.1. Além do que D já propõe, faltam: `plans.start_on`, `cycles`, `cycle_turns`, `cycle_topics`, `tasks.turn_id` e `tasks.planned_focus_count`. Sobram: `topics.snoozed_until_on`, `plan_topics`, `day_overrides.kind` e o tipo `express`.
