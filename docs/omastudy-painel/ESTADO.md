# Omastudy: estado do trabalho (23/12/2026)

**Versão 2 (23/12/2026):** materiais viraram pastas do usuário por disciplina ou do plano, com ligação manual e verificação de cobertura pelo Claude (regras em `materiais.md`); visual refeito (`visual.md`: Inter, cards, ícones, atalhos ocultos); ofensiva estilo Duolingo (15 min por dia, gelo a cada 7 dias, até 2); nota estimada e tendência de acertos em Desempenho. Simulação de um mês: `OUT=<arquivo> build/month_tests`.

Especificação 1.2 em `../omastudy-spec.md`. **Etapa 1a implementada, testada e instalada** (`~/.local/bin/omastudy`); código neste mesmo repositório, com cópia privada no GitHub (`rlimapro/omastudy`).

**Etapa 1c pronta (20/12/2026):** importar edital em PDF e atualizar o plano com uma retificação ou um edital novo (`I`). Testes em `tests/importer_tests.cpp`; com o Claude real e uma cópia do banco, `OMASTUDY_REAL_DB=<pasta> OMASTUDY_REAL_PDF=<pdf> build/importer_tests theRealAmendment`. Nunca testado: edital acima de 400 mil caracteres de verdade.

**Etapa 1b pronta (20/12/2026):** simulados (`S` em Desempenho, ou na tarefa do dia), trilhas de base (`B` em Edital), acertos por disciplina, assuntos para reforçar, tipo de dia "simulado". Testes em `tests/mocks_tests.cpp`.

**Etapa 1d pronta (20/12/2026):** discursivas (`D` em Desempenho, ou na tarefa do dia): temas, escrita, correção, versões. Testes em `tests/essays_tests.cpp`; com o Claude real, `OMASTUDY_REAL=1 build/essays_tests theRealExaminer`.

**Etapa 2, primeira parte, pronta (20/12/2026):** caderno de erros, flashcards, resumos e revisão guiada (aba 5). Testes em `tests/notebook_tests.cpp`. 

**Etapa 2, segunda parte (material gerado e leitor de PDF): feita e depois removida a pedido do usuário (20/12/2026).** A teoria vem de fontes fora do app. O código está no commit `6639eab`.

**Materiais (21/12/2026):** os PDFs dos cursos em `~/Documents/Concursos/Multimateriais` (muda em Configurações) são lidos uma vez e ligados a cada assunto pelo Claude, para estudar e para revisar, com complemento entre cursos; `M` em Hoje, no assunto e no Edital. Regras M1–M22 em `materiais.md` (M22, de 23/12/2026: o Claude confere as ligações em dúvida, `C` em Materiais; teste real `OMASTUDY_REAL_CHECK=<pasta com cópia do omastudy.db> OMASTUDY_REAL_MATERIALS=<pasta> OUT=<arquivo> build/materials_tests theRealCheck`); desde 22/12/2026 Materiais é a aba `6` (Configurações `7`), funciona sem plano e mostra a pasta editável, a última leitura e o tempo que falta. As boas-vindas podem ser puladas (U64), e tarefas demoradas mostram barra com estimativa (U65); o material de discursiva aparece na tarefa de discursiva e em Discursivas (`L`). Teste real (gasta o plano): `OMASTUDY_REAL_LINKING=<pasta com cópia do omastudy.db> OMASTUDY_REAL_MATERIALS=<pasta> PLAN=<id> OUT=<arquivo> QTEST_FUNCTION_TIMEOUT=21600000 build/materials_tests theRealLinking`.

**Casos de fronteira** revisados em 20/12/2026 por dois agentes; 40 correções.

## Falta na 1a
- Uso real por uma semana pelo usuário.
- Nunca conferido no desktop real: notificações e o foco ao clicar nelas, som, lembrete com o app fechado, suspensão da máquina.

## Próximas etapas
Da **3**, estão prontos o widget da barra (`plugin/`), a comparação de editais e o concurso-fim (testes em `tests/goal_tests.cpp`). O Codex responde quando o plano do Claude passa de 90% (testes em `tests/agent_tests.cpp`). Layout refeito em 20/12/2026 (fim de `ux.md`). **Não resta etapa planejada**: o próximo passo vem do uso. Avisar o usuário antes de começar cada uma.

## Como trabalhar no código
- `bin/test` roda tudo; ver telas com `omarchy agent look app -- ./build/omastudy` (dados fictícios; `OMASTUDY_DEMO=empty|new|exam`).
- `OMASTUDY_DATA_DIR` usa outra pasta de dados e não mexe no timer do systemd.
- Importação nas telas: `OMASTUDY_IMPORT=<pasta com edital.pdf ou .txt, overview.json e syllabus.json>`; teste com o Claude real: `OMASTUDY_REAL=1 build/importer_tests theRealAgentAnswers`.

## Orientações do usuário
- Não quer tomar mais decisões de especificação.
- Linha de design aprovada; as cores seguem o tema ativo.
- Caso principal: sem data de prova, em ciclo de estudos.
- Guardar tudo em arquivos permanentes.
