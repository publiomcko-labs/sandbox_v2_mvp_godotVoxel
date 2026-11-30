# DFL4 — resultados automatizados e passagem para avaliação humana

> **HISTÓRICO / SUPERADO:** PASS automatizado do candidato d1403e73 mantido abaixo para auditoria. Avaliação humana FAIL; DFL4 voltou a IN_PROGRESS. Não usar estes resultados para liberar launcher atual ou próxima etapa. Ver [DFL4-R](V3_4_DFL_DFL4_GRAVITY_REDESIGN.md).

**Status:** DFL4 A–D e desempenho pareado normal 1,5 m automatizáveis **PASS** em 2026-11-30, launcher Windows pinado/preflight **PASS**; **avaliação humana PENDENTE**. Não iniciar DFL5, não alterar `main`. Branch `v3/fluid-layer`, source runtime imutável `d1403e73d1b60ff362ab5aed4f3327f8bf6be0c3`.

## Identidade e evidência

- Core GCC/MSVC PASS: [46498531916](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46498531916).
- Native/headless + GPU original PASS: [46498744199](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46498744199). DLL do artefato `15415651598`, SHA-256 `6CD48BC959DC65BD090A62FBDEC2C50AFC384529C0EED9D78F5276D699802759`; Godot SHA-256 `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`.
- GPU cadeia com renderer final e parser corrigido PASS: [46512174077](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46512174077), 88 pinceladas aceitas, 4 no_effect legítimos, 6 links, 4 receptores finitos e transbordamentos sucessivos.
- GPU adversarial SDF e interceptação de FIFO PASS: [46513359543](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46513359543), artefato `15423873206`. Estado final: 88/92, `split_seen=true`, `merge_seen=true`, repartição de 3.014 L, two positive spill transfers 1.638 L e 16 L no gate, ledger exato.
- ON/OFF 1080p **normal 1,5 m** pareado PASS: [46514869191](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46514869191), artefato `15425585465`; 13 operações (12 accepted + 1 no_effect) idênticas por caso. Benchmark histórico 6 m preservado: [46512686917](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46512686917), artefato `15423613051`.

## Gates DFL4-A–D

**A — Topologia:** operações versionadas de split/merge, redirect e FIFO, múltiplas saídas no mesmo lago, testes GCC/MSVC de rollback, soleira e contrapressão, sem dupla contagem de volume. O Core de 8 links/6.000 reservatórios estáticos mantém p95 abaixo de 2 ms.

**B — CSG em água e links:** escavações consecutivas ampliaram a capacidade de receptor de 33.133 para 40.554 L, operação de construção molhada reduziu C(h) de forma conservativa e split/rejoin conservaram 3.014 L do componente. Teste GPU adicional construiu, pelo controlador normal de raio 1,5 m, sobre um link de transbordamento ocupado com 1.313 L: o preflight rejeitou a ruptura total com `DFL4_B: link fully severed, FIFO cut transaction required`, revisão 88, FIFO e ledger inalterados. O teste Core de redução parcial aceita remapeamento apenas após refúgio finito SDF provado; rejeição UNKNOWN não altera terreno.

**C — Cadeia:** um único mundo, seis saídas, quatro proprietários finitos independentes, dois novos links finito→finito certificados por corredores reais SDF, 1.638 L e 16 L entregues nos links no momento do gate, sem sink artificial. O source gate, múltiplas aberturas, reclassificação conservativa de piso aberto e persistência visual de poça após drenagem do link foram verificados no cenário controlado.

**D — Geometria:** o caminho 6-face de busca não é mais usado diretamente como polilinha serrilhada: diagonais somente após sondagem SDF adicional a ~0,125 m, mantendo soleira hidráulica. A camada Godot une spans consecutivos somente quando ambos têm litros FIFO e preserva interrupções secas. Capturas `overview`, `receiver`, `lateral`, `split`, `chain` foram abertas e inspecionadas. As 91 amostras distribuídas nas quatro superfícies molhadas certificadas retornaram SDF conhecido, nenhuma abaixo de −0,10. Publicação de geometria p95 0,199 ms, packing p95 0,133 ms e primeira publicação 83,438 ms; a câmera lateral ainda enfatiza triangulação angular e não comprova acabamento visual irrestrito.

## Desempenho pareado definitivo (pincel normal de 1,5 m)

[Action 46514869191](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46514869191) PASS: GPU GTX 1050 Ti, GL Compatibility 1920×1080, seed 20261119, 12 segundos warmup +34 segundos de medição. Mesmos 13 comandos de remoção SDF em ambos os casos, com **12 edições aceitas e 1 no_effect legítimo por caso**. A única diferença ON/OFF é o classificador de domínio DFL4; o fluxo DFL3 fica ativo em ambos.

| Métrica | OFF | ON |
|---|---:|---:|
| FPS médio | 59,938522 | 59,938527 |
| 1% low FPS | 52,048 | 49,284 |
| Frame-start p95 ms | 17,229 | 17,176 |
| Frame-start p99 ms | 17,859 | 18,024 |
| Máximo ms | 35,649 | 38,915 |
| Frames acima de 20 ms | 2 | 7 |
| Frames acima de 33 ms | 1 | 1 |
| Frames acima de 50 ms | 0 | 0 |
| Publicação de malha p95 ms | 0,198 | 0,218 |

A perda média ON relativa a OFF foi −0,0000089%; delta p95 −0,053 ms e p99 +0,165 ms. Todos os limites ≤10% de perda FPS, ≤4 ms em p95, ≤8 ms em p99 e ≤2 ms de publicação passaram. Medimos início de frame, não o timestamp DXGI de apresentação; não há claim de ausência total de stutter. A campanha histórica pareada de quatro pinceladas de 6 m também passou no Action `46512686917`, preservada sem substituir esta comparação normal de 1,5 m.


**Regressão final pós-comparador de 1,5 m:** [46514873438](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46514873438) PASS para compilação/integração Native headless e gameplay GPU original (37 accepted + 2 no_effect legítimos), após alteração opcional do driver de benchmark, sem mudança da DLL pinada.

## Encerramento controlado

A evidência automatizada foi consolidada com ressalvas transparentes, sem alterar critérios. **Human visual acceptance = PENDING**: o proprietário deve avaliar a escavação de novas margens, anexação/poça, estabilidade do preenchimento, mudança de volume, aparência e fluidez após launcher pinado. O cenário não executa raycast físico de mouse e não representa todas as geometrias reais; bordas angularizadas permanecem. Não permitir save/reopen hidráulico até DFL5. Se a inspeção humana revelar falhas funcionais, reabrir DFL4 por evidência e não invocar o PASS de testes como refutação.

**Launcher Windows PASS**: `scripts/launch-dfl4-visual.ps1`, preflight [46514604092](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46514604092), identidade do commit, DLL e Godot pinados confirmada em runner Windows interativo. Fechamento volátil esperado de água móvel gera aviso explícito, não certificado de save. A saída do `-PreflightOnly` comprova apenas identidade e ambiente, não aprovação humana.
