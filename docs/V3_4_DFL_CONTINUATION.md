# ED-DFL — continuidade (atualizado 2026-11-29)

**DFL0 PASS; DFL1 PASS; próxima etapa DFL2 PENDING, NÃO iniciada.** Linha exclusiva `v3/fluid-layer`; V3.3 `1872e5dcd8d064ffc0881d5d191e662b695f5b4d`. Commit runtime DFL1 validado `5c52b951e767013975a839cbf51ae68721e59aea`; checkpoint administrativo é o commit de encerramento que contém este documento. Nenhum merge ou cherry-pick hidráulico histórico.

DFL0: checkpoint `bb35f9cdbf7a3a2de537cb787dd49dabbc17ed01`; Core `46281418618`, Native `46281151045`, GPU `46281151075`, artefato `15318391199`. Sua referência 59,878 FPS é V3.3 sem água, não comparador de DFL1.

DFL1: Core GCC/MSVC PASS `46300683683`, Native/A5/V3.1–3.3 e amostragem do SDF Voxel Tools PASS `46303182407`, GPU 1080p GTX1050Ti GL Compatibility PASS `46303182407` e artefato `15326781917`. 3 cold locais + 3 oceano remoto: primeira superfície 5,438–11,895 ms após terreno disponível. Comparação pareada mesmo SDF OFF 59,96618 FPS vs ON 59,96712 FPS, Δp95 +0,0500 ms e Δp99 +0,1850 ms, zero ticks individuais. Publicação de tile p95 0,174ms no survey; preparação CPU p95 5,996ms em métrica separada. Cinco de cinco amostras de líquido a 130m cobertas fora de LOD0. Capturas de lago com ilha seca e oceano disponíveis no artefato.

A receita hidrológica está em `godot/mods/dfl/hydro`, geométrica em `godot/scripts/dfl_recipe.gd`, renderização em `godot/scripts/dfl_static_layer.gd`. Nativo V3.4 `V3WorldSession.open_dfl` e `native/src/fluids/static_recipe.hpp`. Em DFL mode, água/natação legada A5 desligadas; alterações que tocariam o fluido são adiadas até DFL3, sem simulação de fluxo nem links nesta etapa.

Artefatos e limitações: `docs/V3_4_DFL_DFL1_RESULTS.md`; contrato `docs/V3_4_DFL_CONTRACT.json`; boundary `docs/V3_4_DFL_ADAPTERS.md`. Faixa escura cosmética em encosta íngreme, tiles com preparação CPU ~6ms p95, proxy de publicação (não first-photon), sem coast-cross-section screenshot ou aprovação global PERF-60. Imagens e logs verificados pelo avaliador. Launcher `scripts/dfl1-visual-windows.ps1` com hash e run fixados pelo contrato.

**Retomada:** ler contrato e relatório; somente iniciar DFL2 em nova interação após revisão do proprietário. Reservatórios/portais/links são responsabilidade DFL2; não retroceder para experimentos celulares/híbridos. Preservar checkpoint DFL1 e quaisquer limitações verificadas.
