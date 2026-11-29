# Sandbox — avaliador geral (linha canônica ED-DFL)

Base canônica: V3.3 commit `1872e5dcd8d064ffc0881d5d191e662b695f5b4d`, branch exclusiva `v3/fluid-layer`. O handoff histórico completo está em `5d2990e20c5247b2c296354b91d4105dc67a75cf:docs/SANDBOX_PROJECT_EVALUATOR_HANDOFF.md`. Não importar implementações celulares, H14 ou híbridas.

## Estado verificado da DFL0

**DFL0 PASS, não pendente.** Checkpoint documental `bb35f9cdbf7a3a2de537cb787dd49dabbc17ed01`; implementação funcional `9798eb5efda2331163441bef2ed967bea72eecf8`. Core Linux/Windows PASS Actions `46281418618`; Native/A5/V3.1–V3.3 PASS `46281151045`; GPU interativa GTX 1050 Ti GL 1080p PASS `46281151075`, artefato `15318391199`. Referência V3.3 sem água: 2036 frames após warmup 12s, FPS por intervalos ~59.878, frame p95 17.568 ms, p99 18.203 ms; não é baseline DFL ON/OFF. Consultar `docs/V3_4_DFL_DFL0_RESULTS.md`.

## V3.4 ED-DFL — checkpoint DFL1

**DFL0 PASS, DFL1 PASS, DFL2–DFL6 PENDING.** Linha canônica `v3/fluid-layer`, base `1872e5dcd8d064ffc0881d5d191e662b695f5b4d`. DFL0 documentado em `bb35f9c`; DFL1 runtime validado em `5c52b951e767013975a839cbf51ae68721e59aea`, Core GCC/MSVC `46300683683`, Native + GPU real GL Compatibility `46303182407`, artefato `15326781917`.

DFL1: registro de mod e receita compartilhada do VoxelGeneratorGraph, lago selado com anel contínuo e ilha seca, oceano com head fixo e representação esparsa. C++20 core para IDs determinísticos e C(h) em litros; A5 water/natação desligados somente no opt-in DFL. 6 cold startups: 5,438–11,895ms entre terreno e superfície; publicação p95 0,174ms; 5/5 amostras oceânicas cobertas em 130m fora de LOD0; zero ticks. Benchmark estático pareado 59,96618 FPS OFF vs 59,96712 FPS ON, deltas p95 +0,050ms, p99 +0,185ms. Capturas visuais incluem lago com ilha seca e oceano; não alegar primeiro pixel apresentado nem aprovação estrita PERF-60/VIEW-130. Faixa escura estreita de contato em encosta íngreme e preparação por tile ~6ms p95 ficam como limites documentados.

Leitura obrigatória: `docs/V3_4_DFL_BLUEPRINT.md`, `docs/V3_4_DFL_STAGES.md`, `docs/V3_4_DFL_CONTRACT.json`, `docs/V3_4_DFL_CONTINUATION.md`, `docs/V3_4_DFL_DFL0_RESULTS.md`, `docs/V3_4_DFL_DFL1_RESULTS.md`, `docs/V3_4_DFL_ADAPTERS.md`, `docs/V3_PROJETO.md`. Launcher Windows pinado: `scripts/dfl1-visual-windows.ps1`. Main e histórico não foram modificados.

DFL2 é a próxima etapa de uma nova interação: reservatórios, portais, links conservativos e ledger, com dinâmica C++20 independente. Não existe implementação de DFL2 neste checkpoint. Até DFL6, não marcar a V3.4 global concluída; V3.5–V3.9 permanecem planejadas.
