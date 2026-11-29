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

## Registro de investigação — ajuste do cenário de escoamento

Actions `46317288547` e `46317716613` falharam corretamente na certificação de receptor na extremidade aberta x=122 m, embora a massa em trânsito fosse conservada (23.014 L) e as latências de abertura/publicação estivessem aprovadas. O SDF revisado encontrou fundo candidato em y=-5,35 m, porém as condições completas de fechamento não foram atendidas. A versão posterior remove a quinta escavação, que estendia o caminho para fora da depressão anteriormente validada, e mantém todos os testes de sólido/fundo/parede; fixture ON/OFF utiliza agora quatro edições idênticas. Não relaxar o gate de conservação, latência ou publicação por causa dessa correção. DFL3 permanece IN_PROGRESS até novo GPU E2E.

## Correção metodológica — benchmark realmente ativo

O survey DFL3 ON mantém a alimentação aberta durante os 12 s de warmup e os 34 s medidos, enquanto o gate separado de drenagem fecha o portal. O redutor `dfl3_reduce.py` exige >=1000 frames com água em trânsito e admissão positiva de litros durante a janela medida, além das mesmas quatro escavações ON/OFF. A comparação anterior podia registrar frames pós-drenagem; não utilizá-la como prova definitiva do overhead ativo. Métricas finais serão extraídas do novo Action.

## Evidência adicional exigida — duas capturas focadas no receptor

O gate do jogo é prolongado somente por dois frames de captura com câmera posicionada sobre a bacia certificada: `dfl3_receiver.png` na execução de drenagem e `dfl3_receiver_filled.png` ao fim do survey ON de 46 s. A simulação não depende da câmera do jogador; a distância entre snapshots demonstra volume crescente no mesmo receptor, sem confundir o reflexo/cor da água com a massa efetivamente contabilizada. O redutor exige volume positivo nas duas capturas e volume maior no segundo instante, com 2039 frames realmente ativos no benchmark. DFL3 continua IN_PROGRESS até aprovação desta evidência.
