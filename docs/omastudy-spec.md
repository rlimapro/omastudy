# Omastudy: especificação 1.2

20/12/2026 · etapas 1a, 1b, 1c, 1d e 2 implementadas. A 1.1 acrescentou discursivas, notificações e escolha do cargo. A 1.2 acrescenta o caderno de erros com o texto da questão e a revisão guiada (etapa 2).

Este documento diz **o que** o app faz. Os detalhes de implementação ficam nos anexos, em `omastudy-painel/`:

| Anexo | Conteúdo |
|---|---|
| [trilha.md](omastudy-painel/trilha.md) | Ciclo, revisões, fórmulas, pseudocódigo, simulação |
| [arquitetura.md](omastudy-painel/arquitetura.md) | Decisões técnicas, banco de dados, classes, testes |
| [schema.sql](omastudy-painel/schema.sql) | Banco de dados, pronto para usar |
| [ia.md](omastudy-painel/ia.md) e [esquemas/](omastudy-painel/esquemas/) | Agentes, importação, material, segurança |
| [ux.md](omastudy-painel/ux.md) | Mapa de telas, estados, fluxos, teclas, cores |
| [arbitragem.md](omastudy-painel/arbitragem.md) | Desempate das divergências |

O protótipo está em [omastudy-prototipo/](omastudy-prototipo/). Em caso de conflito, vale: arbitragem, este documento, anexos, protótipo. Os `debate-*.md` são só histórico.

## 1. Objetivo

O Omastudy transforma um edital, ou outro programa de estudo, em um plano diário. Ele responde: **o que eu estudo agora?**

É um app pessoal, local, de um único usuário. Substitui as planilhas; o material de teoria vem de fora do app.

**Fora do escopo:** banco de questões, integração com o TEC Concursos ou similares (os resultados são digitados), nuvem, celular e vários usuários.

## 2. Princípios

1. **A IA interpreta, o app agenda.** A trilha sai de um cálculo local, previsível e sem tokens.
2. **Nada da IA entra sem conferência.**
3. **Funciona sem IA e sem internet.**
4. **Atraso não vira dívida.** A fila continua de onde parou.
5. **Toda sugestão se explica.** Cada tarefa mostra o motivo.

## 3. Conceitos

| Conceito | Definição |
|---|---|
| **Plano** | Um edital e cargo. Tem data de início e, se houver, data da prova. Só um fica ativo. |
| **Disciplina** e **assunto** | Vêm de um catálogo único. O progresso é do assunto e vale para todos os planos. |
| **Domínio** | Nota de 0 (nunca vi) a 5 (domino) dada por você. Aos poucos, o desempenho real a substitui. |
| **Foco** | 25 minutos de estudo, por padrão. Unidade do planejamento. |
| **Volta** | Uma passagem pelo ciclo de estudos. |
| **Vez** | A entrada de uma disciplina na fila da volta. |
| **Trilha de base** | Conteúdo fora do edital, como matemática básica, com aulas em ordem. |

## 4. Como a trilha funciona

### 4.1 Ciclo de estudos, o modo principal
- Sem data de prova, o app monta uma **fila de disciplinas**. Com 10 disciplinas, uma volta tem cerca de 31 focos, perto de uma semana.
- Mais peso e menos domínio dão mais tempo. Disciplinas com nota 0 ou 1 entram até 4 vezes por volta, em sessões curtas.
- Nenhuma disciplina fica presa a um dia da semana. Dia perdido não muda a fila.
- Os pesos são recalculados na volta seguinte. Mudar nota, edital ou data começa uma nova volta.

### 4.2 Com data de prova
- O app compara os focos disponíveis até a prova com os necessários.
- Se não couber, os assuntos de menor retorno passam de **completo** a **essencial** (25 min de teoria e 25 de questões). Se ainda faltar espaço, ficam **fora**, sempre listados.
- Incluir, mudar ou remover a data não altera o progresso.
- **Reta final**, nas 3 últimas semanas por padrão: nada novo, mais revisão. Na última semana, só revisão, questões e simulado.

### 4.3 O dia
1. Tarefas fixadas por você, simulado e aula de base.
2. Revisões vencidas, em geral até 40% do tempo.
3. Vezes da fila, até **4 disciplinas** por dia.

A lista de hoje não muda sozinha. Você pode adiar, trocar, pular, fixar, mudar as horas do dia ou estudar mais. O dia vira às 4h da manhã.

| Dia, por padrão | Tempo com pausas | Tipo |
|---|---|---|
| Segunda a sexta | 4h30 (8 focos, 3h20 de estudo) | Normal |
| Sábado | 5h | Simulado, quando houver; senão, normal |
| Domingo | 2h | Leve: só revisões |

### 4.4 Revisões
O algoritmo FSRS-6 agenda cada assunto, com intervalo máximo de 60 dias. A avaliação combina sua resposta (errei, difícil, bom, fácil) com o acerto nas questões, e vale a mais conservadora. Três "errei" seguidos reabrem a teoria.

**Hoje** o app define o assunto, o dia e o tempo (cerca de 12 minutos); o estudo é por sua conta.

**Na etapa 2, a revisão é guiada**, nesta ordem, e cada parte só aparece se existir:
1. **Flashcards** do assunto, para lembrar antes de ler.
2. **Questões que você errou** nele, com o seu raciocínio da época.
3. **Resumo curto**, com destaque para o que você costuma errar.

As questões novas continuam no TEC, e o registro no fim não muda.

### 4.5 Simulados
- Quinzenais no pré-edital; semanais depois que o edital sai.
- O primeiro vem quando 20% do peso do edital estiver em revisão.
- O app lista os assuntos, você faz no TEC e lança o resultado. A nota segue a regra do edital, inclusive o desconto por erro.

### 4.6 Cronômetro
- **Pomodoro** (25, 5 e 15 minutos, pausa longa a cada 4 focos) ou **livre**. Simulados usam o livre.
- Só o foco conta como estudo. Fechar o app pausa e salva.
- Notificação e som opcional no fim de cada período (4.9).

### 4.7 Motivação
Gráfico anual no estilo do GitHub, sequência de dias (15 minutos bastam; folga não quebra), progresso da volta e evolução por disciplina.

### 4.8 Discursivas
- Uma a cada 14 dias, semanal nas últimas 8 semanas, só se o edital tiver prova discursiva. Treino avulso, sempre que quiser.
- **Tema:** você insere o seu ou pede 3 sugestões, feitas a partir do edital e no formato da prova.
- **Correção pelo Claude:** pontos por aspecto, erros de português marcados no texto com a correção, o que conferir e até 3 melhorias. O app calcula a nota com a regra do edital, e você pode recusar um erro.
- Dá para reescrever o mesmo tema e comparar as versões.
- A nota é **estimativa**, e a correção não altera o domínio dos assuntos.

### 4.9 Notificações
- **Pomodoro:** fim do foco, fim do intervalo, tarefa concluída e sessão esquecida em pausa.
- **Lembrete da noite:** mesmo com o app fechado, só se você ainda não estudou no dia, dizendo por onde começar (ou quanto falta para manter a sequência). No máximo 1 por dia, e nenhum em folga. Não há horário fixo para começar a estudar: a rotina define só as horas de cada dia (22/12/2026, a pedido do usuário).
- **Edital:** fim da inscrição e do pagamento. **IA:** leitura ou correção pronta.
- Cada grupo pode ser desligado.

## 5. Telas

| Tela | Para quê | Etapa |
|---|---|---|
| **1 Hoje** | Tarefas, cronômetro, volta e semana | 1a |
| **2 Trilha** | A fila da volta e a previsão dos próximos dias | 1a |
| **3 Edital** | Disciplinas, assuntos, situação e domínio | 1a |
| **4 Desempenho** | Atividade, acertos, assuntos fracos, simulados, discursivas | 1a, 1b e 1d |
| **5 Conteúdo** | Materiais, flashcards e caderno de erros | 2 |

Há no máximo três níveis de profundidade, e `Esc` sempre volta. Navegar nunca interrompe a sessão. O app é usável inteiro pelo teclado.

O visual segue o tema, os cantos e o tamanho de texto do Omarchy, ao vivo. As cores são ajustadas para manter o contraste em qualquer tema, e cada tipo de tarefa tem forma e nome, não só cor. Idiomas: inglês e português do Brasil, seguindo o sistema ou escolhido no app.

## 6. Importar o edital (etapa 1c)

1. Você escolhe o PDF. O Claude identifica o concurso: tipo, órgão, banca, vagas, taxa, datas e **todos os cargos**.
2. O app presume o cargo mais próximo de **desenvolvimento de software** e sempre pergunta: "Este é o seu cargo?" Você confirma, escolhe outro na lista ou digita. A área presumida pode ser mudada em Configurações.
3. Só então o Claude lê provas, disciplinas, itens, pontuação e regras da discursiva **desse cargo**: os conhecimentos básicos comuns e os específicos dele.
4. O app procura cada trecho no PDF original. O que não for encontrado, ou sobrar sem dono, vira pendência.
5. O Codex sugere quais assuntos já existem no catálogo.
6. Você resolve as pendências, dá as notas de domínio e confirma.

Uma retificação, ou o edital novo completo, atualiza o plano ativo: o app mostra cada mudança, antes e depois, e só aplica o que você confirmar. O que já foi estudado fica. Sem IA, é possível colar a lista de assuntos ou digitar tudo. O app também grava, sem IA, um resumo de cada edital em `~/.local/share/omastudy/editais/<plano>.md`, com disciplinas, pesos, assuntos e datas.

## 7. Material e leitor (removido)

**Removido em 20/12/2026, a pedido do usuário:** o app não gera material de estudo nem abre PDFs para leitura. A teoria vem de outras fontes, fora do app. Ficam o caderno de erros, os flashcards, os resumos e a revisão guiada. Onde outro trecho ou anexo citar material, leitor ou anotações, vale esta seção.

### 7.1 Caderno de erros
- **Só as questões erradas entram.** As demais ficam no TEC, e no app vão apenas as quantidades.
- **Onde anexar:** ao registrar questões ou revisão no dia a dia, ao lançar simulado, ou depois, pela tela do assunto.
- **Como:** colando o texto, uma ou várias de uma vez, com enunciado e alternativas. `#` vem antes de cada enunciado, `*` antes da alternativa certa (ou de Certo/Errado) e, se quiser, `x` antes da que você marcou. O app mostra o que entendeu antes de salvar.
- **Opcionais:** resposta certa, a que você marcou, motivo, link e **o seu raciocínio** ao errar. Anexar nunca é obrigatório.
- **Volta** em 2, 7 e 21 dias e sai após 3 acertos seguidos, em dias diferentes. Se o assunto estiver em revisão no dia, a questão aparece dentro da revisão.

### 7.2 Erros como prioridade
- Flashcards e resumos de um assunto partem **primeiro dos seus erros** e do seu raciocínio.
- Isso só acontece **quando você pede**, com a quantidade de erros que será enviada e a opção de não enviar.
- Vão só os erros daquele assunto, dos não resolvidos para os resolvidos, com limite de tamanho, para gastar poucos tokens.
- O resumo é gerado uma vez e guardado. Com erros novos, o app oferece refazer; nunca refaz sozinho.

## 8. Comparação entre editais e concurso-fim

Antes de criar o plano de outro concurso, o app mostra os assuntos em comum, os exclusivos de cada um e quanto você já estudou. O Claude pode apontar assuntos iguais com nomes diferentes; você confirma cada par.

- **Mesmo concurso, edital novo:** o plano é atualizado, e o que você estudou fica.
- **Outro concurso:** você foca nele ou só o guarda. O **concurso-fim** continua marcado, e as revisões dele seguem quando o dia tem espaço (configurável, ligado por padrão).
- **Depois da prova do outro concurso,** o app pergunta se quer voltar o foco para o concurso-fim. O que só a outra prova pedia sai dos seus dias.

## 9. Agentes de IA

- O app executa os programas oficiais `claude` e `codex`, já logados por você. Não faz login nem toca em credenciais, e não usa chave de API.
- Os agentes rodam isolados e sem ferramentas. A exceção são os temas de atualidades, que só pesquisam na web.
- O Claude responde. Com o plano dele acima de 90%, ou no limite, o Codex responde no lugar, e o app avisa (configurável).
- Toda execução nasce de um clique seu. Se nenhum dos dois puder responder, o app informa quando o limite volta.

**Termos de uso:** nenhuma página oficial aprova este app em particular. Que o uso pessoal seja permitido é inferência, e o risco maior está no Codex. Se ele deixar de servir, o Claude assume; se nenhum servir, você copia o pedido e cola a resposta.

## 10. Técnica e dados

- C++ e Qt Quick, CMake, no padrão dos apps do Omarchy. Projeto em `~/Work/omastudy`.
- SQLite em `~/.local/share/omastudy/`, com backup diário (14 últimos), restauração e desfazer de 50 ações.

## 11. Etapas

| Etapa | Entrega | Pronta quando |
|---|---|---|
| **1a. Núcleo** | Banco, plano manual ou colado, ciclo, Hoje, Trilha, Edital, cronômetro, revisões, notificações, configurações, backup | Dá para estudar uma semana sem planilha |
| **1b. Acompanhamento** | Desempenho completo, simulados, trilhas de base | Os resultados mudam a volta seguinte |
| **1c. Importação** | Edital por IA, conferência, retificação, fila da IA | O edital do BACEN de 2024 e sua retificação viram um plano conferido |
| **1d. Discursivas** | Temas, escrita, correção, histórico | Um tema do BACEN é escrito, corrigido e reescrito no app |
| **2. Conteúdo** | Caderno de erros, flashcards e resumos a partir dos erros, revisão guiada | Uma semana de estudo acontece dentro do app |
| **3. Refinamento** | Comparação, outros agentes, widget na barra | Definida pelo uso |

## 12. Limites conhecidos

- A simulação validou a **distribuição do tempo**, não o aprendizado.
- A ordem da fila é firme; os **dias são previsão**. Na simulação, só 54% das disciplinas previstas para 3 dias à frente se confirmaram.
- Com faltas, RLM ficou em média a cada 3,6 dias, mas chegou a 13 dias sem teoria ou questões no pior caso. Sem faltas, o pior foi 8.
- O tempo das discursivas, cerca de 4% do total, não entrou na simulação.
- Os tempos de teoria (100 minutos para assunto difícil) são estimativas, a recalibrar após 4 semanas de uso.
- "Com fonte" prova que o trecho existe, não que a explicação está correta.

**Ainda sem teste:**

| O quê | Quando testar |
|---|---|
| Suspensão, som, foco da janela e lembrete com o app fechado | 1a |
| Qualidade e constância da correção de discursivas | Início da 1d |
| Edital com dezenas de cargos | Início da 1c |
| Qualidade da leitura do edital pela IA e mensagens reais de limite | 1c |
