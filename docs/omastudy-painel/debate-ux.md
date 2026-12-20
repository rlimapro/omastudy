# Contestação de UX aos pareceres de trilha, arquitetura e IA

IDs: T = trilha.md, A = arquitetura.md, I = ia.md, U = ux.md. "Cede" indica quem muda o texto na rodada de fechamento. "Todos" significa lacuna sem dono.

## 1. Recordação e registro

| # | IDs | Conflito ou furo | Resolução única | Quem cede |
|---|---|---|---|---|
| X1 | U16, T23 a T25 | Eu pedia recordação na teoria e usava cortes sobre o acerto bruto. | Teoria, aula, simulado e correção não pedem. Valem os cortes de T23, sobre o acerto líquido. | UX |
| X2 | T25, T22 | "Obrigatória, com bom pré-marcado" não é obrigatória: `Enter` distraído vira "bom" no FSRS, e é justamente a revisão sem questões que não tem outra medida. | Com 5 questões ou mais, vem marcada a nota sugerida por T23 e T24. Com menos, **nada vem marcado**, e o foco já está no grupo: `3`, `Enter`. Custa uma tecla. | Trilha |
| X3 | T22, T25 e pseudocódigo `registra` | O algoritmo descarta a nota na fixação incompleta e na segunda avaliação do dia, mas a tela a pediria. | O painel só pede a nota quando ela gera avaliação FSRS. Fora disso, mostra "Sem avaliação hoje". O `Backend` responde isso; o QML não calcula. | Trilha e UX |
| X4 | U13, T8, T40 | "Continuar em outro dia" e "Teoria concluída" dizem o mesmo ao contrário. | Fica só **"Teoria concluída"** ("Aula concluída" na base), no painel Registrar, com a marca automática de T8. Desmarcada, o aviso diz "Continua em outro dia". Não aparece em questões, revisão nem simulado: ali os minutos bastam. Em reforço, o painel mostra "Faltam 25 min de reforço", sem caixa. | UX |
| X5 | U25, A13 | Desfazer um registro devolvia a tarefa pausada com o tempo. Para A13, a sessão ativa está fora do desfazer. | Vale A13: a sessão some, a tarefa volta a planejada e `Ctrl+Shift+Z` refaz. Corrigir é editar. Também aceito que idioma fique fora do desfazer. | UX |
| X6 | A13, T35 | "Editar a sessão" e "excluir sessão" não têm tela. **Meu mapa não tinha.** | `Enter` numa tarefa feita, em Hoje ou Trilha, e numa sessão da lista em **Assunto**, abre o painel Registrar em modo edição, com "Excluir". Uma tarefa com várias sessões abre a última; as outras ficam em Assunto. | UX |
| X7 | U14, A14 (`sessions`) | Eu pedia tempo medido e tempo informado; o banco tem só `focus_secs`. | Guardar só o tempo final. Registro sem cronômetro usa `timer_mode = 'manual'`. | UX |

## 2. Hoje, Trilha e rotina

| # | IDs | Conflito ou furo | Resolução única | Quem cede |
|---|---|---|---|---|
| X8 | T4, U18, A14 | Bloco contínuo de revisões: falta dizer quem inicia a próxima e como aparece. | Hoje mostra o cabeçalho "Revisões · 6 assuntos · 3 focos", com os quadradinhos nele, e uma linha por assunto. `Space` no bloco inicia a primeira. Salvar o registro **passa sozinho à próxima revisão**, no mesmo foco; a contagem para enquanto o painel está aberto. `Esc` no painel volta à revisão atual. Se o intervalo cair no meio, a mesma revisão continua depois. É a única passagem automática entre tarefas. | UX; arquitetura separa o ciclo do Pomodoro da sessão gravada |
| X9 | T6, U33 | "Estudar mais" e "Adiantar a próxima tarefa" são a mesma ação. | Nome único: **"Estudar mais"**. Aparece com `Space` só em Hoje, quando não resta tarefa: dia concluído, folga, dia leve sem revisão. Para aumentar antes disso, `H`. | UX |
| X10 | T30, U22, 4.5 | Tipo do dia contra dia de folga, e `H` só guarda minutos. | Configurações > Rotina tem, por dia da semana, **horas e tipo** (normal, simulado, leve, folga). Folga desliga o campo de horas. `H` muda só as horas da data: mantém o tipo da semana, e folga com horas vira normal. Sem escolha de tipo por data. A Trilha escreve "leve" ou "simulado" ao lado das horas. Antes da 1b, o tipo simulado não aparece, e sábado é normal. | UX |
| X11 | T30, U33 | Domingo leve sem revisão "vira folga", mas o texto "Folga planejada" seria falso. | "Nada para revisar hoje. Não quebra a sequência." com "Estudar mais". | UX |
| X12 | T1, T2, U24 | Horas de relógio e de foco apareceriam misturadas: 5h10 de 4h30. | Cabeçalhos, barras e avisos usam **foco**: "3h20", "10 de 8 focos". Só `H` e Rotina recebem horas de relógio, com a conversão ao lado: "4h30, cerca de 8 focos (3h20)". | UX |
| X13 | T47 | "Dia leve não conta nem quebra": e se houver 1h de revisão nele? | 15 min de foco sempre contam, em qualquer tipo de dia. Sem eles, folga, leve e "sem tarefas" não quebram. | Trilha |
| X14 | T33, U 2.3 | O que fica de fora não tem lugar permanente, e um aviso a cada replanejamento cansaria, pois com 90 dias sobram 16 de 94. | **Permanente:** no topo do Edital, "Previsão: 80% do peso até a prova. 16 assuntos ficam de fora", que filtra a lista. **Faixa na Trilha:** só quando o peso coberto cai 5 pontos ou mais desde a última faixa dispensada. Em tom neutro. Sem data, nada aparece. | Trilha aceita o limiar; UX tira a faixa de Hoje |
| X15 | T12 | Aviso de reforço sem lugar. | Três pontos, sem faixa: no aviso após o registro ("3 revisões sem lembrar. Reforço de 50 min entrou na trilha."); no motivo da tarefa, que segue com a forma ■ e o nome "Teoria"; e na situação em Assunto ("Em reforço, revisões suspensas"). | UX acrescenta |
| X16 | T31, `registra`, A (`CHECK kind`) | O tipo **expresso** é criado, mas `registra` não o trata: como teoria, sairia antes de atualizar questões e FSRS. O banco não o aceita. Na tela, seria uma quinta forma. | `kind = 'express'`. Na tela é **Teoria ■**, com o motivo "Expresso: ler e fazer questões". Registrar pede acertos, erros, brancos e recordação, sem caixa; salvar marca a teoria e a fixação como concluídas e faz a primeira avaliação. | Trilha completa a regra; arquitetura inclui o tipo nos dois `CHECK` |
| X17 | T37, U17 | Trocar: 3 ou 5 alternativas. | 3, com a melhor selecionada. | UX |
| X18 | A20, T34, T35, U21 | A20 replaneja "de hoje em diante", o que mexe na lista de hoje. | De amanhã em diante. Hoje muda só por ação sua, `Ctrl+R` ou troca de plano. | Arquitetura |
| X19 | T34 | Na semana atual, o assunto previsto muda, mas só a disciplina é estável. A tela não diz. | Subtítulo da semana atual: "Disciplinas definidas; os assuntos podem mudar." Nas seguintes, "Previsão". | UX |
| X20 | T14, U 2.3 | "Assuntos para reforçar" seriam ordenados por domínio e mostrados com acerto bruto, parecendo fora de ordem. | Essa lista mostra o **domínio**. O acerto bruto fica no gráfico por disciplina, com rótulo "acerto". | UX |

## 3. Sessão, teclado e foco

| # | IDs | Conflito ou furo | Resolução única | Quem cede |
|---|---|---|---|---|
| X21 | A24, U3, U4 | Botões sem foco por teclado impedem `Tab` nas telas e prejudicam leitor de tela. O motivo de A24 é real: o atalho global venceu o botão focado. | Botões usam `Qt.TabFocus`: recebem foco por `Tab`, **nunca por clique**, o que elimina o caso comum. Os atalhos `Space` e `Enter` ficam com `enabled: false` quando `controleFocado` é verdadeiro, e o próprio botão trata as duas teclas. `Esc` devolve o foco à lista. Um componente único (`AppButton.qml`) e um teste em janela real. A condição proposta ainda não foi testada. | Arquitetura |
| X22 | U5, A14 | Perguntar antes de sair com o tempo rodando. | Não perguntar. Nada se perde, e reabrir mostra a tarefa pausada. Sai um painel do mapa. | UX |
| X23 | A14, U 2.3 | Ao reabrir: faixa com três botões ou cartão pausado? | O próprio cartão, como "Pausado": `Space` continua, `Enter` conclui, botão "Descartar". Sem faixa. | Arquitetura |
| X24 | A24 | Só `sequence` por atalho; `Return` e `Enter` do teclado numérico são teclas diferentes. | Dois `Shortcut` para concluir e revelar, um por tecla. Vale também `+` do teclado numérico. | Arquitetura e UX |

## 4. Cores: um só conjunto

Vale a classe `Palette` (A25) com nomes em inglês, e a regra e os valores de U46 e da seção 6 de ux.md.

**Por quê.** Apliquei a regra de A25 e medi nos quatro fundos usados na tela. Se o ajuste mira só `background`, `textMuted` fica abaixo de 4,5:1 em algum deles nos 24 temas, com mínimo de 3,28 (`kanagawa`). Se mira `background` e `surface`, ainda falha em 21, com mínimo de 3,91. A25 não diz contra qual fundo mede. O `accent` cru tem 2,87:1 sobre `surface` em `rose-pine`. Roteiro: `ux-calc/comparar.py`.

| `Palette` | Papel em ux.md | A25 |
|---|---|---|
| `background` | `fundo` | igual |
| `surface` | `painel` (`dark_background`) | muda a origem |
| `card` | `cartao`, 8% | novo |
| `current` | `selecao`, 14% de `accent` | novo |
| `text`, `textMuted` | `texto`, `texto2` | muda o alvo: pior dos quatro fundos |
| `accent` | `destaque`, já ajustado a 4,5 | absorve `accentText` |
| `onAccent` | `sobreDestaque` | substitui `accentForeground` |
| `control` | `contorno`, 3:1 | novo |
| `border`, `track` | `linha`, `trilho`, 14% | era 16% |
| `success`, `danger`, `warning` | `ok`, `erro`, `aviso` | muda o alvo |
| `kindTheory`, `kindQuestions`, `kindReview`, `kindMock` | `tipo.*`, com forma e nome | novo |
| `heat0` a `heat4` | `calor0..4`, de `track` a `accent` | era 0, 25, 50, 75, 100% |

Passos de 2%, rumo a preto ou branco. **Cedem:** arquitetura na regra; UX nos nomes e na classe. Aceito "disciplina não recebe cor própria". Em `annotations`, a coluna `color` sai: há uma só cor de realce (U42).

## 5. Importação e IA no mapa

| # | IDs | Conflito ou furo | Resolução única | Quem cede |
|---|---|---|---|---|
| X25 | I, seção 7 (abas), U34 | Três abas na Conferência contra lista única. | Uma lista: "Dados do edital" primeiro, depois as disciplinas. "Só pendências" é um filtro, e `U` pula entre elas. Abas dentro de uma tela secundária criariam um quarto nível. | IA |
| X26 | I14, I15, I21, U34 | Pendências só de dúvida e conflito eram insuficientes. | Quatro tipos bloqueiam: **dúvida** de assunto, **não localizado**, **trecho não atribuído** e **conflito** de valor. Soma de questões divergente só avisa. "Ignorar os trechos restantes desta disciplina" evita dezenas de confirmações. | UX; IA aceita a ação em grupo |
| X27 | I20 | Dividir e juntar não têm tecla. | Na Conferência: `S` separar, `J` juntar com o item de baixo. Só nesta tela (ver X43). | UX |
| X28 | I17, A (`plan_imports`) | Cargo ambíguo e falha não têm estado no mapa nem no banco. | Novo estado em Importar: "Encontrei 2 cargos. Qual é o seu?", com a lista. `plan_imports.status` ganha `needs_role` e `failed`. A tabela mantém o nome da arquitetura. | UX e arquitetura |
| X29 | I19, U36 | Retificação: ação dentro do plano ou destino em `I`? E aceite por linha. | Um só lugar: `I` pergunta "Plano novo" ou "Retificação de *plano ativo*". Planos e Edital têm atalhos para esse passo. A tela é a Conferência em modo **antes e depois**. As linhas vêm aceitas, como em U34; `Del` recusa a linha, e tudo se desfaz. | IA no aceite; UX no nome |
| X30 | I3 | Modo manual sem lugar e amplo demais. Colar 139 mil caracteres e um esquema num chat é penoso, e "Colar edital" já atende quem não tem IA. | "Copiar pedido" e "Colar resposta" são botões dos painéis **Antes de enviar** e **Agente indisponível**. Só para ler edital, retificação e equivalências. O trabalho fica na Fila como "Aguardando sua resposta", e de lá também se cola. | IA restringe; UX acrescenta |
| X31 | I31, U 2.2 | Mostrar o envio sempre ou só na primeira vez? | Vale IA: passo fixo na primeira importação; depois, link "Ver o que será enviado". | UX |
| X32 | I10, A (`agent_jobs`) | Estados da fila diferentes. | Os de I10. A Fila mostra: na fila, em andamento com o tempo, "retoma às 15:45", "precisa de ação", falhou, concluído. Ações: cancelar, tentar de novo, colar resposta, ver resposta, usar o outro agente. | Arquitetura |
| X33 | I10, U38 | Um processo por vez: "Explicar" esperaria o material em curso, cujo limite é 15 min. Passar à frente não interrompe. | Exceção única: **explicar e perguntar** podem correr ao lado de um material. No máximo 2 processos. As páginas citadas em I1 não tratam de simultaneidade; "uma por vez" é cautela, não exigência. | IA |
| X34 | I1, I10, A14, U39 | Fechar a janela com agente rodando. | O trabalho atual termina sem janela, limitado pelo tempo máximo de I8, e nenhum outro começa. É a convenção do guia e evita gastar o limite duas vezes. Trabalho interrompido por queda volta à fila. O cronômetro não segue sem janela. | IA |
| X35 | I29, U 2.1 | Botão "Gerar material da próxima semana (n)" e estado "Precisa de fonte" não estão no mapa. | Botão em Trilha e em Conteúdo > Materiais, com `M`. "Precisa de fonte" aparece no Assunto, na Fila e na lista de Materiais, com "Buscar fonte" e "Anexar". | UX |
| X36 | I22, A11, A30 | Material em JSON de blocos em arquivo ou Markdown no banco? Relatar erro num trecho do PDF depende disso. | JSON de blocos, **no banco**, e Markdown e PDF derivados. O trecho selecionado é ligado ao bloco pelo texto citado. Se cair em mais de um, vale o bloco onde a seleção começa. | Arquitetura no formato; IA no local |
| X37 | I28, U43 | Caderno de erros: 1, 4 e 10 dias ou 2, 7 e 21? | 2, 7 e 21. Voltar no dia seguinte mede a memória do gabarito. É julgamento, não medida. Vale de I28: 3 acertos **seguidos**. Em A, `mistakes.reference` passa a aceitar vazio, pois só assunto e motivo são obrigatórios. | IA; arquitetura no campo |

## 6. Lacunas que ninguém cobria

| # | IDs | Furo | Resolução única | Quem cede |
|---|---|---|---|---|
| X38 | U43, T26, A (`tasks`) | Flashcards e erros não existem no planejador, e `tasks` e `sessions` exigem assunto. | Uma tarefa por dia na etapa 2, `kind = 'practice'`, sem assunto, "Cartões e erros (14)", de até 1 foco, dentro do teto de revisões, só se houver algo vencido. Conta tempo e sequência; não altera FSRS nem domínio de assuntos. Uma só tela de prática. Em erros: `1` errei e `3` acertei, iguais às teclas dos cartões. | Todos |
| X39 | T14, T45, A (`plans`, `plan_blocks`) | Provas com valor, desconto, mínimo, duração e nº de alternativas não cabem no meu painel "Configurar plano", e faltam campos no banco. | "Configurar plano" vira **tela secundária**: Geral, Provas e Disciplinas. O plano manual nasce com uma prova e **múltipla escolha de 5**. A criação do plano pergunta só "Certo ou errado" ou "Múltipla escolha", pois isso muda o cálculo do domínio. | UX e arquitetura |
| X40 | T41, A (`topic_prerequisites`) | Nenhuma tela define pré-requisitos, e a importação não os extrai. | Campo "Depende de", com busca no catálogo, ao editar o assunto (`E`). Desde a 1a. Ciclo é recusado ali. | UX |
| X41 | T17, T18, T32, T36, T41, T42, I17, A8, A12, A26, A30 | Estados ausentes do meu mapa. | **Edital:** "Fora da trilha: só discursiva"; "Estudado em *outra disciplina*". **Trilha:** "Aguarda *pré-requisito*"; "Não dá para fixar depois da prova"; "Pré-requisito fora do plano". **Hoje, após a prova:** "Definir nova data" ou "Continuar sem data". **Simulado:** "O primeiro entra na trilha quando 20% do peso estiver em revisão"; lançar avulso é sempre possível. **Configurar plano:** data passada ou provável. **Falha no banco:** "Criado por versão mais nova do app", sem botão de restaurar por cima. **Restaurar:** desligado com sessão ou agente ativo. **Leitor:** sem Qt PDF, abre fora; sem Typst, texto simples sem marcações. O leitor também abre PDFs anexados como fonte. | UX |
| X42 | T46, U32, A (`mock_exam_topics`) | Assuntos errados: lista livre ou até 3? | Até 3 por disciplina, marcados com `Space`. Sem tabela nova: uma coluna `is_weak` em `mock_exam_topics`. | UX e arquitetura |

## 7. O que sai da primeira versão

Critério: nada que a especificação aprovada promete é cortado; saem só acréscimos dos pareceres.

| # | Item | Destino | Perda |
|---|---|---|---|
| X43 | Dividir e juntar assuntos **com histórico** (I20) | Sai. Na Conferência, antes do histórico, fica. Depois, edita-se a qual assunto o item se liga | Pequena |
| X44 | Relevância por assunto, 0,5 a 2 (T16) | Sai da tela e do cálculo. Nível, fixar e trilha de base já puxam um assunto. Fica o **tamanho** (curto, normal, longo) | Pequena |
| X45 | Reserva de limite, domínios aceitos e virada do dia como configurações (I10, I24, A4) | Viram constantes. Agente e modelo por tarefa continuam, pois estão em 4.5 | Nenhuma no uso diário |
| X46 | Retenção do FSRS na tela (T22) | Constante de 0,90. Ninguém calibra isso sem meses de dados | Nenhuma |
| X47 | Backup completo em `.tar.zst` (A11) | Etapa 2. Até lá, só o banco; os PDFs importados nunca são apagados pelo app | Cópia para outra máquina é manual |
| X48 | Pausar a fila e reordenar (U37) | Sai. Cancelar basta | Nenhuma |
| X49 | Editar provas em detalhe antes da 1b (T45) | O banco nasce completo na 1a; a seção Provas aparece na 1b, com os simulados | Nenhuma: a 1a só precisa do formato |
| X50 | Reordenar tarefas em Hoje com `Shift+↑/↓` (U23) | Sai. `Space` inicia a tarefa do cursor, em qualquer ordem | Nenhuma |

## 8. Saldo

- **Cedo em:** recordação na teoria e cortes, "Continuar em outro dia", desfazer, tempo medido, pergunta ao sair, 5 alternativas, tipo do dia, prévia obrigatória do envio e nomes dos papéis.
- **Mantenho:** foco por `Tab`, contraste no pior fundo, lista única na Conferência, explicação ao lado da fila, término sem janela e hoje estável.
- **Depende de teste:** X21 na 1a e a ligação de trecho a bloco, X36, na etapa 2.
