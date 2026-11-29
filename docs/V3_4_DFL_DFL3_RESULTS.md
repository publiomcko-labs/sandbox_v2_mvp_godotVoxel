# ED-DFL DFL3 — checkpoint de integração hidráulica

**DFL3 PASS no cenário controlado; avaliação humana visual pendente.** Em 2026-11-29, branch `v3/fluid-layer`, runtime validado `d21be9aaedae5d50ac11601c731358851c8278f9`. DFL4–DFL6 ainda não iniciadas; V3.4 global permanece IN_PROGRESS. Referência DFL2.1 `49b179e` preservada.

## Entrega e escopo

- C++20 (`transport_core.hpp`, `dfl3_flow.hpp`): links provisórios, debitam origem antes do receptor, FIFO causal, contrapressão adjacente e ledger por litro com volume em trânsito. Reservatórios em repouso não fazem ticks individuais.
- World Core e GDExtension (`v3_world_session.*`): preflight de escavação, SDF autoritativo Voxel Tools via cópia local revisionada 3×3×3, resultados UNKNOWN não são interpretados como ar, pesquisa descendente incremental entre frames, certificação do fundo/parede do receptor e materialização de lago apenas uma vez.
- Godot GL Compatibility (`v3_dfl_flow_main.tscn`, `dfl_dynamic_layer.gd`): canal/queda dinâmicos com ocupação da FIFO, nível de lago cedente, disco receptor conforme inversa C(h), fechamento do portal por G; estado hidráulico independente da posição/câmera do jogador.
- Proteções: bloqueio de escavações incompatíveis com volume ocupado, cavernas secas isoladas e parede sólida respeitadas pelos probes e máscaras de edição. Não usar implementações híbridas históricas.

## Evidência reproduzível

- **Core GCC/MSVC PASS**: [Actions 46318099092](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46318099092). Testes de FIFO saturada entre segmentos, estabilidade, percurso provisório, certificação, atraso causal, conservação e proteção de terreno. Oito links ativos + 6.000 bacias estáticas: p95 GCC **0,005366 ms**, MSVC **0,0128 ms** (limite 2 ms).
- **Native/GPU PASS**: [Actions 46319033942](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46319033942), [artefato de capturas e métricas 15332744738](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46319033942/artifacts/15332744738), [artefato nativo 15332774300](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46319033942/artifacts/15332774300). HEAD de ambos `d21be9aaedae5d50ac11601c731358851c8278f9`, quatro edições efetivamente aceitas. A5/V3.1–V3.3 e DFL1 nativo preservados. Gate gráfico de escoamento, receptor e drenagem concluiu sem stderr.
- Receptor certificado por SDF: 3.296 L na execução de interrupção e 27.010 L ao fim do survey ON; cabeça da origem cedeu. Ledger exato: **5.315 = 3.296 + 2.019** L no caso de drenagem; **30.792 = 27.010 + 3.782** L no caso de fluxo ON. Sem dupla contagem na materialização.
- Captação fotográfica: `gate/dfl3_active.png` mostra o canal/queda no desnível da margem e `gate/dfl3_draining.png` mostra trecho superior seco e água ainda a jusante. `gate/dfl3_receiver.png` e `survey_on/dfl3_receiver_filled.png` registram instantes com volumes crescentes, **mas a superfície da bacia está obstruída pela encosta em ambas as imagens**; portanto **não** servem como prova fotográfica de enchimento visível. Os números nativos e as 60/575 publicações de malha do receptor confirmam atualização do mesh no jogo, sujeita à avaliação humana de visibilidade.

## Benchmarks / metas

| Métrica | Resultado | Gate |
|---|---:|---:|
| Edição até primeira transferência não nula | 129,189 ms | ≤ 250 ms |
| Edição até primeira publicação da malha | 25,358 ms | ≤ 500 ms |
| Solver integrado p95 | 0,0239 ms | ≤ 2 ms |
| Publicação de malha dinâmica p95 | 0,184 ms | ≤ 2 ms |
| Aquisição SDF p95 | 0,042 ms | Separada |
| Descoberta CPU p95 | 0,0023 ms | Separada |
| Preparação da malha p95 | 0,087 ms | Separada |
| Perda média de FPS ON vs OFF | 0,001228% | ≤ 10% |
| Incremento frame p95 | +0,279 ms | ≤ 4 ms |
| Incremento frame p99 | +0,448 ms | ≤ 8 ms |

Benchmark pareado com mesmo gerador de terreno, seed 20261119, **quatro escavações idênticas**, GL Compatibility 1080p, GTX 1050 Ti driver 32.0.15.8157, Xeon E5-2690 v4. Após warmup 12s, 34s medidos com **2.039 frames ON realmente ativos**, 24.025 L admitidos durante a janela; OFF 2.038 frames. Média OFF 59,96784 FPS; ON 59,96711 FPS. VSync ativo, FPS por intervalos entre frames (não timestamps de GPU present). A instrumentação separa preflight, aquisição, descoberta, solver, packing e publicação. Não alegar 60 FPS estritos nem primeiro pixel fisicamente apresentado.

## Limitações / critérios de continuidade

1. **Escopo deliberadamente controlado:** um canal por lago procedural até depressão local SDF-certificada; rotas arbitrárias, várias saídas, split/merge/overflow e edição que altera topologia são DFL4 e ficam bloqueadas. Cavernas isoladas continuam secas por máscaras e leitura conservativa, sem simulação volumétrica global.
2. **DFL5 não começou:** volume dos reservatórios, links e parcelas não tem journal/save definitivo. Com líquido em trânsito, o fechamento limpo é bloqueado para impedir reabertura inconsistente. Cada avaliação usa mundo descartável.
3. **Revisão visual humana necessária:** a água do canal tem leves juntas de segmento e a borda do terreno exibe bandas/sombras; fotos focadas na piscina foram obstruídas pela encosta. Sem inferir enchimento *visível* por foto ausente ou qualidade cosmética final.
4. Testes em uma GPU/driver e percurso específico não qualificam comportamento global/infinitas edições. A ausência de transferências por sólido é uma propriedade do probe e da fixture, não um mapa exaustivo do mundo.

## Launcher pinado para avaliação humana

`scripts/launch-dfl3-visual.ps1` exige contrato DFL3 PASS, código `d21be9aaedae5d50ac11601c731358851c8278f9` em `godot/native/third_party.lock`, artefato nativo da run **46319033942**, SHA-256 da DLL **043B8B8A103B932637CCE78BDF050A322FF1508918EA5DC4F1705182C72A720B**, Godot **4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3**; gera pasta isolada e usa GL Compatibility. Tecla G alterna a alimentação. A verificação automatizada de bootstrap encontra-se no workflow dedicado `dfl3-launcher-smoke.yml`; nenhum novo survey de física é necessário. A observação humana é etapa posterior, não autorização para iniciar DFL4.

## Encerramento do launcher e checkpoints de CI

- Preflight do launcher Windows [run 46324442931](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46324442931): **PASS**, executado no runner com `-ArtifactRoot` e `-PreflightOnly`. Buscou/descompactou artefato nativo do Actions aprovado `46319033942` e validou o HEAD funcional, as diferenças `godot/native/third_party.lock`, hash da DLL `043B8B8A103B932637CCE78BDF050A322FF1508918EA5DC4F1705182C72A720B` e hash de Godot `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`. Corrigido caso de checkout Git raso (`4a829911`). Isso **não substitui** a sessão manual com o jogo.
- Contratos de consolidação [run 46324363058](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46324363058): GCC/MSVC **PASS**, após commit documental `79126a95`. Nenhuma modificação no runtime desde `d21be9aaedae5d50ac11601c731358851c8278f9`.
- Artefato `15332744738` contém `paired.json`, `gate/metadata.json` e quatro PNGs. `15332774300` contém DLL aprovada e extensão.
- **Estado final DFL3:** PASS no cenário limitado, aberto para avaliação humana; DFL4 PENDING e não iniciado. Manter `V3_4_DFL_CONTRACT.json.status=IN_PROGRESS` até o fim da arquitetura.
