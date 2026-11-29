> **LINHA ENCERRADA — SOMENTE HISTÓRICO (2026-11-29).** Não continuar implementações, não mesclar e não promover. O desenvolvimento ativo da V3.4 está em [v3/fluid-layer](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/tree/v3/fluid-layer), derivado diretamente do checkpoint V3.3. A versão exata anterior a este aviso foi preservada em [history/v3-4-volume-graph-20261129](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/tree/history/v3-4-volume-graph-20261129) (`ab3500f6d61bca0e71eb1d90a5de48485fd7892f`). Os resultados abaixo são históricos, não gates da nova arquitetura.

# Sandbox V2 — MVP A | Godot + Voxel Tools + C++

**Estado (25/11/2026):** `MVP_FUNCTIONAL_COMPLETE_WITH_LIMITATIONS` — versão funcional final A5/CPU16. A6–A8 encerradas como investigações diagnósticas, sem promoção de variantes. Os quatro requisitos gráficos estritos continuam `NOT_QUALIFIED`. Consulte o [encerramento final](docs/MVP_A_ENCERRAMENTO_FINAL.md) e o [backlog pós-MVP](docs/POS_MVP.md).

MVP independente de sandbox volumétrico 3D com Godot 4.7.2 + Voxel Tools 1.7 integrado e lógica nativa em C++20. Meta final: 60 FPS/16,7 ms por frame completo, movimento contínuo de 18 m/s sem lacunas, raio visual efetivo de 130 m em 360°, edição visível <=100 ms, rochas físicas, água básica e persistência.

## Próxima etapa — Sandbox V3

Planejamento aprovado pelo proprietário em 26/11/2026. **Estado: PLANNED — implementação ainda não iniciada.** A V3 amplia o A5/CPU16 para sandbox explorável, mod-first e simulação escalável, incluindo investigação de desempenho, geologia, cavernas, líquidos localizados e dinâmicos, árvores/rochas procedurais, exploração física e benchmarks de escala. Consulte o [projeto V3](docs/V3_PROJETO.md), o [plano de benchmarks de escala](docs/V3_BENCHMARKS_ESCALA.md) e o [contrato de campanhas (JSON)](docs/V3_BENCHMARK_CONTRACT.json). A referência A5 permanece congelada; o plano não modifica código nem saves.

## Documentos
- [Checkpoint, resultados e limitações finais](docs/MVP_A_ENCERRAMENTO_FINAL.md)
- [Backlog pós-MVP](docs/POS_MVP.md)
- [Matriz de qualificação e proveniência (JSON)](docs/MVP_A_RESULTADOS.json)
- [Especificação técnica do MVP A](docs/MVP_A_GODOT_VOXEL_TOOLS_CPP.md)
- [Contrato comum de requisitos e benchmarks](docs/CRITERIOS_COMUNS.md)
- [A0: bootstrap, execução e gates](docs/A0_IMPLEMENTACAO.md)
- [A1: mundo SDF, cavernas e LOD](docs/A1_IMPLEMENTACAO.md)
- [A2: rotas determinísticas, streaming e telemetria](docs/A2_IMPLEMENTACAO.md)
- [A3: edição C++, SQLite e teste de reabertura](docs/A3_IMPLEMENTACAO.md)
- [A4: rochas em MultiMesh, promoção para RigidBody e estado persistido](docs/A4_IMPLEMENTACAO.md)
- [A5: oceano y=0, empuxo, arrasto, corrente e nado](docs/A5_IMPLEMENTACAO.md)

## A0 Windows (PowerShell)
Pré-requisitos: MSVC Build Tools x64, Python 3.12, Git e SCons 4.10.0.
```powershell
py -3.12 -m pip install scons==4.10.0
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\bootstrap-windows.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\smoke-windows.ps1
& .\.tools\godot.exe --path .\godot
```
O bootstrap usa o editor Godot+Voxel Tools oficial do release v1.7, confere SHA-256, baixa `godot-cpp` em commit fixo, gera `extension_api.json` no editor **customizado** e compila `native/` contra esta API. CI inclui verificação estática e smoke headless; **não** classifica teste headless como 60 FPS gráfico.

A1 usa `VoxelGeneratorGraph` determinístico para relevo, túnel curvo subterrâneo e acesso vertical em aproximadamente (x=38,z=0), com um único `VoxelLodTerrain` + Transvoxel. Solicita 192 unidades de view distance e 4 LODs; 130 m efetivamente visíveis e costuras sem falhas precisam de teste gráfico, não de smoke headless. W/A/S/D movem a 18 m/s, E/Q controlam altura; clique esquerdo captura o mouse e Escape libera. Este observador não possui colisão.

Princípios: um único sistema de terreno/LOD, geometria válida retida até substituição, recursos não antecipam terreno, tarefas e publicação limitadas por orçamento e qualificações por benchmark gráfico real. Ver detalhes nos documentos de arquitetura.

## A2 — benchmark gráfico reproduzível (experimental)
Sem substituir o streamer do Voxel Tools. Registra rotas a 18 m/s e métricas de frame/filas/meshing (não confundir intervalos CPU com GPU+present).

\`\`\`powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\a2-benchmark-windows.ps1 -Route out_and_back_18mps_300s -Duration 300 -Warmup 45
\`\`\`

JSONL e resumo aparecem em \`reports/generated/\`. Para capturas periódicas, inclua \`-Capture\`, em execução separada. A aprovação visual 18m/s e 130m efetivos ainda requer inspeção dos resultados.


## A3 — edição nativa e persistência
Novo C++ exige recompilação da GDExtension após mudar para a branch A3:
\`\`\`powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\bootstrap-windows.ps1 -SkipDownload
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\a3-smoke-windows.ps1
& .\.tools\godot.exe --path .\godot
\`\`\`
No jogo, clique para capturar mouse, botão esquerdo remove terreno e direito adiciona; segure até 10Hz, Ctrl+S salva, Esc libera mouse. SQLite padrão: \`user://worlds/a3_v1_seed_20261119.sqlite\`. O smoke usa banco temporário isolado e verifica reabertura em novo processo. A edição aceita somente áreas LOD0 carregadas; falhas não executam brush parcial. **Latência até pixel realmente apresentado e colisão pós-edição ainda exigem qualificação gráfica.**


## A4 — rochas físicas por promoção
A4 parte do checkpoint A3 e mantém o mesmo C++/ABI (sem recompilação nativa). Usa \`VoxelInstancer\` + \`VoxelInstanceLibraryMultiMeshItem\` para renderizar rochas por LOD nativo e marca remoções como persistentes. Pressione **F** mirando o terreno junto a uma rocha (até 24 m) para promovê-la a \`RigidBody3D\`. No máximo 24 corpos ficam fisicamente ativos; os demais promovidos são congelados. \`Ctrl+S\` salva os estados dos corpos num JSON separado, associado à mesma seed; a remoção dos objetos estáticos é salva pelo \`VoxelStreamSQLite\` do terreno. Os relatórios headless verificam contagem de instâncias, física e reabertura, **não** pixels, 130 m efetivos, estabilidade visual ou desempenho.


## A5 — água básica
Uma única superfície transparente acompanha a câmera em y=0 (sem chunks, tiles ou lacunas de LOD). A costa é determinada pela oclusão geométrica do terreno; escavar abaixo da cota zero expõe a água imediatamente, sem remalhar a superfície aquática. \`Area3D\` de 128m de lado calcula empuxo e arrasto de no máximo 24 corpos físicos próximos; rochas de densidade > água afundam. Um canal com corrente prescrita ocupa a faixa \`z≈30 ±7m\`. A água não usa CFD.

A câmera inicia no voo livre original a 18m/s. **G** alterna para \`CharacterBody3D\` (gravidade, colisão de terreno e nado quando imerso); E/Q controlam subida/descida na água. G novamente retorna ao voo original. Não prometer 18m/s *nadando*: o alvo de 18m/s é para movimento terrestre/livre; nado fica limitado a 7m/s. Edição A3, promoção A4 e \`Ctrl+S\` permanecem.

\`\`\`powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\a5-smoke-windows.ps1
& .\.tools\godot.exe --path .\godot
\`\`\`

\`reports/generated/a5-ci\` contém testes de física e de geometria/edição. O CI headless verifica fórmulas, forças, colisão em fixture e correspondência do nível nominal y=0, não pixels, continuidade 130m nem p99 GPU/present.
