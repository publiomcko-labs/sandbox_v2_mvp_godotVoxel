# V3.4 DFL — Modo substituição: bacias + links por taxa + fita cosmética

Status: `PROPOSED / NOT_AUTHORIZED` · `HOLD_HUMAN_FLOW_REVIEW` · aceite humano `NOT_ISSUED`
Branch: `exp/v3-scout-transfer-links` (única onde isto pode ser implementado)
Autor: Claude (sessão de 2026-12-17..21). Só desenho; nenhum código de substituição existe.

## 0. Decisões já tomadas pelo usuário

1. O fluido antigo (RPL: parcelas, relay, turnos de dono) **não é fonte da verdade** — tem problemas de nível, busca de boca, saída de boca e erros de exploração.
2. O **repasse (relay) do RPL não entra no link**; o link usa física de vertedouro.
3. Na branch experimental é permitido **remover** a feature antiga para colocar a nova (2026-12-21). Este desenho respeita isso, mas remove só no fim, depois de A/B (seção 8).
4. Godot simultâneo na runner é permitido nos workflows `scout2-*`.

## 1. Objetivo e não-objetivos

Objetivo: água parada vive em **bacias** (litros inteiros); transbordo e vazão são **transferências por taxa** entre bacias por **links**, achados uma única vez por um **scout** de custo limitado; o que o jogador vê em movimento é uma **fita** puramente visual.

Não-objetivos desta fase: dinâmica de ondas/turbulência, pressão entre vasos além de vasos comunicantes, lava/outros fluidos (mesmo mecanismo depois), multiplayer, otimização de GPU da fita.

## 2. Papéis (como acordado)

| Papel | Dono do estado | Já existe? |
|---|---|---|
| Bacia | litros, `excess`, curva de capacidade, nível | `Basin` em `scout_link.hpp` (testado) |
| Link | taxa `Q = lei_da_boca(h)`, fila de trânsito em litros inteiros, ledger | `Link/Graph` (testado, 3 fixtures sintéticas + rev7 + rev37 em sombra) |
| Scout | achar receptor/sink/pit uma vez; invalidar por edição | `Scout` + adaptador SDF real (`scout_terrain_adapter.hpp`) |
| Fita | só visual, sem estado de jogo | **não existe** |
| Certificador de poço novo | curva de capacidade + bocas de um poço recém-achado | **não existe** (hoje só o RPL faz) |
| Fonte de água | injeta litros (editor, fonte, chuva) | **não existe** fora do RPL |

## 3. O que o código atual já prova (sombra, runner real)

- Ledger `injetado = bacias + trânsito + sinks` exato em todas as amostras (rev7, rev21, rev36, rev37, extrapolação de 300 s).
- Regime estacionário correto (saída = entrada; carga = `(Q/(1000·cw·W))^(2/3)`) em 1 e 3 bacias analíticas, rev7 (2 bacias) e rev37 (3 bacias, 2 cabeceiras), com sink terminal.
- Custo: probe ≈ 8–15 ms por boca na primeira vez; passo do gêmeo ≤ 8,5 ms; 0 respostas UNKNOWN nas fixtures.
- Defeitos achados e corrigidos: link `Unresolved` nunca refeito (agora `retry_unresolved`), receptor sem saída enche sem limite (precisa de saída/extensão/sink), teto de canal placeholder falseava a taxa (opcional, desligado no gêmeo).
- Fatos do RPL que orientam o desenho: ~94–97% do transporte do RPL era **relay** (deslocamento), a emissão autônoma era só 10–25 L/s por boca; velocidade média das parcelas 2,6–4,0 m/s; tempo de trânsito de referência ≈ 3,8 s (o scout com atrito padrão dá 8–22 s: **atrito de deslize não calibrado**, ver 9).

## 4. Arquitetura alvo

```
 Fontes (edição/jarra/chuva)         Terreno (SdfAuthority, revisão, halo)
          │ litros                              │ SDF, block_key
          ▼                                     ▼
   ┌─────────────┐   scout 1x    ┌────────────────────────────┐
   │ BasinStore  │◄─────────────►│ LinkGraph (scout_link.hpp) │
   │ litros/excess│  taxa+fila    │  mouths, links, sinks      │
   └──────┬──────┘               └───────────┬────────────────┘
          │ nível                             │ polilinha + vazão
          ▼                                   ▼
   Superfície da bacia (render)         Fita (render, sem estado)
```

Módulos novos (todos puros C++ em `native/src/fluids/`, sem Godot): `scout_world.hpp` (BasinStore + LinkGraph + fontes + persistência), `scout_certifier.hpp` (poço → curva + bocas), `scout_ribbon.hpp` (amostragem da fita). Ponte Godot: `V3WorldSession::scout_step/scout_snapshot/scout_edit/...` em arquivo separado (`v3_scout_session.cpp`) para não inchar `v3_world_session.cpp`.

## 5. Laço por tick (orçamento)

1. `on_terrain_edit(block_keys)` → invalida links cujos blocos de caminho foram tocados; poços tocados são re-certificados (seção 6).
2. `inject(fonte → bacia)` com litros inteiros e resto fracionário guardado.
3. `Graph::step(dt)`: `retry_unresolved` → `schedule` (novos scouts p/ bocas com carga>0) → `run_scouts` (orçamento fixo de passos por tick, ex. 512) → `transfer` → `deliver`.
4. Publica `scout_snapshot` (bacias: nível, litros, excesso; links: id, estado, polilinha, vazão instantânea, litros em trânsito).

Custo esperado: O(bocas ativas) por tick, sem busca contínua; SDF só em scouts novos. Limite duro de scouts por tick; UNKNOWN pausa o scout sem débito.

## 6. Pontos difíceis (onde o desenho precisa de decisão)

### 6.1 Certificador de poço (maior peça nova)
Hoje `Certified{basin, mouths}` vem de uma fábrica injetada; no jogo real não há fábrica sem o RPL. Precisa: dado um ponto de pouso, achar o poço (flood-fill vertical no SDF), construir curva `{altura, litros}`, achar a(s) boca(s) = pontos mais baixos da borda, largura, e a caixa de domínio. **Fase inicial:** reaproveitar o código de certificado do RPL (`rpl3_adaptive_certificate.hpp`, `g20_reservoir_certificate.hpp`) como biblioteca atrás de uma interface `PitCertifier`; **fase final:** reescrever mais simples. Critério: mesma curva (±1 %) que o RPL nas fixtures rev7/rev37.

### 6.2 Edições de terreno e conservação
- Escavar abaixo da superfície: capacidade aumenta; litros ficam, nível cai (ok).
- Aterrar/colocar sólido dentro de água: o volume deslocado precisa ir para algum lado. Proposta: sai como `excess` da própria bacia (sobe o nível) e, se passar da soleira, vaza pelo link normal. Nunca destruir litros sem registro no ledger (`displaced → excess`).
- Furar a parede de uma bacia (nova boca mais baixa): re-certificar; os litros acima da nova soleira viram `excess` e escoam pelo link novo.
- Unir duas bacias (nível igual): `merge_candidate` já existe no grafo; falta o merge de verdade (curvas somadas).

### 6.3 Receptor cheio sem saída
Enche e vai para `excess` sem limite (visto na etapa 4b). Regra proposta: um receptor cheio **estende** (re-certifica com o novo nível: a "extensão agendada" que você descreveu) e, quando o nível chega à soleira da própria boca, ganha link novo. Sink só em borda do mundo/mar. Precisa de teste em 3+ bacias reais.

### 6.4 Atrito/tempo de trânsito
Scout com atrito padrão dá 8–22 s contra ≈3,8 s do RPL, e nenhum atrito único serve nas duas fixtures. Como o RPL não é verdade, a calibração será **por critério visual/humano**: o tempo de trânsito afeta só atraso da água, não a vazão em regime. Decisão humana (seção 10).

### 6.5 Muitas bocas por bacia
rev37 tem 4 bocas numa bacia (bocas `g:1`, `g:2` e duas `overflow`). Vasos comunicantes funcionam (nivelam em ≈ receptor). Regra de agrupamento de bocas na mesma soleira fica para a implementação.

## 7. Fita (cosmética)

- Entrada: polilinha do link (já guardada em `Link::path.polyline`), vazão instantânea Q, estado.
- Saída: geometria/partículas puramente visuais; **nenhum litro, nenhuma colisão, nenhum efeito sobre o ledger**.
- Largura ∝ `sqrt(Q)`; velocidade ao longo do caminho = comprimento/`transit_s`; some quando `Q=0` e a fila esvazia (`Draining`).
- LOD: só links dentro do halo da câmera; teto de partículas por link; fita nunca consulta o SDF (usa a polilinha).
- Desligável (`SCOUT_RIBBON=0`) sem alterar a simulação.

## 8. Plano em fases (cada uma termina com teste e uma run na runner)

| Fase | Entrega | Prova |
|---|---|---|
| R0 | `SCOUT_SUBSTITUTE=1` (padrão desligado) + `scout_snapshot` na sessão; RPL continua rodando | sombra idêntica à atual |
| R1 | Em modo substituição o RPL **não emite parcelas** nas bocas resolvidas; litros transferem só pelos links; bacias ainda vêm do RPL | ledger exato; rev7/rev37 com nível estacionário; custo/tick menor que o RPL |
| R2 | Fontes de água próprias (sem `received_litres` do RPL) | entrada nula quando fonte para; sem drift |
| R3 | `PitCertifier` próprio (ou RPL como biblioteca) + extensão de receptor cheio | curvas ±1 % vs RPL; cadeia de 3+ bacias real |
| R4 | Edições: escavar, aterrar, furar parede, merge | testes de conservação por edição; fixtures de edição rev36/rev37 |
| R5 | Fita (render) + painel de diagnóstico | revisão humana no jogo |
| R6 | **Remoção** de parcelas/relay/owner turns/absorvedores do RPL, atrás de revisão humana | build limpo; testes antigos que dependem do RPL removidos ou migrados |

Regra: nada de R6 sem aceite humano; R0–R5 mantêm o caminho antigo atrás do flag para A/B. Portões `G21_HUMAN_*` não são relaxados; testes que dependem do RPL antigo (ex.: `G21_HUMAN_CAUSAL_PROGRESS_NOT_PROVEN` na rev37) passam a ter critério próprio de substituição **definido por decisão humana**, não por mim.

## 9. Invariantes e testes obrigatórios

1. Ledger: `injetado = em_bacias + em_trânsito + em_sinks` a cada tick (já testado).
2. Litros inteiros; nenhum litro criado/destruído por edição sem entrada no ledger.
3. Determinismo: mesma sequência de edições + fontes ⇒ mesmo estado (hoje o scout é determinístico; a ordem de links usa `std::map`).
4. Regime estacionário analítico (1, 3 bacias; já testado) e em fixtures reais.
5. Edição: invalidação só dos links cujos blocos mudaram; nenhum link órfão com litros.
6. Persistência: salvar `{bacias, excess, fila de trânsito, fontes}`; links recalculáveis (scout) ao carregar; round-trip exato.
7. UNKNOWN: pausa sem débito; retoma ao carregar o chunk.
8. Orçamento: passos de scout por tick limitados; teste de pior caso (muitas bocas ao mesmo tempo).

## 10. Decisões humanas (respondidas em 2026-12-21)

1. **Escopo de R1:** usar o RPL (bacias/certificado) **se for o mais adequado** à nova arquitetura; caso contrário, um certificador próprio. Regra de implementação: o RPL entra só atrás da interface `PitCertifier` (biblioteca de curva/bocas), sem parcelas, relay ou turnos; se a curva/bocas do RPL não bastarem (ex.: extensão de receptor cheio), escreve-se o próprio.
2. **Critério de aceite:** ainda não existe; após o desenvolvimento será **teste visual** no jogo para ver se faz sentido. Até lá valem só invariantes técnicos (seção 9). Nenhum portão `G21_HUMAN_*` foi alterado.
3. **Tempo de trânsito/fita:** o mais próximo da vazão real da água, **priorizando desempenho**. Consequência: trânsito físico (comprimento / velocidade de escoamento realista, sem calibrar contra o RPL), fita barata (polilinha + teto de partículas, sem SDF).
4. **Aterrar dentro d'água:** o volume deslocado vira `excess` na própria bacia.
5. **Receptor cheio:** estende **automaticamente** (re-certificação com novo nível; sem teto fixo por padrão, apenas limite de segurança configurável).
6. **R6:** se a nova arquitetura ficar melhor, o RPL antigo é mantido como `legacy/` (fora do build), não apagado.

## 10b. Estado de implementação

- **R0 (feito nesta etapa):** flag `SCOUT_SUBSTITUTE` (padrão desligado; só reporta intenção) e `V3WorldSession::scout_snapshot(world)` com bacias (litros, excesso, nível) e links (estado, vazão, trânsito, comprimento, polilinha), somente leitura em relação ao RPL (apoiado no gêmeo de sombra). `Link::rate_lps` novo. Smoke `SCOUT2_SNAPSHOT` nos testes de sombra rev7/rev37.
- R1–R6: não iniciados.

## 11. Riscos

- O certificador de poço pode ser tão complexo quanto o RPL de certificado (mitigação: R1 reutiliza o do RPL).
- Atrito/trânsito sem referência confiável (mitigação: decisão visual humana).
- Várias bocas por soleira e merge de bacias não provados em terreno real.
- A rev37 muda de topologia entre execuções; comparações só por invariantes, não por ids.
- Teste automático só cobre sombra; a aceitação final é humana, no jogo.

### R0 verificação na runner (run 50865296258)

Native compilou e o `scout_snapshot` rodou na rev7 (14 amostras) e na rev37 (7 amostras): `ok` em todas, `substitute_flag=false`, `shadow_only=true`, ledger exato, sem erros. Links trazem estado (0=Active), vazão instantânea (rev7: 350,9 L/s; rev37: 206,1 e 269,1 L/s), litros em trânsito, comprimento e polilinha (14–37 pontos). Extrapolação com sink continuou em regime estacionário (rev7 e rev37). rev7 PASS; rev37 mantém o portão conhecido, inalterado. R0 concluída; R1 não iniciada.

## R1 — resultados na runner (flag `SCOUT_SUBSTITUTE=1`, rev7 e rev37)

Status: `PROPOSED / NOT_AUTHORIZED`, `HOLD_HUMAN_FLOW_REVIEW`, aceite humano `NOT_ISSUED`. Padrão desligado; caminho antigo intacto sem o flag.

**Mecanismo implementado (R1a–R1c).**
- `Core::set_scout_managed(opening)`: boca gerenciada não emite parcelas (`step`) nem faz relay (`relay_at` → `Invalid`).
- `Core::scout_debit/scout_credit`: litros que saem para o link contam como `drained`, os entregues como `injected`; ledger do RPL exato (teste em `test_rpl0_core.cpp`).
- `Core::scout_absorb_rest` + gancho no intake de `rpl2_basins.hpp`: o que uma bacia cheia **gerenciada** não consegue guardar sai do RPL (`drained`) e vai para o grafo, que o guarda acima da soleira (litros "só do grafo", `go`).
- `Graph::set_capacity`: o grafo acompanha a extensão/encolhimento da capacidade das bacias do RPL sem reconstruir (total de litros preservado).
- `scout_substitute_tick` (em `rpl2_step`, só com o flag): marca bocas dos links Ativos como gerenciadas; espelha débitos (primeiro os litros só-do-grafo, depois o reservatório do RPL) e entregas; reconstrução do grafo preserva trânsito e `go`.

**Evolução dos testes (3 execuções com o flag ligado).**
1. Sem sincronizar capacidade: grafo acumulava excesso falso (61 mil L) e o débito pedido era 2× o aceito.
2. Com capacidade sincronizada: divergência grafo×RPL = 0 e débito aceito = pedido, mas links só passavam ≈85 L/s (carga 0,165 m) e parcelas se acumulavam sem destino em bacias cheias (20 mil L na rev7, 70 mil L na rev37): relay desligado + bacia no limite da soleira.
3. Com `scout_absorb_rest` (run 51037825634): parcelas restantes ficam em 240–760 L (sem acúmulo); vazões dos links sobem para ≈390–400 L/s (rev7 400,2 L/s; rev37 390,5 e 378,2 L/s), perto da entrada; fontes estacionam em carga ≈0,61–0,62 m (excesso ≈2,1 mil L), como no gêmeo; `lost_litres`=0; débito aceito = pedido; ledger do RPL e do grafo exatos em todas as amostras; divergência grafo×(RPL+go) = 0 L (rev7) e ≤231 L (rev37, 59 L no fim). Entregas a receptor cheio ficam como `go` (crédito parcial, ex. 33 018 de 35 291 L) em vez de se perderem.
- rev7 PASS; rev37 mantém o portão `G21_HUMAN_CAUSAL_PROGRESS_NOT_PROVEN` (não relaxado; sob decisão humana, ver seção 10).

**Limites conhecidos.** Duas fixtures; só a rev7/rev37 de sombra; relay desligado apenas em bocas gerenciadas; water acima da soleira existe só no grafo (a superfície do RPL fica na soleira — o render deve usar `scout_snapshot`); receptor cheio guarda `go` mas ainda não estende automaticamente (R3); sem edições durante o teste de substituição (R4); aceite final é visual no jogo (decisão humana).

**Próximo:** R2 (fontes de água próprias) e R3 (extensão automática de receptor cheio + certificador), ou revisão visual do R1 no jogo com `SCOUT_SUBSTITUTE=1`.

## R2/R3/R5 results (flag ON, `[sub]`, runs 51046814567, 51050740685, 51203484594)

Status stays `PROPOSED / NOT_AUTHORIZED`, `HOLD_HUMAN_FLOW_REVIEW`, human acceptance `NOT_ISSUED`. No gate was relaxed;
rev37 still reports the known `G21_HUMAN_CAUSAL_PROGRESS_NOT_PROVEN`.

- **R2 lake as source.** The lake is a huge *Finite* reservoir (not FixedHead). Any opening whose source is not an RPL basin
  becomes a fixed-surface graph basin; its mouths are managed links. Lake `emitted_litres` collapsed from ~102 720 L to a few
  thousand; links `lake-opening:4 -> basin:52` (rev7), `lake-opening:4 -> basin:54`, `lake-opening:2 -> basin:81` (rev37) are Active.
- **Lake mouth law.** With the generic weir law the lake link delivered up to 5 093 L/s. Copying the opening's own law
  (orifice, area 0.27 m2, coef 0.68, max_lps 2200) gives a steady ~1 240 L/s per mouth (rev7 1 242, rev37 1 240/739). This is the
  physical orifice discharge; the old RPL only emitted ~100 L/s because of its parcel/relay mechanics, which is not ground truth.
- **Ledgers.** graph and RPL ledgers exact in every sample, `lost_litres` 0, mismatch 0 (rev7) / <=13 L (rev37).
- **Open issue.** Receiver basins cannot discharge what the lake delivers: credit_ok 171 865 of 404 129 L (rev7, 270 s), graph-only
  excess `go` grows to ~105 k L (rev7) and ~167 k L (rev37), basin 52 surface_y 1.7 m while its overflow link carries only ~44 L/s.
  Either the overflow mouth geometry/head is under-resolved (surface_y vs sill, top-area approximation R3-lite) or the lake
  discharge is a design choice that needs a human decision (visual test).
- **R5 ribbon.** `scout_ribbon_smoke` PASS (4 links, 1 mesh, 1 rebuild). Real in-game check is the user's visual test.
- Not yet investigated: late rev37 Unresolved link `basin:148:overflow:0`, basins 150-154 with y -36..-67.

### R2d/R2e diagnosis (runs 51210169103, 51214521053)

Status unchanged: `PROPOSED / NOT_AUTHORIZED`, `HOLD_HUMAN_FLOW_REVIEW`, acceptance `NOT_ISSUED`; `G21_HUMAN_CAUSAL_PROGRESS_NOT_PROVEN` on rev37 is the known gate, not relaxed.

- Core check (test group 17): lake orifice 1242 L/s -> pit (66 m2) -> 0.75 m weir, 30 s transit -> big pit. The overflow rate settles (1239.6..1242.0 L/s)
  at the analytic head (~0.98 m over the sill): the core does not oscillate and ~1 m of head over a 0.75 m weir is physical.
- Per-link diagnostics (`h_m`, `sill_y`, `src_y`, `recv_y` in `scout_snapshot`) showed the real-run overflow collapsing (44 L/s) because
  the receiver's in-flight back-pressure used a top area from the last, noisy curve segment (~3 m2): 12 k L in flight raised `recv_y` to +1.47 m
  (real surface -2.2 m). Fix: `robust_top_area` = mean plan area of the upper half of the certified curve, refreshed with each capacity sync.
- After the fix overflow rates follow the head (rev7 752 -> 1053 -> 538 -> 1480 L/s as the pit and the receiver fill), ledgers exact, lost 0.
- Remaining: `go` (graph-only water) still grows (rev7 106 k L, rev37 115 k L at ~220-270 s) and credit_ok stays ~43 % of credit_req.
  Cause: managed basins no longer receive parcels, which are what trigger the RPL certificate extension (G20 / r14 strict extension), so the RPL
  capacity of a receiver never grows while the graph keeps delivering. This is the R3 proper work item (receiver extension / recertification).

### R3 pit extension results (run 51224944862, commit "scout R3")

Status unchanged: `PROPOSED / NOT_AUTHORIZED`, `HOLD_HUMAN_FLOW_REVIEW`, acceptance `NOT_ISSUED`; rev37 `G21_HUMAN_CAUSAL_PROGRESS_NOT_PROVEN` is the known gate, not relaxed.

- `scout_pit.hpp` (bounded priority flood on the SDF; unknown/budget => INCONCLUSIVE) passes its synthetic tests (ASan/UBSan, GCC, MSVC).
  Cost on the runner: ~0.1 s per certification, 0.83 s (rev7) / 1.6 s (rev37) in total over ~280 s of simulation.
- Ledgers exact, lost 0, mismatch 0 (rev7) in all samples. Several certifications are INCONCLUSIVE (`unknown_sdf`, probe revision not covering the area yet) and retried after 20 s.
- Finding: the RPL certified top is already the physical sill, so volume above it is exterior terrain. The certifier reports spill levels
  0.19..0.91 m with 60 k..1.26 M L of "extra" volume (20 k cells): a basin at its sill next to flat ground floods an area of ~10^3 m2.
  The extension therefore absorbs `excess` into a much larger curve but does not make the water exist anywhere in-game:
  `go` (graph-only water) still reaches ~200 k L (rev7) / ~255 k L (rev37) and credit_ok stays ~30 % of credit_req.
- Conclusion: the remaining gap is not the transfer physics but the representation. Graph-only water has no in-game body; the RPL reservoir
  (and its mesh) only holds what its own certificate covers. Two decisions are needed from a human: (1) the intended discharge of the lake mouths
  (physical orifice gives ~1240 L/s, the old RPL emitted ~100 L/s); (2) whether certified extensions should be published back into the RPL core
  (`revise_capacity`) so that the reservoir mesh grows, which can only be judged in the visual test.

### G2-G4: graph-owned water, scout-discovered basins, merged pits (runs 51333517816, 51335255945, 51484978144, 51561289718)

Status unchanged: `PROPOSED / NOT_AUTHORIZED`, `HOLD_HUMAN_FLOW_REVIEW`, acceptance `NOT_ISSUED`; rev37 `G21_HUMAN_CAUSAL_PROGRESS_NOT_PROVEN` is the known gate, not relaxed. Human decision (2026-12-23): keep the physical lake
discharge (~1 240 L/s per mouth); the hybrid "RPL holds the water" mode is abandoned in favour of graph-owned water. All behind `SCOUT_SUBSTITUTE=1` (default off).

- `scout_pit.hpp`: `certify_basin` (lowest-first flood on the SDF from one or several seeds) returns the full floor-to-rim volume curve, per-layer wet footprints and the spill rim.
  Unknown SDF, cell budget, rise limit or a wet layer > 4096 cells => INCONCLUSIVE (never "closed").
- Screenshot finding (user, 2026-12-23): water filled a big pit although no link fed it and the pit is deep: the RPL certificate (119 k L) covered only part of the volume and the
  level was drawn too high. The new rule: a pit that nobody owns is not a continuation of the basin that spills into it. The scout that lands there asks the factory, which certifies
  the pit and creates a NEW basin (own curve, spill mouth, membership test); it fills, then spills onwards by the same rule ("creating and spilling").
- rev7 (G3b/G4b): lake 1 246 L/s -> pit (floor -1.5 m, 57 250 L) -> pit (floor -3.7 m, 129 125 L) -> deep cave pits (floor -70.8 m, 39 375 L; -73.9 m). Link rates 1 246 L/s at ~0.81 m weir head.
- rev37 (G4b): pits that spill into each other (communicating vessels) are detected and certified together (multi-seed flood; synthetic test: 98 000 L, spill 2.5 m instead of 1.5 m); one merge,
  flow reaches the cave pits (-68.7 m, -71.3 m), links 1 239 -> 1 976 L/s.
- In-flight back-pressure is now optional and off: it throttled sources whose receiver was full but passing the water on.
- Ledgers (graph and RPL) exact, lost 0 in all samples. Cost: ~113 ms (rev7), ~817 ms (rev37, 41 certifications, repeated on every rebuild: cache by landing point is open work).
- Not yet verified: the in-game picture (this is the human visual test), the water mesh of scout basins (G1/G3 draw them through `rpl3_surface_cells`/snapshot entries), persistence format,
  edit fixtures beyond rev7/rev37, moving the RPL to `legacy/` (R6, after the visual test).
