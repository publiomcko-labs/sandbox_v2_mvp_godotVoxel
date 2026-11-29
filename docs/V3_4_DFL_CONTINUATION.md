# ED-DFL — Continuidade após checkpoint DFL3 (2026-11-29)

**Status canônico: DFL0 PASS · DFL1 PASS · DFL2 PASS · DFL2.1 PASS · DFL3 PASS (cenário controlado) · DFL4/DFL5/DFL6 PENDING.** V3.4 inteira ainda não concluída. Branch `v3/fluid-layer` a partir da V3.3 `1872e5dcd8d064ffc0881d5d191e662b695f5b4d`. HEAD DFL3 de runtime e GPU `d21be9aaedae5d50ac11601c731358851c8278f9`; checkpoint documental posterior sem alterar `native/` ou `godot/`.

## DFL3 aprovado, por onde verificar

- Core GCC/MSVC `46318099092` PASS (p95 0,005366/0,0128ms com 8 links e 6000 bacias estáticas), inclusive FIFO adjacente saturada. Native e GPU `46319033942` PASS; artefatos GPU `15332744738`, DLL `15332774300`. GL 1920×1080 GTX 1050 Ti. Todos os dados e ressalvas em `docs/V3_4_DFL_DFL3_RESULTS.md` e `docs/V3_4_DFL_CONTRACT.json`.
- Escavação real da margem, primeira transferência 129,189ms, publicação 25,358ms; detecção SDF revisionada de corredor e fundo, enchimento finito 3.296→27.010 L, redução de nível da fonte e drenagem de cima para baixo após corte. Ledger exato, inclusive 3.782 L em trânsito no survey ativo. Sem segundo streamer/varredura global.
- Mesma seed e quatro brushes OFF/ON, 12s warmup +34s medidos, 2.039 frames ON com alimentação contínua e +24.025L admitidos. FPS perda 0,00123%, delta p95 +0,279ms, p99 +0,448ms; solver p95 0,0239ms, publicação 0,184ms; aquisição 0,042ms, descoberta CPU 0,0023ms e packing 0,087ms, separadamente.
- Capturas `dfl3_active.png`/`dfl3_draining.png` mostram o canal e secagem superior; fotos aproximadas `dfl3_receiver.png`/`dfl3_receiver_filled.png` estão visualmente obstruídas pela encosta. As evidências de enchimento são volumétricas e de publicação de mesh; **a confirmação visual humana da piscina ainda é necessária**.

## Uso e limites

Executar no Windows com checkout em `v3/fluid-layer`: `powershell -NoProfile -ExecutionPolicy Bypass -File .\\scripts\\launch-dfl3-visual.ps1`. Requer GitHub CLI `gh` autorizado, runner interativo, GPU GL Compatibility, bootloader Godot pinado; usa artifact run `46319033942` e DLL SHA-256 `043B8B8A103B932637CCE78BDF050A322FF1508918EA5DC4F1705182C72A720B`. Estado hydraulic volatile: não fechar/salvar esperando reabertura; usar mundo descartável, até DFL5. A tecla G fecha/reabre o inlet após abrir um canal. O cenário controlado materializa até um receptor local por lago, não tem topologia arbitrária (DFL4).

**Launcher preflight PASS em [46324442931](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46324442931)**, build pinado e hashes conferidos no Windows; GCC/MSVC de consolidação [46324363058](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46324363058) PASS. A execução humana de mouse/tecla G continua decisão do usuário, não foi simulada no preflight.

**Não iniciar DFL4 automaticamente.** Próxima ação: proprietário avaliar visualmente no launcher e deliberar sobre DFL4. Correções funcionais pontuais DFL3 só diante de falha concreta, sem importar experimento hidráulico híbrido ou celular. DFL5 será journal e persistência; DFL6 avaliação integrada. Preservar `main`, os marcos DFL1/DFL2/DFL2.1 e branches históricas; não reivindicar first-presented-pixel, 360° VIEW-130, universal PERF-60 ou reabertura em meio ao fluxo.

Referências: `docs/V3_4_DFL_BLUEPRINT.md`, `docs/V3_4_DFL_STAGES.md`, `docs/V3_4_DFL_ADAPTERS.md`, `docs/V3_4_DFL_DFL3_RESULTS.md`, `docs/V3_PROJETO.md`, `docs/SANDBOX_PROJECT_EVALUATOR_HANDOFF.md`.
