# Omastudy: anexo de interface

Versão final, 19/12/2026. Só decisões em vigor, já com `arbitragem.md` aplicada. Os IDs U e X permitem rastrear a origem; F, R, T, D e I vêm dos outros documentos.

**Vocabulário:** *sessão* é o cronômetro de uma tarefa, rodando ou em pausa. *Tela* ocupa a área principal. *Painel* é um diálogo modal. *Faixa* é um aviso dentro da tela. *Volta* é uma passagem pelo ciclo de estudos, e *vez* é a entrada de uma disciplina na fila da volta. *Foco* são 25 minutos, por padrão.

## 1. Decisões

### 1.1 Teclado e foco

| ID | Decisão |
|---|---|
| U1 | `1` a `4` trocam de aba nas telas. Em Registrar, avaliam só com o foco em "Recordação"; em campo numérico, são dígitos. Na Prática, os números das abas somem e as teclas avaliam. |
| U2 | `Enter` registra só em **Hoje** e com sessão existente. Em outra lista, abre o item; em painel, confirma. Em Hoje sem sessão, abre o detalhe. Para registrar a partir de outra tela: `1`, `Enter`. |
| U3 | `Space` controla a sessão em toda tela, inclusive Leitor e Prática. Cede a campo de texto, painel aberto e controle focado por `Tab`. Sem sessão, inicia a tarefa do cursor em Hoje, ou a tarefa de origem no Leitor; nas demais, avisa "Nenhuma tarefa em andamento". |
| U4 | Atalhos de uma tecla exigem: nenhum campo com cursor de texto, nenhum painel aberto. `F1`, `Ctrl+Q` e `Ctrl+Enter` funcionam ao digitar. `Ctrl+Enter` salva o formulário, nunca a sessão. |
| F20 | Botões recebem foco por `Tab`, nunca por clique (`Qt.TabFocus`). Com controle focado por `Tab`, `Space` e `Enter` são dele, e os atalhos ficam desligados. `Esc` devolve o foco à lista. |
| X24 | `Return` e `Enter` numérico são dois `Shortcut`. O mesmo vale para o `+` e o `-` do teclado numérico. |
| F1 | `Q` e fechar a janela não perguntam: pausam, salvam e chamam `window.close()`. |
| U6 | `Esc` volta um nível por toque, nesta ordem: edição de campo da tela, popover, painel, foco em controle, seleção ou filtro, tela secundária, Hoje. Em Hoje, dispensa a faixa. Nunca sai do app, registra ou descarta. Em painel, um só `Esc` fecha e guarda o que foi digitado. |
| U7 | `+` e `-` mudam o domínio de 0 a 5 da linha. Dígitos, nunca. |
| U8 | Recurso de etapa futura não aparece em rodapé, topo nem `?`. |
| U9 | Tarefa em andamento: fundo `current`, barra vertical de 3 px em `accent`, ícone de tocar ou pausar e texto. Cursor: contorno de 2 px em `text`. Podem coincidir. |
| U10 | O rodapé traz as teclas da tela atual, e `?` por último. `?` e `F1` listam as da tela primeiro e as globais depois. |

### 1.2 Sessão, registro e tarefas

| ID | Decisão |
|---|---|
| U11 | Fora de Hoje, o topo mostra a sessão: ícone, tempo e assunto. Clique leva a Hoje. Navegar, importar e trocar tema ou idioma não a afetam. |
| U12 | Uma sessão por vez. Com outra aberta, "Iniciar" no detalhe fica desligado: "Conclua a tarefa atual primeiro". |
| U18 | No Pomodoro, o intervalo começa sozinho e o foco seguinte espera `Space` (padrões configuráveis). Acabados os focos, nada conclui sozinho. Espera não conta tempo. |
| D14, R10 | Suspender pausa; bloquear a tela, não. Sessão pausada pode ser retomada no mesmo dia de estudo. Na virada, às 04:00, ela é encerrada: os minutos ficam no dia em que começou, sem avaliação, e a vez continua na fila. Foco em andamento segura a virada. |
| X8 | **Bloco de revisões:** cabeçalho "Revisões · 4 assuntos · 2 focos" e uma linha por assunto. Salvar o registro passa sozinho à próxima revisão, no mesmo foco. É a única passagem automática entre tarefas. O tempo para enquanto Registrar está aberto. |
| U15 | Você digita acertos, erros e brancos; o total é calculado. Vazios significam "sem questões". |
| T25 | A recordação só aparece quando gera avaliação FSRS, e é obrigatória. Com 5 questões ou mais, vem marcada a nota sugerida; com menos, nada vem marcado. O `Backend` decide; o QML só mostra. Teoria, aula, simulado e correção não pedem. |
| X4 | "Teoria concluída" (ou "Aula concluída") vem marcada ao atingir o tempo previsto. Desmarcada: "O assunto continua na próxima vez." Em reforço, no lugar da caixa: "Faltam 25 min de reforço". |
| U14, F3 | `R` registra sem cronômetro, com assunto, tipo, data e minutos editáveis. Guarda-se um só tempo, o final. |
| X6 | Corrigir é editar: `Enter` numa tarefa feita, ou numa sessão da lista em Assunto, abre Registrar em edição, com "Excluir". |
| T37 | **Adiar (`A`):** a vez fica no começo da fila e volta no próximo dia. **Pular (`X`):** a vez é consumida. **Trocar (`T`):** até 3 vezes seguintes, de outras disciplinas. Revisão só se adia. Nenhuma vale na tarefa com sessão. |
| X9, R4 | "Estudar mais" traz a próxima vez da fila e a consome. Aparece, com `Space`, quando não resta tarefa: dia concluído, folga ou dia leve sem revisão. |
| T34 | Hoje fica congelado desde a primeira abertura. Só muda por ação sua: adiar, trocar, pular, fixar, `H`, trocar de plano ou `Ctrl+R`. |
| F6 | Rotina define horas e tipo de cada dia da semana: normal, simulado, leve ou folga. `H` muda só as horas de uma data; 0 é folga. |
| X12 | Barras, totais e avisos usam tempo de foco. Horas de relógio só em `H` e Rotina, com a conversão: "4h30, cerca de 8 focos (3h20)". |

### 1.3 Ciclo, plano e conteúdo

| ID | Decisão |
|---|---|
| T55 | A **ordem da fila** é o que a Trilha destaca. Todo dia futuro é "previsão", inclusive os desta semana. Nada usa a palavra "atrasado". |
| U23, T36 | `Shift+←/→` fixa a vez selecionada um dia antes ou depois do previsto. `F` fixa no dia previsto, ou solta. Com mouse, arrastar da fila para um dia. Valem para vezes do ciclo, aulas e simulado; não para revisões e prática. Depois da prova, é recusado. |
| U24 | Fixar em dia cheio, folga ou antes do pré-requisito é permitido, com aviso em texto no dia. |
| U25, F2 | Desfazer cobre 50 ações desta execução e restaura as linhas exatas. Um registro desfeito some, e a tarefa volta a planejada. Mudanças feitas numa visita a Configurações, Edital ou Configurar plano viram um só grupo ao sair. Ficam fora: idioma, sessão ativa, fila da IA e arquivos. A virada, excluir plano e restaurar backup limpam a pilha. |
| U26 | Excluir plano e restaurar backup pedem confirmação, e antes o app faz um backup. |
| U27, F11 | No plano manual, `Ctrl+V` em Edital abre Colar edital: `#` inicia disciplina, as outras linhas são itens. Nome igual na mesma disciplina liga sozinho; em outra disciplina, a prévia pergunta. |
| X39, F7 | Criar plano pergunta "Certo ou errado" ou "Múltipla escolha", esta com o nº de alternativas. É obrigatório e não traz valor marcado. |
| R6 | Mudar início ou prova mostra a conta antes de confirmar, e avisa que começa uma nova volta a partir de amanhã. |
| U28 | Planos (`P`) ativa, cria, renomeia, arquiva e exclui. Com sessão, "Ativar" fica desligado. Trocar refaz hoje, menos o feito ou iniciado. |
| U29 | Etapa 2: aba **5 Conteúdo**, com Materiais, Flashcards e Erros. |
| U30 | Tela **Assunto**: situação, domínio, por que agora, sessões, próxima revisão, tamanho e pré-requisitos. Na etapa 2, também material, fontes, cartões e erros. |
| X40 | Pré-requisitos: campo "Depende de", ao editar o assunto. Ciclo é recusado ali. |
| U31 | Trilhas de base são a segunda lista de Edital (`B`). Simulados são uma seção de Desempenho. |
| X42 | No simulado, até 3 assuntos errados por disciplina, opcionais. Só eles têm a revisão antecipada. |
| X20 | "Assuntos para reforçar" mostra domínio. O gráfico por disciplina mostra acerto bruto. Cada um com seu rótulo. |
| X38 | Etapa 2: uma tarefa por dia, "Cartões e erros (14)", de até 1 foco, antes das revisões. Erros voltam em 2, 7 e 21 dias, e saem após 3 acertos seguidos. Na 1.2: cartão ou erro de assunto em revisão hoje aparece **na revisão** (5.10), conta como a tentativa do dia e sai desta tarefa. |

### 1.4 Importação, IA e leitor

| ID | Decisão |
|---|---|
| U34, D43 | Itens localizados chegam aceitos. Bloqueiam: **dúvida** de disciplina ou assunto, **conflito** de valor, **não localizado**, **trecho não atribuído** e **formato das questões** ausente. Os trechos têm "Ignorar todos os restantes". Soma de questões divergente só avisa. Os outros campos podem ficar em branco. |
| X25 | A Conferência é uma lista só: dados do edital, depois disciplinas. "Só pendências" é um filtro. Sem abas. |
| U35 | A leitura corre em segundo plano, e cada edição é salva em rascunho. Uma importação por vez. Pronta, avisa por faixa e, sem foco na janela, por notificação. |
| U36, F23 | `I` pergunta "Plano novo" ou "Retificação de *plano ativo*". A retificação usa a Conferência em modo **antes e depois**: linhas já marcadas, e nada vale até confirmar a tela. |
| F10 | Separar e juntar assuntos existe só na Conferência. |
| F16 | "Antes de enviar" é passo fixo só na primeira importação. Depois, há o link "Ver o que será enviado". Explicar e perguntar também têm o link. |
| X30 | "Copiar pedido" e "Colar resposta" ficam em Antes de enviar, Agente indisponível e na Fila. Só para edital, retificação e equivalências. |
| U37 | A Fila (`G`, ou clique no estado no rodapé) lista os trabalhos, com cancelar, tentar de novo, usar o outro agente, ver pedido, ver e colar resposta. Sem pausar nem reordenar. |
| F14, F15 | Etapa 2: explicar e perguntar correm ao lado de um trabalho de lote. Ao fechar a janela, o interativo é cancelado e o lote atual termina. Nada novo começa. |
| F18 | Botão "Gerar material dos próximos assuntos (n)", até 10, em Trilha e Conteúdo (`M`). Nada é gerado sozinho. |
| U40 | No Leitor, `V` seleciona por linha, `Shift+↑/↓` estende, e `Enter` abre as ações. A seleção fica em uma página. |
| U41 | Marcação guarda o trecho. Em versão nova é religada; sem correspondência, vai para "Sem posição", nunca some. |
| U42 | O PDF mantém suas cores. Um só realce, `#ffd54a` a 40%. |
| U44 | Sem agente, nenhuma tela quebra: a ação abre Agente indisponível, com causa, comando e caminho manual. |

### 1.5 Janela, idioma e acessibilidade

| ID | Decisão |
|---|---|
| U45 | **Larga** a partir de 1000 px lógicos, **média** de 640 a 999, **estreita** abaixo. Mínimo 480 × 480, inicial 1080 × 675. Os limites multiplicam por `textSize / 12`. Se o Hyprland forçar menos, o conteúdo rola. |
| U46, F19 | O QML usa só os papéis de `roles` (seção 8). |
| U47 | Teoria ■, Questões ◆, Revisão ●, Simulado ▲, sempre com nome. Aula usa ■ e "Aula"; correção usa ● e "Correção"; prática usa ● e "Prática". São formas desenhadas, não caracteres. |
| U48 | Sem opacidade em texto. Feito: `textMuted`, riscado, ✓ e nome acessível. |
| U49 | Idioma: "Seguir o sistema" (padrão), "English", "Português (Brasil)". Motivos e erros são guardados como código e parâmetros. Nomes do edital não são traduzidos. As teclas não mudam. |
| U50 | Botões não têm largura fixa. Rótulo cortado tem dica e nome acessível completos. |
| U51 | Fonte monoespaçada do sistema. Corpo = `textSize` (12), secundário = corpo − 1, mínimo 11, título = corpo × 1,6, cronômetro = corpo × 5,5, ou × 3,5 fora da larga. |
| U20 | Até 4 focos, quadradinhos; acima, "2 de 6 focos". Modo livre: "50 min". |
| U52 | No gráfico anual, as setas percorrem os dias, e uma linha mostra data, tempo e questões. Níveis: 0, 1 a 59, 60 a 119, 120 a 209, 210 min ou mais. Dia futuro é só contorno. |
| U53 | Transições de até 120 ms, desligadas com as animações do sistema. Leitor de tela avisado em mudança de estado e a cada 5 min. |

### 1.6 Notificações

| ID | Decisão |
|---|---|
| U54 | **Cronômetro:** fim do foco ("Foco 1 de 2 concluído. Intervalo de 5 min"), fim do intervalo ("Pronto para o foco 2"), focos da tarefa concluídos. Se o foco não começar em 5 min, um único reforço. Sessão pausada há 15 min: um aviso. Som só no fim de foco e de intervalo. |
| U55 | **Estudo**, mesmo com o app fechado. Na hora de início do dia: "Hora de estudar. 8 focos hoje, começando por Português: Crase. 5 revisões." Às 21:00, só sem 15 min feitos: "Ainda dá tempo: 15 min mantêm sua sequência de 12 dias." No máximo 2 por dia. Nada em folga, horas 0, dia concluído, sessão aberta ou véspera. O 1º não sai se você já estudou. Dia de simulado ou discursiva diz isso no texto. Sem cobrança nem "atrasado". |
| U56 | **Datas do edital** (1c): inscrição e pagamento, 3 dias antes e no último dia, às 10:00, só se a data tiver "Lembrar" ligado na Conferência. Vem ligado para datas futuras. |
| U57 | **IA:** edital pronto, escolha o cargo, correção pronta, limite atingido. Só sem foco na janela. |
| U58 | Configurações > Notificações liga cada grupo, o som e os horários. A Rotina ganha "Começo" por dia da semana, com 19:00 preenchido. Clicar só traz a janela. O "Não perturbe" do Omarchy é respeitado. |

### 1.7 Cargo e discursivas

| ID | Decisão |
|---|---|
| U59 | **Escolha do cargo** é passo fixo da importação. Cartão: "Este é o seu cargo?", nome, vagas, escolaridade, remuneração, data da prova e motivo da sugestão. `Enter` confirma; `O` mostra a página; "Escolher outro" abre a lista com campo de texto no topo, que filtra e aceita nome digitado. Sem sugestão, abre direto na lista, e nada vem marcado. |
| U60 | **Discursivas:** tela secundária, `D` em Desempenho. Lista de temas com versões, nota e linhas. `N` tema próprio. "Sugerir temas" (`M`) traz 3 opções. |
| U61 | **Escrever:** nível 3. Enunciado em cima ou à esquerda, texto, linhas estimadas e tempo. Sem corretor ortográfico, como na prova. Salva sozinho. `Ctrl+Space` pausa, `Ctrl+Enter` conclui e envia para correção, `Esc` volta com rascunho. |
| U62 | **Correção:** nota estimada e conta aberta, aspectos com pontos, erros marcados no texto, a conferir, melhorias. `Del` recusa um erro, `N` escreve nova versão. Sem agente, o texto fica salvo e vale "Copiar pedido". |
| U63 | Na lista de Hoje, discursiva usa a forma ▬, com a cor `kindMock` e o nome. Sem tema escolhido, `Space` abre a escolha antes de iniciar. |
| U64 | **Sem plano (22/12/2026):** o passo 3 das boas-vindas tem "Pular por agora". O app abre normalmente; Hoje, Trilha, Edital, Desempenho e Caderno mostram "Ainda não há um plano", com Importar o edital (`Enter`), Escrever o plano (volta ao passo 3) e Ler os materiais (`6`). As teclas próprias dessas telas ficam desligadas. No pé do menu, "Sem plano ainda · Importar o edital". |
| U65 | **Carregamento com estimativa:** tarefa demorada mostra barra, tempo gasto e "faltam cerca de X". Leitura e ligação de materiais estimam pelo ritmo; as tarefas do Claude (importação, correção, temas, caderno, ordem) pela média das últimas vezes de cada tipo (`app_state` `took:<tipo>`), com um palpite até a primeira. Passou do esperado: "demorando mais que o normal". A barra para em 95% até terminar. |
| U66 | **Edital da prova (22/12/2026):** o formulário do plano pergunta "Edital: Ainda não saiu: estudo pelo anterior / Já saiu, o da minha prova", com uma linha que explica o efeito (simulados a cada 15 dias e sem data, ou semanais com reta final). A data da prova só aparece com "Já saiu"; sem ela, o plano não guarda data. Importar um edital antigo diz que o conteúdo dele é a base e o plano começa como pré-edital. Plano pré-edital mostra "Saiu o edital?" no pé do menu: o painel oferece importar o novo por cima (atualização, vendo cada mudança) ou só marcar que saiu, que abre a configuração do plano com a data em foco. |
| U67 | **Sem horário de início (22/12/2026, a pedido do usuário):** a Rotina tem só horas e tipo de cada dia; o passo 2 pergunta "Quanto você estuda em cada dia?". O lembrete "Hora de estudar" saiu. Fica só o da noite (U55), que agora avisa sempre que o dia não teve estudo: com sequência, "Ainda dá tempo: 15 min mantêm sua sequência de N dias"; sem ela, ou em dia leve, "Você ainda não estudou hoje. N focos hoje. Primeiro: …". Substitui a parte de U55 e U58 sobre o horário de começo. |

### 1.8 Fora da primeira versão

Relevância por assunto; juntar ou separar assuntos com histórico; reordenar Hoje à mão; tipo do dia por data; pausar e reordenar a Fila; retenção do FSRS, virada do dia, domínios aceitos e reserva de limite como configurações (são constantes). Backup com os arquivos fica para a etapa 2; o do banco, com restauração, existe desde a 1a. Foto de discursiva manuscrita não entra. Outros agentes e widget da barra são da etapa 3 e não têm tela definida.

## 2. Mapa de telas

Profundidade máxima de 3 níveis: **principal, secundária, leitor ou prática**. Um painel por vez; confirmação substitui o painel. Cada tela lembra cursor, rolagem e filtro enquanto o app está aberto.

### 2.1 Por etapa

| Etapa | O que passa a existir |
|---|---|
| **1a** | Boas-vindas, Hoje, Trilha, Edital, Desempenho (horas e sequência), Assunto, Configurar plano (Geral e Disciplinas), Configurações, Falha no banco |
| **1b** | Desempenho completo, Simulado, trilhas de base em Edital, Configurar plano > Provas, tipo de dia "simulado" |
| **1c** | Importar, Escolha do cargo, Conferência, Fila da IA, agentes em Configurações |
| **1d** | Discursivas, Escrever, Correção |
| **2** | Conteúdo, Leitor, Prática; material, fontes, cartões e erros em Assunto |
| **3** | Comparação |

### 2.2 Telas

| Tela | Etapa | Nível | Entra por | Sai por | Ação principal |
|---|---|---|---|---|---|
| Boas-vindas | 1a | Cheia | Banco sem plano | Ao criar o plano; `Q` mantém o rascunho | Criar plano |
| **1 Hoje** | 1a | Principal | `1`, início | Outra aba | Iniciar ou pausar |
| **2 Trilha** | 1a | Principal | `2` | Outra aba, `Esc` | Ver a volta e fixar vezes |
| **3 Edital** | 1a | Principal | `3` | Outra aba, `Esc` | Abrir assunto |
| **4 Desempenho** | 1a, 1b | Principal | `4` | Outra aba, `Esc` | Abrir assunto fraco |
| **5 Conteúdo** | 2 | Principal | `5` | Outra aba, `Esc` | Abrir material |
| Assunto | 1a, 2 | Secundária | `Enter` em Edital e Desempenho; botão no detalhe da tarefa e em Conteúdo | `Esc` à origem | Ajustar domínio; na 2, ler |
| Configurar plano | 1a, 1b | Secundária | `C` em Edital; botão em Planos e nos estados de data | `Esc` à origem | Salvar |
| Configurações | 1a | Secundária | `,` | `Esc` à origem | Ajustar rotina |
| Simulado | 1b | Secundária | `S` em Desempenho; `Enter` na tarefa | `Esc`, com rascunho | Lançar resultado |
| Importar | 1c | Secundária | `I`; Planos; Boas-vindas | `Esc` volta um passo | Enviar ao agente |
| Conferência | 1c | Secundária | Faixa; `I` com rascunho | `Esc`, com rascunho | Criar plano ou aplicar retificação |
| Discursivas | 1d | Secundária | `D` em Desempenho | `Esc` | Escolher ou criar tema |
| Escrever e Correção | 1d | Nível 3 | `Enter` em Discursivas; `Space` na tarefa de Hoje | `Esc`, com rascunho | Enviar para correção |
| Comparação | 3 | Secundária | Planos > Comparar | `Esc` | Ativar o outro plano |
| Leitor | 2 | Nível 3 | `L` em tarefa ou assunto; `Enter` em Materiais ou em uma fonte | `Esc` à origem | Ler |
| Prática | 2 | Nível 3 | `Space` na tarefa; botão em Conteúdo | `Esc`; respostas já salvas | Revelar ou abrir questão |
| Falha no banco | 1a | Cheia | Banco não abre ou migração falha | Restaurar ou `Q` | Restaurar backup |

**Configurações**, por seção: Idioma, Rotina, Pomodoro, Notificações, Reta final, Backup (1a); Simulados, Trilhas de base (1b); Agentes, com versão, login, modelo por tarefa e área preferida (1c).

### 2.3 Painéis e avisos

| Elemento | Etapa | Entra por | `Enter` |
|---|---|---|---|
| Registrar | 1a | `Enter` em Hoje; `R`; edição de sessão | Salvar |
| Detalhe da tarefa | 1a | `D` em Hoje; `Enter` em Trilha | Iniciar, se for de hoje |
| Trocar tarefa | 1a | `T` | Usar a selecionada |
| Horas do dia | 1a | `H` em Hoje ou num dia da Trilha | Aplicar |
| Planos | 1a | `P`, clique no plano | Ativar |
| Novo ou editar item, disciplina ou assunto | 1a | `N`, `Shift+N`, `E` | Salvar |
| Colar edital | 1a | `Ctrl+V` em Edital | Nova linha; `Ctrl+Enter` aplica |
| Confirmar | 1a | Excluir plano, restaurar backup | Foco inicial em Cancelar |
| Atalhos | 1a | `?`, `F1` | Fechar |
| Fila da IA | 1c | `G` | Ver o trabalho |
| Antes de enviar | 1c | Primeira importação; link nos demais | Enviar, ou fechar se for só consulta |
| Agente indisponível | 1c | Ação de IA sem CLI, login ou versão aceita | Verificar de novo |
| Ações do trecho (popover) | 2 | `Enter` na seleção; soltar o mouse | Destacar |
| Lateral do Leitor | 2 | `M`, ou ação do trecho | Ir ao trecho |
| Anotar erro | 2 | `N` em Erros; após o registro | Salvar |

`Esc` fecha todos. **Faixa**, uma por vez, com botão de ação e Fechar: volta de ausência; sessão encerrada na virada; edital pronto; escolha o cargo; cobertura caiu 5 pontos ou mais (só em Trilha e com data); backup falhou. **Aviso de desfazer:** 6 s, no pé da tela. **Portal do sistema:** escolher PDF, anexar fonte, exportar PDF marcado, restaurar backup.

### 2.4 Estados

**Carregando** aparece só após 300 ms, como texto. **Erro** diz a causa e oferece uma ação. **Vazio** nunca é área em branco.

| Tela | Estado | O que mostra |
|---|---|---|
| Hoje | Pronto, em andamento, pausado, intervalo | Cartão conforme 5.2 |
| Hoje | Reaberto com sessão | Cartão "Pausado, 12 min feitos": `Space` continua, `Enter` registra, botão Descartar |
| Hoje | Dia concluído | Total, acertos, sequência, "Próxima vez: Português". `Space`: Estudar mais |
| Hoje | Folga | "Folga planejada. Não quebra a sequência." Estudar mais |
| Hoje | Dia leve sem revisão | "Nada para revisar hoje. Não quebra a sequência." Estudar mais |
| Hoje | Voltou após faltar | Faixa: "Você ficou 3 dias sem estudar. O ciclo continua de onde parou. Há 4 revisões vencidas." |
| Hoje | Início no futuro | "O plano começa em 5 de janeiro." Começar hoje |
| Hoje | Plano sem assuntos | Abrir Edital |
| Hoje | Véspera e dia da prova | "Véspera: só revisões, metade do tempo." / "Boa prova." |
| Hoje | Prova passou | Definir nova data, ou Continuar sem data |
| Trilha | Sem data, com data, volta nova | Seção 4 |
| Trilha | Vez bloqueada | "Aguarda *pré-requisito*" no assunto. Disciplina toda bloqueada não aparece na fila, e o Edital diz por quê |
| Edital | Vazio | Colar edital ou adicionar disciplina; na 1c, importar |
| Edital | Sem data | Topo: "42% do peso em revisão" |
| Edital | Com data | Topo: "Se cumprir o plano: 81% do peso em revisão até a prova" e filtros Completo, Essencial, Fora |
| Edital | Marcas na linha | Situação; "essencial"; "fora até a prova"; "só discursiva, fora da trilha"; "estudado em *disciplina*"; "aguarda *assunto*"; "estimado" no peso |
| Edital | Busca vazia | "Nada com *termo*." `Esc` limpa |
| Desempenho | Sem dados | "O gráfico começa no seu primeiro dia de estudo." |
| Desempenho | Menos de 10 questões | Quantidade no lugar do percentual |
| Assunto | Não visto, em estudo, em revisão, dominado | Situação e o que falta: "Dominado exige mais 12 questões" |
| Assunto | Em reforço | "3 revisões sem lembrar. Revisões suspensas até concluir 50 min de reforço." |
| Simulado | Cedo demais | "Entra na trilha quando 20% do peso estiver em revisão." Lançar avulso continua possível |
| Importar | PDF com senha, sem texto ou acima do limite | Causa; Escolher outro, Colar texto ou Criar à mão |
| Importar | Lendo | "Lendo o edital, 1 min 20 s." Cancelar. Pode sair da tela |
| Importar | Identificando | "Identificando o concurso e os cargos" |
| Importar | Confirmar cargo | "Este é o seu cargo?" e Escolher outro (U59) |
| Importar | Cargo digitado não encontrado | "Não achei *termo* neste edital." Volta à lista |
| Discursivas | Vazio | Sugerir temas ou Criar tema. Sem discursiva no edital: "Seu edital não tem discursiva. Você pode treinar mesmo assim." |
| Correção | Enviada, pronta, falhou | "Corrigindo"; nota estimada; causa e Tentar de novo, com o texto salvo |
| Importar | Limite, erro, resposta inválida | "Retoma às 15:45, com o app aberto", ou causa e Tentar de novo |
| Importar | Modo manual | "Aguardando sua resposta." Colar resposta |
| Importar | Prova já passada | Aviso; o plano fica sem data |
| Conferência | Com e sem pendências | "3 pendências" ou "Pronto para criar" |
| Configurações | Agente | Não instalado, sem login, login por chave (bloqueado) ou versão antiga, com o comando |
| Configurações | Restaurar | Desligado com sessão ou agente ativo, com o motivo |
| Falha no banco | Arquivo danificado | Restaurar backup |
| Falha no banco | Versão mais nova que o app | "Atualize o app." Sem restaurar |
| Conteúdo | Lista vazia | Gerar ou anexar; criar cartão; anotar erro |
| Assunto, Conteúdo, Fila | Precisa de fonte | "Este assunto exige fonte oficial." Buscar fonte ou Anexar. Não bloqueia a trilha |
| Leitor | Na fila, gerando, falhou | Estado e fontes para abrir |
| Leitor | Sem Qt PDF, ou sem Typst | Abrir fora; ou texto simples, sem marcações, com o comando de instalação |
| Prática | Nada para hoje | Data da próxima |

### 2.5 Larguras

| | Larga | Média | Estreita |
|---|---|---|---|
| Topo | Abas com nome, sessão, plano e data | Sem a marca; plano curto; sessão só com tempo | Números e nome da aba ativa; tempo da sessão |
| Hoje | Lista e coluna direita de 345 | Cartão compacto no topo, lista, volta em uma linha | Igual; tipo acima do título |
| Trilha | Fila e coluna de dias de 345 | Fila **ou** dias; `←/→` alterna | Igual à média |
| Edital, Conferência, Configurar plano | Lista e detalhe | Um por vez; `Enter` abre, `Esc` volta | Igual à média |
| Desempenho | 3 colunas, 12 meses | 1 coluna, 6 meses | 1 coluna, 3 meses |
| Leitor | Página e lateral de 320 | Lateral cobre a página | Igual à média |
| Painéis | 520 | 520 | Janela menos 32 |
| Rodapé | 5 teclas e `?` | 3 e `?` | Ação principal e `?` |

Com altura abaixo de 560, somem o rodapé e, em Hoje, tudo na coluna direita exceto o cartão.

## 3. Tela Hoje

Mantém a linha do protótipo: lista à esquerda, coluna de 345 à direita, sem caixas na lista.

**Cabeçalho.** Data por extenso. Abaixo: "8 focos planejados, 4 concluídos. Término previsto às 22h05."

**Lista.** Ordem: fixadas, simulado, aula de base, prática, bloco de revisões, vezes do ciclo. Cada linha tem marca de feito, forma e tipo, assunto, "Disciplina. Motivo" e quadradinhos. No bloco de revisões, os quadradinhos ficam no cabeçalho; bloco concluído recolhe para uma linha.

**Coluna direita**, de cima para baixo, separada por linhas:
1. **Cartão do cronômetro**, como no protótipo.
2. **Volta:** "Volta 4" em negrito e "16 de 31 focos" à direita. Abaixo, a **régua da volta**, com 8 px de altura. Abaixo, "Depois de hoje: Português, RLM, Economia".
3. **Esta semana:** barras como no protótipo, com 60 px de altura, e "8h03 de 18h45" de foco.
4. **Sequência e próximo simulado.** Com data de prova, o topo mostra "prova em 95 dias", e a fase quando não for normal: "reta final", "última semana".

**Régua da volta.** Um segmento por vez, na ordem da fila, com largura proporcional aos focos e 2 px de intervalo. Feita: cheia em `accent`. Em andamento: cheia até o foco atual, com contorno `accent`. Hoje, por fazer: contorno `accent`. Depois: contorno `control`. Pulada: contorno `control` com traço diagonal. Nome acessível: "Volta 4, 16 de 31 focos concluídos". Não mostra disciplina por cor. Clique abre a Trilha. Só conta o foco de vezes concluídas; revisão, aula, prática e simulado não entram.

### Dados para o protótipo (ilustrativos)

Quarta, 23 de dezembro. Dia normal, 4h30, 8 focos.

| Estado | Tipo | Assunto | Disciplina. Motivo | Focos |
|---|---|---|---|---|
| ✓ | ● Revisões | 4 assuntos | Crase, Testes de software, Juros simples, Atos administrativos | 2 |
| ✓ | ◆ Questões | Padrões de projeto | Engenharia de Software. Domínio alto: praticar | 2 |
| Em andamento | ■ Teoria | Normalização | Bancos de Dados. Assunto novo, vez da disciplina | 1 de 2 |
| | ■ Teoria | Gestão de riscos | Gestão em TI. Assunto novo, vez da disciplina | 2 |

Cartão: "Foco 1 de 2", 16:42, "Bancos de Dados. Depois: intervalo de 5 min". Sequência de 12 dias. Próximo simulado: sáb, 26. Rodapé: `D` Detalhe, `R` Registrar, `A` Adiar, `T` Trocar, `X` Pular, `?` Atalhos.

## 4. Tela Trilha

As sete colunas de dias do protótipo saem. O centro passa a ser a volta e a fila; os dias ficam na coluna direita, como previsão.

### 4.1 Sem data de prova

```text
Volta 4                                           ■ Teoria  ◆ Questões  ● Revisão  ▲ Simulado
16 de 31 focos. Deve terminar por volta de ter, 29 (previsão).
[■■][■][■][■][■■][■■][■][■][■][■][■][■■][▪□][□□]|[□][□][□][□□][□][□][□][□][□][□]

Fila                                                      Próximos dias          previsão
> 12 vezes feitas                                         Hoje  23   normal   4 de 8 focos
 HOJE                                                     Qui   24   normal   8 focos
 13  Bancos de Dados     ■ Normalização        em andam.     ● 5 revisões
 14  Gestão em TI        ■ Gestão de riscos    □□            Português, RLM, Economia, Infra
 EM SEGUIDA                                               Sex   25   folga
 15  Português           ■ Regência verbal     □   qui    Sáb   26   simulado 9 focos
 16  RLM                 ■ Tabela-verdade      □   qui       ▲ Simulado, 60 questões
 17  Economia            ◆ Inflação            □   qui    Dom   27   leve     4 focos
 18  Infraestrutura      ■ TLS                 □□  qui       ● só revisões
 19  Ciência de Dados    ■ Regressão linear    □   seg    Seg   28   normal   8 focos
 ...                                                      Ter   29   fim da volta 4
 24  Economia            ◆ Política monetária  □   ter    [Gerar material dos próximos assuntos (7)]  etapa 2
```

**Cabeçalho.** "Volta 4" no tamanho de título. Subtítulo com focos e término previsto. À direita, a legenda das formas. Se a volta foi refeita, o subtítulo diz por quê: "Montada hoje porque a nota de RLM mudou".

**Régua.** A mesma de Hoje, com 14 px de altura e a largura toda. O cursor da fila realça o segmento correspondente com contorno de 2 px em `text`, e o mouse sobre um segmento mostra a disciplina.

**Fila (coluna principal).** Uma linha de 44 px por vez: número, disciplina em `text`, forma e assunto previsto em `textMuted`, quadradinhos e dia previsto.
- Grupos: **feitas**, recolhidas em uma linha que `Enter` expande; **Hoje**; **Em seguida**.
- A disciplina e a ordem são firmes; assunto e dia são previsão e usam `textMuted`.
- Marcas em texto: "fixada qui, 24", com alfinete; "aguarda Razão e proporção".
- Quando restam menos de 9 focos e a volta seguinte já existe, ela vem depois de um divisor "Volta 5".
- Revisões, aulas, prática e simulado não estão na fila: aparecem nos dias.

**Próximos dias (coluna direita, 345).** Lista contínua de 4 semanas, com "previsão" no título.
- Cada dia: nome e data, tipo se não for normal, e focos. Dia alterado com `H` leva "ajustado".
- Do dia seguinte ao 6º: revisões previstas, aula, simulado e disciplinas.
- **Do 7º em diante:** só tipo, focos, simulado e fixadas. A ordem das disciplinas por data é incerta demais para mostrar.
- `Enter` expande o dia com as tarefas. Rolar para cima mostra os dias passados: ✓ feito, "não feita", minutos reais.
- Dia cheio por fixadas: "10 de 8 focos".

**Teclas.** `↑/↓` percorrem a coluna. `←/→` passam entre fila e dias. `Enter` abre o detalhe da vez, ou expande o dia. `Shift+←/→` fixa a vez um dia antes ou depois. `F` fixa ou solta. `H` muda as horas do dia. `Home` volta a hoje. `M` gera material (etapa 2).

Fixar uma vez não muda seu número na fila: só reserva aquele dia. Feita a tarefa, ela consome a vez da disciplina.

### 4.2 Com data de prova

A mesma tela, com uma seção entre a régua e a fila, sem cartão:

```text
Prova em 95 dias, dom, 28 de março                         Reta final a partir de 7 de março
Cabem 232 de 456 focos. 28 completos · 66 essenciais · 0 fora                  [Ver no Edital]
Se cumprir o plano: 81% do peso em revisão até a prova
```

- "Cabem" é a **capacidade**; o total é o necessário para ver tudo completo. Se tudo cabe: "Cabe tudo. 94 assuntos completos."
- As três quantidades são botões: abrem o Edital filtrado.
- **Essencial:** 25 min de teoria e 25 de questões. A vez traz "essencial" ao lado do assunto. Completo não leva marca.
- **Fora:** não está na fila. A lista fica só no Edital, marcada "fora até a prova".
- O tom é neutro, em `text` e `textMuted`. Faltar espaço é resultado do prazo, não erro.
- Na reta final, a primeira linha vira "Reta final. Sem assuntos novos." Nos últimos 7 dias: "Última semana. Só revisão, questões e simulado." Cada fase começa uma nova volta.
- A faixa de cobertura só aparece se a previsão cair 5 pontos ou mais desde a última dispensada.

Definir, mudar ou tirar a data é em Configurar plano. Antes de salvar: a mesma conta, "Começa uma nova volta a partir de amanhã. Seu progresso não muda." Depois: "Nova volta montada. Ctrl+Z desfaz."

### 4.3 Largura média e estreita

Cabeçalho e régua no topo, com a seção da prova em duas linhas. Abaixo, "Fila" e "Dias" como duas palavras alternadas por `←/→`, uma visível por vez. Na estreita, o assunto vai para a linha de baixo da disciplina.

### 4.4 Dados para o protótipo

24 vezes, 31 focos. Número entre parênteses: focos da vez.

1 Português (2), 2 RLM (1), 3 Economia (1), 4 Direito (1), 5 Infraestrutura (2), 6 Ciência de Dados (2), 7 Segurança (1), 8 Português (1), 9 RLM (1), 10 Economia (1), 11 Direito (1), 12 Engenharia de Software (2), **13 Bancos de Dados (2)**, 14 Gestão em TI (2), 15 Português (1), 16 RLM (1), 17 Economia (1), 18 Infraestrutura (2), 19 Ciência de Dados (1), 20 Segurança (1), 21 Direito (1), 22 Português (1), 23 RLM (1), 24 Economia (1).

Feitas: 1 a 12, 16 focos. Hoje: 13 e 14, além da 12, já feita. Qui, 24: 15 a 18. Sex: folga. Sáb: simulado e correção. Dom: revisões. Seg, 28: 19 a 22. Ter, 29: 23 e 24, fim da volta. São dados de exemplo, não saída do algoritmo.

## 5. Fluxos

### 5.1 Primeira execução (1a)
1. **Idioma**, com o do sistema marcado. `Ctrl+Enter` avança em todos os passos, e `Esc` volta um.
2. **Rotina:** horas, começo e tipo de cada dia, com os padrões preenchidos e a conversão em focos.
3. **Plano:** nome, formato das questões (obrigatório), início (hoje) e prova, opcional e vazia: "Pode ficar em branco. O ciclo funciona sem data."
4. **Edital:** Colar edital ou Adicionar disciplina. Na 1c, Importar PDF vem primeiro.
5. **Domínio** por disciplina, com `+` e `-`: 0 nunca vi, 1 já ouvi, 2 sei pouco, 3 sei o básico, 4 sei bem, 5 domino. Começa em 0.
6. O app monta a Volta 1 e abre Hoje, com a faixa "Space inicia. ? mostra os atalhos."

Bastam 1 disciplina e 1 assunto. Fechar no meio retoma no mesmo passo.

### 5.2 Estudar uma tarefa

| Estado do cartão | Mostra | `Space` | `Enter` |
|---|---|---|---|
| Pronto | Tarefa do cursor, duração | Inicia | Detalhe |
| Foco | Tempo restante, "Foco 1 de 2" | Pausa | Registrar |
| Pausado | Tempo parado, "Pausado" | Continua | Registrar |
| Intervalo | Tempo do intervalo | Pula e inicia o foco | Registrar |
| Aguardando | "Pronto para o foco 2" | Inicia o foco | Registrar |
| Focos feitos | "Focos concluídos" | Mais um foco | Registrar |
| Livre | Tempo crescente | Pausa | Registrar |

1. O cursor já está na próxima tarefa. `Space` inicia. `L` abre o material (2).
2. No fim do foco, o sistema notifica. Clicar na notificação só traz a janela.
3. `Enter` abre **Registrar**, e o tempo para. `Esc` volta ao estado anterior.
4. O painel mostra só o que vale para o tipo:

| Tipo | Campos | Foco inicial |
|---|---|---|
| Teoria | Teoria concluída, tempo; questões opcionais recolhidas | Botão Salvar |
| Aula | Aula concluída, tempo | Botão Salvar |
| Questões | Acertos, erros, brancos, recordação se couber, tempo | Acertos |
| Revisão | Recordação, questões opcionais, tempo | Recordação |
| Correção, prática | Tempo | Botão Salvar |

5. `1` errei, `2` difícil, `3` bom, `4` fácil. `Enter` salva de qualquer campo. Sem recordação exigida, o foco vai até ela, com mensagem. Há "Descartar este tempo", que pode ser desfeito.
6. O aviso confirma: "Registrado. Próxima revisão em 4 dias. Ctrl+Z desfaz." O cursor vai à próxima tarefa, e a régua avança.

Caminho curto da teoria: `Space`, estudar, `Enter`, `Enter`. Da revisão: `Enter`, `3`, `Enter`, e a próxima já começa.

### 5.3 Registrar sem cronômetro
`R` em Hoje usa a tarefa do cursor; em Assunto, o assunto aberto. Informe minutos e resultados. Se o assunto for outro, a tarefa continua pendente, e o estudo consome a próxima vez daquela disciplina.

### 5.4 Criar o plano à mão (1a)
1. `P`, Novo plano: nome e formato das questões. O Edital abre vazio.
2. `Ctrl+V` abre Colar edital:
   ```
   # Português
   Crase
   Concordância verbal
   # Engenharia de Software
   Padrões de projeto
   ```
3. Prévia: "2 disciplinas, 3 itens, 1 já no catálogo". Perguntas de nome repetido aparecem na linha. `Ctrl+Enter` aplica.
4. `N` novo item, `Shift+N` nova disciplina, `E` edita nome, tamanho e "Depende de", `Del` remove.
5. `C` abre Configurar plano: início, prova, questões por disciplina. Em branco, pesos iguais, com "estimado".
6. `+` e `-` ajustam o domínio. Ao sair, o app monta a volta.

Remover um item não apaga o assunto nem o histórico.

### 5.5 Importar e conferir o edital (1c)
1. `I`: Plano novo ou Retificação. PDF pelo portal, ou Colar texto.
2. O app extrai o texto e aponta problemas do arquivo. Na primeira vez, "Antes de enviar" mostra agentes, texto e tamanho.
3. O Claude identifica o concurso e os cargos. O app pergunta: **"Este é o seu cargo?"** Confirme, escolha outro ou digite.
4. A leitura das provas e do conteúdo desse cargo segue em segundo plano.
5. Na **Conferência**, à esquerda, dados e disciplinas com itens; à direita, trecho e página calculada pelo app. `O` mostra a imagem da página.
6. `U` pula entre pendências. Em dúvida, `Enter` aceita o assunto selecionado ou "Criar novo". Não localizado: corrigir, aceitar à mão ou excluir. Trecho não atribuído: criar item ou ignorar.
7. `S` separa um assunto, e `J` junta com o de baixo. `+` e `-` marcam o domínio.
8. `Ctrl+Enter` mostra o resumo e, com data, a conta de capacidade. `Enter` cria e ativa. Com sessão aberta, cria sem ativar.

**Retificação:** linhas com antes, depois, trecho e página, já marcadas. `Del` desmarca. `Ctrl+Enter` aplica tudo de uma vez.

### 5.6 Simulado (1b)
1. `Enter` na tarefa abre Simulado: assuntos por disciplina e quantidade. `Ctrl+C` copia a lista para montar no TEC.
2. `Space` em Hoje inicia no modo livre. `Enter` para o tempo e abre o lançamento.
3. Por disciplina: acertos, erros, brancos e, se quiser, até 3 assuntos errados. Soma diferente da prevista só avisa.
4. Parcial: percentual dos pontos. Inteiro: nota por prova e mínimos.
5. `Ctrl+Enter` salva e libera a correção. Os pesos mudam na próxima volta.

Feito por fora: `S` em Desempenho. Sair antes de salvar guarda o rascunho.

### 5.6A Discursiva (1d)
1. Na tarefa de Hoje, `Space`. Escolha um tema da lista, peça 3 sugestões ou crie o seu.
2. Escreva no app, ou no papel com o tempo correndo, e digite depois.
3. `Ctrl+Enter` conclui a sessão e envia. A correção corre em segundo plano.
4. Veja nota estimada, aspectos e erros. Recuse o que discordar.
5. `N` abre a versão 2 do mesmo tema, com as melhorias ao lado.

### 5.7 Voltar depois de faltar
1. O app marca como "não feitas" as tarefas passadas e solta as fixadas vencidas.
2. Hoje recebe a lista normal, começando pelas revisões dentro do teto, e a **mesma fila** de onde parou.
3. A faixa explica: "O ciclo continua de onde parou." Surge a partir de 1 dia planejado sem estudo.
4. `H` reduz o dia, se quiser recomeçar leve.

Não há pergunta, cobrança nem recuperação de horas. Com data, a conta de capacidade é refeita na próxima volta.

### 5.8 Ler e marcar (2)
1. `L` abre na última página lida. Ler não inicia o tempo; `Space` inicia a tarefa de origem.
2. Selecione com o mouse ou `V`. Ações: `D` destacar, `A` anotar, `E` explicar, `P` perguntar, `F` flashcard, `R` relatar erro no trecho.
3. Anotar e Perguntar usam a lateral; `Ctrl+Enter` salva ou envia. Explicar responde ali e guarda a resposta como anotação, com "não verificado" quando não houver fonte.
4. `M` lista as marcações: `Enter` vai ao trecho, `Del` remove. Também exporta a cópia marcada.
5. `Shift+O` abre no leitor do sistema, onde o app não vê marcações.

### 5.9 Questão errada (2)
1. Registrar **questões, revisão ou simulado** com erros oferece "Salvar e anexar erros" (`Ctrl+Enter`). `Enter` só salva. No Simulado, onde `Ctrl+Enter` já salva, a oferta vem depois, no aviso. Na tela Assunto, "Anexar erro" vale a qualquer momento.
2. **Anexar erros:** caixa de colar, como a do edital; `#` começa cada questão. Linhas `Resposta:`, `Marquei:`, `Motivo:` e `Raciocínio:` são reconhecidas, e todas são opcionais. A prévia diz "3 questões". Depois, uma por vez, dá para completar esses campos: "2 de 3". Sair com `Esc` mantém o que já foi salvo.
   O assunto vem preenchido. No simulado, escolhe-se entre os assuntos da disciplina.
3. No dia, a tarefa "Cartões e erros" abre a **Prática**. Cartões: `Enter` revela, `1` a `4` avaliam. Erros: `O` abre o link ou copia o código, `1` errei, `3` acertei.
4. Após 3 acertos seguidos, a questão sai e fica no filtro Resolvidas.

### 5.10 Revisão guiada (2)
`Enter` na revisão abre a tela do assunto em três passos, pulando os que não existem: Flashcards, Seus erros, Resumo. Em "Seus erros", aparece a questão; `Enter` revela resposta e raciocínio; `1` errei, `3` acertei. `M` abre o material. O cronômetro corre durante todos. `Ctrl+Enter` vai ao registro de sempre. Sem nenhum dos três, vale o comportamento atual: só cronômetro e registro.

## 6. Diagrama de navegação

`Esc` volta à origem. As abas alcançam umas às outras pelos números; as setas entre elas são um resumo. Sintaxe revisada à mão, ainda não renderizada.

```mermaid
flowchart TD
    Inicio(["Abrir o app"]) --> Banco{"Banco abre?"}
    Banco -->|"não"| Falha["Falha no banco"]
    Falha -->|"restaurar"| Inicio
    Banco -->|"sim"| TemPlano{"Há plano?"}
    TemPlano -->|"não"| BoasVindas["Boas-vindas"]
    TemPlano -->|"sim"| Hoje
    BoasVindas -->|"criar plano"| Hoje

    subgraph Abas["Telas principais"]
        Hoje["1 Hoje"]
        Trilha["2 Trilha"]
        Edital["3 Edital"]
        Desempenho["4 Desempenho"]
        Conteudo["5 Conteúdo, etapa 2"]
        Hoje <--> Trilha
        Trilha <--> Edital
        Edital <--> Desempenho
        Desempenho <--> Conteudo
    end

    Hoje -->|"D"| Detalhe["Painel: detalhe da tarefa"]
    Trilha -->|"Enter"| Detalhe
    Hoje -->|"Enter ou R"| Registrar["Painel: registrar"]
    Registrar -->|"salvar"| Hoje
    Registrar -->|"anotar erros, etapa 2"| Erro["Painel: anotar erro"]
    Hoje -->|"T"| Trocar["Painel: trocar tarefa"]
    Hoje -->|"H"| Horas["Painel: horas do dia"]
    Trilha -->|"H"| Horas
    Trilha -->|"completos, essenciais, fora"| Edital

    Detalhe --> Assunto["Assunto"]
    Edital -->|"Enter"| Assunto
    Desempenho -->|"Enter"| Assunto
    Conteudo --> Assunto
    Edital -->|"C"| Configurar["Configurar plano"]
    Edital -->|"Ctrl+V"| Colar["Painel: colar edital"]
    Desempenho -->|"S"| Simulado["Simulado, 1b"]
    Desempenho -->|"D"| Discursivas["Discursivas, 1d"]
    Discursivas -->|"Enter"| Escrever["Escrever e Correção, 1d"]
    Hoje -->|"Space na discursiva"| Escrever
    Hoje -->|"Enter no simulado"| Simulado

    Assunto -->|"L"| Leitor["Leitor, etapa 2"]
    Detalhe -->|"L"| Leitor
    Conteudo -->|"Enter"| Leitor
    Hoje -->|"Space em cartões e erros"| Pratica["Prática, etapa 2"]
    Conteudo --> Pratica

    Geral(("De qualquer tela"))
    Geral -->|"P"| Planos["Painel: planos"]
    Geral -->|"vírgula"| Ajustes["Configurações"]
    Geral -->|"G"| Fila["Painel: fila da IA, 1c"]
    Geral -->|"interrogação"| Atalhos["Painel: atalhos"]
    Geral -->|"I"| Importar["Importar, 1c"]
    Planos -->|"plano novo"| Edital
    Planos --> Configurar
    Planos -->|"comparar"| Comparacao["Comparação, etapa 3"]
    BoasVindas -->|"importar PDF, 1c"| Importar
    Importar -->|"concurso identificado"| Cargo["Escolha do cargo, 1c"]
    Cargo -->|"leitura pronta"| Conferencia["Conferência, 1c"]
    Conferencia -->|"criar ou aplicar"| Hoje
```

## 7. Teclas

### 7.1 Globais

| Tecla | Ação | Etapa | Com painel | Digitando |
|---|---|---|---|---|
| `1` a `5` | Trocar de aba; `6` Materiais, `7` Configurações (22/12/2026) | 1a | Desligada | Dígito |
| `Space` | Iniciar, pausar, continuar | 1a | Controle focado | Espaço |
| `Esc` | Voltar um nível | 1a | Fecha | Painel: fecha. Tela: desfaz a edição |
| `P` | Planos | 1a | Desligada | Letra |
| `,` | Configurações | 1a | Desligada | Vírgula |
| `I` | Importar PDF | 1c | Desligada | Letra |
| `G` | Fila da IA | 1c | Desligada | Letra |
| `Ctrl+Z`, `Ctrl+Shift+Z` | Desfazer, refazer | 1a | Desligada | Do campo |
| `Ctrl+Enter` | Salvar ou avançar o formulário | 1a | Confirma | Funciona |
| `?`, `F1` | Atalhos | 1a | Desligada | Só `F1`, fora de painel |
| `Q`, `Ctrl+Q` | Pausar, salvar e fechar | 1a | Só `Ctrl+Q` | Só `Ctrl+Q` |
| `Tab`, `Shift+Tab` | Próximo controle ou região | 1a | Presa no painel | Funciona |

### 7.2 Por tela

| Tela | Teclas |
|---|---|
| Hoje | `↑/↓` · `Enter` registrar, ou detalhe sem sessão, ou editar se feita · `D` detalhe · `R` registrar sem cronômetro · `A` adiar · `T` trocar · `X` pular · `F` soltar fixada · `H` horas · `Ctrl+R` replanejar hoje · `L` ler (2) |
| Trilha | `↑/↓` · `←/→` fila ou dias · `Enter` detalhe ou expandir · `Shift+←/→` fixar um dia antes ou depois · `F` fixar ou soltar · `H` horas do dia · `Home` hoje · `M` gerar material (2) |
| Edital | `↑/↓` · `←/→` recolher, expandir · `Enter` abrir · `+` `-` domínio · `N` item · `Shift+N` disciplina · `E` editar · `Del` remover · `Ctrl+V` colar edital · `C` configurar plano · `B` trilhas de base (1b) · `/` buscar |
| Trilhas de base | `Enter` abrir aula · `N` aula · `Shift+N` trilha · `E` `Del` · `Shift+↑/↓` ordem das aulas · `B` voltar |
| Desempenho | `Tab` entre seções · setas · `Enter` abrir · `S` lançar simulado (1b) · `D` discursivas (1d) |
| Discursivas | `↑/↓` · `Enter` abrir · `N` tema próprio · `M` sugerir temas · `E` `Del` |
| Materiais | `Space` ler, pausar, continuar · `E` mudar a pasta · `↑/↓` `Enter` assuntos para ver |
| Sem plano | `Enter` importar o edital · `6` materiais (as telas do plano mostram como criá-lo) |
| Escrever | `Ctrl+Space` pausar · `Ctrl+Enter` concluir e enviar · `Esc` voltar |
| Correção | `↑/↓` entre erros · `Del` recusar erro · `N` nova versão · `Esc` |
| Conteúdo | `←/→` lista · `↑/↓` · `Enter` abrir · `N` `E` `Del` · `M` gerar material · `/` buscar |
| Assunto | `+` `-` domínio · `E` editar · `R` registrar · `Enter` editar sessão · `L` ler, `O` anexar fonte (2) |
| Simulado | `Tab` · `Ctrl+C` copiar assuntos · `Ctrl+Enter` salvar |
| Conferência | `↑/↓` · `U` próxima pendência · `Enter` aceitar ou editar · `E` `Del` · `S` separar · `J` juntar · `O` ver página · `+` `-` · `Ctrl+Enter` concluir |
| Leitor | `↑/↓` `PgUp/PgDn` `Home` `End` · `Ctrl+F` buscar · `V` selecionar · `M` marcações · `Ctrl++` `Ctrl+-` `Ctrl+0` zoom · `Shift+O` abrir fora |
| Prática | `Enter` revelar · `1` a `4` avaliar cartão · `O` abrir questão · `1` errei, `3` acertei · `Esc` sair |
| Registrar | `Tab` · dígitos no campo · `1` a `4` e `←/→` em recordação · `Enter` salvar · `Ctrl+Enter` salvar e anotar erros (2) |

Toda ação também existe como botão ou item clicável, que mostra a tecla. Combinações com Super não são usadas.

## 8. Papéis de cor

### 8.1 Regra

1. `contraste(a, b)`: luminância relativa da WCAG 2.
2. `misturar(a, b, t)`: canal a canal, em sRGB de 8 bits, com arredondamento.
3. `garantir(cor, meta)`: mistura a cor com preto ou branco, o que contrastar mais com o **pior** dos quatro fundos (`background`, `surface`, `card`, `current`), em passos de 2%, até cumprir a meta nos quatro. Cor que já passa fica intacta.
4. `distancia(a, b)`: euclidiana em OKLab.
5. A classe `Roles` calcula uma vez por troca de tema e é exposta ao QML como `roles`. `Theme` segue o guia.
6. Sem `muted` ou cor de tipo no tema, usa-se `foreground`; sem `dark_background`, `misturar(background, preto, 0,20)`.

| Papel | Definição | Meta | Uso |
|---|---|---|---|
| `background` | `background` do tema | | Janela |
| `surface` | `dark_background` | | Cartão do cronômetro, painéis |
| `card` | `misturar(background, foreground, 0,08)` | | Mouse sobre a linha, dia expandido |
| `current` | `misturar(background, accent, 0,14)` | | Tarefa em andamento |
| `text` | `garantir(foreground, 7)` | 7:1 | Texto, cursor, cronômetro |
| `textMuted` | `garantir(muted, 4,5)` | 4,5:1 | Secundário, feito, previsão |
| `accent` | `garantir(accent, 4,5)` | 4,5:1 | Botão principal, aba, progresso, régua |
| `onAccent` | `background` se tiver 4,5:1 sobre `accent`; senão preto ou branco | 4,5:1 | Texto do botão principal |
| `control` | `garantir(muted, 3)` | 3:1 | Borda de campo, botão, quadradinho, vez futura |
| `border` | `misturar(background, foreground, 0,14)` | decorativo | Divisórias; nunca o único limite de um controle |
| `track` | igual a `border` | `accent` a 3:1 | Parte vazia de barra |
| `success`, `danger`, `warning` | `garantir(green / red / yellow, 4,5)` | 4,5:1 | Sempre com ✓, ✕ ou ! e texto |
| `kindTheory`, `kindQuestions`, `kindReview`, `kindMock` | Abaixo | 4,5:1 | Forma e nome do tipo |
| `heat0` a `heat4` | `track`; `misturar(track, accent, t)`, t = 0,30; 0,53; 0,76; 1 | em ordem | Gráfico anual |

**Tipos.** Na ordem da tabela, usa-se a primeira candidata que, depois de `garantir(…, 4,5)`, fique a 0,06 ou mais de cada cor já escolhida. Sem candidata, `text`.

| Tipo | Forma | Candidatas |
|---|---|---|
| Teoria, aula | ■ | `blue`, `accent`, `cyan` |
| Questões | ◆ | `green`, `cyan`, `blue` |
| Revisão, correção, prática | ● | `yellow`, `red`, `magenta` |
| Simulado | ▲ | `magenta`, `cyan`, `red` |

A cor só reforça: forma e nome são obrigatórios. Disciplina não tem cor própria. Nada usa `selection`, `dark_foreground` ou `muted` crus.

### 8.2 Last Horizon, para o protótipo

| Papel | Cor | Papel | Cor |
|---|---|---|---|
| `background` | `#0c0b0c` | `accent`, `kindTheory` | `#b59790` |
| `surface` | `#090809` | `onAccent` | `#0c0b0c` |
| `card` | `#1f1e1f` | `kindQuestions`, `success` | `#87a9b0` |
| `current` | `#241f1e` | `kindReview`, `warning` | `#8f8595` |
| `text` | `#fafcfb` | `kindMock` | `#c4d8e2` |
| `textMuted` | `#8d8789` | `danger` | `#c38b7b` |
| `control` | `#736a6d` | `heat0` a `heat2` | `#2d2d2d` `#564d4b` `#756561` |
| `border`, `track` | `#2d2d2d` | `heat3`, `heat4` | `#947e78` `#b59790` |

### 8.3 Verificação

Menor contraste entre os quatro fundos; `track` e `onAccent` são medidos com `accent`. Entre parênteses, a cor crua sobre o fundo da janela. Roteiro: `ux-calc/papeis.py`.

| Tema | Modo | `text` | `textMuted` (muted) | `accent` (accent) | `onAccent` | `control` | `track` | pior estado | pior tipo | cores dos tipos |
|---|---|---|---|---|---|---|---|---|---|---|
| anduril-bluechip | escuro | 11,60 | 4,58 (2,39) | 4,63 (5,13) | 5,30 | 3,07 | 4,02 | 4,63 | 4,63 | blue, green, yellow, magenta |
| catppuccin-latte | claro | 7,05 | 4,70 (1,91) | 4,58 (4,34) | 5,49 | 3,11 | 4,44 | 4,58 | 4,58 | blue, green, yellow, magenta |
| catppuccin | escuro | 8,60 | 4,61 (2,45) | 5,91 (7,78) | 7,78 | 3,01 | 5,47 | 5,37 | 5,91 | blue, green, yellow, magenta |
| ethereal | escuro | 11,65 | 4,63 (4,89) | 4,81 (5,64) | 5,64 | 4,17 | 4,27 | 4,95 | 4,81 | blue, green, yellow, magenta |
| everforest | escuro | 7,06 | 4,51 (1,55) | 4,55 (5,73) | 5,95 | 3,09 | 4,35 | 4,59 | 4,52 | blue, green, yellow, magenta |
| flexoki-light | claro | 15,15 | 4,62 (1,99) | 5,17 (6,35) | 6,35 | 3,04 | 4,71 | 4,54 | 4,54 | blue, green, red, magenta |
| gruvbox | escuro | 7,01 | 4,64 (2,26) | 4,61 (5,93) | 5,93 | 3,08 | 4,35 | 4,59 | 4,59 | blue, green, yellow, magenta |
| hackerman | escuro | 12,92 | 4,60 (1,59) | 11,13 (15,04) | 15,04 | 3,15 | 10,67 | 9,11 | 5,30 | blue, green, yellow, red |
| jade-horse | escuro | 9,67 | 4,52 (4,02) | 6,27 (8,49) | 8,49 | 3,07 | 5,72 | 4,53 | 4,98 | blue, green, yellow, magenta |
| kanagawa | escuro | 7,93 | 4,61 (2,23) | 7,93 (11,26) | 11,26 | 3,13 | 7,93 | 4,51 | 4,51 | blue, green, yellow, red |
| last-horizon | escuro | 15,80 | 4,62 (2,45) | 6,04 (7,29) | 7,29 | 3,11 | 5,11 | 4,61 | 4,61 | blue, green, yellow, magenta |
| lumon | escuro | 8,86 | 4,59 (1,67) | 6,46 (8,79) | 8,79 | 3,11 | 6,02 | 4,56 | 5,35 | blue, cyan, text, text |
| lupine | claro | 12,78 | 4,62 (2,56) | 4,58 (4,83) | 5,52 | 3,05 | 4,20 | 4,55 | 4,53 | blue, green, red, magenta |
| matte-black | escuro | 8,22 | 4,60 (1,48) | 5,99 (7,35) | 7,35 | 3,08 | 5,63 | 4,50 | 4,50 | blue, green, yellow, cyan |
| miasma | escuro | 7,43 | 4,59 (2,77) | 4,57 (3,85) | 5,42 | 3,03 | 4,00 | 4,55 | 4,55 | blue, cyan, yellow, text |
| nord | escuro | 7,38 | 4,64 (1,69) | 4,54 (4,63) | 5,69 | 3,07 | 3,93 | 4,52 | 4,54 | blue, green, yellow, magenta |
| retro-82 | escuro | 10,50 | 4,54 (2,95) | 7,29 (9,29) | 9,29 | 3,02 | 6,69 | 4,57 | 4,57 | blue, cyan, yellow, text |
| ristretto | escuro | 8,46 | 4,62 (2,82) | 4,89 (6,33) | 6,33 | 3,05 | 4,38 | 4,53 | 4,89 | blue, green, yellow, magenta |
| rose-pine | claro | 7,21 | 4,62 (1,48) | 4,52 (3,13) | 5,18 | 3,08 | 4,21 | 4,63 | 4,52 | blue, cyan, yellow, magenta |
| solitude | escuro | 9,91 | 4,62 (2,23) | 4,62 (4,70) | 5,39 | 3,12 | 4,01 | 4,58 | 4,62 | blue, green, yellow, text |
| starship | escuro | 12,06 | 4,51 (5,21) | 6,38 (8,27) | 8,27 | 4,02 | 5,52 | 4,52 | 6,07 | blue, green, yellow, magenta |
| tokyo-night | escuro | 7,03 | 4,53 (1,91) | 5,35 (6,78) | 6,78 | 3,07 | 5,17 | 5,09 | 4,99 | blue, green, yellow, magenta |
| vantablack | escuro | 18,42 | 4,60 (4,89) | 5,55 (6,32) | 6,32 | 4,29 | 4,67 | 7,39 | 5,55 | blue, green, yellow, text |
| white | claro | 17,61 | 4,60 (3,94) | 4,53 (5,09) | 5,40 | 3,31 | 3,90 | 7,43 | 7,43 | blue, green, yellow, red |

- Todas as metas são cumpridas nos 24 temas.
- `muted` cru fica abaixo de 4,5:1 em 21 deles, e `yellow` cru em 6.
- Só `lumon` repete cor entre dois tipos.
- Níveis vizinhos do gráfico anual têm de 1,32:1 (`nord`) para cima; a linha de valor (U52) torna o dado legível.

Teste: copiar os `colors.toml` para `tests/`, calcular os papéis e falhar se alguma meta não for cumprida.

## 9. Glossário

| pt-BR | en (origem) | pt-BR | en (origem) |
|---|---|---|---|
| Hoje | Today | Volta | Cycle |
| Trilha | Schedule | Vez | Turn |
| Edital | Syllabus | Fila (do ciclo) | Queue |
| Desempenho | Progress | Próximos dias | Coming days |
| Conteúdo | Library | Previsão | Forecast |
| Disciplina | Subject | Completo | Full |
| Assunto | Topic | Essencial | Essential |
| Plano | Plan | Fora até a prova | Left out before the exam |
| Teoria | Theory | Reta final | Final stretch |
| Questões | Questions | Foco | Focus |
| Revisão | Review | Intervalo | Break |
| Simulado | Mock exam | Sequência | Streak |
| Correção | Corrections | Folga planejada | Planned day off |
| Aula | Lesson | Dia leve | Light day |
| Prática | Practice | Estudar mais | Study more |
| Domínio | Mastery | Adiar | Postpone |
| Recordação | Recall | Trocar | Swap |
| Errei | Again | Pular | Skip |
| Difícil | Hard | Fixar | Pin |
| Bom | Good | Registrar | Log |
| Fácil | Easy | Descartar | Discard |
| Teoria concluída | Theory finished | Reforço | Refresher |
| Trilha de base | Foundation track | Pré-requisito | Prerequisite |
| Conferência | Check import | Pendência | Open issue |
| Retificação | Amendment | Trecho | Excerpt |
| Fila da IA | AI jobs | Fonte | Source |
| Caderno de erros | Mistake log | Não verificado | Unverified |
| Não visto | Not started | Em estudo | In progress |
| Em revisão | In review | Dominado | Mastered |

Catálogos: `en.json` e `pt.json`. `pt-BR`, `pt` e `pt-PT` usam `pt.json`; qualquer outro idioma usa inglês. Datas e números seguem o idioma do app.

## 10. O que falta comprovar

- Renderizar o diagrama Mermaid.
- Seleção por teclado em página de duas colunas (etapa 2).
- Ligação entre seleção e bloco do material por `block_map` (etapa 2).
- O layout de Hoje com a seção da volta em 1080 × 675: conferir no próximo protótipo.

## Desvios na implementação da 1a (19/12/2026)
- Boas-vindas em 3 passos (idioma, rotina, plano); edital e domínio são preenchidos na tela Edital.
- A busca (`/`) é um painel, aberto a partir do Edital.

## Trilha e Edital (20/12/2026, a pedido do usuário)
- Trilha refeita: só os próximos 3 dias, uma linha por dia; `Enter` abre o dia com suas vezes, `M` mostra a semana. Hoje não aparece nela. A fila completa, a legenda e as duas colunas saíram.
- Edital: com mudança ainda não aplicada à volta, aparece "Já está salvo" e o botão Concluir (`Ctrl+Enter`), que leva a Hoje.

## Repaginação (20/12/2026, a pedido do usuário)
Vale sobre as descrições de layout anteriores. As cores continuam vindo do tema (`Roles`).
- **Menu lateral** (`SideMenu`) no lugar da barra de cima: seis telas numeradas, a sessão em andamento e o plano no pé. Com menos de 1000 px, só os números.
- **Uma coluna** para todas as telas (`Ui.measure`, até 1000 px), centralizada no espaço que o menu deixa, com o mesmo cabeçalho (`PageHead`): título, uma linha de contexto e as ações ao lado.
- **Sem molduras:** seleção por fundo e uma linha à esquerda (`RowGround`), botões e campos por fundo; linhas divisórias só entre partes (Configurações, simulado). O texto das linhas alinha com o título; o fundo avança `Ui.inset` para fora.
- **Hoje:** cartão do que fazer agora, com o cronômetro ao lado e o progresso no pé; abaixo, a lista do dia e uma coluna discreta com volta, semana e sequência. O que já foi feito ocupa uma linha só.
- **Desempenho:** as últimas 26 semanas ao lado dos quatro números; medidores finos (`Meter`) em duas colunas.
- **Rodapé:** só os atalhos que nenhum botão da tela já mostra (`offered`, em `Main.qml`); `?` mostra todos.
- Texto um ponto maior que o tamanho do Omarchy; medidas seguem o tamanho do Omarchy (`Ui.unit`).

## Materiais (21/12/2026, a pedido do usuário)
Nova página **Materiais** (`M` no Edital, ou "Ver os materiais" em Configurações): botão "Ler a pasta" / "Pausar" / "Continuar" (Espaço), progresso, avisos em cor de alerta, totais, curso principal, uma barra por disciplina (assuntos com material) e a lista "Para ver" (sem material primeiro, depois as dúvidas; ↑/↓ e Enter). Painel **Materiais** do assunto (`M` em Hoje e no assunto): cada material com tipo, uso, páginas e marcas ("Complementado · curso", "em parte", "confira", "fora da pasta"); Enter abre na página, `N` liga outro, `E` troca estudar/revisar, `C` confirma, `Del` tira. Detalhes da tarefa ganham "Abrir o material". Regras em `materiais.md`.
