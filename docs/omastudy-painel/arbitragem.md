# Arbitragem final

Vale sobre qualquer parecer ou debate. O que os debates resolveram sem conflito entre si está aceito como escrito; R1 a R25 (debate-trilha.md) estão aceitos. Aqui só os impasses.

| Nº | Assunto | Decisão | Motivo |
|---|---|---|---|
| F1 | `Q` com foco rodando (D17 × X22) | **Não pergunta.** Pausa, salva e fecha com `window.close()`, nunca `Qt.quit()`. | Nada se perde; perguntar só atrasa. |
| F2 | Desfazer um registro (D10 × X5) | A sessão some e a tarefa volta a planejada; refazer devolve. Corrigir é editar a sessão. `active_session` fica fora do desfazer. | Mais simples, e já testado. |
| F3 | Tempo medido (D18 × X7) | Só o tempo final. Sem cronômetro: `timer_mode = 'manual'`. Sem `measured_secs`. | Um número só. |
| F4 | Tipos de tarefa | `theory`, `questions`, `review`, `lesson`, `mock`, `mock_fix`, `practice`. Sem `express`, `cards` e `mistakes`. `practice` não tem assunto, até 1 foco por dia, antes das revisões e dentro do teto delas. | R5, R8. |
| F5 | Profundidade | "Essencial" e "fora" ficam em `cycle_topics`. | R5, R7. |
| F6 | Tipo do dia | Por dia da semana, na Rotina. `H` muda só as horas da data. Sem `day_overrides.kind`. | R9. |
| F7 | Nº de alternativas | Pergunta obrigatória na importação e no plano manual, sem valor presumido. Nenhum "5" padrão. | R12. |
| F8 | Desconto por erro | Gravado negativo ou zero; a nota é soma simples. | R11. |
| F9 | Relevância por assunto | Não existe. Sem `plan_topics`. O tamanho (curto, normal, longo) fica e a IA o sugere. | R13. |
| F10 | Juntar e dividir assuntos | Só na Conferência, antes de haver histórico. Sem `merged_into`. | X43. |
| F11 | Ligação com o catálogo | Automática só para nome igual na mesma disciplina. Nome igual em outra disciplina é dúvida. Disciplinas ligam por nome normalizado ou por confirmação. | D41, D42. |
| F12 | Importações | Tabela `imports`, com `kind` e estados que incluem `needs_role` e `failed`. | D32, X28. |
| F13 | Estados de `agent_jobs` | Os de I10, explícitos (`paused_limit`, `needs_action`...), mais `awaiting_reply` para o modo manual. | Evita decifrar `error_code`. |
| F14 | Processos | Na 1c, um. Na etapa 2, até dois: um interativo e um de lote. Nunca dois do Codex. | D7, debate-ia. |
| F15 | Fechar a janela com IA rodando | O interativo é cancelado; o lote atual termina sem janela, dentro do tempo máximo; nada novo começa. Reabrir mostra a mesma janela. | D4 a D6. |
| F16 | "Antes de enviar" | Passo fixo só na primeira importação; depois, link "Ver o que será enviado". O botão do lote mostra a quantidade. | Um clique a menos, sem esconder nada. |
| F17 | Material | Blocos JSON no banco (`materials.content`), texto em Markdown com LaTeX. Typst gera o PDF. Sem `material_citations` e `plan_facts`. `materials.block_map` liga página e altura ao bloco. | D1, D2, debate-ia. |
| F18 | Lote de material | Sai da fila do ciclo: "Gerar material dos próximos assuntos (n)", até 10. | R16. |
| F19 | Cores | Regra e valores de UX, contra o pior fundo. Nomes em inglês. Classe `Roles`, exposta como `roles`; `palette` colide com o Qt Quick. | D20, seção 4 de debate-ux. |
| F20 | Foco | Botões com `Qt.TabFocus`; atalhos desligados com controle focado por `Tab`. | D19 (testado), X21. |
| F21 | Backup | Banco: diário, com restauração, desde a 1a. Arquivos junto, na etapa 2. | X47. |
| F22 | Catálogo em português | `pt.json`. | D21 (testado). |
| F23 | Retificação | Linhas com antes e depois, já marcadas; nada vale até confirmar a tela. | X29 e princípio 2. |
| F24 | Disciplinas por dia | Até 4. Revisões, base, simulado e prática não contam. | T29. |
| F25 | Intervalo longo de RLM no pior caso, com faltas | **Aceito como está.** A proteção de 7 dias foi simulada e descartada: com 120 sementes, RLM foi de 9,3 para 9,2 dias de média, sem melhora no pior caso, e criou picos em outras disciplinas. Sem faltas, o pior caso de RLM é 8 dias. | Regra sem efeito só acrescenta complexidade. |
| F27 | Discursivas | Saem da etapa 3 e viram a **1d**, com tarefa própria (`essay`), grade fixa por tema e nota calculada pelo app. | Pedido do usuário; no BACEN 2024 valem 80 de 200 pontos. Dispensa Typst e material. |
| F28 | Cargo do edital | Duas leituras. O app presume a área de desenvolvimento de software e **sempre pergunta**. | Pedido do usuário; testado com o BACEN. |
| F29 | Lembrete de estudo | Timer do systemd, sem processo residente; no máximo 2 por dia. | O app costuma estar fechado na hora do lembrete. |
| F26 | Teste da retificação do BACEN | Fica como caso de aceite da 1c. | Não conferida pela trilha. |
