## DFL3.2 — geometric correction subsequent to this historical DFL3.1 report

The authoritative later report for adaptive flow is [DFL3.2 RESULTS](V3_4_DFL_DFL32_RESULTS.md). Functional C++/Godot runtime e93ef6676888047e3f335bff204c455add2bf54a passed native + all 10 real-controller GPU scenarios [46408654644](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46408654644) with exact conservation and paired active FPS gate; this section preserves the older DFL3.1 observations as history. Launcher/human assessment and DFL4+ limitations are tracked independently.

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


---

## DFL3.1 — escavação livre e ativação acumulada (PASS, 2026-11-29)

**Checkpoint runtime `a0448fd9b07958f894bf31796b367506a11185e2`**. A implementação DFL3 original permanece no histórico, mas a correção DFL3.1 é agora a referência de gameplay. [Core GCC/MSVC 46332520041](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46332520041) PASS, [Native+GPU 46333339518](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46333339518) PASS. Artefatos [GPU 15338882361](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46333339518/artifacts/15338882361) e [DLL 15338898190](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46333339518/artifacts/15338898190).

**Correção:** `FlowRuntime::preflight` autoriza remoção de margem independentemente da criação do portal; o `V3EditController` comunica a razão de bloqueio apenas nos casos de remapeamento hidráulico complexo. Após cada edição aceita, candidatos limitados por evento verificam no Voxel Tools uma faixa SDF **8×6** revisionada, somente por faces contíguas e em sentido horizontal/descendente, impedindo atravessar sólido ou assumir UNKNOWN como ar. A rota só surge após o caminho estar certificado. O link debitado causalmente inicia com os trechos SDF comprovados e estende-se após novas edições sem perda de parcelas; área/soleira do portal são reamostradas e a largura gráfica acompanha a área. Mantidos C++20, mod-first, GL Compatibility, um único streamer e nenhum scan global.

**Teste normal de jogo:** o harness invocou o método verdadeiro `V3EditController._do_edit` (sem chamadas diretas ao Core) em **34/34 pinceladas de 1,5m**, zero indeferimentos. Primeiro ficou sólido, **zero fluxo**; após cortes submersos cumulativos certificou a abertura automaticamente. Duas pinceladas adicionais na garganta elevaram a área **0,70→0,84m²** e baixaram a soleira **2,9→2,5m**, mantendo litro já em trânsito. Escavação adicional prolongou o canal; o receptor encheu progressivamente e a origem diminuiu. Na interrupção: **19.582L debitados = 7.121L no receptor + 12.461L em trânsito**, com os segmentos superiores secos e downstream ainda molhado. No survey prolongado: receptor atingiu 58.000L e o link conservou 25.282L sob contrapressão.

| Medida pareada / gate | Obtido | Meta |
|---|---:|---:|
| Primeira transferência após abertura | 34,205ms | ≤250ms |
| Primeira publicação da malha (CPU) | 83,321ms | ≤500ms |
| Solver Godot p95 | 0,0172ms | ≤2ms |
| Publicação dinâmica p95 | 0,167ms | ≤2ms |
| FPS OFF → ON | 59,9681 → 59,6743 | perda ≤10% |
| Perda FPS | 0,4899% | ≤10% |
| Delta de frame p95 / p99 | +0,252ms / +0,374ms | ≤4 / ≤8ms |
| Core oito links+6000 estáticos p95 GCC / MSVC | 0,004086 / 0,0129ms | ≤2ms |

Comparador: mesmo SDF/seed 20261119 e 34 edições iguais OFF/ON, 12s warmup +34s medidos, 2.029 frames ON com 74.061L admitidos dentro da janela. GPU NVIDIA GTX 1050 Ti, GL Compatibility, 1920×1080. FPS por intervalos entre frames, não tempo de pixel apresentado.

**Ressalvas explícitas:** um pico ON de **194,561ms** ocorreu em t≈38,995s (3 intervalos >20ms; OFF nenhum, máximo 17,981ms); gates de p95/p99/média foram aprovados, mas investigar se o pico reaparecer. As screenshots `gate/dfl31_flow.png`/`dfl31_draining.png` mostram lago e vala estreita escura com um trecho azul perto da margem: **não comprovam visualmente toda a fita líquida**, enquanto a geometria foi publicada e o ledger do fluxo/drenagem passou. Avaliação humana de ângulo e encontro água/terreno permanece. O harness usa o método real de edição e raio real, mas não reproduz o raycast do mouse. Topologia arbitrária e remapeamento são DFL4; persistência de estado hidráulico é DFL5. Nenhum código DFL4 foi iniciado.

**Launcher Windows:** `scripts/launch-dfl3-visual.ps1` atualizado para buscar a DLL da run `46333339518` e conferir SHA-256 `F036C350444F7997AAD92A4A490B42B20C909C17EC99C1EA40A01A6265B65334`, engine `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`. **Preflight launcher PASS** no [Action 46334263275](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46334263275) sobre o commit documental `0c778aaf`: baixado o artefato `15338898190`, validada a igualdade de fontes `godot/`, `native/`, `third_party.lock` com o runtime `a0448fd9`, DLL SHA-256 `F036C350444F7997AAD92A4A490B42B20C909C17EC99C1EA40A01A6265B65334` e Godot `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`. Contratos [GCC/MSVC 46334263232](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46334263232) PASS sobre o mesmo commit, sem repetição do benchmark hidráulico. Avaliação de mouse e visão humana continua **PENDENTE**.
