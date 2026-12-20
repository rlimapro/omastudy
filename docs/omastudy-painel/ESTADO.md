# Omastudy: estado do trabalho (20/12/2026)

Especificação 1.2 em `../omastudy-spec.md`. **Etapa 1a implementada, testada e instalada** (`~/.local/bin/omastudy`); código neste mesmo repositório, com cópia privada no GitHub (`rlimapro/omastudy`).

**Etapa 1c, primeira parte, pronta:** importar edital em PDF (tela Importar, `I`). Testada com o edital do BACEN 2024 (131 itens, todos localizados) e com uma chamada real pelo app. Falta nela: retificação, documentos acima de 400 mil caracteres, editais com dezenas de cargos (nunca testado) e o seletor de arquivos no desktop real.

**Etapa 1b pronta (20/12/2026):** simulados (`S` em Desempenho, ou na tarefa do dia), trilhas de base (`B` em Edital), acertos por disciplina, assuntos para reforçar, tipo de dia "simulado". Testes em `tests/mocks_tests.cpp`.

**Etapa 1d pronta (20/12/2026):** discursivas (`D` em Desempenho, ou na tarefa do dia): temas, escrita, correção, versões. Testes em `tests/essays_tests.cpp`; com o Claude real, `OMASTUDY_REAL=1 build/essays_tests theRealExaminer`.

**Etapa 2, primeira parte, pronta (20/12/2026):** caderno de erros, flashcards, resumos e revisão guiada (aba 5). Testes em `tests/notebook_tests.cpp`. 

**Etapa 2, segunda parte (material gerado e leitor de PDF): feita e depois removida a pedido do usuário (20/12/2026).** A teoria vem de fontes fora do app. O código está no commit `6639eab`.

**Casos de fronteira** revisados em 20/12/2026 por dois agentes; 40 correções.

## Falta na 1a
- Uso real por uma semana pelo usuário.
- Nunca conferido no desktop real: notificações e o foco ao clicar nelas, som, lembrete com o app fechado, suspensão da máquina.

## Próximas etapas
Próxima: **retificação da 1c**. Depois: 3 (comparar editais, outros agentes, widget da barra). Avisar o usuário antes de começar cada uma.

## Como trabalhar no código
- `bin/test` roda tudo; ver telas com `omarchy agent look app -- ./build/omastudy` (dados fictícios; `OMASTUDY_DEMO=empty|new|exam`).
- `OMASTUDY_DATA_DIR` usa outra pasta de dados e não mexe no timer do systemd.
- Importação nas telas: `OMASTUDY_IMPORT=<pasta com edital.pdf ou .txt, overview.json e syllabus.json>`; teste com o Claude real: `OMASTUDY_REAL=1 build/importer_tests theRealAgentAnswers`.

## Orientações do usuário
- Não quer tomar mais decisões de especificação.
- Linha de design aprovada; as cores seguem o tema ativo.
- Caso principal: sem data de prova, em ciclo de estudos.
- Guardar tudo em arquivos permanentes.
