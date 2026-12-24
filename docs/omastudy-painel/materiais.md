# Materiais (versão 2, 23/12/2026)

A ligação automática de PDFs a assuntos pelo Claude (versão 1, regras M1–M23) foi removida a pedido do usuário: era lenta e errava. O código antigo está no ramo local `arquivo/ligacao-4-etapas` e no histórico antes do commit `a2c3ce4`.

## Regras
- **M1.** Cada disciplina do plano pode ter uma pasta própria, escolhida no diálogo de pastas do desktop (portal). O plano pode ter uma pasta geral, que vale para todas as disciplinas. Um PDF dentro da pasta de uma disciplina é dela, mesmo que esteja também dentro da pasta geral.
- **M2.** As pastas são vigiadas: arquivos novos, mudados ou apagados aparecem sozinhos (só nomes e tamanhos; nada é lido).
- **M3.** O usuário liga PDFs a assuntos à mão (com a página, se quiser); o que ele liga é dele e a verificação nunca mexe.
- **M4.** "Verificar com IA" lê de cada PDF novo só o sumário (ou, sem sumário, os títulos e as primeiras linhas), localmente, e pergunta ao Claude quais assuntos cada arquivo ensina: "bem" ou "parcial". Até três perguntas ao mesmo tempo; ~25 PDFs por pergunta. Estimativa para 100 PDFs: 3 a 6 minutos (abaixo do limite de 10 minutos que o usuário pôs).
- **M5.** Cada arquivo lembra contra quais assuntos já foi visto (`shelf_files.checked_topics`). Um PDF novo ou mudado é perguntado contra todos os assuntos do seu escopo; um assunto novo do edital faz só os arquivos do seu escopo serem perguntados, e só sobre ele.
- **M6.** Um PDF que o usuário tirou de um assunto nunca volta pela verificação.
- **M7.** Cobertura de um assunto: "bem coberto" (algum PDF bem), "ligado por você", "em parte", "não coberto" (todos os PDFs do escopo vistos, nenhum ensina), "a verificar" (há PDF ainda não visto para ele) ou "sem pasta".
- **M8.** Uma verificação que falha guarda o que já foi respondido; o resto espera a próxima.
