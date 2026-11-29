# ED-DFL DFL1 — camada líquida estática, relatório final

**Status:** PASS. Data: 2026-11-29. Runtime validado: `5c52b951e767013975a839cbf51ae68721e59aea`. Branch `v3/fluid-layer`, V3.3 `1872e5dcd8d064ffc0881d5d191e662b695f5b4d`. Esta revisão implementa SOMENTE DFL1; não há links, portais, escoamento, solver nem segundo streamer de terreno.

## Entrega
- Dados mod-first: `godot/mods/dfl/hydro`, handler `static_fluid_profile` e `V3WorldSession.open_dfl/get_fluid_json` com pins do Content Registry e gerador V3.4 versionado.
- Receita única `dfl_recipe.gd` para SDF físico de bacia parabólica selada, ilha interna, anel de contenção e plataforma costeira/oceano; máscara do renderer usa exatamente o mesmo deslocamento macrorregional; `NODE_WRAP` no Voxel Tools recebe deslocamento de meio período antes do módulo. A transição da margem é composição CSG contínua, não `NODE_SELECT` radial.
- Identificadores estáveis por mod, seed e célula; curva analítica C(h) e volume inicial por lago `26.383.346 L` (seed 20261119); oceano de head fixo não contabilizado como volume finito.
- Superfície líquida esparsa independente de sólidos e LOD0, tiles de 64 m e malha indexada de 4 m com recorte do contorno, área de interesse de quatro tiles ao redor da câmera. Reservatórios em equilíbrio têm zero ticks individuais; paredes, cavernas e materiais sólidos continuam pertencentes ao Voxel Tools.
- Água A5 e natação A5 desativadas apenas na cena DFL, sem alterar a cena A5 ou a linhagem histórica. Edições molhadas são deferidas até preflight conservativo da DFL3.

## Evidências reproduzíveis
- **Core GCC/MSVC:** [Actions 46300683683](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46300683683), PASS. Perfis externos, IDs, C(h) e determinismo.
- **Native, A5, V3.1–3.3 e DFL SDF real:** [Actions 46303182407](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46303182407), PASS. Teste usa `VoxelGenerator.generate_block` para amostrar ar na bacia, fundo sólido, ilha seca, selo de margem e a mesma bacia transladada 256 m; clean close/SQLite verificados.
- **GPU física GTX 1050 Ti / GL Compatibility:** mesmo run 46303182407, PASS; [métricas, logs e capturas PNG](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46303182407/artifacts/15326781917). 1920×1080, VSync 1, Intel Xeon E5-2690 v4. Hash editor `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`; DLL `928F6F34268C2F28DEE5B545A0FEB39C24298C02BACDB26780005EC7CDA729B8`. 3 cold lake + 3 cold oceano em mundos novos, 2 surveys pareados 12s warmup/34s medidos, câmera visual separada de medição.
- **Disponibilidade:** lago após terreno 7,112/8,658/11,895 ms; oceano 5,687/5,438/5,659 ms. Launch-to-water absoluto: lago 1930,743/1703,318/1718,382 ms; oceano 1688,446/1691,065/1689,073 ms. Máximo após terreno 11,895 ms < 1000 ms (amostras individuais; não chamar p95 estatístico).
- **Cobertura:** oito direções a 130 m da câmera oceânica, 5/5 amostras esperadas molhadas cobertas, todas 5/5 fora de LOD0. Não implica 360 graus completos.
- **Render:** publicação `add_surface/material/add_child` p95 survey 0,174 ms, visual 0,211 ms, cold 0,188–0,267 ms; preparação de vértices/contorno mede separadamente p95 survey 5,996 ms e cold 5,903–8,039 ms; 113 tiles publicados no survey ON; zero ticks hidráulicos de corpos estáveis.

## Pareamento com o MESMO SDF V3.4
| Métrica | DFL OFF | DFL ON | Δ ON-OFF |
|---|---:|---:|---:|
| Frames (34 s) | 2039 | 2039 | — |
| FPS médio (intervalos entre frames) | 59,96618 | 59,96712 | perda −0,00157% |
| p95 de frame | 17,566999 ms | 17,617001 ms | +0,050002 ms |
| p99 de frame | 18,127001 ms | 18,312000 ms | +0,184999 ms |
| Máximo | 30,535 ms | 32,908 ms | +2,373 ms |
| Intervalos >20 ms | 2 | 13 | +11 |
| Intervalos >33 ms | 0 | 0 | 0 |

Gates estáticos: perda média <=5%, aumento p95 <=2ms, p99 <=4ms, publicação p95 <=1ms: **todos PASS**. A referência DFL0 V3.3 de 59,878 FPS é somente contexto e não entra no cálculo.

## Limitações e próximas etapas
A captura da margem mostra uma faixa escura fina no contato com a encosta íngreme, sem desaparecimento de todo o lago, ilhas inundadas ou fissuras grandes de geometria; ainda pode merecer refinamento cosmético após o núcleo hidráulico. Preparação de malha em GDScript custa ~6ms p95 quando há novo tile e merece observação: ON teve 13 intervalos >20ms vs 2 OFF, embora p95/p99 permaneçam aprovados. Somente a publicação/commit foi medida <1ms; não somar ou atribuir os custos de preparação à métrica de publicação.

A disponibilidade foi cronometrada da malha do terreno à primeira mesh líquida publicada; não houve medição fotométrica de primeiro pixel apresentado. As cavernas fora da bacia não recebem água por altitude: o perfil protege a casca do fundo e o renderer não renderiza líquido fora das máscaras procedurais. A imagem oceânica mostra a superfície, mas não documenta uma seção costeira. Nenhum sistema DFL2+ foi antecipado. A5 e World Core continuam íntegros, sem benchmark estrito PERF-60/VIEW-130 completo.

**Launcher Windows para revisão humana:** `scripts/dfl1-visual-windows.ps1 -Spawn lake` ou `-Spawn ocean` (com `gh` autenticado ou `-ArtifactZip` do run nativo). O launcher exige contrato PASS, compara árvore de runtime com commit aprovado e valida SHA256 da DLL; o teste de apresentação humana não faz parte da validação automática DFL1.

**Próxima etapa:** DFL2, somente após avaliação do usuário. DFL0 permanece PASS; main, branches históricos e checkpoints anteriores intactos.
