# Omastudy: especificação

Versão 0.2 · 19/12/2026 · rascunho para aprovação, nada implementado

## 1. Objetivo

O Omastudy transforma um PDF (o edital de um concurso, ou outro programa de estudo) em um plano diário. Ele responde a uma pergunta: **o que eu estudo agora?**

Ele substitui as planilhas de organização e, a partir da etapa 2, o material em PDF dos cursinhos. É um app pessoal, local, de um único usuário.

**Fora do escopo:** banco de questões, integração com o TEC Concursos ou similares (os resultados são digitados), sincronização em nuvem, versão móvel e múltiplos usuários.

## 2. Princípios

1. **A IA interpreta, o app agenda.** A IA lê editais, sugere equivalências e escreve material. A trilha sai de um algoritmo local, previsível e sem custo de tokens.
2. **Nada da IA entra sem conferência.** O que ela extrai é uma proposta, que você edita e confirma.
3. **Funciona sem IA e sem internet.** Só importar com IA, gerar material e pedir explicações dependem de um agente.
4. **Atraso não vira dívida.** Perder um dia replaneja a semana, sem empilhar tarefas.
5. **Toda sugestão se explica.** Cada tarefa mostra o motivo: "revisão vencida há 2 dias", "peso alto e domínio baixo".

## 3. Conceitos

| Conceito | Definição |
|---|---|
| **Plano** | Um objetivo de estudo, normalmente um edital e cargo. Tem data de prova opcional e regra de pontuação. Um é o ativo. |
| **Disciplina** | Agrupa assuntos. Tem um domínio inicial de 0 a 5. |
| **Assunto** | Unidade de estudo, em um **catálogo único** compartilhado por todos os planos. O progresso pertence ao assunto, não ao plano. |
| **Item do edital** | O texto literal do edital, ligado a um ou mais assuntos. |
| **Trilha de base** | Conteúdo fora do edital, como um curso de matemática básica, com aulas em ordem. |
| **Pré-requisito** | Assunto ou aula que vem antes de outro. |
| **Sessão** | Um bloco de estudo: teoria, questões, revisão ou simulado. |

## 4. Telas da etapa 1

### 4.1 Hoje (tela inicial)
- Tarefas do dia em ordem, com tipo, duração e motivo.
- Ação principal: iniciar a próxima tarefa. O cronômetro, livre ou Pomodoro, pausa e retoma (ver 4.6).
- Ao terminar: tempo, questões feitas, acertos, erros e brancos, e a facilidade da recordação (errei, difícil, bom, fácil).
- Adiar, trocar ou pular uma tarefa.
- Sequência de dias, horas da semana e, se houver data, contagem regressiva.

### 4.2 Trilha
- Semana atual e próximas. As próximas são previsão e mudam com o desempenho.
- Mover uma tarefa de dia a fixa ali, e o replanejamento a respeita.

### 4.3 Edital
- Edital verticalizado: disciplinas, itens e situação (não visto, em estudo, em revisão, dominado).
- Domínio de 0 a 5 por disciplina, ajustável por assunto.
- Configurações: data da prova, pesos, número de questões, pontuação e nota mínima.

### 4.4 Desempenho
- Gráfico de atividade anual, no estilo GitHub, por minutos estudados.
- Acerto por disciplina ao longo do tempo e assuntos mais fracos.
- Histórico de simulados.

### 4.5 Configurações
- **Rotina:** horas por dia da semana, dia de simulado e dia de folga.
- **Simulados:** frequência normal, frequência perto da prova e quantas semanas antes ela muda.
- **Trilhas de base:** cota semanal de tempo.
- **Reta final:** quantas semanas antes da prova ela começa.
- **Pomodoro:** ver 4.6.
- Agente e modelo por tipo de tarefa.
- Backup e restauração.

Os valores deste documento são apenas os padrões iniciais. Mudar uma configuração replaneja os próximos dias, sem alterar o histórico nem as tarefas fixadas.

### 4.6 Cronômetro e Pomodoro
- Dois modos: **livre** (conta o tempo até você parar) e **Pomodoro** (padrão).
- Ciclo inicial: 25 min de foco, 5 min de pausa e 15 min de pausa longa a cada 4 focos. Tudo configurável.
- O ciclo fica ligado à tarefa em andamento. Uma tarefa pode ocupar vários focos, e terminar antes do fim do foco é permitido.
- Notificação do sistema, com som opcional, no fim de cada foco e pausa. O início do próximo período é manual ou automático.
- Só o tempo de foco conta como estudo; pausas não entram no gráfico nem nas horas da semana. Um foco interrompido conta pelos minutos feitos.
- Em simulados, o app usa o modo livre, para reproduzir o ritmo da prova.
- O tempo é salvo durante a sessão, e fechar o app não perde o que já foi estudado.

## 5. Importação do edital

1. Você escolhe o PDF, e o app guarda uma cópia.
2. O texto é extraído localmente com `pdftotext`. PDF só de imagem gera um aviso; OCR fica para depois.
3. Você informa o cargo, como "TI, desenvolvimento", e só os trechos relevantes vão para o agente.
4. O agente devolve dados estruturados: banca, cargo, disciplinas, itens, pesos, questões, pontuação e data.
5. **Tela de conferência:** cada item mostra o trecho original e a página. O que não foi encontrado fica em branco, nunca estimado.
6. O agente sugere a ligação com o catálogo: assunto existente, novo ou dúvida. Você confirma as dúvidas.
7. Você marca o domínio por disciplina e, se quiser, a data da prova.
8. O app gera a trilha e um resumo do edital em `.md`.

Também é possível criar e editar um plano à mão. Um edital retificado é reimportado mostrando as diferenças, sem perder progresso.

**Pesos ausentes:** se o edital só informa questões por bloco, o app divide por igual entre as disciplinas do bloco e marca o valor como estimativa.

## 6. Regras da trilha

### 6.1 Disponibilidade padrão

| Dia | Tempo | Conteúdo |
|---|---|---|
| Segunda a sexta | 4h30 | 2 ou 3 disciplinas |
| Sábado | 5h | Simulado e correção; sem simulado, estudo normal |
| Domingo | até 2h | Pendências leves ou folga |

Todos os valores são configuráveis.

### 6.2 Prioridade de um assunto

`prioridade = peso × (1 - domínio) × urgência × reaproveitamento`

- **Peso:** participação no plano ativo.
- **Domínio:** de 0 a 1. Começa na sua nota e migra para o desempenho real, que predomina a partir de cerca de 30 questões. Nunca chega a 1 no cálculo, para que nenhum assunto suma.
- **Urgência:** cresce com a proximidade da prova e o tempo sem contato.
- **Reaproveitamento:** bônus moderado para assuntos presentes em outros planos.

### 6.3 Montagem do dia
1. Revisões vencidas primeiro, até 40% do tempo. O excedente é distribuído nos dias seguintes.
2. Assuntos novos por prioridade, respeitando pré-requisitos.
3. Sessões de 25 a 60 minutos, com questões após a teoria. No modo Pomodoro, a duração é arredondada para focos inteiros, e as pausas cabem no tempo do dia.
4. No máximo 3 disciplinas e sem duas sessões longas seguidas da mesma.
5. Domínio 0 a 2: sessões curtas e frequentes (caso de Português e RLM). Domínio 4 a 5: principalmente questões (caso de Engenharia de Software).
6. Trilhas de base têm uma cota semanal de tempo (padrão: 3h) e só bloqueiam os assuntos que dependem delas.

### 6.4 Revisões
- Intervalos calculados pelo algoritmo **FSRS**, por assunto, com retenção alvo inicial de 90%.
- A avaliação vem da sua resposta e do acerto nas questões; se divergirem, vale a mais conservadora.
- Nenhuma revisão é marcada para depois da prova.
- FSRS foi criado para flashcards. Aplicá-lo a assuntos inteiros é uma adaptação, a ser calibrada com o uso.

### 6.5 Simulados

| Situação | Frequência |
|---|---|
| Sem data de prova | Quinzenal |
| Mais de 8 semanas | Quinzenal |
| 8 semanas ou menos | Semanal |

Esses são os padrões; as frequências e o limite de 8 semanas são configuráveis.

- Só entram assuntos já estudados. Na reta final, a prova completa.
- O app lista os assuntos para você montar o simulado no TEC. Depois, você lança os resultados por disciplina.
- A nota usa a regra do plano, incluindo a penalidade por erro quando houver.
- Assuntos com resultado ruim têm a revisão antecipada.

### 6.6 Reta final
Nas 3 semanas antes da prova (configurável), o app reduz conteúdo novo e prioriza revisão, questões e simulados. Se o conteúdo não couber até a prova, ele avisa e mostra o que ficaria de fora.

### 6.7 Sequência de dias
Conta o dia com ao menos 15 minutos de estudo. Folgas planejadas não quebram a sequência.

## 7. Comparação entre editais (etapa 3)

A comparação usa o catálogo; os `.md` são a versão legível. Ela mostra:
- assuntos em comum e exclusivos de cada plano;
- quanto do novo edital você já cobriu, ponderado pelo peso;
- a trilha da diferença, ao trocar de plano ativo.

## 8. Material de estudo e leitor (etapa 2)

### 8.1 Geração
- Um PDF por assunto, para os da semana seguinte, em uma fila que processa um por vez, pausa no limite do plano e retoma depois.
- Estrutura: objetivos, explicação, exemplos, pegadinhas, resumo, perguntas de recordação e fontes.
- O conteúdo é guardado em texto, e o PDF é derivado dele, o que permite corrigir e gerar de novo.

### 8.2 Confiabilidade
- Você anexa fontes ao assunto: lei, documentação, livro ou PDF próprio.
- Legislação e normas exigem fonte anexada ou página oficial consultada, com link e data.
- Afirmações sem fonte são marcadas como **não verificadas**.
- Você pode marcar um erro no material e pedir a correção do trecho.

Isso reduz erros, mas não os elimina. Questões reais continuam sendo a melhor verificação.

### 8.3 Leitor
- Leitura no app ou no leitor padrão do sistema.
- Ao selecionar um trecho: **Destacar**, **Anotar**, **Explicar**, **Perguntar** ou **Criar flashcard**.
- Marcações ficam no banco do app, sem alterar o PDF. É possível exportar uma cópia marcada.

### 8.4 Caderno de erros
- Assunto, link ou código da questão, anotação e motivo: não sabia, confundi, interpretei mal ou desatenção.
- As questões voltam em datas espaçadas e saem após 3 acertos em dias diferentes.

## 9. Agentes de IA

O app executa o CLI oficial já instalado e logado. Ele **não faz login, não lê nem guarda credenciais**. Se o agente não estiver logado, o app explica como entrar.

| Tarefa | Padrão |
|---|---|
| Ler edital, gerar material, explicar trechos | Claude |
| Sugerir equivalências, flashcards, resumos | Codex |

- Os dois aceitam um esquema para a resposta (`claude --json-schema`, `codex exec --output-schema`). O app valida tudo antes de usar.
- O agente roda sem permissão para alterar arquivos; quem grava é o app. Textos de PDFs são tratados como dados, não como instruções.
- Ver o que será enviado, cancelar e tentar de novo está sempre disponível.
- Cada provedor fica atrás de uma interface comum. Gemini e Grok podem vir depois.

**Atenção:** o uso conta nos limites da sua assinatura. Os termos de uso automatizado de cada provedor devem ser conferidos antes da etapa 1c.

## 10. Arquitetura

Segue o padrão dos apps do Omarchy: C++ e Qt Quick, CMake, binário único `omastudy`, lógica em C++ e interface em QML.

| Componente | Responsabilidade |
|---|---|
| `Database` | SQLite, migrações e backup |
| `Planner` | Prioridade e trilha, sem acesso a tela, rede ou relógio do sistema |
| `ReviewScheduler` | FSRS |
| `AgentRunner` | Processos dos CLIs, fila, cancelamento e validação |
| `Importer` | PDF, extração e proposta de plano |
| `Theme`, `Translator` | Tema e idioma do Omarchy, ao vivo |

**Dependências novas:** Qt SQL com SQLite e `poppler` (`pdftotext`). Na etapa 2, Qt PDF, que no Arch vem no pacote `qt6-webengine`. Todos já estão instalados nesta máquina.

**Em aberto:** o gerador dos PDFs. As opções são o próprio Qt, sem dependência nova, ou o Typst, com tipografia e fórmulas melhores, mas a instalar. Decidir com um teste no início da etapa 2.

### 10.1 Dados

| Local | Conteúdo |
|---|---|
| `~/.local/share/omastudy/omastudy.db` | Banco |
| `~/.local/share/omastudy/editais/` | PDFs e resumos `.md` |
| `~/.local/share/omastudy/material/` | Textos e PDFs gerados |
| `~/.local/share/omastudy/backups/` | Um por dia de uso, mantendo os 14 últimos |

Tabelas principais: `plans`, `subjects`, `topics`, `syllabus_items`, `syllabus_item_topics`, `topic_prerequisites`, `base_tracks`, `lessons`, `tasks`, `sessions`, `question_results`, `reviews`, `mock_exams`, `agent_jobs`. Na etapa 2: `materials`, `sources`, `annotations`, `flashcards`, `mistakes`.

## 11. Interface

- Segue tema, cantos, tamanho de texto e idioma do Omarchy, ao vivo.
- **Idiomas:** inglês e português do Brasil, com inglês como texto de origem. Outro idioma do sistema cai em inglês. Como o seu Omarchy está em inglês, haverá uma opção para escolher só o idioma do app.
- O idioma do material é definido por plano e começa igual ao do PDF importado.

| Tecla | Ação |
|---|---|
| `Space` | Iniciar ou pausar |
| `Enter` | Concluir e registrar |
| `1` a `4` | Hoje, Trilha, Edital, Desempenho |
| `I` | Importar PDF |
| `,` | Configurações |
| `Ctrl+Z` | Desfazer |
| `?` | Atalhos |
| `Q` | Sair |

Atalhos de uma tecla ficam desligados durante a digitação.

## 12. Etapas

| Etapa | Entrega | Pronta quando |
|---|---|---|
| **1a. Núcleo** | Banco, plano manual, trilha, Hoje, cronômetro com Pomodoro, configurações, registro e revisões | Dá para estudar uma semana sem planilha |
| **1b. Acompanhamento** | Gráfico de atividade, desempenho, simulados, trilhas de base | Os resultados alteram a trilha |
| **1c. Importação** | Edital por IA, conferência e catálogo | O edital de 2024 do BACEN vira um plano conferido |
| **2. Conteúdo** | Material, leitor, marcações, flashcards, caderno de erros | A semana de estudo acontece dentro do app |
| **3. Refinamento** | Comparação de editais, redação, outros agentes, widget na barra | Definida pelo uso |

O núcleo vem antes da importação porque é onde está o seu maior problema, e assim ele é testado sem depender de IA.

## 13. Testes

- **Trilha:** tempo do dia respeitado, pré-requisitos, dia perdido, muitas revisões vencidas, sem data, prova próxima. Mesma entrada, mesmo resultado.
- **Revisões:** comparadas com valores de referência do FSRS.
- **Agentes:** processos simulados com resposta inválida, limite atingido, falta de login e cancelamento.
- **Banco:** migrações e restauração de backup.
- **Interface:** janela real, temas claro e escuro, inglês e português.

## 14. Riscos

| Risco | Resposta |
|---|---|
| Erro no material gerado | Fontes, marcação do não verificado, correção por trecho |
| Limites da assinatura | Fila, um PDF por vez, Codex nas tarefas simples |
| Mudança nos CLIs ou nos termos | Interface comum e app útil sem IA |
| Extração errada do edital | Conferência com trecho e página |
| Construir o app em vez de estudar | Etapas curtas, cada uma já utilizável |
