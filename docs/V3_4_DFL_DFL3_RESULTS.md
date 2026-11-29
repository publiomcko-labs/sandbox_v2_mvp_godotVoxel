# ED-DFL DFL3 — integração jogo/fluxo, validação em andamento

**Status: IN_PROGRESS — NÃO APROVADA.** Data: 2026-11-29. Branch: `v3/fluid-layer`. DFL2.1 de origem: `49b179e950496e443b0e71392f33a7c469018119`.

## Entregas em desenvolvimento
- `native/src/fluids/transport_core.hpp`: pré-checagem de fila do segmento de destino antes de movimentar lotes, além de `push()` exception-safe para saturação; link com destino provisório, extensão de segmentos e certificação do receptor, sem crédito antecipado.
- `native/src/fluids/dfl3_flow.hpp`: preflight remove-only limitado à margem, snapshot SDF revisionado e explícito UNKNOWN, materialização de lagos determinística uma vez, segmento inicial molhado antes da descoberta completa, aquisição incremental limitada a poucos pontos e reservatório receptor apenas após certificação local. O núcleo continua em C++20 e SceneTree-free.
- `native/src/v3_world_session.*`: ponte GDExtension/World Core, VoxelTool copy de 3×3×3 pontos revisionados, scheduler de 20 Hz separado do World Core de 10 Hz, snapshot de volumes e geometria, controle do portal e ledger diagnóstico. Quando fluido tiver massa dinâmica, recusa checkpoint limpo até DFL5.
- `godot/scenes/v3_dfl_flow_main.tscn`, `v3_runtime.gd`, `dfl_dynamic_layer.gd`: cena opt-in, ribbon de canal/queda derivado dos segmentos molhados e projeção do nível de lago, mantendo `v3_dfl_main.tscn` como cenário de referência estática intacta.
- `tests/v3/test_dfl3_flow.cpp`: fixture C++ puro de abertura, primeira transferência antes do receptor, parada da descoberta por SDF desconhecido, certificação e chegada com conservação. `test_dfl2_transport.cpp`: fixture focalizado FIFO saturada entre segmentos consecutivos e retorno sem exceções.
- `godot/tests/dfl3_game_harness.gd`, `dfl3_game_driver.gd`, `scripts/dfl3-active-windows.ps1`, `dfl3_reduce.py`, workflow `dfl3-active-gpu`: gate de escavações VoxelTool reais, capturas e comparação pareada mesma receita e workload.

## Evidências atuais
- [Core GCC/MSVC run 46314976916](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46314976916): PASS para FIFO adjacente, propagação provisória, descoberta revisionada sintética, ledger por tick e benchmark anterior (p95 GCC 0,005909 ms; MSVC 0,0127 ms, 8 links/6000 estáticos). Isso **não** é validação de jogabilidade real.
- Native integrada e GPU: aguardando [Actions 46315168222](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46315168222). Não atribuir métricas de FPS/250ms/500ms sem esse gate.

## Riscos e ressalvas
- O recorte inicial DFL3 trata um canal por lago até fundo receptor local certificado, sem topologia arbitrária; split/merge/overflow são DFL4.
- Exploração do SDF só ocorre em regiões VoxelTool conhecidas/editáveis e revisões válidas. O fluxo já conhecido continua sem depender da câmera, mas descoberta em dados não residentes aguarda aquisição do único streamer existente.
- Volume hidráulico alterado em runtime **não é salvo** nesta etapa; fechamento limpo é bloqueado para evitar reabertura falsa. Journal/checkpoint hidráulico pertence à DFL5.
- Sem PASS se não existir prova GPU de edição real, canal, receptor, secagem, conservação e metas. `main` e os experimentos históricos permanecem intocados.

**Ponto de retomada:** conferir HEAD remoto e [Actions 46315168222](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46315168222), inspecionar logs `dfl3-active-gpu` e artefatos; corrigir GDScript/nativo/geometry até gate integral, depois atualizar esta documentação e contrato DFL3 PASS. Não iniciar DFL4.
