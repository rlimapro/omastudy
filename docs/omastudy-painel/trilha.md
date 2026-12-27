# Anexo: trilha, revisões e planejamento

Versão final, 19/12/2026. Contém só regras em vigor, já com a arbitragem (F1 a F29). Os IDs T1 a T58 são estáveis para citação.
Simulação: `trilha_sim.py` (motor), `tabela.py` (20 sementes; saída em `resultado.txt`) e `ablacao.py`. As constantes abaixo são as simuladas, salvo as de prática (T57), que não foi simulada.

O caso principal é estudar **sem data de prova**, em um **ciclo de estudos**. Com data, o mesmo ciclo continua, e o app ajusta a profundidade do que ainda não foi estudado.

**Unidade do planejador: o foco (25 min).** "Nível" é a nota de 0 a 5; "domínio" é o valor calculado de 0 a 1.

## 1. Decisões

Tipos de tarefa: `theory`, `questions`, `review`, `lesson`, `mock`, `mock_fix`, `practice` e `essay`.

### Tempo e Pomodoro

| ID | Tema | Decisão | Motivo |
|---|---|---|---|
| T1 | Horas do dia | O tempo configurado é de **relógio, com pausas**. O planejador o converte em focos: 270 min = **8 focos (3h20 líquidas)**; 300 min = 9; 120 min = 4. Nunca planeja a pausa depois do último foco. | As pausas cabem no tempo do dia. |
| T2 | Metas e barras | Metas e barras comparam foco com foco: "2h05 de 3h20 de foco", com "4h30 com pausas" em texto menor. | Só foco conta como estudo. Sem isso, um dia completo pareceria falha. |
| T3 | Duração da sessão | Curta = 1 foco; normal = `max(1, arred(50/foco))` focos. Foco configurável de 15 a 60 min. O modo livre usa a **mesma trilha**; só muda o cronômetro. | Trocar o cronômetro não pode mudar o plano. |
| T4 | Bloco de revisões | As revisões do dia formam um **bloco**. Cada assunto é uma tarefa e tem seu registro, e o mesmo foco continua de uma para a outra. Fora do bloco, concluir no meio encerra o foco. | Sem isso, cada revisão forçaria uma pausa. |
| T5 | Virada do dia | Vira às **04:00** locais; a sessão pertence ao dia em que começou; a semana começa na segunda. | Estudo de madrugada pertence ao dia anterior. |
| T6 | Dia maior ou menor | `H` ajusta as horas de uma data (0 = folga). Reduzir hoje corta do fim da lista; aumentar, ou escolher "Estudar mais", acrescenta a próxima tarefa do algoritmo. Adiar ou pular **não** preenche o buraco sozinho. | Hoje só muda por ação do usuário. |

### Estados e ciclo do assunto

| ID | Tema | Decisão | Motivo |
|---|---|---|---|
| T7 | Estados do assunto | **Não visto:** nenhuma sessão. **Em estudo:** houve teoria ou questões, sem a primeira avaliação FSRS. **Em revisão:** tem FSRS. **Dominado:** em revisão, domínio ≥ 0,75, estabilidade ≥ 21 dias e ≥ 30 questões reais. É calculado, nunca gravado, e pode regredir. Dominado continua em revisão. | Não exige controle manual. |
| T8 | Teoria | Orçamento pela faixa do assunto **quando ainda não visto**: baixa 100 min, média 50, alta 0. Multiplicador por assunto: curto 0,5; normal 1; longo 2. Termina quando você marca **"Teoria concluída"**, que vem marcada ao atingir o orçamento. Desmarcada, acrescenta 25 min, quantas vezes precisar. Marcada antes, cancela o resto. | O orçamento só serve para prever; quem sabe se terminou é você. |
| T9 | Fixação | Fixação: baixa 50 min, média 50, alta 25. Sugestão de 14 questões por foco (7 por revisão). Ao completar, há a primeira avaliação FSRS. Nos níveis 4 e 5, esse é o primeiro contato. | Domínio alto não precisa de teoria para medir. |
| T10 | Faixas e disciplina fraca | Faixas pelo **domínio atual**: baixa < 0,50; média < 0,66; alta ≥ 0,66. Sessão de 1 foco se a média da disciplina é baixa; até 2 nas demais. **Disciplina fraca** = nota 0 a 2 e média < 0,66: garante as vezes mínimas do ciclo (T50). | Português passa a ter sessões normais ao melhorar, sem perder a frequência cedo demais. |
| T11 | Assuntos abertos | No máximo **1 assunto em estudo por disciplina**. O próximo só abre com o anterior em revisão. | Evita vários começados e nenhum terminado. |
| T12 | Falhas seguidas | **3 notas "errei" seguidas** suspendem a revisão e abrem 50 min de reforço de teoria. A revisão volta no dia seguinte ao reforço. | Insistir em revisar o que nunca foi aprendido só enche a fila. |

### Fórmulas

| ID | Tema | Decisão | Motivo |
|---|---|---|---|
| T13 | Domínio | Dois números por assunto, A e N. Início: `d0 = 0,10 + 0,16 × nível`, `N = 15`, `A = 15 × d0`. Resultado com n questões e acerto líquido q: `f = 0,98^n; A = A·f + n·q; N = N·f + n`. **Domínio = A/N.** Mudar a nota reinicia A, N e a contagem de questões reais. | Aos 30 acertos e erros, a nota inicial pesa cerca de 25%. Questões antigas perdem peso sozinhas. |
| T14 | Acerto líquido | `q = limitar((C − E/(k−1)) / (C+E+B), 0, 1)`; k = nº de alternativas (2 em certo/errado). O k é **obrigatório** na importação e no plano manual, sem valor presumido, e fica gravado com cada resultado. Brancos contam no total. A tela mostra o **acerto bruto**; só o algoritmo usa q. | 80% em certo/errado equivale a 60% de conhecimento. O progresso é compartilhado entre planos de bancas diferentes. |
| T15 | Urgência | Só tempo sem contato: `1 + min(dias, 30)/30`; nunca visto = 1. A prova atua pelas fases (T31), pelo ajuste (T52) e pela frequência de simulados. | A proximidade da prova multiplicaria todos por igual, sem mudar a ordem. |
| T16 | Pesos | Peso da disciplina = questões × valor da questão ÷ total. Dentro dela, divide por igual entre os itens e, em cada item, entre os assuntos ligados. Sem nenhum dado: disciplinas iguais. | O edital quase nunca dá peso por assunto. |
| T17 | Disciplina só discursiva | Peso 0: aparece no Edital com "fora da trilha: só discursiva" e não gera tarefas. O piso não se aplica. | Ela fornece temas às discursivas (T58). Caso real: Atualidades no BACEN 2024. |
| T18 | Assunto em duas disciplinas | Estuda-se uma vez. Os pesos somam e ele fica na disciplina de maior peso; empate, a primeira do edital. | Evita estudar em dobro. Caso real: HTTP e TLS em Engenharia de Software e em Infraestrutura. |
| T19 | Reaproveitamento | **1,15** se o assunto está em outro plano não arquivado; 1 caso contrário. Não acumula. | Moderado: desempata, não domina. |
| T20 | Ordem de escolha | Em **dois níveis**: a disciplina vem da **fila do ciclo** (T50); dentro dela, o assunto de maior prioridade. | O ciclo garante proporção **e** frequência; ordenar só por assunto faria as disciplinas leves sumirem. |

### FSRS e revisões

| ID | Tema | Decisão | Motivo |
|---|---|---|---|
| T21 | Versão do FSRS | **FSRS-6**, 21 parâmetros padrão, fixos. Referência: `py-fsrs` 6.3.4. Sem otimizador. | Versão estável, com vetores de teste públicos. O FSRS-7 serve a intervalos fracionários, que não usamos. |
| T22 | Configuração do FSRS | Retenção 0,90, constante. Intervalo em dias inteiros, de 1 a **60**. Sem aleatoriedade (*fuzz*) nem passos de aprendizado. **Uma** avaliação por assunto por dia: a primeira; as demais só atualizam o domínio. | Determinismo é requisito de teste. Um assunto inteiro não deve ficar meses sem contato. |
| T23 | Do acerto à nota | Pelo acerto líquido q: < 0,30 errei; < 0,55 difícil; < 0,80 bom; ≥ 0,80 fácil. Em certo/errado, os cortes brutos são 65%, 77,5% e 90%. Vale a menor entre a sua nota e a das questões. | A mais conservadora vale. |
| T24 | Poucas questões | Menos de **5**: só vale a sua resposta. De **5 a 9**: as questões baixam no máximo **1** nível. **10 ou mais**: efeito total. O domínio sempre é atualizado. | 7 questões erram muito por acaso. |
| T25 | Quando pedir a facilidade | Só quando gera avaliação FSRS: revisões, questões de assunto em revisão e a sessão que **completa** a fixação. Com 5 questões ou mais, vem marcada a nota de T23 e T24. Com menos, nada vem marcado, e é preciso escolher. Teoria, simulado, correção e aula não pedem. | Reler não mede recordação, e um "bom" automático falsearia o FSRS. |
| T26 | Teto e ordem das revisões | Teto = `max(1, piso(0,40 × focos))`: 3 de 8 focos, 6 revisões. Ordem: atrasadas há mais de **7 dias** (mais antigas antes); depois, maior `peso × (1 − R)`. Fila acima de 3 dias de teto: sobe para **60%**. O excedente fica vencido e concorre amanhã, sem data nova. | O FSRS já trata revisão atrasada. |
| T27 | Número ímpar de revisões | Completa com uma que vença em até 2 dias. Sem candidata, divide o foco entre as que houver. | Sem tempo morto. |
| T28 | Revisão depois da prova | O vencimento real é **gravado**, mas ignorado pelo planejador enquanto for igual ou posterior à prova. O assunto continua candidato às questões da reta final. | Remover a data devolve as revisões sem recalcular nada. |

### Montagem, estabilidade e ações

| ID | Tema | Decisão | Motivo |
|---|---|---|---|
| T29 | Disciplinas por dia | Até **4** disciplinas de teoria e questões por dia. Revisões, base, simulado e prática não contam. Por disciplina: 2 focos se fraca; senão, `max(2, teto(focos de conteúdo ÷ 4))`. Se a fila travar, esse limite por disciplina cai. | Em 90 dias, RLM aparece a cada 3,1 dias com 4 disciplinas e a cada 3,7 com 3; a cobertura é de 82% contra 78%. |
| T30 | Tipo do dia | Cada dia da semana tem um tipo, definido na Rotina: **normal, simulado, leve ou folga**. `H` muda só as horas da data, nunca o tipo. Domingo = leve, 2h: só revisões e prática, sem teto. Sem nada vencido, nada é pedido. "Estudar mais" traz a próxima vez do ciclo, também em dia leve ou folga. | Um conceito cobre folga, domingo e sábado. |
| T31 | Fases da reta final | Reta final = `min(configurado, 25% dos dias entre início e prova)`. **Final:** termina os assuntos em estudo, não abre novos; teto de revisões 60%. **Últimos 7 dias:** só revisão, questões e simulado. **Véspera:** metade dos focos, só revisões. **Dia da prova:** nada. Mudar de fase começa nova volta. | O que coubesse de novo já entrou antes, pelo ajuste de T52. |
| T32 | Depois da prova | Vale só para prova que passou **com o plano em uso**: a trilha para e Hoje oferece "Definir nova data" ou "Continuar sem data". Progresso intacto. Data **já passada na importação** não é gravada: `exam_on` fica vazio, e o plano começa sem data, no modo normal. | Não inventar objetivo, nem abrir um plano novo já parado. |
| T33 | O que fica de fora | O **ajuste** (T52) decide o que entra. O que a **tela mostra** vem de executar o planejador até a prova, supondo tarefas feitas, nota "bom" e acerto igual ao domínio: lista do que não chega a "em revisão" e **% do peso coberto**, com "se cumprir o plano". Sem data, só "42% do peso em revisão". | A conta do ajuste sozinha é otimista: para 45 dias, promete 79% do peso, e a simulação deu 65% mesmo sem faltas. |
| T34 | O que é estável | **Hoje** congela na primeira abertura do dia. A **ordem da fila** só muda em uma volta nova, ao adiar ou trocar (T37). Dias futuros são **previsão**: mostram a fila distribuída no tempo. | Prender disciplina a dia da semana contradiz o ciclo. |
| T35 | Quando refazer a previsão | A **previsão** é refeita após registrar, editar ou excluir sessão; após adiar, trocar, pular ou mover; ao sair de Configurações e Edital; na virada. Sempre de **amanhã em diante**. Preserva histórico, hoje e fixadas. `Ctrl+R` refaz o resto de hoje. Trocar de plano refaz hoje, menos o que foi feito ou iniciado. Quando a **volta** recomeça: T51. | O dia de hoje só muda por ação sua. |
| T36 | Fixadas | Reservam tempo antes de tudo e, feitas, consomem a próxima vez da disciplina. Se passam do dia, ficam todas, com aviso, e nada é acrescentado. Não feita, o alfinete expira na virada. Se perde o sentido (assunto já concluído), sai com aviso. Dia cheio, folga ou pré-requisito pendente: permitido com aviso. Depois da prova: recusado. | A decisão manual prevalece, sem virar dívida. |
| T37 | Adiar, pular e trocar | **Adiar:** a vez continua no começo da fila e volta no próximo dia. **Pular:** a vez é consumida; a disciplina reaparece na próxima vez dela. Revisão só se adia. **Trocar:** até 3 das próximas vezes da fila, de outras disciplinas, com a primeira selecionada; a escolhida vem para hoje e a original fica no começo da fila. Nenhum altera FSRS ou domínio. | O ciclo dá significado natural às três, sem guardar "adiado até". |
| T38 | Tarefa interrompida ou longa | Os minutos valem para o orçamento do assunto. Concluir consome a vez inteira, mesmo antes da hora. Sem concluir até a virada, a vez fica na fila. Sessão pausada continua no mesmo dia; na virada, é encerrada no dia em que começou, sem avaliação. Estudo registrado à mão consome a próxima vez daquela disciplina, se houver. Sessão com menos de 1 min é descartada. | O histórico é a fonte da verdade. |
| T39 | Dias perdidos | A fila **continua de onde parou**. Nada é empilhado nem recalculado. | Ponto central do ciclo. |

### Base, pré-requisitos, simulados e sequência

| ID | Tema | Decisão | Motivo |
|---|---|---|---|
| T40 | Trilha de base | Fora do ciclo: 180 min = 7 focos por semana, `teto(restante ÷ dias normais e de simulado restantes)`, até 2 por dia. Não feita, **não** passa para a outra semana. Pausa na reta final. Cada aula é um assunto do catálogo e termina por "Aula concluída"; não tem domínio nem FSRS. Duas trilhas ativas alternam por dia. | Base é meio, não fim. |
| T41 | Pré-requisitos | Assunto: "em revisão" ou domínio na faixa alta. Aula: concluída. Só bloqueia **assunto novo**. Fora do plano ativo, ou de trilha desativada, não bloqueia e gera aviso. Ciclo de pré-requisitos é recusado ao salvar. Vez de disciplina toda bloqueada sai da fila. | Evita impasse e bloqueio invisível. |
| T42 | Primeiro simulado | Só se os assuntos em revisão somam ≥ **20% do peso**. Parcial: `arred(N × cobertura, de 10 em 10)`, mínimo 30. Na reta final: prova inteira. | Na simulação, o primeiro sai em geral entre o 3º e o 5º sábado. |
| T43 | Duração do simulado | Minutos por questão = duração da prova ÷ N (padrão 1,75, BACEN 2024). Correção = metade do tempo, até o fim do dia. O que sobrar vira estudo. Parcial é reduzido para caber; inteiro pode exceder, com aviso. | 120 questões: 3h30 + 1h30 = as 5h do sábado. |
| T44 | Frequência do simulado | Primeiro dia de simulado com ≥ 14 (ou 7) dias desde o último **feito** ou o início do plano. Não feito, concorre no próximo dia de simulado. Nenhum nos 6 dias antes da prova. | Sem reposição nem dívida. |
| T45 | Nota do simulado | O plano tem **provas** (`exam_parts`): nome, disciplinas, nº de alternativas, pontos por acerto, por erro e por branco, e mínimo. E um mínimo geral. O valor do erro é gravado **negativo ou zero**, e a nota é soma simples: **`nota = C × acerto + E × erro + B × branco`**. Pode ser negativa. BACEN 2024: +1, −0,5 e 0. Mínimos só são comparados no simulado inteiro; no parcial, mostra-se a % dos pontos. | É como o edital escreve: "0,50 ponto negativo". O BACEN 2024 tem três mínimos: 10 na P1, 21 na P2 e 36 no conjunto. Projetar a prova a partir de parte dela enganaria. |
| T46 | Efeito do simulado | As questões se dividem entre os assuntos incluídos na disciplina, pelo peso, em frações, e atualizam o domínio. Só os assuntos **marcados como fracos** (até 3 por disciplina) têm a revisão antecipada para os próximos dias, um por dia. O FSRS não muda. | O app não sabe qual assunto falhou se você não disser. |
| T47 | Sequência de dias | Dia com ≥ 15 min de foco **sempre conta**, em qualquer tipo, inclusive base e simulado. Sem isso, folga, horas 0, dia leve e "sem tarefas" não quebram. Hoje ainda não quebra. O tipo e os focos previstos são gravados na virada. | Mudar a rotina não reescreve o passado. |
| T48 | Plano ativo | Domínio, FSRS e teoria são do assunto. Só assuntos do plano ativo geram tarefas. Fora dele, a retenção cai naturalmente e, na volta, as revisões vencidas entram pelo teto. Cada plano tem a própria fila; ativá-lo começa nova volta. | Trocar de plano não apaga nada nem cria avalanche. |
| T49 | Desempates | Ordem do edital e depois `id`. Sem relógio nem aleatoriedade. A data é parâmetro. | Teste determinístico. |

### Ciclo de estudos e data de prova

| ID | Tema | Decisão | Motivo |
|---|---|---|---|
| T50 | A volta | Uma fila de **vezes**. Tamanho V = `3 focos × nº de disciplinas`, entre 12 e 40; com 10 disciplinas, cerca de 31 focos (13h líquidas), perto de 7 dias corridos. Focos de cada uma: V × cota, com cota = Σ dos assuntos **ainda não em revisão** de `peso × (1 − domínio) × reaproveitamento` (questões em assunto em revisão só alimentam o domínio; quem o mantém são as revisões). Disciplina toda em revisão fica com a vez mínima. Vezes mínimas se fraca: nota 0 ou 1, **4**; nota 2, **2**; limitadas ao dobro da cota. Demais, 1. Uma vez tem até 2 focos. As vezes se espalham por igual na volta. | Frequência e proporção em uma regra só. Primeira volta da simulação: Português, RLM e Economia 4 vezes; Direito 3; Ciência de Dados, Segurança e Infraestrutura 2; as outras 1. |
| T51 | Avanço da fila | Uma vez só sai da fila quando **concluída ou pulada**. Os pesos são recalculados **ao montar a próxima volta**, quando restam menos de 9 focos na fila. Começa volta nova, descartando o resto da atual, ao mudar nota, edital, pesos, pré-requisitos, data, plano ativo ou fase. Mudar horas **não** a refaz. | A volta não depende do calendário: com menos horas, só demora mais. |
| T52 | Caber até a prova | **Capacidade** = focos dos dias de hoje até a reta final, menos base e 7 focos por simulado, × 0,70 (revisões) × 0,75 (faltas e imprevistos). **Necessário** = focos que faltam de teoria e fixação. Se não cabe: (1) os assuntos de menor `valor ÷ focos` passam de **completo** a **essencial** (25 min de teoria + 25 de questões); (2) se ainda não cabe, os de menor valor ficam **fora**. Valor = peso × (1 − domínio) × reaproveitamento. Refeito a cada volta. Assunto já em revisão nunca é cortado. | Decide o que entra, em que profundidade e o que sai. A fila funciona do mesmo jeito. |
| T53 | Inserir ou remover a data | Profundidade é do **plano naquela volta**, não do assunto. **Inserir:** nova volta a partir de amanhã, com o ajuste de T52. **Remover:** nova volta, todos completos, sem reta final, e simulado quinzenal. Nos dois casos, domínio, FSRS, minutos e vencimentos não mudam. Assunto concluído como essencial continua em revisão, e o reforço (T12) reabre a teoria se falhar. | Testado: estado dos assuntos idêntico antes e depois das duas mudanças. |
| T54 | Data de início | `início` do plano, padrão hoje. No futuro, a trilha só começa nela; a capacidade conta de `max(hoje, início)`. Vale também sem data de prova. Prova antes do início é recusada. | Simples e suficiente. |
| T55 | Mostrar o ciclo | Em Hoje e Trilha: **"Volta 4 · 17 de 31 focos"**, com as vezes em ordem: feitas, hoje e seguintes. Os dias futuros levam "previsão". Com data, o Edital marca "essencial" e "fora até a prova". Nada de "atrasado". | A fila é o compromisso; a data é estimativa. |
| T58 | Discursivas (etapa 1d) | Só se o plano tem prova discursiva; avulsa, sempre. Uma tarefa `essay` **a cada 14 dias**, ou 7 nas últimas 8 semanas, contados da última **feita**. A primeira segue o limite de 20% de T42. Cai no dia de simulado sem simulado; se ele estiver ocupado, no dia normal anterior. Não feita, concorre no próximo dia possível. Duração: 2 min por linha, arredondada em focos, até 4. Alterna entre as discursivas do edital. Entra antes das revisões, não consome vez, não conta nas 4 disciplinas e não muda domínio nem FSRS. Em T52, desconta da capacidade como o simulado. Nenhuma nos 6 dias antes da prova. | No BACEN 2024 são 80 de 200 pontos. Custa cerca de 3 a 4 focos por quinzena, em torno de 4% do tempo. **Não simulado.** |
| T57 | Prática: cartões e erros (etapa 2) | Uma tarefa `practice` por dia, sem assunto, só se houver cartão ou erro vencido. Até **1 foco**, **antes das revisões e dentro do teto delas**; se o teto do dia é de 1 foco e há revisão vencida, fica com meio foco. Não consome vez do ciclo, não conta nas 4 disciplinas e não muda domínio, FSRS nem último contato de assunto. O que não couber concorre amanhã. | Recordar cartões é revisão; por isso, disputa o mesmo tempo. |

## 2. Algoritmo

### Constantes

| Nome | Valor | Nome | Valor |
|---|---|---|---|
| foco, pausa, pausa longa, focos até a longa | 25, 5, 15, 4 | VOLTA: focos por disciplina, mín., máx. | 3, 12, 40 |
| MIN_REVISAO | 12 min (2 por foco) | VEZES mínimas, nota 0 a 5 | 4, 4, 2, 1, 1, 1 |
| TETO_REV normal / cheio / final | 0,40 / 0,60 / 0,60 | MAX_DISC / focos por dia, se fraca | 4 / 2 |
| ACUMULO | 3 dias de teto | REAPROVEITAMENTO | 1,15 |
| ATRASO_MAX | 7 dias | RETENCAO / INTERVALO_MAX | 0,90 / 60 |
| TEORIA baixa/média/alta | 100 / 50 / 0 min | PRIOR_N / DECAI | 15 / 0,98 |
| FIXACAO baixa/média/alta | 50 / 50 / 25 min | FALHAS / REFORCO | 3 / 50 min |
| Faixas de domínio | 0,50 e 0,66 | Cortes da nota (q) | 0,30 / 0,55 / 0,80 |
| BASE | 180 min por semana | COBERTURA_MIN do simulado | 0,20 |
| ESSENCIAL | 25 + 25 min | RESERVA de revisão / FOLGA | 0,30 / 0,25 |
| CUSTO_SIMULADO | 7 focos | Refazer a fila abaixo de | 9 focos |
| | | PRATICA (T57) | até 1 foco por dia |

FSRS-6, `w0..w20`: 0.212, 1.2931, 2.3065, 8.2956, 6.4133, 0.8334, 3.0194, 0.001, 1.8722, 0.1666, 0.796, 1.4835, 0.0614, 0.2629, 1.6483, 0.6014, 1.8729, 0.5425, 0.0912, 0.0658, 0.1542.

### Pseudocódigo

```text
# --- tempo ---
focos(min):  maior n tal que n*FOCO + pausas entre os n focos <= min
             (a pausa antes do foco i, i>0, é LONGA se i % CICLO == 0, senão PAUSA)
arr(min) = 0 se min <= 0, senão max(1, arred(min/FOCO))

# --- FSRS-6, t em dias inteiros, nota g de 1 a 4 ---
DEC = -w20;  FAT = 0.9^(1/DEC) - 1
R(t,S)  = (1 + FAT*t/S)^DEC
D0(g)   = w4 - e^(w5*(g-1)) + 1
primeira: S = w[g-1];  D = lim(D0(g), 1, 10)
depois, com r = R(t,S) e o D anterior:
  g == 1: S' = min(w11 * D^-w12 * ((S+1)^w13 - 1) * e^((1-r)*w14),  S / e^(w17*w18))
  g >= 2: S' = S * (1 + e^w8 * (11-D) * S^-w9 * (e^((1-r)*w10) - 1) * (w15 se g==2) * (w16 se g==4))
  D' = lim(w7*D0(4) + (1-w7)*(D + (10-D)*(-w6*(g-3))/9), 1, 10)
S = max(S, 0.001)
intervalo(S) = lim(arred(S/FAT * (RETENCAO^(1/DEC) - 1)), 1, INTERVALO_MAX)

# --- valores derivados ---
prioridade(a, d) = peso(a) * max(0.10, 1 - dominio(a)) * urgencia(a, d) * reaprov(a)
cota[x] = SOMA em a de x sem S: peso * max(0.10, 1 - dominio) * reaprov;  normaliza entre as vivas
fraca(x) = nota[x] <= 2 e média ponderada do domínio de x < 0.66
fase(d), f = dias até a prova; reta = min(config, piso(0.25 * (prova - início)))
  sem data: normal | f<=0: fim | f==1: véspera | f<=min(7,reta): última | f<=reta: final | normal

# --- registrar resultado (dia d) ---
registra(a, tipo, minutos, C, E, B, auto):
  ultimo_contato = d                   # do assunto
  se tipo != revisao: consome da fila a próxima vez da disciplina
  se tipo == teoria:
     se reforco > 0: reforco -= minutos; se <= 0: falhas = 0; vence = d+1
     senão: teoria_min += minutos        # fim: "Teoria concluída" (T8)
     retorna
  n = C+E+B;  q = acerto líquido (T14)
  se n > 0: atualiza A, N e questoes_reais (T13)
  se a não tem S e tipo == questoes: fixacao_min += minutos; se faltar fixação: retorna
  se já houve avaliação FSRS em d: retorna
  g = auto
  se n >= 5:
     gq = nota pelos cortes de q;  se n < 10: gq = max(gq, auto - 1)
     g = min(auto, gq)
  S, D = fsrs(...);  vence = d + intervalo(S)
  falhas = falhas+1 se g == 1, senão 0
  se falhas >= FALHAS: reforco = REFORCO; vence = nulo
  # vencimento depois da prova é gravado e ignorado ao montar (T28)

# --- nota do simulado (T45) ---
nota = SOMA nas provas p:  C[p]*acerto[p] + E[p]*erro[p] + B[p]*branco[p]      # erro[p] <= 0

# --- com data: quanto cabe (T52) ---
custo(a, prof) = 0 se a tem S ou prof == fora; senão arr(teoria que falta) + max(1 se falta fixação, arr(fixação que falta))
ajusta(d):  prof[a] = completo para todos;  sem data: retorna
  cap = SOMA dos dias não leves de max(d, início) até prova - reta:
          (focos(dia) - 7 se simulado previsto) * (1 - RESERVA)
        menos focos de base no período;  tudo * (1 - FOLGA)
  falta = SOMA custo(a, completo);  candidatos = assuntos sem S
  por valor/custo crescente, enquanto falta > cap:  prof = essencial;  falta -= economia
  por valor crescente,       enquanto falta > cap:  prof = fora;       falta -= custo
metas(a) = (teoria, fixação) do assunto; se essencial, cada uma no máximo 25 min

# --- ciclo ---
nova_volta(d):
  prof = ajusta(d)
  vivas = disciplinas com peso > 0 e atividade possível
  V = lim(3 * nº de vivas, 12, 40)
  minv[x] = fraca(x) ? max(1, min(VEZES[nota], arred(2 * V * cota[x]))) : 1
  f[x] = max(minv[x], piso(V * cota[x]));  completa até V pelos maiores restos
  vezes[x] = max(minv[x], teto(f[x] / 2)); divide f[x] entre elas, as maiores primeiro
  a vez j de n fica na posição (j + 0.5) / n;  ordena por posição e ordem do edital
  acrescenta ao fim da fila, com o número da volta
abre_dia(d):
  se a fase mudou: esvazia a fila
  remove vezes de disciplinas sem atividade possível
  se restam menos de 9 focos: nova_volta(d)

# --- próxima atividade de uma disciplina x ---
atividade(x, d, usados, fase):
  lim = 1 se faixa(média ponderada de x) é baixa, senão focos da sessão normal (2)
  se há assunto em reforço, não usado:            (teoria, a, min(lim, arr(reforco)))
  a = assunto em estudo;  sem ele, em fase normal: não visto, liberado, prof != fora, maior prioridade
  se há a, não usado, e fase != última:
     falta teoria pelas metas:                    (teoria, a, min(lim, arr(falta)))
     senão:                                       (questoes, a, min(lim, max(1, arr(falta))))
  entre os em revisão não usados hoje:            (questoes, maior prioridade, lim)
  senão: nada

# --- montar o dia d ---
monta(d):                              # não altera o estado
  fs = fase(d); se fim ou d < início: retorna []
  C = focos(tempo do dia);  desconta fixadas;  se C <= 0: retorna só as fixadas
  véspera: C = C div 2 e tipo = leve
  1. simulado, se cabível (T42 a T44):  simulado + correção;  C = focos(resto)
     Cd = C
  2. base, em dia não leve e fase normal:
       n = min(2, teto(focos restantes da semana / dias restantes), C);  C -= n
  3. prática e revisões, sob o mesmo teto:
       venc = assuntos sem reforço, com vence <= d e vence < prova, na ordem de T26
       teto = 0.40 (normal) ou 0.60 (final, última); fila > 3 tetos: 0.60; dia leve: 1.00
       T  = min(C, max(1, piso(Cd*teto)))             # focos para prática + revisões
       pr = 0 se não há cartão nem erro vencido; 0.5 se T == 1 e há venc; senão 1
       rv = min(arred((T - pr) * revisoes_por_foco), nº de venc)
       nf = teto_int(pr + rv / revisoes_por_foco)
       pega rv revisões; se sobra lugar em nf, completa com as que vencem em até d+2 (T27);  C -= nf
       dia leve: termina aqui
  4. conteúdo, andando na fila:
       enquanto C > 0 e há fila:
          v = primeira vez cuja disciplina x:
                já está em hoje, ou hoje tem menos de 4 disciplinas;
                tem hoje[x] < 2 se fraca, senão < max(2, teto((Cd-nf)/4));
                tem atividade(x)
          se não há: dispensa uma vez o limite de focos por disciplina; se ainda não há, para
          n = min(focos de v, focos da atividade, C, limite - hoje[x])
          acrescenta; desconta n de v, só neste rascunho; simula o avanço do assunto;  C -= n
          # a vez pulada por limite continua na frente e entra primeiro amanhã
  5. ordem: fixadas; simulado; base; prática; revisões;
     conteúdo na ordem da fila, adiantando a próxima de disciplina diferente da anterior

# --- replanejar ---
virada ou primeira abertura:
  grava o resumo do dia anterior; tarefas não feitas viram "perdidas"; alfinetes vencidos caem
  abre_dia(hoje);  hoje = monta(hoje) e congela
depois de cada evento de T35:   refaz a previsão de amanhã até 4 semanas
evento de T51:                  esvazia a fila antes de refazer
preve(d, n): copia o estado; para cada dia, abre_dia, monta e registra com nota 3 e q = domínio
```


## 3. Resultado da simulação

Edital real do BACEN 2024 (TI): 120 itens; 94 assuntos na minha divisão dos tópicos. Notas: Engenharia de Software 4; Infraestrutura, Bancos de Dados e Gestão 3; Ciência de Dados e Segurança 2; Português, RLM e Direito 1; Economia 0. O estudante perde 12% dos dias e corta 20% dos demais. Médias de 20 sementes, as mesmas em todos os casos.

### Sem data, 180 dias (caso principal)

| Disciplina | Itens | % do tempo | Estuda a cada | Maior intervalo: médio / pior | O mesmo, contando revisões |
|---|---|---|---|---|---|
| Português | 25 | 20,1 | 2,2 dias | 6,0 / 8 | 5,6 / 7 |
| Economia | 10 | 12,1 | 3,3 | 8,0 / 10 | 7,6 / 10 |
| Engenharia de Software | 24 | 11,3 | 3,9 | 8,8 / 14 | 7,3 / 14 |
| Direito Administrativo | 5 | 11,1 | 3,6 | 8,2 / 11 | 6,8 / 10 |
| **RLM e Estatística** | 10 | 10,8 | **3,6** | **9,3 / 13** | 8,4 / 12 |
| Infraestrutura | 17 | 10,6 | 3,7 | 8,1 / 11 | 7,0 / 9 |
| Ciência de Dados | 14 | 10,4 | 3,7 | 8,7 / 11 | 7,0 / 9 |
| Segurança | 7 | 6,8 | 4,9 | 10,1 / 12 | 8,7 / 10 |
| Bancos de Dados | 4 | 3,4 | 7,3 | 11,7 / 14 | 10,5 / 12 |
| Gestão em TI | 4 | 3,4 | 7,4 | 12,2 / 16 | 10,8 / 13 |

"Estuda" = teoria ou questões, sem contar revisões. Intervalos em dias corridos. Uma volta dura 7,2 dias em média (4 a 14). Revisões: 12% do tempo; pior fila, 10. Cobertura do peso: 99%; 31 assuntos dominados.

Em 90 dias, RLM aparece a cada 3,1 dias, com maior intervalo médio de 6,8 e pior de 10; a cobertura é de 82%.

### Com data de prova

| Dias até a prova | Cobertura sem ajuste | **Com ajuste** | Nota esperada no modelo, sem / com |
|---|---|---|---|
| 45 | 38% | **51%** | 54,8 / 58,7 |
| 90 | 72% | **81%** | 64,2 / 65,2 |
| 120 | 88% | **91%** | 70,4 / 70,3 |
| 180 | 98% | 98% | 77,0 / 77,0 |

O ajuste só faz diferença quando o prazo é curto. Data inserida no dia 60 (prova no 150) e removida no 100, em 180 dias: 99% de cobertura, igual a nunca ter tido data.

### Outros casos

| Caso | Resultado |
|---|---|
| Adiar 8% e pular 4% das tarefas, pré-requisitos em cadeia, entre disciplinas e da trilha de base, 180 dias | Nenhum assunto aberto antes do pré-requisito; 94% de cobertura; RLM a cada 3,9 dias. A volta sobe para 10 dias, e Bancos de Dados chegou a 44 dias sem estudo em uma semente |
| Trilha de base de 3h por semana, 90 dias | Cobertura cai de 82% para 72%; volta de 8,5 dias |
| 12 dias parado | Pior fila: 22 revisões; a volta continua de onde parou |
| Quem sempre erra, 180 dias | Revisões em 30%; atraso máximo de 9 dias; só 25% de cobertura |
| 2 disciplinas | Funciona; uma volta dura 2,4 dias |

### Limitações

1. **RLM ainda pode ficar cerca de 10 dias, e até 14, sem teoria ou questões** quando se juntam dias perdidos, simulado e domingo. Testei levar a disciplina fraca ao começo da fila após 7 dias de estudo sem contato: com 120 sementes, a média foi de 9,3 para 9,2 e o pior caso não mudou, enquanto o pior de Economia e de Bancos de Dados subiu. A regra foi descartada. Sem dias perdidos, o pior em 180 dias foi 8.
2. **Disciplinas leves e sem nota baixa não têm proteção:** Bancos de Dados e Gestão chegaram a 14 e 16 dias sem estudo novo, ou 12 e 13 contando revisões.
3. **Datas futuras são pouco confiáveis:** só 80% das disciplinas previstas se confirmam no dia seguinte, 54% em 3 dias e 34% em 6. A ordem da fila é mais estável, e é ela que a tela destaca.
4. **Direito Administrativo recebe 11% do tempo com 5 itens**, porque lhe dei nota 1 e as vezes mínimas o protegem. Com nota maior, cai.
5. **Com prazo curto, as revisões chegam a 35% do tempo** e a fila a 30, pois o essencial deixa muitos assuntos frágeis.
6. **A previsão "se cumprir o plano" é otimista** para quem falta: em 90 dias, 94% com a rotina cumprida contra 81% com faltas.
7. **Limites do método:** o estudante simulado e sua memória seguem curvas escolhidas por mim. Isso valida distribuição, carga e estabilidade, **não** aprendizado. "Nota esperada" só serve para comparar regras. Não simulei fixadas, trocar, "Estudar mais", prática nem reaproveitamento: precisam de testes unitários.
8. **100 min de teoria** são um palpite. A Lei 8.112 exige "longo". Recalibrar com as durações reais após 4 semanas.

## 4. Testes

FSRS, uma revisão por dia, sempre no vencimento:

| Nota | S | D | Intervalo |
|---|---|---|---|
| 3 | 2.3065 | 2.1181 | 2 |
| 3 | 10.9643 | 2.1112 | 11 |
| 2 | 32.2033 | 4.7483 | 32 |
| 1 | 2.4011 | 8.2590 | 2 |
| 3 | 5.0828 | 8.2460 | 5 |
| 4 | 15.7301 | 7.6451 | 16 |

Minha implementação reproduz o vetor `test_memo_state` do `py-fsrs` (S = 53,6269; D = 6,35749). A tabela acima foi gerada por ela, não pela biblioteca: não a executei.

Invariantes, em todo dia montado: focos ≤ capacidade, salvo fixadas ou simulado inteiro; ≤ 4 disciplinas de conteúdo; revisões ≤ teto; nenhum assunto novo com pré-requisito pendente; nada depois da prova; mesma entrada, mesma saída; toda disciplina com peso e atividade possível tem ao menos uma vez em cada volta; uma vez não concluída nem pulada continua na fila; prática e revisões juntas ≤ teto; inserir e remover a data deixa o estado dos assuntos idêntico.

Casos: dia de 0, 10 e 30 min; início no futuro; data inserida, mudada e removida; volta que atravessa dias perdidos; volta nova no meio do dia; todas as disciplinas bloqueadas; plano com 1 assunto; plano sem peso; prova amanhã; prova que passou com o plano em uso (a trilha para) e prova já passada na importação (plano sem data); 60 dias parado; 94 revisões vencidas; fixadas acima do dia; ciclo de pré-requisitos; C = E = B = 0; sessão que cruza as 04:00; foco de 60 min em dia de 45.



Prática (T57): sem cartão nem erro vencido, não há tarefa; teto de 3 focos e 10 revisões vencidas: 1 foco de prática e 4 revisões; teto de 1 foco: meio foco e 1 revisão; concluir não consome vez da fila.

Nota (T45), com +1, −0,5 e 0: C = 80, E = 30, B = 10 dá **65**; C = 10, E = 40, B = 0 dá **−10**; valor do erro positivo é recusado ao gravar.

## 5. O que as outras áreas precisam atender

**Interface**
- Registro: "Teoria concluída"; facilidade só quando gera avaliação FSRS (T25).
- Hoje: bloco de revisões com foco contínuo; meta em foco líquido; "Estudar mais"; aviso de reforço.
- Hoje e Trilha: volta atual e fila (T55); dias futuros como "previsão". Edital: cobertura, "essencial", "fora até a prova" e tamanho do assunto.
- Configurar plano: início e data da prova, com a conta "cabem 232 de 456 focos" antes de confirmar.
- Simulado: marcar até 3 assuntos fracos por disciplina; mínimos por prova.

**Dados**
- Vale `schema.sql`. Memória (A, N, S, D, vencimento, falhas, reforço) é **cache**, refeito pelos eventos em ordem de dia e horário.
- A fila fica em `cycles`, `cycle_turns` e `cycle_topics` (só "essencial" e "fora"), que entram no desfazer. `tasks.turn_id` diz qual vez consumir; `tasks.planned_focus_count` guarda o previsto em focos.
- `exam_parts.points_wrong` ≤ 0. `topic_memory.due_on` guarda a data calculada, mesmo depois da prova (T28).
- O tipo e o tempo de cada dia da semana ficam em `settings`, chave `week_schedule`.

**IA (importação)**
- Extrair: provas, valor por acerto, erro e branco, mínimos, duração, nº de alternativas e disciplinas só da discursiva.
- Escolher o cargo **pelo nome**: no edital de abertura, TI é "Cargo 2" no item 2 e "Cargo 1" no quadro de provas.
- Assunto com alvo de 1h a 2h30 de estudo; acima disso, "longo" ou dividido.

## 6. Fontes

- FSRS-6, fórmulas e parâmetros: [scheduler.py do py-fsrs](https://github.com/open-spaced-repetition/py-fsrs/blob/main/fsrs/scheduler.py), 6.3.4; [testes](https://github.com/open-spaced-repetition/py-fsrs/blob/main/tests/test_basic.py).
- FSRS-7: [wiki do projeto](https://github.com/open-spaced-repetition/awesome-fsrs/wiki/The-Algorithm). Em junho de 2026, o [fórum do Anki](https://forums.ankiweb.net/t/when-will-anki-integrate-fsrs-7/69997) ainda o tratava como em andamento; não achei confirmação de adoção no Anki.
- Itens, pontuação (+1, −0,5, 0), mínimos e duração (3h30): [Edital nº 1 do BACEN 2024](https://www.bcb.gov.br/content/acessoinformacao/analista_2024/Edital-n-1-de-Abertura-do-concurso.pdf), itens 7.1, 7.2, 8.11 e 18.2. Há [retificação](https://cdn.cebraspe.org.br/concursos/BCB_24/arquivos/ED_2_BCB_23_RET.PDF), que não conferi.

## Ordem de aprendizado (21/12/2026, a pedido do usuário)
Muda a T28/T50 na escolha do **assunto novo dentro da disciplina**: vem primeiro o de menor `topics.learn_order` (migração 7); sem ordem, vale o peso, como antes; quem não tem lugar fica no fim. Assunto já começado e reforço continuam na frente, e pré-requisito não cumprido faz o assunto esperar.
- O peso continua decidindo o tempo de cada disciplina e o que cortar perto da prova.
- A ordem é do assunto, e não do plano. O usuário a muda em Edital (`Shift+↑/↓` ou as setas da linha); `Ctrl+Z` desfaz.
- `O` pede ao Claude uma sugestão para todas as disciplinas (só nomes; tarefa `order`), que espera a confirmação. Ao criar um plano por importação, o pedido sai sozinho.
- Motivo: no edital do BACEN, "Reescrita de frases" pesa quatro itens e vinha antes de classes de palavras.
- **Chamada real:** 135 assuntos, 21 s; em Português, a mesma sequência combinada antes com o usuário.

## Base fora dos totais (21/12/2026, a pedido do usuário)
Muda a T40. Configuração `baseCounts`, **desligada por padrão**: as aulas vêm por cima das horas do dia, que ficam inteiras para o edital, e não entram em focos previstos e feitos, semana, horas totais, mapa de atividade nem tempo por disciplina. Ligada, vale a regra antiga: ocupam as horas do dia e contam em tudo.
- Continua igual nos dois casos: cota semanal (`baseMinutes`), até 2 focos por dia, nada em dia leve, folga ou reta final, e qualquer estudo mantém a sequência (T47).
- "Termina por volta de" inclui a aula, porque o relógio anda. O tempo de cada trilha de base aparece na tela Base.

## Pontos e discursivas à mão (21/12/2026, a pedido do usuário)
- O peso da disciplina é **questões × pontos por questão** (T16). Antes, o "peso" dado pelo edital a uma disciplina era lido e perdido; agora vai para `plan_subjects.points_right`. Igual ao da prova, fica nulo e segue a prova. Se a prova repete o peso de alguma disciplina, valem os das disciplinas; se diz outro valor, os dois se multiplicam.
- A conferência da importação usa a mesma conta do plano: prova que só dá o total o divide entre as disciplinas sem número ("cerca de 6 questões, 2,5 pontos cada, 13%").
- Configurações do plano (`C`): questões × pontos por disciplina, com a estimativa em cinza, e a lista de discursivas (nome, linhas, pontos). Sem nenhuma, o treino sai do plano; os textos escritos ficam. Critérios e descontos lidos no edital são mantidos.
- Reler o edital ou uma retificação também propõe mudança de peso por disciplina.
- **Edital real:** Dataprev 2026, perfil 3: módulos de 40 × 1 e 30 × 2,5 pontos lidos certo, 65% para as específicas.
