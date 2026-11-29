# Sandbox — avaliador geral (linha canônica ED-DFL)

Base canônica: V3.3 commit \`1872e5dcd8d064ffc0881d5d191e662b695f5b4d\`, branch exclusiva \`v3/fluid-layer\`. O handoff histórico completo está em \`5d2990e20c5247b2c296354b91d4105dc67a75cf:docs/SANDBOX_PROJECT_EVALUATOR_HANDOFF.md\`. Não importar implementações celulares, H14 ou híbridas.

## Estado verificado da DFL0

**DFL0 PASS, não pendente.** Checkpoint documental \`bb35f9cdbf7a3a2de537cb787dd49dabbc17ed01\`; implementação funcional \`9798eb5efda2331163441bef2ed967bea72eecf8\`. Core Linux/Windows PASS Actions \`46281418618\`; Native/A5/V3.1–V3.3 PASS \`46281151045\`; GPU interativa GTX 1050 Ti GL 1080p PASS \`46281151075\`, artefato \`15318391199\`. Referência V3.3 sem água: 2036 frames após warmup 12s, FPS por intervalos ~59.878, frame p95 17.568 ms, p99 18.203 ms; não é baseline DFL ON/OFF. Consultar \`docs/V3_4_DFL_DFL0_RESULTS.md\`.

## V3.4 ED-DFL

**DFL1 em implementação/validação; não declarar PASS antecipadamente.** Escopo somente receita procedural de água/lago/ilha/costa, caverna seca, malha esparsa e benchmark ON/OFF, sem solver de links/ticks volumétricos. Fonte de verdade do status: \`docs/V3_4_DFL_CONTRACT.json\` e \`docs/V3_4_DFL_CONTINUATION.md\`. Fases DFL2–DFL6 permanecem pendentes.

Critérios DFL1: três cold locais e remotos, água <=1000 ms após terreno disponível, superfícies coerentes até 130 m e fora do LOD0, sem inundar cavidades isoladas, IDs/volumes determinísticos, zero tick hidráulico por lago estável, publicação p95 <=1 ms, custo FPS <=5%, p95 delta <=2 ms, p99 delta <=4 ms na comparação DFL ON/OFF com mesma nova receita. Evidência de captura GPU real e launcher pinado; logs headless não substituem visuais. Não reivindicar primeiro pixel apresentado apenas por montagem de mesh. V3.5–V3.9 são futuros.

Ponto de saída DFL6, não iniciar DFL2 antes de aceite/revisão DFL1. Manter main, demais branches e checkpoints imutáveis. Gates globais PERF-60, STREAM-18, VIEW-130 e EDIT-100 não se consideram qualificados automaticamente pela DFL1.
