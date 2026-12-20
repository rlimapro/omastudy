# Debate: IA contra trilha, arquitetura e UX

Só conflitos, lacunas e erros. T = trilha, A = arquitetura, U = UX, I = IA. "Cede" indica quem muda o texto no fechamento.

## 1. Pontos obrigatórios

| IDs | Conflito ou furo | Resolução única | Quem cede |
|---|---|---|---|
| I22, A11, A30 | JSON em arquivo contra Markdown no banco. Só Markdown perde bloco, citação e a marca "não verificado". JSON em arquivo cria uma segunda verdade, fora do backup. | `materials.content_json` no banco é o original: blocos cujo `texto` é **Markdown com LaTeX**. Cada bloco é convertido em separado no `.typ`. `.json` e `.md` em disco só por exportação; o PDF é cache. | **IA** no local (banco). **Arquitetura** no formato: troca `markdown` por `content_json`. Typst, `cmarker` e `mitex` ficam. |
| I22, A30 | Fórmula ruim derrubaria o PDF inteiro, e imagem ou HTML no Markdown poderia ler arquivo. | Em erro, só o bloco culpado vira código. Antes da conversão, o app remove imagens e HTML de cada bloco. | Arquitetura acrescenta |
| I10, U38 | Um processo contra dois. Os termos que li **não fixam número de processos**; "um por vez" era cautela minha, e deixa "Explicar" esperando até 15 min. | Até 2: um interativo (explicar, perguntar, corrigir bloco) e um de lote (edital, equivalências, fontes, material). **Nunca dois do Codex ao mesmo tempo**: a documentação dele para automação pede um "serialized job stream" por cópia da credencial. | **IA** |
| I1, I10, U39, A14 | Fechar a janela: eu pausava tudo; UX termina o trabalho atual. Terminar um pedido já clicado continua sendo uso iniciado por você (inferência minha; nenhum termo trata disso), e cancelar desperdiça limite. | Ao fechar: sessão de estudo pausa; interativo é cancelado; o **lote em execução termina sem janela**, até o tempo máximo dele, grava, notifica e o processo sai. **Nada novo começa nem retoma sem janela.** Encerrar a sessão do Linux devolve o trabalho à fila. Reabrir mostra a janela do mesmo processo. | **IA** |
| I16, T43, T45 | Meu esquema tem provas P1/P2, valor, desconto, mínimos por prova e geral, "só discursiva" e cargo por nome. **Faltam duração e número de alternativas.** No BACEN, 3h30 valem para P1 e P2 juntas. | Acrescentar `duracao_objetivas_min` no nível do edital; mover `formato` para cada prova e incluir ali `alternativas` (2 em certo/errado; 0 = não informado, e o app usa 5). | **IA** |
| I16, A3, T45 | `blocos` e `provas` se sobrepõem no meu esquema. | Um só: `provas`, definida como o menor grupo com quantidade ou regra própria. Corresponde a `plan_blocks`. Mínimo que una parte dos blocos vira aviso. | **IA** remove `blocos` e `bloco` |
| A (DDL), T45, I16 | `plans.wrong_penalty` é único e em fração; mínimos estão em %. O edital real tem valor, desconto e mínimo **em pontos, por prova**. Eu gravava o desconto negativo. | `plan_blocks`: `points_right`, `points_wrong` (positivo, subtraído), `min_points`, `options_count`, `kind`. `plans`: `min_total_points`, `exam_minutes`. Percentual do edital é convertido em pontos. `question_results` ganha `options_count`. | Arquitetura nos campos; IA no sinal |
| T8, I20, A (`theory_min`) | Tamanho definido de três modos. | `topics.size`: curto, normal ou longo, com os multiplicadores de T8. **A IA sugere** o tamanho na chamada de equivalências; aparece na conferência; padrão normal. Assunto que exceda "longo" é dividido. | Arquitetura troca `theory_min`; IA acrescenta `tamanho` |
| T16, A (`syllabus_items.weight`) | Relevância: quem define e onde fica. Nada no edital a comprova, e incidência em prova seria invenção. | Só **o usuário** define: 0,5, 1 ou 2, padrão 1. A IA não sugere. Fica em `syllabus_item_topics.relevance`; sai `syllabus_items.weight`. | Arquitetura; trilha mantém |
| I14, I15, U34 | UX só bloqueia em dúvida e conflito. Assim, um trecho omitido ou inventado pela IA passa sem ser visto. | Quatro pendências: **dúvida**, **conflito**, **trecho não localizado** e **trecho não atribuído**. As duas últimas têm "Ignorar todos os restantes". Soma de questões divergente só avisa. Itens localizados chegam aceitos. | **UX** acrescenta duas; IA aceita as demais regras de U34 |
| I17, U 4.3, A (`plan_imports`) | Cargo ambíguo não tem tela nem estado. | Estado `needs_role`: faixa "Escolha o cargo" abre a lista com trecho e página; a leitura roda de novo. | UX e arquitetura |
| I19, U36, A (`plans.document_id`) | UX cobre a entrada ("Atualizar") e a lista de diferenças, mas não as retificações só com mudanças. O banco guarda um único documento por plano. | Entrada de U36, sem ação separada. Cada linha mostra **antes, depois, trecho e página**, com aceitar ou recusar. Conteúdo não citado na retificação fica intacto. Nova tabela `plan_documents(plan_id, document_id, kind, number, added_at)`. | IA no nome; UX e arquitetura no resto |
| I21, U35 | Ninguém diz quando roda a segunda chamada (equivalências). | Edital, conferência local e equivalências em sequência; só então "Edital pronto". "Antes de enviar" informa os dois agentes. Se a segunda falhar, a conferência abre com as ligações locais, e o resto entra como "novo". Item editado depois liga por nome, sem nova chamada. | IA |

## 2. Outros conflitos e lacunas

| IDs | Conflito ou furo | Resolução única | Quem cede |
|---|---|---|---|
| I17, T32 | Prova já passada na importação: eu trato como sem data; T32 para a trilha. | Na importação, a data vem como "já passou", sem bloquear, e `exam_on` fica vazio. T32 só vale quando a data passa com o plano em uso. `plans` ganha `exam_is_tentative`. | Trilha restringe T32 |
| I23, A (`sources`) | O `CHECK` proíbe fonte com link **e** cópia. Sem cópia, a citação não pode ser conferida. | `kind='url'` exige `url` e `document_id`, com data. O texto extraído fica em `documents` (`text_raw`, `text_layout`). Página baixada ou texto colado contam como 1 página. | Arquitetura |
| IA (seção 6), A (DDL) | Minhas tabelas `exam_parts` e `plan_facts` duplicam o DDL. | Usar `plan_blocks`. As provas de cada dado ficam em `plan_imports.proposal`, que é conservado. `syllabus_items` ganha `source_page_end` e `source_status`. `merged_into` sai: juntar move os vínculos e cria apelido. | **IA** nas tabelas; arquitetura nos campos |
| I10, A (`agent_jobs`) | Estados diferentes; faltam campos para retomada e prioridade. | Valem os estados de A: limite, login e falta de fonte são `paused` com `error_code`. Acrescentar `lane`, `input_hash`, `prompt_version`. Material ganha `material_citations`. | IA nos estados; arquitetura nos campos |
| I22, A27, A28, U 4.7 | Relatar erro parte de uma seleção no PDF, mas a correção troca um **bloco**. Com fórmula ou hifenização, procurar por texto falha. | O `.typ` marca o início de cada bloco, e `typst query` devolve página e altura, gravadas em `materials.block_map`. A seleção acha o bloco pela posição; na falta, o usuário escolhe na lista. **Suposto:** incluir no teste de entrada da etapa 2. | Arquitetura e IA |
| I27, U 4.7, A (`annotations`) | "Explicar" em PDF próprio não tem bloco. | Enviar a seleção e o texto da página, até 6 mil caracteres; o próprio documento é a fonte. A resposta é guardada como anotação, sem perguntar. | IA |
| I28, U43 | Caderno de erros: eu dizia 1, 4 e 10 dias; UX, 2, 7 e 21. | 2, 7 e 21. Mais espaçado, e já alinhado à tela. | **IA** |
| U43, A (`tasks`), T26 | Erros e flashcards viram tarefa em Hoje, mas `tasks` não tem esses tipos, exige assunto, e a trilha não os conta. | Tipos `mistakes` e `flashcards`, sem assunto obrigatório. Entram primeiro no teto de revisões, até 1 foco somado por dia, e só na etapa 2. | Arquitetura e trilha |
| I29, U 2.1 | Não há onde gerar o material da semana. | Botão "Gerar material da próxima semana (n)" em Trilha, tecla `M`, e em Conteúdo > Materiais. Um painel "Antes de enviar" aprova o lote, até 10. | UX |
| I31, U 2.2 | "Antes de enviar": eu mostrava só na primeira vez; UX, em todo lote. | Em todo lote, um painel por clique. Em explicar e perguntar, só o link. | **IA** |
| I24, U 2.3 | Falta o estado "precisa de fonte" para norma. | Em Assunto, Conteúdo e Leitor: "Esta matéria exige fonte oficial", com Buscar fonte e Anexar. Não bloqueia a trilha. | UX |
| I3, U44 | O caminho manual de UX é só digitar o plano. | "Agente indisponível" ganha **Copiar pedido** e **Colar resposta**; "Continuar à mão" permanece. | UX |
| I10, U 2.3 | No limite, UX só oferece tentar de novo. | Mostrar "Retoma às 15:45, com o app aberto", além de cancelar. | UX |
| I30, U 4.3 | Texto invisível do PDF aparece como trecho legítimo; a tela mostra só texto. | `O` na Conferência abre a imagem da página. | UX |
| I20, U 5.2 | Dividir e juntar assuntos não têm ação. | Botões no painel "Editar item" e na tela Assunto. Ao juntar, o histórico é recalculado em ordem de data (cache de T). Ao dividir, ele fica no primeiro, e os outros recebem o nível equivalente. | UX |
| I11, U 2.1 | Configurações não detalha os agentes. | Seção Agentes: versão e login, agente e modelo por tarefa, domínios aceitos, reserva de limite. | UX |
| I7, A21 | Temporários em `~/.cache` ou no diretório de execução. | Tarefas de agente em `$XDG_RUNTIME_DIR/omastudy/`: não expõe o nome do usuário e some ao sair. O resto segue A21. | Arquitetura, só nisso |

## 3. Efeito nos esquemas JSON, no fechamento

- **edital:** entram `duracao_objetivas_min` e, em cada prova, `formato` e `alternativas`; saem `blocos`, `bloco` e o `formato` geral.
- **equivalencias:** cada ligação ganha `tamanho` (curto, normal, longo). Sem relevância.
- **material:** sem mudança; `texto` é Markdown com LaTeX.
- **retificacao:** sem mudança.
