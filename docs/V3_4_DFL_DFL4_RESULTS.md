# DFL4 — resultados automatizados e passagem para avaliação humana

**Status:** gates A–D automatizáveis PASS em 2026-11-30; **avaliação humana PENDENTE**. Não iniciar DFL5, não alterar `main`. Branch `v3/fluid-layer`, source runtime imutável `d1403e73d1b60ff362ab5aed4f3327f8bf6be0c3`.

## Identidade e evidência

- Core GCC/MSVC PASS: [46498531916](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46498531916).
- Native/headless + GPU original PASS: [46498744199](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46498744199). DLL do artefato `15415651598`, SHA-256 `6CD48BC959DC65BD090A62FBDEC2C50AFC384529C0EED9D78F5276D699802759`; Godot SHA-256 `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`.
- GPU cadeia com renderer final e parser corrigido PASS: [46512174077](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46512174077), 88 pinceladas aceitas, 4 no_effect legítimos, 6 links, 4 receptores finitos e transbordamentos sucessivos.
- GPU adversarial SDF e interceptação de FIFO PASS: [46513359543](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46513359543), artefato `15423873206`. Estado final: 88/92, `split_seen=true`, `merge_seen=true`, repartição de 3.014 L, two positive spill transfers 1.638 L e 16 L no gate, ledger exato.
- ON/OFF 1080p pareado PASS: [46512686917](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46512686917), artefato `15423613051`.

## Gates DFL4-A–D

**A — Topologia:** operações versionadas de split/merge, redirect e FIFO, múltiplas saídas no mesmo lago, testes GCC/MSVC de rollback, soleira e contrapressão, sem dupla contagem de volume. O Core de 8 links/6.000 reservatórios estáticos mantém p95 abaixo de 2 ms.

**B — CSG em água e links:** escavações consecutivas ampliaram a capacidade de receptor de 33.133 para 40.554 L, operação de construção molhada reduziu C(h) de forma conservativa e split/rejoin conservaram 3.014 L do componente. Teste GPU adicional construiu, pelo controlador normal de raio 1,5 m, sobre um link de transbordamento ocupado com 1.313 L: o preflight rejeitou a ruptura total com `DFL4_B: link fully severed, FIFO cut transaction required`, revisão 88, FIFO e ledger inalterados. O teste Core de redução parcial aceita remapeamento apenas após refúgio finito SDF provado; rejeição UNKNOWN não altera terreno.

**C — Cadeia:** um único mundo, seis saídas, quatro proprietários finitos independentes, dois novos links finito→finito certificados por corredores reais SDF, 1.638 L e 16 L entregues nos links no momento do gate, sem sink artificial. O source gate, múltiplas aberturas, reclassificação conservativa de piso aberto e persistência visual de poça após drenagem do link foram verificados no cenário controlado.

**D — Geometria:** o caminho 6-face de busca não é mais usado diretamente como polilinha serrilhada: diagonais somente após sondagem SDF adicional a ~0,125 m, mantendo soleira hidráulica. A camada Godot une spans consecutivos somente quando ambos têm litros FIFO e preserva interrupções secas. Capturas `overview`, `receiver`, `lateral`, `split`, `chain` foram abertas e inspecionadas. As 91 amostras distribuídas nas quatro superfícies molhadas certificadas retornaram SDF conhecido, nenhuma abaixo de −0,10. Publicação de geometria p95 0,199 ms, packing p95 0,133 ms e primeira publicação 83,438 ms; a câmera lateral ainda enfatiza triangulação angular e não comprova acabamento visual irrestrito.

## Desempenho pareado

GPU GTX 1050 Ti, GL Compatibility 1920×1080, seed 20261119, 12 s warmup +34 s medida, mesma sequência e terreno para ON/OFF. Mean FPS OFF 59,968677 e ON 59,967895 (perda 0,001305%); p95 +0,183 ms; p99 +1,180001 ms; publicação ON p95 0,209 ms. 1% low OFF/ON 50,909/45,119 FPS; máximos OFF/ON 23,773/26,895 ms; frames >20 ms OFF/ON 7/15, >33 ms ambos 0. Gates ≤10% FPS, ≤4 ms p95, ≤8 ms p99, ≤2 ms publicação PASS. A comparação específica usa o workload histórico de quatro edições de 6 m, **não** a cadeia de 1,5 m; a cadeia de 1,5 m é validada separadamente por GPU real. Os intervalos são de início de frame, não tempos de apresentação DXGI.

## Encerramento controlado

A evidência automatizada foi consolidada com ressalvas transparentes, sem alterar critérios. **Human visual acceptance = PENDING**: o proprietário deve avaliar a escavação de novas margens, anexação/poça, estabilidade do preenchimento, mudança de volume, aparência e fluidez após launcher pinado. O cenário não executa raycast físico de mouse e não representa todas as geometrias reais; bordas angularizadas permanecem. Não permitir save/reopen hidráulico até DFL5. Se a inspeção humana revelar falhas funcionais, reabrir DFL4 por evidência e não invocar o PASS de testes como refutação.

Launcher: `scripts/launch-dfl4-visual.ps1`, pins do contrato com preflight do runner a confirmar após este checkpoint. A saída do `-PreflightOnly` comprova apenas identidade e ambiente, não aprovação humana.
