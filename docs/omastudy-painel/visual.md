# Omastudy: linguagem visual (versão 2, 23/12/2026)

O usuário pediu um app "elegante e refinado, como os feitos com Electron ou React", que ainda siga as cores do tema do Omarchy. O app deixa de ser ensinado pelo teclado: os atalhos continuam funcionando, mas não aparecem mais (o `KeyCap` não desenha nada), e tudo pode ser feito com o mouse.

## Fundação (não mudar sem combinar)
- `Ui.qml` (singleton): tamanhos e tokens. Tipografia: `Ui.family` (Inter), `Ui.displayFamily` (Inter Display, títulos), tamanhos `Ui.caption`, `Ui.small`, `Ui.base`, `Ui.heading`, `Ui.title`, `Ui.display`. Cantos: `Ui.corner` (controles, linhas), `Ui.radius` (cards), `Ui.panelRadius`. Cores derivadas: `Ui.line`, `Ui.lineStrong` (bordas), `Ui.hover`, `Ui.raised` (fundo de card), `Ui.sunken`. Durações: `Ui.fast`, `Ui.calm`.
- `G.qml` (singleton): ícones por nome (`G.today`, `G.fire`, `G.pdf`...), desenhados com `Icon { glyph: G.x }`.
- `Card.qml`: a superfície padrão. Cantos suaves, fundo levemente elevado, borda fina. Filhos vão num ColumnLayout interno (`spacing`, `padding`). `hoverable: true` + `onClicked` para cards clicáveis; `accented: true` para destacar.
- `AppButton.qml`: `primary` (cor de destaque), padrão (sutil, com borda), `quiet` (sem fundo até passar o mouse), `bare` (link), `danger`; `glyph` põe um ícone antes do texto; sem texto vira botão de ícone (dê `Accessible.name`).
- `PageHead` (`eyebrow`, `title`, `subtitle`, ações à direita), `SectionHead`, `RowGround` (linha com hover arredondado), `Meter` (barra arredondada), `AppCheck` (agora é um switch), `AppField`, `Panel` (diálogo arredondado com animação).
- `StreakChip.qml`: a ofensiva no menu.

## Regras de composição
1. Cada página é uma coluna centrada (`Ui.measure`) com `PageHead` no topo e o conteúdo agrupado em `Card`s. Nada de listas soltas no fundo da página: agrupe em cards com título (`SectionHead` dentro do card).
2. Hierarquia por peso e tamanho, não por caixa alta: títulos `Font.DemiBold`, números de destaque em `Ui.displayFamily` grande, rótulos em `muted` e `small`.
3. Espaço generoso: 18–24 px entre cards, 20–24 px de padding dentro deles.
4. Cores só do tema (`roles.*`, `Ui.*`). Verde/amarelo/vermelho = `roles.success`/`roles.warning`/`roles.danger`. A única cor fixa permitida é a da ofensiva (laranja `#ff9632`, gelo `#6cc4ff`).
5. Animações curtas (`Ui.fast`, `Ui.calm`), sempre com `Easing.OutCubic`; nada que pisque ou salte.
6. Tudo clicável tem cursor de mão e estado de hover.
7. Textos dinâmicos sempre `Text.PlainText` (o `AppText` já faz).
8. Os atalhos de teclado continuam: não remova `Key`/`Shortcut` nem funções que a janela chama (`move`, `enter`, `load`, `run`...), nem `objectName`s, que os testes usam.
