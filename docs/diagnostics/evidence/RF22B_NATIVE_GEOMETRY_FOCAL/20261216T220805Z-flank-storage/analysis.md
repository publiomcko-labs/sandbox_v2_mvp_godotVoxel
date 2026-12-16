# RF22B Native — geometria focal

- Escopo: HEAD `c3e3e69221fdcf8d8398371567988bb8dbdcff86`, branch `exp/v3-reservoir-parcels`; runtime `0052631a5733fff591c834237df249f750acc4e9`.
- DLLs reutilizadas sem build: aprovada `804ae253da9efb7084b3df49502d7394e046069969385bb79a460a4b3001cfaa`; diagnóstica `831fa5a14ec65c1820b8a9483da30cd09b23d1c7a663af354d26d7ec8e1ef7fa`.
- Geometria focal única: cenário anterior de 95 brushes ordinários mais um brush subtrativo comum, raio 1,5 m, centro `(106.31,1.10,27.32)`, ancorado na primeira ocorrência `offcentre_flank`. Seed `20261119`; roots baseline/diagnóstico independentes.
- Um start inicial falhou antes de abrir a cena porque o launcher passou caminho relativo com aspas literais. O único par efetivo foi reexecutado com caminhos absolutos; esse erro não iniciou simulação.

## Nove observações de entrada

As nove linhas `offcentre_flank` do trace anterior foram extraídas para `nine-offcentre-flank.json`. São 3–5 L, com apoio do solver verdadeiro e normais quase verticais (`normal.y` 0,9937–0,9975). Em 9/9, a observação direta central da entrada RF22B era `KNOWN/floor=true`, motivo `CENTRAL_FLOOR_PRESENT`. São distintas dos nove IDs testemunhos históricos (474, 448, 519, 531, 588, 598, 618, 628, 666).

A diferença de semântica importa: `g20_floor_contact` no snapshot vem de `RetentionHistory.current_floor/current_known/current_lower`, que guarda posição, revisão, idade e resets históricos. No tick físico, depois do solver, forma final e eventual reseating, RF22B chama `retention_observe` diretamente no corpo final: inicia em `position - half_axes.y`, amostra SDF conhecido para baixo até 0,25 m e procura cruzamento ar→rocha. Na rota alternativa elegível, o retorno pode ocorrer antes de `h.observe`, mantendo histórico do snapshot. Assim, estágio, posição consultada e histórico são diferentes; nos nove flancos, o produtor mediu piso central naquele instante.

## Resolução e resultado geométrico

`native/src/v3_world_session.cpp:536-540` usa coordenadas de voxel por `floor` e lê oito cantos com interpolação trilinear; o espaçamento mundial é 1 m sem escala. A fixture Core aprovada `scripts/ci-opt2/rf22b_focal.cpp:113-132` usa flanco inclinado, normal.y 0,2, coluna central sem piso na busca local de 0,25 m e rota lateral até leito em -1,25 m.

O preflight real pós-brush teve 23/23 probes conhecidos na revisão 94. A linha central foi positiva nas seis amostras que cobrem 0,25 m (SDF 0,0294–0,0596 m), portanto há ausência conhecida de piso nesses pontos. Porém contato previsto e probes ±10 mm da normal também ficaram positivos (0,0456; 0,0413; 0,0500 m): não havia rocha no flanco projetado. A trilha descendente amostrada foi conhecida e positiva até a vizinhança do fundo; o SDF ficou negativo entre y=-0,10 e -0,25 m. Isso mostra ar e um leito conhecido em pontos, mas não certifica envelope contínuo ou formação de reservatório físico.

## Execução pareada e gates

Ambos os modos executaram 96 edições (94 aceitas, duas sem efeito), revisão 94, 1.850 linhas de timeline e 92,45 s simulados. Edits e timeline foram exatamente iguais. Houve observações de parcelas 1–5 L; ledger foi exato em todas as linhas. Exit codes `12/12`, ambos `FAIL / FOCAL_NOT_REACHED_OR_GATE_FAILED`.

O trace diagnóstico completo e bounded tem 12.174 decisões; todas terminaram em `CENTRAL_FLOOR_PRESENT`, zero `offcentre_flank`. Não houve tentativa de `prove_local_floor`, consulta ROI/epoch/certificado do produtor, fila ou decisão do consumidor. Limite 32 tentativas/tick ficou `NOT_REACHED`; limite 1 survey/tick não é observável no overlay.

Conclusão: a edição abriu o eixo central medido, mas também deixou o ponto de apoio previsto em ar. A variante não alcançou apoio lateral legítimo e não submeteu demanda ao produtor; o caminho físico certificado ao armazenamento continua `NOT_REACHED`. A lattice suporta interpolação subvoxel, porém a variante ordinária medida não materializou o contato Core. Uma variante apenas foi executada; sem nova geometria nesta entrega.

Os relatórios completos estão comprimidos sem perda, trace íntegro, logs sanitizados, harness, comparação, probes e manifesto/hash no pacote. Nenhum build, Action, benchmark ou etapa C/D/E foi executado.
