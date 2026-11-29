# ED-DFL — continuidade, 29-11-2026

**DFL0 PASS · DFL1 PASS · DFL2 PASS (inclui DFL2.1 PASS) · DFL3 PENDING, NÃO iniciada.** Branch exclusiva `v3/fluid-layer`. Base V3.3 `1872e5dcd8d064ffc0881d5d191e662b695f5b4d`; ponto de saída DFL1 `0261cbeca95dc08415f09cbb52d9137113df7b7a`. Runtime DFL2 validado `6021506a5bf1ac87c549e9d01890c483de69f24c`; HEAD de implementação e suíte consolidada `6c0b1c29a8cd3c056828781a6d2ec22cc7b3aae3`. O commit final de handoff sucede este HEAD apenas com documentos. Main, v3/development, branches experimentais e checkpoints históricos não foram alterados.

DFL0: Core `46281418618`, Native `46281151045`, GPU `46281151075`. Referência 59,878 FPS V3.3 sem água, apenas contexto.

DFL1: Core `46300683683`, Native+GPU `46303182407`, artefato `15326781917`; baseline estático ON/OFF mesmo SDF V3.4, publicação p95 0,174ms, 5/5 cobertura amostrada a 130m fora LOD0. Consulte `docs/V3_4_DFL_DFL1_RESULTS.md`. Visual e renderer DFL1 permanecem inalterados pela DFL2.

DFL2: `native/src/fluids/transport_core.hpp` (C++20 puro, SceneTree-free), `native/src/fluids/static_adapter.hpp`, `native/src/content_registry/dfl_materials.hpp` e mod `godot/mods/dfl/hydro/content/lava.json`. Estado de reservatórios, portais, links e FIFO segmentado; débito na origem, propagação com latência, crédito na chegada, drenagem e suspensão bloqueada, contabilidade exata por material e limites de capacidade. Fonte/sumidouro fixed-head com ledger explícito, viscosidade água 1/lava 400, links causalmente persistentes durante inatividade, zero ticks individuais de reservatórios estáveis. Capacidade de bacia DFL1 quantizada e ID determinístico, sem duplicação ao materializar a mesma célula.

Core GCC/MSVC PASS `46306746195` (commit `6c0b1c29a8cd3c056828781a6d2ec22cc7b3aae3`); 8 links ativos + 6.000 reservatórios estáticos, 4096 amostras: p95 GCC 0,008465ms, MSVC 0,0102ms (meta ≤2ms), sem ledger na janela cronometrada. Native/A5/V3.1-3.3 e regressão GPU DFL1 PASS `46306231386` sobre runtime `6021506a5bf1ac87c549e9d01890c483de69f24c`, [artefato DFL1 regressão](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46306231386/artifacts/15328710200). O commit subsequente só adicionou o teste de link bloqueado à suíte principal, sem alteração de runtime.

**Ler antes de qualquer continuidade:** `docs/V3_4_DFL_BLUEPRINT.md`, `docs/V3_4_DFL_STAGES.md`, `docs/V3_4_DFL_CONTRACT.json`, `docs/V3_4_DFL_ADAPTERS.md`, `docs/V3_4_DFL_DFL2_RESULTS.md`, `docs/V3_4_DFL_DFL1_RESULTS.md`, `docs/V3_PROJETO.md`, `docs/SANDBOX_PROJECT_EVALUATOR_HANDOFF.md`.

**Próximo passo DFL3 em nova interação, após avaliação do usuário:** integrar World Core e Voxel Tools SDF por snapshots revisionados, descoberta geométrica limitada e renderização dinâmica de canais/quedas com screenshots e latência edit-to-flow. Não confundir status DFL2 PASS com jogabilidade hidráulica integrada: ainda indisponível. Topologia split/merge/overflow é DFL4; save/reopen/journal DFL5. Preserve limites e evidências históricos; não use código das branches hidráulicas encerradas.

## DFL2.1 — checkpoint de correção (2026-11-29)

Correção de sobre-drenagem abaixo da soleira e substituição da admissão sequencial por apuração do estado hidráulico comum + distribuição conservativa por faixas de C(h), arredondamento 64 bits exato e desempate rotativo por tick. ID, nome ou ordem de inserção não recebe prioridade fixa. Resíduo inferior a 1 L só persiste se existir transferência física elegível; bloqueio limpa o crédito. Em trânsito continua avançando após fechar a alimentação.

Reprodução pré-fix `46309396280` GCC FAIL esperado (501 L na origem, somente 1 L acima da soleira). Bug do gate MSVC revelado pelo mesmo teste: `Assertion failed` com retorno negativo havia sido mascarado; todos os checks CMD Windows foram corrigidos e o preflight de status negativo passou.

**Validação final:** [GCC/MSVC 46309850835](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46309850835) PASS; código `214efdbf05c5b19ff351c4106af43720681787b4`, CI `5ac383b6c8f4ab4e975accbadf9d21782133461e`, checkpoint documental posterior. 8 links + 6000 bacias estáticas, p95 GCC 0,005451 ms e MSVC 0,0127 ms < 2 ms. Testes de soleira 10/9m, fairness 60/60, drenagem, bloqueio, backpressure, lava, ledger exato em todos os ticks e regressões hidráulicas anteriores passaram. Nenhuma alteração no Godot ou material DFL1, portanto a GPU DFL1 anteriormente validada não precisa ser reexecutada.

**Retomada após avaliação:** DFL3, não iniciada. Documento técnico definitivo: `docs/V3_4_DFL_DFL2_RESULTS.md` seção DFL2.1; contrato `docs/V3_4_DFL_CONTRACT.json` campo `results[].dfl21`. O checkpoint DFL2 inicial continua no histórico, sem merge ou alterações em main.
