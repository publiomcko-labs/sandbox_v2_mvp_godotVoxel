# ED-DFL DFL2 — Núcleo hidráulico de reservatórios, portais e links

**Status: PASS.** 29-11-2026. Branch exclusiva `v3/fluid-layer`; HEAD de checkpoint funcional `6c0b1c29a8cd3c056828781a6d2ec22cc7b3aae3`. Runtime `6021506a5bf1ac87c549e9d01890c483de69f24c`, seguido apenas por correção da suíte de testes (sem alterações no código runtime). Base DFL1 validada `0261cbeca95dc08415f09cbb52d9137113df7b7a`. Nenhum merge ou código herdado das tentativas hidráulicas experimentais.

## Entrega técnica

- **`native/src/fluids/transport_core.hpp` (C++20 puro, header-only):** reservatórios com ID, tipo de líquido, capacidade monotônica com inversa C(h), volume em inteiros de 64 bits, nível derivado, revisão e estado Stable/Active; fonte/sumidouro `FixedHead` sem massa infinita registrada.
- **Portal:** ID, origem/destino, material, soleira, abertura, área, coeficiente, vazão máxima e pressão disponível; `Q = min(Qmax, Cd · A · 1000 · sqrt(2g · min(hs−soleira, hs−hd)) / sqrt(viscosidade_relativa))` em L/s, quando elegível. A vazão inteira por tick 50ms usa carry fracionário para não congelar líquidos muito viscosos ou descargas inferiores a 1 L/tick.
- **Links segmentados:** `GeometryProvider::describe(link_id)` fornece 1–64 segmentos abstratos (comprimento, seção e desnível). Cada segmento conserva geometria, velocidade aproximada, capacidade, `travel_ticks`, ocupação em litros e `deque<Parcel>` causal com limite fixo de 4096 lotes. Velocidade aproximada `clamp(4/sqrt(viscosidade_relativa) · (1+sqrt(queda/comprimento)), 0.05, 80)` m/s. Cada lote só alcança o próximo segmento após a latência local; a saída é debitada da origem na admissão e creditada no receptor na chegada, sem salto instantâneo.
- **Ciclo:** `Discover → Advance → Transfer → Drain → Dormant`; a alimentação interrompida drena os pacotes da origem para o fim e a área molhada diminui da origem ao destino. Quando a saída está completamente backpressured, a água permanece propriedade do link e o scheduler dorme até evento no destino. Reinício de link completamente seco retorna à fase `Advance`.
- **Scheduler:** tick fixo de 20 Hz acionado pelo futuro host, sem SceneTree, sem segundo streamer e sem varredura hidráulica global. Somente links ativos recebem trabalho; default 8 link-ticks por tick, cursor ordenado determinístico, debt explicitamente reportado. Cada reservatório estável recebe **zero ticks individuais**.
- **Ledger por material:** `initial + injected − drained = finite_reservoirs + links_in_flight + inactive_persisted_owner`, sempre em `int64_t` e operações verificadas contra overflow. Fontes de nível fixo não contribuem para massa inicial; injeções e drenagens são lançamentos explícitos. `inactive_persisted_owner=0` na DFL2, pois a persistência de deltas/journal é DFL5. `register_material` e `compile_fluid_material` impedem mistura incompatível.
- **Mod-first:** `hydro:water` existente, viscosidade relativa 1; novo `hydro:lava`, densidade 3100 kg/m³, viscosidade relativa 400; parâmetros compilados dos registros JSON pela mesma Content Registry. `native/src/fluids/static_adapter.hpp` materializa bacia DFL1 por seed + célula + ID do mod, curva em 64 amostras monotônicas, primeiro volume 26.383.346 L. Segunda materialização do mesmo ID é rejeitada, sem duplicar água.

## Validação focada

**[Core GCC/MSVC, run 46306746195](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46306746195) — PASS.** Todos os executáveis `test_dfl2_transport.cpp`, `test_dfl2_bootstrap.cpp`, `test_dfl2_materials.cpp` e `bench_dfl2_transport.cpp` passaram nas duas toolchains. Casos:
- Barragem → canal → canal → queda → bacia: avanço segmentado, nenhuma chegada prematura, fase TRANSFER e ledger exato em cada tick.
- Interrupção, drenagem espacial da origem, estado Dormant e retomada com nova frente.
- Duas saídas de uma fonte com volume escasso e sem duplicação; limites de capacidade receptora; contrapressão, link contendo massa em dormência e reativação por drenagem do destino.
- Fonte fixa → lago finito → sumidouro fixo: exemplo 9.000 L injetados, 729 L drenados, saldo contido nos reservatórios e links; proprietário infinito nunca soma massa.
- Água versus lava: primeira travessia de segmento de 1 m em 5 versus 100 ticks; material incompatível rejeitado antes da mutação.
- Lava com vazão inferior a 1 L/tick acumula resíduo e progride; fila de 4096 parcelas por segmento satura sem perda.
- Determinismo sob orçamento 2 para 8 links; dívida explícita de 1341 link-ticks no fixture saturado, sem débitos negativos; 4.000 reservatórios estáveis sem ticks; duplicação de bacia pristine bloqueada.

**Microbenchmark `Core.tick()` com 8 links continuamente ativos e 6.000 reservatórios estáveis:** 160 ticks de warm-up, 4.096 amostras medidas por `std::chrono::steady_clock`; verificações do ledger fora da janela medida. Meta p95 ≤ 2 ms.

| Build hospedado | p95 (ms) | p99 (ms) | máximo (ms) | Gate |
|---|---:|---:|---:|---|
| GCC Linux, `-O2` | 0,008465 | 0,009378 | 0,042871 | PASS |
| MSVC Windows, `/O2` | 0,0102 | 0,0117 | 0,0684 | PASS |

**[Regressão Native + GPU, run 46306231386](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46306231386) — PASS na versão runtime `6021506a`.** Passaram A5, V3.1–V3.3, edição ordenada Voxel Tools, SQLite/reopen e DFL1 headless. Runner Windows real GTX 1050 Ti GL Compatibility em 1080p: seis cold starts, pareamento estático DFL1 ON/OFF, capturas de lago e oceano e 5/5 amostras molhadas a 130m fora de LOD0. Na regressão: maior diferença entre superfície de terreno e água 10,513 ms; publicação de patch líquido p95 0,225 ms; custo ON de FPS médio +0,05095% de perda; aumento p95 +0,073 ms e p99 +0,811 ms. [Artefato com screenshots e métricas](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46306231386/artifacts/15328710200). O commit final após este run é estritamente a inclusão de um teste que faltava e remoção de arquivo de teste acidental, portanto o código nativo e GL testado não se alterou.

## Limites aceitos e interface com a próxima etapa

DFL2 não altera o Godot runtime: o núcleo é usado pelos executáveis C++ de contrato, e não há canal ou queda desenhados no mundo Voxel Tools. **DFL3** integrará `TerrainEdited`, aquisição autoritativa/revisionada do SDF, `GeometryProvider` incremental, preflight de escavações e malhas dinâmicas de links. DFL4 responde por split/merge/overflow e novos perfis de capacidade. DFL5 responde por journal de intenção, persistência, reabertura e índices incrementais; os testes de ledger DFL2 são exclusivamente em memória.

O backlog cresce se o número de link-ticks devidos exceder persistentemente o orçamento: o scheduler expõe essa dívida, sem descartar tempo físico nem prometer desempenho em saturação. O custo microbenchmark não inclui UI, renderização, I/O, validação do ledger ou trabalho de geometria real. Limite fixo de 4096 lotes por segmento aplica contrapressão sem apagar massa. Lei hidráulica aproximada, sem CFD, pressão volumétrica integral, mistura ou simulação de células. A aparência da água DFL1 foi testada somente como regressão, não como demonstração de escoamento DFL2.

**Ponto de saída:** DFL2 PASS. Próxima etapa DFL3 PENDING, não iniciada. O proprietário deve avaliar o checkpoint antes de abrir a próxima interação; main e ramos históricos intactos.

## Correção pontual DFL2.1 — descarga por soleira e distribuição conservativa (29-11-2026)

**Status: PASS.** Revisão hidráulica `214efdbf05c5b19ff351c4106af43720681787b4`, implementação + CI negativa validada no commit `5ac383b6c8f4ab4e975accbadf9d21782133461e`. HEAD administrativo contém esta atualização. DFL3 não iniciada.

**Defeito comprovado antes da correção:** [Core run 46309396280](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46309396280), GCC FAIL em `test_dfl21_sill_reproduction`: origem com 501 L, capacidade `C(10 m)=500 L`, apenas **1 L acima da abertura**, mas o solver antigo admitia até 250 L no segmento. O MSVC também imprimiu `Assertion failed`; o workflow anterior ocultou o código negativo porque verificava apenas `if errorlevel 1`. A correção de CI troca todas as 21 verificações por `if not "%ERRORLEVEL%"=="0" exit /b 1` e executa preflight controlado de retorno `-1`.

**Novo processamento em duas fases no `Core::tick()`:** para os links ativos selecionados dentro do orçamento, (1) avançam-se lotes previamente admitidos e calcula-se uma única fotografia consistente das cargas e das demandas `Q·0,05s`; (2) por origem, distribuímos os litros inteiros disponíveis entre portas elegíveis, com tetos por `C(soleira)`, capacidade de primeiro segmento, contrapressão e viscosidade. Os volumes são distribuídos em **faixas de capacidade da maior soleira até a menor**; uma porta alta compete somente por litros disponíveis acima da sua soleira. Cada faixa utiliza proporcionalidade entre demandas restantes, quociente/resto exato com aritmética portátil de 64 bits e desempate determinístico **rotativo pelo tick**; a ordem do ID não determina prioridade fixa. Depois dos grants, a origem é debitada uma vez e os volumes ingressam nos FIFOs sem salto ou duplicação. Fontes de nível fixo continuam lançando `injected` explicitamente. O resíduo sublitro acumula somente com porta elegível e espaço disponível; bloqueio ou falta de capacidade acima da soleira zera o crédito para impedir pulsos artificiais na retomada.

**[Validação final GCC/MSVC run 46309850835](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46309850835): PASS**, incluindo o preflight Windows `DFL21_CMD_NEGATIVE_STATUS_GUARD_PASS`. Testes novos: descarga de 1 L sem atravessar a soleira, drenagem posterior do litro em trânsito mesmo após fechamento; saídas com soleiras 10 m/9 m e 51 L de vazão total, terminando em 450 L na origem; duas saídas concorrentes idênticas dividem 120 L em 60/60 L ao longo de 40 ticks, com IDs e ordem de inserção invertidos; bloqueio elimina carry fracionário e retomada não injeta litros prematuramente. Todas as regressões DFL2 de conservação por tick, contrapressão, dormência, causalidade, scheduler, água/lava, FIFO limitado e capacidade continuaram PASS.

| Plataforma | p95 solver | p99 solver | máximo | Limite |
|---|---:|---:|---:|---:|
| GCC Linux -O2 | **0,005451 ms** | 0,005992 ms | 0,029108 ms | ≤2 ms |
| MSVC Windows /O2 | **0,0127 ms** | 0,0176 ms | 0,0548 ms | ≤2 ms |

Fixture preservado: 8 links ativos, 6.000 bacias estáticas, orçamento de 8 link-ticks, 20 Hz, 160 ticks warmup, 4096 medições por `std::chrono::steady_clock`; auditoria do ledger fora da janela cronometrada. O custo de distribuição cresce com o número **ativo** de demandas e soleiras por origem, não com os reservatórios estáticos.

**Escopo preservado:** somente `native/src/fluids/transport_core.hpp`, `tests/v3/test_dfl2_transport.cpp` e gate `.github/workflows/v3-core-contracts.yml`. Nenhuma alteração ao código do terreno, DFL1, SceneTree ou GDExtension compilada; a evidência GPU DFL1 já aprovada continua válida, sem nova campanha gráfica exigida por DFL2.1. DFL2 permanece PASS com a correção, DFL3 permanece PENDING. A topologia dinâmica e persistência permanecem DFL4/DFL5.
