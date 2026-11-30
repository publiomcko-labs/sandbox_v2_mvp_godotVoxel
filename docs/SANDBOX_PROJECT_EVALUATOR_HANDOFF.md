# Sandbox — avaliador geral (linha canônica ED-DFL)

## Protocolo de orquestração e retomada — obrigatório

Leia primeiro [SANDBOX_PROJECT_ORCHESTRATOR.md](SANDBOX_PROJECT_ORCHESTRATOR.md). Define o comportamento permanente de novos avaliadores/orquestradores e executores, inclusive recuperação sem aviso de limite de contexto, verificação de HEAD/Actions, papéis, critérios de parada, prompts e checkpoints incrementais. Não dependa do histórico do chat.

## Correção em andamento — DFL3.1 (fotografia de coordenação)

**DFL3.1 IN_PROGRESS, DFL4 NÃO AUTORIZADA.** A DFL3 original permanece aprovada somente no cenário controlado do runtime `d21be9aa`. Após teste humano, escavações normais próximas à margem ficaram bloqueadas. Correção autorizada: permitir escavações sucessivas e ativar o fluxo só após abertura SDF certificada; validar ampliação/aprofundamento durante fluxo, enchimento, drenagem, conservação e gates DFL3. Não avançar para topologia DFL4.

- Base documental aprovada `285fc7ad4f362764bd1754920e9a5fc4aa6888c4`. HEAD observado ao preparar este registro: `a0448fd9b07958f894bf31796b367506a11185e2`. **Outro executor pode ter publicado novos commits; confirmar HEAD e Actions na retomada.**
- Core [46332520041](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46332520041) PASS no candidato `d6e5c37f`. Native PASS, GPU FAIL [46332520095](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46332520095): 33 brushes reais 1,5 m aceitos, zero deferimentos, abertura na revisão 28, transferência 50,893 ms, publicação 83,093 ms, receptor 58.000 L e ledger exato. Falha restante: gate de ampliação de portal e drenagem não concluído.
- [46332972408](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46332972408) no candidato `90fe091`: native PASS/GPU FAIL; novamente 33 aceitos, zero deferimentos, receptor 58.000 L, transferência 35,074 ms, publicação 83,328 ms, ledger exato, gate_closed=false. O timeout ocorreu sem comprovação da mudança de portal exigida para fechar a alimentação; não atribuir falha de drenagem física sem verificar o gatilho. O candidato `a0448fd9` modifica a fixture para aprofundar duas células adjacentes da garganta; [46333339518](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46333339518) estava em execução na inspeção inicial.
- Próxima ação: consultar runs mais recentes, analisar valores antes/depois de área e soleira e a certificação local; corrigir runtime ou metodologia conforme evidência, validar escoamento real e benchmark pareado. Evitar repetir provas já aprovadas. Consolidar documentação/contrato e atualizar launcher somente após aprovação integral da correção.
- O JSON e o documento de continuidade ainda registram o checkpoint DFL3 anterior. Não interpretar `next_stage=DFL4` como autorização. O launcher antigo está pinado ao runtime DFL3; não o usar como prova do candidato DFL3.1. A atualização desses arquivos fica a cargo do executor no encerramento para evitar concorrência.

As seções seguintes registram checkpoints históricos, não o estado vivo da correção. Consultar o protocolo acima e o Git remoto antes de agir.

## Estado canônico atual — DFL3 aprovada (2026-11-29)

**DFL0, DFL1, DFL2/DFL2.1 e DFL3 PASS; DFL4–DFL6 PENDING, V3.4 global IN_PROGRESS.** Branch exclusiva `v3/fluid-layer`. Runtime validado `d21be9aaedae5d50ac11601c731358851c8278f9`, Core GCC/MSVC [46318099092](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46318099092), Native/A5/V3.1–V3.3/GPU GL 1080p [46319033942](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46319033942), artefato GPU `15332744738`, nativo `15332774300`. Testes quatro escavações reais, primeira admissão 129,189ms, primeira malha 25,358ms, receptor 3.296→27.010L e drenagem ascendente→descendente conservativa; benchmark 2.039 frames ON com +24.025L na janela, FPS -0,00123%, deltas p95 +0,279ms e p99 +0,448ms. Solver p95 0,0239ms, publicação p95 0,184ms. Ledger exato, FIFO segura, SDF autoritativo Voxel Tools, sem segundo streamer. **A piscina não está visível nas fotos focadas (oclusão por relevo); confirmação humana pendente.** Sem topologia ampla até DFL4, sem salvamento hidráulico até DFL5; launcher `scripts/launch-dfl3-visual.ps1` pinado ao hash da DLL e ao commit. Launcher preflight físico PASS Actions `46324442931`; Core de consolidação GCC/MSVC PASS `46324363058`. Nenhum teste novo de hidráulica ou ajuste de runtime após o commit `d21be9aa`. Veja `docs/V3_4_DFL_DFL3_RESULTS.md` e `docs/V3_4_DFL_CONTINUATION.md`. **Não iniciar DFL4 sem avaliação do usuário.**

*As seções abaixo são snapshots históricos e suas frases antigas de “DFL3 PENDING” não representam o status atual.*

Base canônica: V3.3 commit `1872e5dcd8d064ffc0881d5d191e662b695f5b4d`, branch exclusiva `v3/fluid-layer`. O handoff histórico completo está em `5d2990e20c5247b2c296354b91d4105dc67a75cf:docs/SANDBOX_PROJECT_EVALUATOR_HANDOFF.md`. Não importar implementações celulares, H14 ou híbridas.

## Estado verificado da DFL0

**DFL0 PASS, não pendente.** Checkpoint documental `bb35f9cdbf7a3a2de537cb787dd49dabbc17ed01`; implementação funcional `9798eb5efda2331163441bef2ed967bea72eecf8`. Core Linux/Windows PASS Actions `46281418618`; Native/A5/V3.1–V3.3 PASS `46281151045`; GPU interativa GTX 1050 Ti GL 1080p PASS `46281151075`, artefato `15318391199`. Referência V3.3 sem água: 2036 frames após warmup 12s, FPS por intervalos ~59.878, frame p95 17.568 ms, p99 18.203 ms; não é baseline DFL ON/OFF. Consultar `docs/V3_4_DFL_DFL0_RESULTS.md`.

## V3.4 ED-DFL — checkpoint DFL1

**DFL0 PASS, DFL1 PASS, DFL2–DFL6 PENDING.** Linha canônica `v3/fluid-layer`, base `1872e5dcd8d064ffc0881d5d191e662b695f5b4d`. DFL0 documentado em `bb35f9c`; DFL1 runtime validado em `5c52b951e767013975a839cbf51ae68721e59aea`, Core GCC/MSVC `46300683683`, Native + GPU real GL Compatibility `46303182407`, artefato `15326781917`.

DFL1: registro de mod e receita compartilhada do VoxelGeneratorGraph, lago selado com anel contínuo e ilha seca, oceano com head fixo e representação esparsa. C++20 core para IDs determinísticos e C(h) em litros; A5 water/natação desligados somente no opt-in DFL. 6 cold startups: 5,438–11,895ms entre terreno e superfície; publicação p95 0,174ms; 5/5 amostras oceânicas cobertas em 130m fora de LOD0; zero ticks. Benchmark estático pareado 59,96618 FPS OFF vs 59,96712 FPS ON, deltas p95 +0,050ms, p99 +0,185ms. Capturas visuais incluem lago com ilha seca e oceano; não alegar primeiro pixel apresentado nem aprovação estrita PERF-60/VIEW-130. Faixa escura estreita de contato em encosta íngreme e preparação por tile ~6ms p95 ficam como limites documentados.

Leitura obrigatória: `docs/V3_4_DFL_BLUEPRINT.md`, `docs/V3_4_DFL_STAGES.md`, `docs/V3_4_DFL_CONTRACT.json`, `docs/V3_4_DFL_CONTINUATION.md`, `docs/V3_4_DFL_DFL0_RESULTS.md`, `docs/V3_4_DFL_DFL1_RESULTS.md`, `docs/V3_4_DFL_ADAPTERS.md`, `docs/V3_PROJETO.md`. Launcher Windows pinado: `scripts/dfl1-visual-windows.ps1`. Main e histórico não foram modificados.

DFL2 é a próxima etapa de uma nova interação: reservatórios, portais, links conservativos e ledger, com dinâmica C++20 independente. Não existe implementação de DFL2 neste checkpoint. Até DFL6, não marcar a V3.4 global concluída; V3.5–V3.9 permanecem planejadas.

## DFL2 — core hidráulico puro, checkpoint 6c0b1c29

**DFL2 PASS após GCC/MSVC e regressão Native/GPU**, não implica DFL3. Runtime puro C++20 `6021506a5bf1ac87c549e9d01890c483de69f24c`; HEAD com suíte e auditoria `6c0b1c29a8cd3c056828781a6d2ec22cc7b3aae3`; Core [`46306746195`](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46306746195) PASS, Native/DFL1 GPU [`46306231386`](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46306231386) PASS, artefato `15328710200`. 8 links ativos, 6000 reservatórios estáticos, 4096 ticks medidos, solver p95 GCC 0,008465 ms e MSVC 0,0102 ms, meta 2 ms. Ledger exato por material, múltiplos portais, contrapressão e dormência, água/lava mod-first sem mistura, FIFO com máximo 4096 parcelas por segmento, 20 Hz e dívida explícita. DFL1 unchanged e revalidada: GPU 1080p PASS, primeiro patch após terreno ≤10,513 ms, publicação p95 0,225 ms, aumento frame p95 +0,073ms e p99 +0,811ms, cobertura molhada 5/5 a 130m fora de LOD0.

**Distinção de escopo:** no runtime Godot o líquido permanece estático. A dinâmica DFL2 só existe como módulo C++20 validado em testes determinísticos, sem portal/canal 3D conectado às escavações. DFL3 precisa adaptar o SDF revisionado do Voxel Tools e publicar visualização dinâmica; DFL4 topologia split/merge/overflow; DFL5 persistência/journal. Expor dívida e limite FIFO, nunca descartar massa. Ver `docs/V3_4_DFL_DFL2_RESULTS.md`, `docs/V3_4_DFL_CONTINUATION.md` e o contrato JSON. DFL3–DFL6 PENDING; sem alterações em main ou ramas históricas.

## DFL2.1 — descarga conservativa por soleira, duas fases e validação Windows

**PASS.** Implementação de core C++20 `214efdbf05c5b19ff351c4106af43720681787b4`; checkpoint de CI validado `5ac383b6c8f4ab4e975accbadf9d21782133461e`; [Core GCC/MSVC run 46309850835](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46309850835) PASS. Defeito reproduzido no [run 46309396280](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46309396280): fonte 501 L, 500 L abaixo da soleira, antigo débito excessivo. Agora somente 1 L admite-se e drena causalmente em trânsito após fechar a porta. Demandas de saídas por fotografia única, bandas de C(h), cotas inteiras proporcionais e desempate rotativo por tick; teste de saídas iguais distribuiu 120 L em 60/60 L independentemente de ID e ordem de inserção. Água/lava, pressão de retorno, resíduos sublitro e ledger exato mantidos.

Benchmark oito links ativos com 6000 estáticos: GCC p95 0,005451 ms, MSVC p95 0,0127 ms, limite 2ms; 4096 amostras. O gate MSVC agora identifica erros com `%ERRORLEVEL%` negativo, após caso anterior em que `Assertion failed` foi impresso porém o workflow ficou verde. **Nenhum runtime Godot/DFL1 ou GPU foi alterado**, sem nova campanha gráfica requerida.

Fontes: `docs/V3_4_DFL_DFL2_RESULTS.md`, `docs/V3_4_DFL_CONTRACT.json`, `docs/V3_4_DFL_CONTINUATION.md`. DFL0/DFL1/DFL2 PASS, **DFL3 PENDING e não iniciada**, sem merge em main.
