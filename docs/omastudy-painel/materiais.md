# Materiais: os PDFs dos cursos ligados a cada assunto (21/12/2026)

O usuário estuda por PDFs de cursinho (Estratégia e outros). O app lê a pasta desses PDFs uma vez, devagar e em segundo plano, e liga cada assunto do edital às partes que o ensinam, para estudar e para revisar. O Claude faz a ligação; o usuário corrige à mão o que quiser.

Código: `src/library.{h,cpp}` (leitura, ligação, telas), `src/outline.{h,cpp}` (sumário e páginas), `src/schema/8.sql`, `src/ai/material_folders.*` e `src/ai/materials.*`, `src/MaterialsPage.qml`, `src/MaterialsPanel.qml`. Testes em `tests/materials_tests.cpp` e `materialsFromTheKeyboard` em `tests/edgewin_tests.cpp`.

## Regras

**M1. A pasta.** Por padrão `~/Documents/Concursos/Multimateriais`, com uma pasta por curso (o "pacote"): `BACEN/…`, `DATAPREV/…`. Muda em Configurações → Materiais; `~/` vale. A pasta padrão é guardada como "nenhuma escolha", para seguir a pasta pessoal.

**M2. Só leitura, só PDF.** Os arquivos nunca são copiados, movidos ou alterados. O texto sai do `pdftotext` (poppler), no computador, sem custo: as 6 primeiras páginas com layout (para o sumário) e o texto inteiro (para achar as páginas). Vídeos e outros arquivos são ignorados por enquanto. PDF sem texto (só imagem) ou ilegível fica de fora e aparece em "Deixados de fora".

**M3. O tipo pelo nome.** Livro ("apostila", ou o padrão `N. Título` dos pacotes novos), slides, mapa mental, resumo, questões, outro. Na ordem de um assunto, o livro vem antes de resumo, mapa e slides. O título é o nome do arquivo; quando o nome só diz a posição no curso ("Aula 03_007_Slide"), são as primeiras linhas da capa, até o sumário.

**M4. Cópias.** "Grifada" e "Simplificada" são a mesma aula do livro e vão com ele (o painel diz "também grifada"); arquivos com o mesmo texto contam uma vez. Cópias não são enviadas ao Claude.

**M5. O sumário.** Os PDFs não têm marcadores; o sumário impresso é lido numa das 6 primeiras páginas: linhas com pontilhado e número de página, ou numeradas sob "Sumário/Índice/Conteúdo". Partes de questões (questões comentadas, lista, gabarito, simulado) são marcadas e não são ligadas aos assuntos. Arquivo sem sumário vai inteiro, com o começo do texto, sem as saudações.

**M6. A página de cada parte.** A página impressa nem sempre é a do PDF: cada título é procurado no texto, como título de página, a partir da parte anterior. Um deslocamento só é usado quando a maioria das partes concorda. A parte vai até a página antes da seguinte.

**M7. Pastas e disciplinas.** Primeiro o Claude diz, pasta por pasta, de quais disciplinas do plano ela ensina algo (com os títulos dos arquivos e das partes), ou nenhuma. Pasta sem nada do edital não entra nas ligações e aparece em "Deixados de fora". Até 40 pastas por pedido.

**M8. Assuntos e partes.** Depois, disciplina por disciplina, o Claude recebe os assuntos (com o texto do edital) e as partes das pastas daquela disciplina (até 90 mil caracteres por pedido; o resto vai num pedido seguinte) e devolve as partes de cada assunto, de todos os cursos. "Parcial": a parte trata só de um pedaço do assunto. "Dúvida": o usuário deve conferir; vai para "Para ver" na página de Materiais. Modelo Sonnet, esforço médio, também nas pastas (com esforço baixo, pastas de Lógica e de Desenvolvimento ficavam de fora numa rodada e entravam na outra).

**M9. Estudar ou revisar.** O Passo Estratégico (pelo caminho ou pela capa), resumos e mapas mentais são "para revisar"; o resto, "para estudar". A tarefa de teoria abre o primeiro "para estudar"; a revisão e as questões abrem o primeiro "para revisar", ou o livro se não houver.

**M10. Curso principal.** O plano tem um curso principal: o escolhido em Materiais, ou o pacote cujo nome está no nome do plano, ou o que mais cobre. Os PDFs dele vêm primeiro; os de outro curso trazem "Complementado · <curso>". A página de Materiais conta, por disciplina, os assuntos com material e quantos usam outro curso.

**M11. À mão.** No painel do assunto (`M` em Hoje, no assunto e em Materiais → Enter): Enter abre, `N` liga uma parte procurando pelo título (sem acento), `E` troca estudar/revisar, `C` confirma a dúvida, `Del` tira. Tudo se desfaz com Ctrl+Z. Uma ligação tirada fica marcada e o Claude não a devolve nas leituras seguintes; ligar de novo à mão a recupera.

**M12. Abrir na página.** Pelo leitor de PDF padrão do sistema: Papers, Evince, Atril e Xreader com `-i` (página do PDF), Okular `-p`, Zathura `-P`; outro leitor abre o arquivo no começo. Arquivo que saiu da pasta aparece riscado, "fora da pasta", e avisa em vez de abrir.

**M13. Avisos.** Sem travar o app: pasta inexistente, pasta vazia, nenhum PDF, nada a ver com o edital, sem `pdftotext`, plano sem edital, Claude indisponível (pausa; "Continuar" retoma de onde parou). A pasta inexistente já aparece em Configurações. Sem plano não é aviso: os PDFs ficam lidos e a página diz para voltar e apertar Espaço quando houver plano.

**M14. Ler de novo.** Só arquivos novos ou alterados (tamanho e data) são lidos; os que saíram da pasta saem do índice. Os assuntos já ligados só são enviados de novo com as partes de arquivos novos. Pausa a qualquer momento; o que já foi lido fica. Ao fim, notificação "Materiais ligados" se o app não estiver em foco.

**M15. Discursivas.** No passo das pastas, o Claude também marca as que ensinam a escrever a discursiva ou trazem temas para treinar. O material dessas pastas é do plano, não de um assunto: aparece na tarefa de discursiva do dia (`M` em Hoje, ou "Material de discursiva" nos detalhes), em Discursivas (`L`) e em Materiais ("Ver"), e abre na primeira página. Se a pasta também tratar de disciplinas do edital (rodadas de temas de TI), as partes dela entram também nesses assuntos.

**M16. O que o Claude vê das disciplinas.** No passo das pastas vai a lista inteira de assuntos de cada disciplina (até 80). Com só o começo da lista, pastas como Desenvolvimento de Software (Java, Git, DLT) ficavam de fora numa rodada e entravam na outra. Na dúvida, o Claude inclui a disciplina, porque o passo seguinte confere parte por parte.

**M17. Edital atualizado.** Quando uma retificação ou um edital novo muda o plano, os assuntos novos são procurados sozinhos, sem o usuário pedir, desde que o plano já tenha sido ligado uma vez; só eles vão ao Claude. Se mudaram as disciplinas, o passo das pastas é refeito (1 a 2 pedidos), porque uma disciplina nova não teria pasta. Assuntos que continuam no plano mantêm as ligações, inclusive as feitas à mão. Os que saem do edital somem das telas, e as ligações deles ficam guardadas caso voltem.

**M18. A pasta é vigiada.** Depois da primeira leitura feita pelo usuário (mesmo sem plano), o app percebe sozinho, pelo sistema (inotify, via `QFileSystemWatcher`), quando um PDF ou uma pasta entra ou sai. Ele espera 30 segundos sem mudanças, para uma cópia ou um download terminar, e então faz a leitura incremental (M14): os removidos saem do índice, e os novos só vão ao Claude se o plano já foi ligado uma vez; senão ficam lidos, esperando o usuário apertar Espaço. Ao abrir, confere o que mudou com o app fechado. A notificação "Materiais ligados" só aparece quando o Claude foi chamado.

**M19. Sem plano, e a página no menu.** Materiais é o item `6` do menu lateral, sempre disponível, também sem plano (boas-vindas puladas). A página mostra a pasta num campo editável (`E` foca; em branco volta à padrão), a data da última leitura ("Última leitura em …", guardada em `app_state.materials_checked`) e, durante a leitura ou a ligação, uma barra com o tempo gasto e quanto falta: na leitura, pelo ritmo dos arquivos; na ligação, pelo ritmo das disciplinas, com 20 s por disciplina como primeira estimativa.

**M20. A primeira ligação é perguntada (22/12/2026, a pedido do usuário).** Com a pasta já lida (`materials_checked`), um plano com assuntos e nunca ligado faz o app perguntar uma vez, fora de sessão, importação ou outro painel: "Ligar seus PDFs aos assuntos?", com "Ligar agora" (Enter) e "Agora não" (Esc). "Agora não" grava `materials_not_now:<plano>` e não pergunta de novo; a ligação fica em Materiais (`6`, Espaço) ou no botão "Ligar agora" do painel `M` de um assunto, que também explica que os PDFs foram lidos e não ligados, e mostra o andamento enquanto a ligação corre. Depois da primeira ligação, PDFs e assuntos novos seguem ligados sozinhos (M18).

**M21. O que há dentro de cada parte (22/12/2026, a pedido do usuário).** O sumário só traz títulos gerais: SAML e OAuth ficam dentro de "Autenticação e Seus Mecanismos". Na leitura, do mesmo texto já extraído, o app guarda para cada parte (sem sumário: o arquivo inteiro) até 30 termos técnicos (duas maiúsculas ou mais: SAML, OAuth, GraphQL), com a página onde aparecem primeiro, e até 20 subtítulos (linhas curtas e sozinhas, com cara de título, sem cabeçalho de questão nem cabeçalho de página), em `material_terms`. Na ligação, cada parte vai ao Claude com "dentro:" e seus termos mais raros no conjunto dos PDFs (6 a 15, mais 3 a 10 subtítulos, conforme o tamanho), e ele pode indicar a página em que o assunto começa. Assunto que fica sem material é procurado, no computador, pelas siglas e pelo nome nos termos das pastas da disciplina; o que for achado entra na página, até 3 cursos, a teoria antes do resumo e o curso principal à frente. O peso do achado decide o "conferir": um subtítulo com o nome do assunto, ou suas palavras ditas 6 vezes ou mais numa parte de teoria, é a parte ensinando o assunto e entra sem conferir; poucas menções, ou só um resumo, entram para conferir. Parcial quando parte das siglas do assunto não aparece. Uma parte de uma página com a seguinte começando na mesma página é o título sobre o que vem abaixo ("Código de Ética", depois "1.1 Código de Ética - Teoria"): a primeira do arquivo vai até o fim da teoria, as outras até o fim da parte de baixo; antes disso o capítulo era ligado como sua primeira página. PDFs já lidos são acertados uma vez (`materials_spans`), com as ligações feitas a eles, e ganham os termos de novo. Medido na ligação completa do plano do BACEN com o Claude (amostras de 60 ligações conferidas à mão): 68% ensinando o assunto antes dessa correção, 85% depois; erradas, 2% nas duas. PDFs lidos antes disso ganham os termos uma vez, sem contar como novos; um plano já ligado então pergunta de novo só pelos assuntos que tinham ficado sem nada, uma vez (`materials_terms:<plano>`).

## Custo medido

Rodada real de 21/12/2026, numa cópia do banco com o plano do BACEN (11 disciplinas, 131 assuntos) e a pasta Multimateriais (973 PDFs, 4,4 GB):
- Leitura local: cerca de 3,5 minutos (780 PDFs, 193 cópias, 3.563 partes), sem custo.
- Ligação: 13 pedidos ao Claude (1 de pastas e 1 a 2 por disciplina), cerca de 2,5 minutos.
- Plano: a janela de 5 horas foi de 17% a 26% com as duas rodadas e o trabalho de programação no mesmo plano; a semana foi de 59% a 60%. Uma leitura completa custa no máximo uns 5% da janela de 5 horas e menos de 1% da semana.
- Resultado: 122 de 131 assuntos com material, 58 complementados por outro curso, 1.177 ligações, 92 marcadas para conferir. Sem material: comunicação dos atos administrativos, oferta e demanda, SAML/OAuth2/OIDC, privacidade por padrão, tratamento de incidentes, IaC, monitoramento, Puppet/Ansible e, numa das rodadas, redes LAN/WAN/SDN (o Claude varia entre rodadas nos casos de fronteira).
- Rodada final, depois de M15 e M16: 123 de 131 assuntos com material, 1.251 ligações, 88 para conferir; Discursivas virou material de discursiva; só o Inglês da Dataprev ficou de fora.

## Otimização (21/12/2026)
- Os capítulos vão ao Claude agrupados sob o seu arquivo (linha ARQUIVO com curso, pasta e nome, uma vez), em vez de repetir curso, pasta e arquivo em cada capítulo; arquivos só de questões não vão. Estimativa: cerca de 40% menos texto enviado (rodada real: 13 pedidos, 459 mil caracteres no total).
- A leitura local usa metade dos núcleos (de 2 a 6 pdftotext ao mesmo tempo, em vez de 3): de cerca de 210 s para 134 s com os 973 PDFs.
- Qualidade conferida numa rodada real: 125 de 131 assuntos com material (antes 123), 1.249 ligações (antes 1.251), 85% delas idênticas às da rodada anterior; o resto é a variação normal do Claude.
- O que pesa agora: 350 arquivos de slides da Dataprev sem sumário (85 mil caracteres). Ficam, porque servem de complemento e não há como saber de antemão quais repetem a apostila.
- A importação do edital já faz triagem com Sonnet de esforço baixo antes do Opus; roda uma vez por edital, e não foi mexida.
