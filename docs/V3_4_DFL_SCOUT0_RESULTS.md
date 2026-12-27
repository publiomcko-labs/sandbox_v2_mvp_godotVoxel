# V3.4 — SCOUT0: resultados do protótipo isolado

Data: 2026-12-17. Branch exclusiva: `exp/v3-scout-transfer-links` (derivada de `exp/v3-reservoir-parcels` em 48f3ebd). **Estado: PROTOTYPE_CI_PASS_SYNTHETIC_ONLY / NOT_AUTHORIZED_FOR_INTEGRATION.** Sem aceite humano, sem promoção, sem alteração de runtime da RPL, de contrato ou de qualquer branch existente. Especificação: [V3_4_DFL_SCOUT_TRANSFER_PROPOSAL.md](V3_4_DFL_SCOUT_TRANSFER_PROPOSAL.md).

## Escopo entregue
- `native/src/fluids/scout_link.hpp` (namespace `sandbox::scout`, C++20, sem SceneTree; reutiliza apenas `Vec3`, `Capacity`, `Litres` e `add_exact` de `rpl0_core.hpp`): explorador de volume zero, bacias donas da massa, bocas, links com fila de trânsito em litros inteiros, invalidação por evento de edição, retomada de UNKNOWN por evento, ledger exato.
- `tests/v3/test_scout_link.cpp`: 11 grupos de propriedades sobre SDF analítico (caixas e rampas).
- `.github/workflows/scout0-core.yml`: GCC (+ASan/UBSan) e MSVC `/W4 /WX`, disparado por push neste branch (somente nos três arquivos acima) e por `workflow_dispatch`.

## O que foi verificado localmente
GCC 13.3 `-O2 -Wall -Wextra -Werror -pedantic`, clang++ com os mesmos flags, e GCC com `-fsanitize=address,undefined -fno-sanitize-recover=all`: todos PASS. O teste `test_rpl0_core.cpp` existente continua compilando e passando (nenhum arquivo da RPL foi tocado). **CI (GitHub Actions, run 50266914712, commit a40a51c, 2026-12-18): GCC (com ASan/UBSan) e MSVC `/W4 /WX` PASS.** A primeira execução (commit e9d8f22) falhou só no MSVC por aviso C4996 (`std::getenv`) em `rfc123_trace.hpp`, header já existente puxado por `rpl0_core.hpp`; resolvido com `/D_CRT_SECURE_NO_WARNINGS` neste workflow, sem tocar em arquivos da RPL. O mesmo aviso pode afetar qualquer outro alvo MSVC `/WX` que inclua `rpl0_core.hpp`; não foi investigado.

| Grupo | Propriedade comprovada |
|---|---|
| 1 | Queda a partir da boca superior pousa no ponto analítico (±0,3 m), caminho monotonicamente descendente, termina em Pit |
| 2 | Determinismo bit a bit e independência do orçamento de passos por chamada (budget 7 = ilimitado) |
| 3 | Entrada em corpo d'água conhecido encerra com receptor/sumidouro corretos |
| 4 | UNKNOWN pausa sem avançar; retomar reproduz exatamente o caminho completo |
| 5 | Boca dentro de sólido → `ClosedMouth`, nenhum caminho inventado |
| 6 | Largura do canal medida: 0,50 m com paredes, ≥5,9 m (teto) em terreno aberto; comprimento ≈ 40,9 m numa rampa de 40 m a 0,2 |
| 7 | Cascata A→B(poço)→C(poço)→oceano: ledger exato em todo tick, bacias B e C criadas pela certificação, **zero consultas SDF em repouso**, água chega ao oceano |
| 8 | Com orçamento pequeno o link fica pendente e a água **não é debitada** enquanto o caminho não existe |
| 9 | Edição sem relação não faz nada (mesmo link, mesmas consultas); edição no caminho: link vai a Draining, litros em voo ainda chegam, novo explorador gera novo link mais curto; edição que fecha a boca: link Closed, nada descartado, `excess` acima da capacidade certificada |
| 10 | Canal estreito limita a vazão ao seu teto (493 L em 10 s para teto de 49,4 L/s); o largo transfere mais, limitado pelo volume acima da soleira |
| 11 | Receptor sobe até a soleira da origem: fluxo cessa hidraulicamente, `merge_candidate` sinalizado, equilíbrio em 2,15 m, igual ao valor analítico; nada descartado acima da capacidade |

## Medidas observadas (máquina local, não CI, não comparáveis com GPU/jogo)
- Queda de 4 m até o poço: 130 consultas SDF, 57 passos.
- Cascata completa A→B→C→oceano (três caminhos descobertos): **227 consultas SDF e 154 passos de explorador no total**; depois disso, 0 consultas.
- Rampa de 40,9 m com medição de largura: 1638 consultas (o custo se concentra nas sondas de normal e de largura, ~40 consultas/m). Largura e normal são os candidatos a otimização.
- Referência de contexto, **sem equivalência de carga**: o G21 registra 42179 consultas num único tick final de movimento da RPL (rev7). Os dois números medem cargas diferentes e não provam ganho; a comparação válida é a do §10 da proposta, na mesma fixture.

## Defeito encontrado e corrigido durante o protótipo
Com atraso de trânsito, a vazão calculada só pelo nível instantâneo do receptor ignora os litros em voo: a fonte continuava despejando com a carga inicial e o receptor terminou 0,94 m **acima** da fonte (≈940 L de ultrapassagem). Corrigido usando como contrapressão a superfície **comprometida** do receptor (litros dele mais os que estão na fila), `Basin::surface_y_if`. Passou a coincidir com o equilíbrio analítico e o teste 11 verifica que o receptor nunca ultrapassa a fonte em mais de 5 cm. Relevante para a integração: qualquer modelo com fila de trânsito precisa dessa contrapressão.

## Limitações conhecidas (não resolvidas)
1. **Terreno sintético.** Caixas e rampas com SDF analítico; sem saliências/cavernas reais, sem Voxel Tools, sem LOD. Nada aqui prova comportamento no terreno real nem na fixture rev7; essa comparação com a RPL (§10 da proposta) não foi feita.
2. **Critério de poço ingênuo.** O explorador declara Pit onde o fundo é plano e ele para. Um piso plano aberto não é um poço; no sistema real a certificação deve decidir se o ponto é fechado ou tem uma borda mais baixa (e então gera nova boca). No protótipo a fábrica de certificação é um stub de teste.
3. **Bocas não são descobertas.** Elas são fornecidas (a busca incremental de bocas, §7 da proposta, não foi prototipada).
4. **Merge só é sinalizado**, não executado (a fusão real de dois reservatórios pertence ao G20.3).
5. **Um único caminho** por boca (linha central); divisões em cristas e espalhamento em lajes não são representados.
6. **Lei de capacidade do canal e vertedouro são placeholders** (`1000·Cw·b·H^1,5`, profundidade de projeto 0,15 m); precisam de calibração contra a RPL.
7. Invalidação por edição é O(links × chaves) por evento; sem índice chave→links ainda. Sem persistência de links nem de filas em trânsito. Os scouts pendentes são atendidos em ordem de id, sem justiça entre eles.
8. A água só sai da fonte até a soleira; escoamento reverso (receptor acima da fonte antes do merge) não é modelado.

## Próximos passos possíveis (nenhum autorizado)
- Comparar o explorador com as trajetórias da RPL na fixture rev7 (receptor, tempo de chegada, consultas).
- Reduzir o custo de normal/largura e prototipar a fila de prioridade da borda (§7 da proposta).
- Definir o contrato do critério de poço com a certificação R14.

## SCOUT1 fase 1: adaptador de terreno (2026-12-18)

Estado: **ADAPTER_CORE_CI_PASS, sem Godot, sem Voxel Tools, sem terreno real.** CI run 50270211552 (commit 6803050): GCC estrito, GCC com ASan/UBSan e MSVC `/W4 /WX` PASS.

Entregue:
- `native/src/fluids/scout_terrain_adapter.hpp`: `BasicAuthorityTerrain<Authority, Point>`, template sobre qualquer autoridade com `bool sample(Point, uint64_t revision, double&)`. `false`, revisão diferente, entrada não finita e saída não finita viram UNKNOWN, nunca ar. Sem vínculo (`unbind`) tudo é UNKNOWN. O `TerrainView` devolvido continua válido entre `bind()` sucessivos (o probe real vive um tick).
- `native/src/fluids/scout_terrain_fluids.hpp`: alias `AuthorityTerrain` sobre o `sandbox::fluids::SdfAuthority` real (`dfl3_flow.hpp`); incluir só do lado Godot. Compilado contra o header real num teste descartável (compila; o `dfl3_flow.hpp` emite um aviso antigo `range-loop-construct` no GCC 13.3 que impede `-Werror` nele, por isso o adaptador testado não o inclui).
- Chaves de bloco e `tile_keys_for_edit` espelham o `RevisionedVoxelProbe` (`kTile=8`, tile lido com 1 voxel de borda, interpolação trilinear). Uma edição em voxel `v` afeta amostras com `floor(p)` em `[v-1, v]`; a margem padrão de 1 voxel cobre isso.
- `tests/v3/test_scout_terrain_adapter.cpp`: contrato UNKNOWN/revisão/NaN, unicidade e sinal das chaves, chaves de edição com vizinho pela borda, caminho idêntico via adaptador e via vista direta, detecção de edição, e `Graph` que pausa sem débito em UNKNOWN e em revisão defasada e retoma por evento. Teste de mutação manual: 6 mutantes do adaptador (margem 0, aceitar NaN, ignorar revisão, aceitar entrada não finita, piso errado em negativos, UNKNOWN como ar) foram todos detectados.

Não verificado / premissas:
1. Nada foi lido do Voxel Tools real. A borda de 1 voxel e `kTile=8` vêm da leitura de `v3_world_session.cpp`, não de uma edição real medida.
2. Sinal do SDF (negativo = sólido) é inferido do código de edição do projeto (`old>=0` virando `<0` ao adicionar), igual ao protótipo.
3. As chaves dos blocos tocados guardam pontos do caminho e das paredes laterais, não todos os pontos intermediários das sondas de largura; uma edição entre a parede e o caminho pode escapar da invalidação em casos extremos (a margem de 1 voxel mitiga, não elimina).
4. A pergunta de receptor do `Graph` ainda usa caixas alinhadas aos eixos, não os domínios molhados certificados da RPL. Isso é trabalho da fase 2.

Fase 2 (não iniciada): converter bacias e bocas da RPL (`rpl2_basins.hpp`: `Basin`, `G21PrismBox`, geometria de boca com `throat`/`sill_m`) para `Basin`/`Mouth` do SCOUT, trocar `receiver_at` por consulta ao domínio real, e comparar em modo sombra (sem alterar o runtime da RPL) receptor, tempo de chegada e consultas na fixture rev7. Exige expor o estado via `V3WorldSession` e recompilar a extensão nativa no runner.

## SCOUT2 fase 2c: modo sombra no terreno real (rev7)

Estado: `PROPOSED / NOT_AUTHORIZED`. Aceite humano: `NOT_ISSUED`. O RPL não foi alterado; o scout só lê.

**O que foi feito.** `V3WorldSession::scout_shadow_probe(world)` (novo, somente leitura) lê bacias e aberturas do RPL vivo, monta um `scout::Graph` pela ponte (`scout_rpl_bridge.hpp`, domínio molhado exato do certificado do RPL), liga o terreno real (`RevisionedVoxelProbe` preso à revisão) e devolve por boca: receptor, caminho, trânsito, largura mínima e consultas ao SDF. O teste `godot/tests/rpl3_scout_shadow.gd` estende o rev7 sem alterá-lo e chama a sonda a cada 4 amostras. Workflow: `.github/workflows/scout2-shadow.yml` (runner DESKTOP-SAFGO15, mesmo grupo de concorrência dos fluxos CI-OPT-1).

**Medições (fixture rev7, run 50414041215, revisão 7).**

| Item | Valor |
|---|---|
| Bacias finitas lidas | 2 (`rpl:basin:52`, `rpl:basin:66`) |
| Boca escaneada | `rpl:basin:52:overflow:0` |
| Receptor encontrado pelo scout | `rpl:basin:66` |
| Passos / consultas SDF | 108 passos, 958 consultas |
| Comprimento / trânsito / largura mínima | 16,30 m / 22,4 s / 1,5 m |
| Respostas UNKNOWN | 0 |
| Tempo da sonda | cerca de 8,3 ms por chamada (na thread principal) |
| Scouts não resolvidos | 0 |

Para comparação: o RPL tem 44 pontos de `certified_path` nessa boca e, no G21, 42179 consultas SDF no último tick.

**Não comparável / não verificado.**
- `downstream_owner` do RPL está vazio nessa boca, então não existe receptor do RPL para confrontar (`receiver_match` não se aplica). O scout achou `basin:66`, coerente com haver 2 donos no rev7, mas isso NÃO é concordância verificada com o RPL.
- O caminho do scout (29 pontos) não foi comparado ponto a ponto com o `certified_path` (44 pontos); falta exportar o JSON (o proxy do ambiente bloqueia o download de artefatos, só os logs são legíveis).
- A boca `rpl:lake-opening:4` pertence ao lago estático (`hydro:static_water`), que não é bacia finita do RPL; não foi escaneada.
- No shadow, toda bacia é tratada como cheia com 2000 L de excedente, para que as bocas fiquem acima da soleira. Nível e receptor reais podem diferir.
- Capacidade de canal e largura usam a lei provisória (placeholder) do protótipo.
- Premissas do SDF (sinal, halo, chaves de bloco) seguem apenas inferidas; o fato de o scout ter pousado numa bacia real sugere sinal correto, mas não prova.

**Não interferência.** Rev7 com a sombra: observações 1851 L móveis / 5217 ticks (run 50412985888) e 1831 L / 5216 ticks (run 50414041215); o baseline sem sombra deu 1851 L / 5217 ticks (run 50338295825) e a própria sombra reproduziu esse valor numa execução. O rev7 varia entre execuções (tempo de relógio); a sombra não demonstrou efeito, mas isso não substitui um teste pareado.

**Defeitos encontrados no caminho.** (1) Os headers do Windows definem `small`/`large` como macros: renomeei variáveis em `scout_link.hpp`. (2) O laço da sombra checava scouts pendentes antes do primeiro `step()` e nunca rodava: corrigido.

### Comparação de caminho (run 50480273334, rev7, mesma boca `rpl:basin:52:overflow:0`)

| Medida | RPL (`spill_paths`) | Scout |
|---|---|---|
| Pontos / comprimento | 44 / 16,5 m | 29 / 16,3 m |
| Ponto final | (96,62; 0,16; 47,20) | (108,38; −2,61; 47,88) |
| Distância entre os finais | 12,1 m | |
| Distância média / máxima, pontos do scout até a polilinha do RPL | | 5,26 m / 12,08 m |
| Distância média / máxima, pontos do RPL até a polilinha do scout | | 3,32 m / 8,56 m |

**Leitura (honesta).** Os caminhos divergem. O caminho do RPL fica em y≈0,16 (altura da soleira) e termina a cerca de 3,4 m da boca em planta, portanto parece ser a rota de transbordo dentro do domínio molhado, não uma descida até o receptor. O scout desce 2,9 m e anda cerca de 13 m para leste. Por isso essa comparação NÃO prova nem refuta o scout: mede grandezas de natureza diferente. A divergência de 12 m no fim é um dado, não um erro confirmado.

**Ainda aberto.** Confrontar o receptor do scout (`rpl:basin:66`) com o destino real dos parcels que o RPL emite dessa boca (campo `source_opening` dos parcels no snapshot, onde acabam), pois é o único comportamento observável do RPL equivalente a "receptor". O teste pareado (com e sem sombra) também continua pendente. Os valores de 1851 L / 5217 ticks desta run coincidem com o baseline.

### Receptor do scout vs destino observável do RPL (run 50485618379, rev7, uma amostra)

O RPL não preenche `downstream_owner`, mas o comportamento dele é observável nos litros e nos parcels:

| Dado do RPL | Valor |
|---|---|
| Litros transportados pela boca `rpl:basin:52:overflow:0` | 28979 L |
| Litros recebidos por `rpl:basin:66` | 27328 L |
| Litros ainda em parcels emitidos dessa boca (114 parcels) | 1651 L |
| Soma recebido + em trânsito | 27328 + 1651 = 28979 L (fecha exatamente com o transportado) |
| Centro de `rpl:basin:66` / soleira | (114,16; −2,61; 50,77) / −2,19 |
| Posição média dos parcels em trânsito / y mínimo | (102,3; −1,22; 46,7) / −2,32 |

**Leitura.** Nessa amostra, todo o transporte contabilizado da boca 52 chegou à bacia 66 ou está a caminho dela, e os parcels em trânsito estão descendo para leste em direção ao centro da 66. O scout apontou `rpl:basin:66` como receptor, com final em (108,38; −2,61; 47,88), na mesma cota do fundo da 66 e a cerca de 6,6 m do centro dela. Isso é **concordância de receptor** para esta boca e esta amostra, e só isso: é uma boca, um fixture, uma amostra. Não valida trânsito (22,4 s) nem taxa, e a concordância não mede a trajetória exata dos parcels (que não foi registrada ponto a ponto). Caveat: o scout rodou com a bacia 52 tratada como cheia + 2000 L; o resultado é de receptor, não de volume.

**Pendente.** Teste pareado com e sem sombra; mais bocas e fixtures (rev21, rev36, rev37); comparar trânsito e taxa com o RPL em vez de só o receptor; escrever a evidência em JSON legível (artefatos bloqueados pelo proxy).

### Fixture rev21 (run 50487928257, modo `g204_on`)

Resultado: caso nulo. No rev21 o RPL termina com 1 dono (`owners=1`, 469 L móveis, 2820 ticks): só o lago estático, sem bacia secundária. A sombra lê 1 abertura (a do lago, fonte não finita) e 0 bocas carregadas, sem erro, em cerca de 0,3 ms. Não houve scout, portanto nada a comparar. Serve só como prova de que a sombra não quebra nem custa nada quando não há bacia secundária.

Variação do rev7 entre execuções com a sombra: 1851 L/5217 ticks, 1831 L/5216, 1830 L/5212. O baseline sem sombra deu 1851/5217. A diferença entre execuções existe, mas a sombra não tem como ser distinguida dela sem um teste pareado; segue pendente. Os fixtures rev36 e rev37 usam outros testes/launchers (`g21-human-rev37.ps1`) e não foram rodados.

### Fixture rev37 (37 edições humanas; runs 50494640712 e 50496695781)

**Portão pré-existente.** O teste `rpl3_g21_human_rev37.gd` termina em `G21_HUMAN_CAUSAL_PROGRESS_NOT_PROVEN` mesmo SEM a sombra: na run 50496695781 rodei o rev37 original (`scripts/g21-human-rev37.ps1`, `[only37]`) e ele falhou com o mesmo motivo antes de qualquer chamada do scout. (Atenção: o passo do workflow aparece como `success` na API porque usa `continue-on-error`; o log mostra a falha.) A causa desse portão não foi investigada. Consequência: o rev37 só rodou até essa falha, então só 2 amostras da sombra (fase `original`, antes do ponto de falha) e nenhuma na extensão posterior. Não há teste pareado que comprove ausência de interferência; só sei que a falha ocorre com e sem a sombra.

**Amostras da sombra (revisão 37).**

| Amostra | Bacias | Bocas carregadas / ligadas | Receptor do RPL informado | Scout concorda | Consultas SDF | UNKNOWN | Tempo |
|---|---|---|---|---|---|---|---|
| 1 | 3 | 3 / 3 | 2 | 2 | 599 | 0 | 4,9 ms |
| 2 | 3 | 4 / 4 | 3 | 3 | 554 | 0 | 7,4 ms |

Bocas (valores do final do replay): `basin:99:overflow:0` e `:1` têm `downstream_owner` = `basin:98` no RPL e o scout também aponta `basin:98` (caminhos curtíssimos, 0,35 m e 0,06 m, bocas praticamente coladas ao receptor, concordância trivial). `basin:43:overflow:0` (RPL sem `downstream_owner`): o scout aponta `basin:98` (9,2 m, trânsito 8,2 s, largura 2,0 m, 430 consultas). Em amostras anteriores a mesma estrutura apareceu com outros ids (`basin:71` para `basin:74`, 15,5 m, 876 consultas), pois os ids mudam durante o replay.

**Observável do RPL (último truth, mesma amostra).** `basin:43` transportou 26379 L; `basin:98` recebeu 87438 L no total, vindo de `basin:99` (53938 + 117 L transportados) e do restante; os parcels em trânsito da boca 43 (20 parcels, 940 L) estão em média em (99,0; −0,47; 46,8) com y mínimo −1,63, descendo na direção de `basin:98` (centro (114,1; −1,92; 50,9)), o mesmo padrão do rev7. Não consegui fechar o balanço exato por bacia, porque `basin:98` também recebe parcels de outras origens (lago), então a conta de litros não prova sozinha que a 43 vai para a 98.

**Leitura.** No rev37 há 3 de 3 receptores concordando onde o RPL informa o dono, e 1 caso (43→98) consistente com o movimento observado mas sem confirmação formal. É evidência a favor do scout, em um fixture que não passa o próprio portão causal do projeto, com 2 amostras.

## SCOUT2: teste pareado do rev7 e diagnóstico do portão do rev37 (runs 50500326288 e 50502790769)

**Pareado do rev7 (3 rodadas, baseline original `g21-rev7.ps1` vs `scout2-shadow.ps1`, mesma build, mesmo runner).**

| Rodada | Baseline (L móveis / ticks) | Com sombra (L móveis / ticks) |
|---|---|---|
| 1 | 1870 / 5218 | 1870 / 5218 |
| 2 | 1870 / 5218 | 1870 / 5218 |
| 3 | 1851 / 5217 | 1851 / 5217 |

Em todas as rodadas, o par é idêntico (owners=2, blocked100=0). O rev7 varia entre rodadas (1851 ou 1870), mas a sombra não deslocou nenhum resultado dentro do par. Cada execução levou 276 s, com e sem sombra. Isso sustenta, para o rev7 e três pares, que a sonda não interfere; não prova ausência de interferência em outros fixtures nem em outras cargas. (Numa tentativa anterior, o baseline estourou o timeout do script, `RPL2_GPU_TIMEOUT`, sem relação com a sombra; a causa não foi investigada.)

**Portão do rev37 (`G21_HUMAN_CAUSAL_PROGRESS_NOT_PROVEN`), diagnóstico só de leitura (`rpl3_diag_rev37.gd`).** O único dono avaliado, `rpl:basin:98`, está limpo (`clean`), sem blockers, `growth=true`, `dirty=false`, sem limite estrutural, `internal_return=0`, `false_sill=0`. O que reprova é `load_at_least_prior=false`: carga de fonte emitida 193169 L contra o piso histórico 193276 L (falta 107 L, 0,055%). Também `historical_numeric_gate=false` (picos: nodes 18221 < 32768, pages 0). O piso é uma constante histórica fixa; o total emitido depende do tempo de parede da máquina. Isso explica a falha com e sem a sombra. Não alterei o portão nem recomendo relaxá-lo sem decisão humana.

### Fixture rev36 (36 edições; run 50516236845)

O teste (`rpl3_scout_shadow_rev36.gd`, estende `rpl3_r14_human_replay.gd`) terminou `PASS` (`R14_REPLAY_36_EDITS_233_SECONDS`, `ledger_exact=True`). 33 amostras da sombra, 0 respostas UNKNOWN, 0 scouts pendentes, cerca de 5,6 a 9,2 ms por sonda quando há scout (0,3 a 0,8 ms quando não há).

Estrutura do RPL no rev36: 2 bacias (`basin:45`, `basin:46`) e 1 boca de transbordo (`basin:45:overflow:0`, `downstream_owner` vazio). O scout aponta `basin:46` (10,15 m, trânsito 10,6 s, largura mínima 2,06 m, 528 consultas SDF).

**Sem comparador.** Nessa amostra final a boca do RPL emitiu e transportou 0 L (`basin:45` está em 73652 L, igual ao que recebeu), então o RPL não moveu água por ela e não existe destino observável para confrontar. O scout só roda porque a sombra trata toda bacia como cheia + 2000 L. Portanto o rev36 dá estrutura e custo, não concordância de receptor. Observação: o stderr do Godot traz `Destination block (1, 0, 0) not found when cascading edits on LOD 2` (módulo de voxel); não verifiquei se aparece sem a sombra, o teste passa mesmo assim.

**Resumo dos fixtures.** rev7: concordância de receptor (destino observável 52 para 66, balanço fecha). rev21: sem bacia secundária. rev36: receptor achado, sem comparador. rev37: 3 de 3 concordando onde o RPL informa dono; portão do teste falha com e sem a sombra por 107 L.

## SCOUT2 etapa 2: taxa e trânsito do scout contra o RPL (run 50520474624; rev7 e rev37)

> **CORREÇÃO (etapa 3, run 50523640355).** A conclusão abaixo de que "o scout subestima a taxa em cerca de 4,7 vezes" está ERRADA. Usei `transported_litres`, que é `emitted_litres + relay_litres`; cerca de 94 a 97% disso é **relay** (deslocamento: o volume que entra na bacia empurra o mesmo volume para fora pela abertura, sem passar pela lei de vertedouro). A descarga autônoma do RPL (`emitted_litres`) é muito menor. Veja a etapa 3. A parte de trânsito (tempo 3,8 s pela lei de Little) continua válida e foi confirmada com a velocidade medida dos parcels.

Método: a cada amostra (2 a 3 s de parede) registrei, por abertura do RPL, `transported_litres` e, por bacia, `received_litres`, com o tempo simulado; o scout calcula a taxa que teria na altura real da água do RPL (`rpl_head_above_sill`), com a lei provisória `Q = min(1000·cw·W·h^1,5 ; capacidade do canal)`, `cw=1,7`, `W=0,75 m` (largura de vertedouro do RPL para essa abertura). Taxa observada = variação de `transported_litres` por segundo simulado. Rev7: 47 amostras úteis; rev37: 28 (boca 43) e 43 (bocas de 99). O rev37 falha o portão de sempre (107 L), mas gera a série.

**Taxa em regime.** O RPL estabiliza a água na boca 52 (rev7) e na 43 (rev37) com carga h = 0,165 m sobre a soleira e vazão observada ≈ 400 L/s (396 a 403 L/s em todas as janelas). A lei do scout dá 85,5 L/s para a mesma carga: **o scout subestima a taxa em cerca de 4,7 vezes**, nos dois fixtures. Em regime, vazão de saída = vazão de entrada (a água que a bacia recebe do lago), então o equilíbrio do scout ficaria numa carga bem maior: h = (400/(1700·0,75))^(2/3) ≈ 0,46 m contra 0,165 m do RPL. A largura efetiva implícita pelo dado do RPL é 400/(1700·0,165^1,5) ≈ 3,5 m, e não 0,75 m. No início da subida (carga 0,09 a 0,14 m) o RPL emite 0 a 64 L/s e o scout prevê 36 a 69 L/s, ordem de grandeza compatível, mas o RPL passa por uma rampa que o modelo de vertedouro não reproduz.

**Trânsito.** Rev7, boca 52 para 66: litros em trânsito ≈ 1455 L (transportado 29760 menos recebido 28305; a 66 só recebe dessa boca), taxa média 387 L/s, logo pela lei de Little o tempo médio de trânsito do RPL ≈ 3,8 s. O scout dá 21,9 s para o mesmo caminho: **cerca de 5,8 vezes mais lento**. Dos 16,3 m de caminho, o RPL implica ≈ 4,3 m/s; o scout implica ≈ 0,74 m/s. No rev37 a boca 43 para 98 não permite o mesmo cálculo, porque a 98 recebe também de 99 e do lago (recebido 93521 L contra 30639 L transportados pela 43); as bocas 99 para 98 têm caminhos de 0,02 a 0,35 m, sem informação.

**Leitura.** O receptor concorda, mas taxa e tempo do scout, tal como estão, NÃO reproduzem o RPL: a lei de vertedouro/canal e a velocidade de deslizamento são provisórias (parâmetros do protótipo, nunca calibrados). Se o modo substituto fosse ligado hoje, a bacia de origem esvaziaria cerca de 4,7 vezes mais devagar e a água chegaria cerca de 5,8 vezes mais devagar. A taxa observada de 400 L/s é uma única condição de regime (carga 0,165 m): um ponto de calibração, não uma curva; a dependência com h (expoente) não foi medida. Limitação adicional: a vazão observada vem de `transported_litres` (litros emitidos como parcels), não de uma medição independente na bacia receptora.

## SCOUT2 etapa 3: lei de vazão e velocidade (run 50523640355; rev7 e rev37)

Mudanças: `Mouth::law_lps` (lei de orifício estilo RPL opcional, com teste de unidade; padrão continua o vertedouro), ponte copiando tipo/área/coeficiente/`max_lps` da abertura do RPL, varredura de atrito e retenção de impacto no scout, e velocidade dos parcels do RPL registrada. Aberturas de transbordo do RPL nos dois fixtures são do tipo **vertedouro** (coeficiente 0,62, largura 0,75 m, `max_lps` 1400 a 14000), não orifício.

**Descarga autônoma × relay.** Na carga de regime (0,165 m sobre a soleira):

| Fixture, abertura | Emitido autônomo (RPL) | Lei do scout (1,7·W·h^1,5) | Parte de relay no total transportado |
|---|---|---|---|
| rev7, 52 | 10 a 11 L/s | 85,5 L/s | 97,2% |
| rev37, 43 | 23 a 25 L/s | 85,5 L/s | 93,7% |
| rev37, 99 (0) | 13 a 15 L/s | 85,5 L/s | 96,3% |

A taxa autônoma observada é de 8,5 vezes (rev7) a 3,5 vezes (rev37) menor que a lei de vertedouro do scout, e difere entre fixtures com a mesma carga, então não é função só da carga (a lei do RPL inclui coeficiente 0,62, a carga a jusante e orçamentos de emissão que o scout não modela; nem com o coeficiente 0,62, que daria 53 L/s, bate). Além disso, a água que o RPL realmente passa para a bacia de baixo (cerca de 400 L/s, igual à entrada que a bacia de cima recebe do lago) vai por relay: o RPL mantém a bacia no nível da soleira e repassa a entrada. O scout, com lei de vertedouro, subiria a bacia até a carga em que saída = entrada (≈0,46 m contra 0,165 m). São comportamentos físicos diferentes, não um parâmetro mal calibrado; decidir qual vale é decisão de projeto.

**Trânsito.** Velocidade medida dos parcels emitidos pela abertura (média ponderada por litros): rev7, 52: 3,95 m/s (máx. 5,95), compatível com a lei de Little (3,9 s para ≈16 m); rev37, 43: 2,57 m/s (máx. 5,48). Varredura do scout (transit s / comprimento m):

| Atrito, retenção | rev7, 52 para 66 | rev37, 43 para 98 |
|---|---|---|
| 1,5; 0,5 (padrão atual) | 22,7 s / 16,6 m | 8,5 s / 9,7 m |
| 0,5; 0,5 | 9,0 s / 19,6 m | 4,2 s / 10,0 m |
| 0,2; 0,5 | 6,9 s / 20,6 m | 3,4 s / 9,9 m |
| 0,05; 0,5 | 6,5 s / 22,9 m | 3,1 s / 9,9 m |
| 0,05; 0,9 | 5,8 s / 23,5 m | 2,5 s / 9,8 m |
| 0,0; 0,9 | 5,8 s / 25,0 m | 2,4 s / 9,8 m |
| Referência RPL (Little ou comprimento/velocidade) | ≈3,9 s | ≈3,8 s (9,7 m a 2,57 m/s) |

O receptor é o mesmo em todas as combinações. O padrão atual (1,5) é de 2,2 a 5,8 vezes lento demais. Nenhuma combinação acerta os dois fixtures: atrito 0,5 dá 9,0 s no rev7 (2,3 vezes alto) e 4,2 s no rev37 (+10%); atrito 0 a 0,05 dá o contrário. Com atrito baixo o caminho do rev7 também alonga (de 16,6 para 23 a 25 m), o que indica que o atrito muda a trajetória, não só o tempo. Uma calibração com dois pontos de dados não é conclusiva; seria preciso mais bocas.

**Conclusão da etapa 3.** O receptor é robusto. Tempo de trânsito pode ser aproximado com atrito baixo (0,2 a 0,5, erro de cerca de 10% a 130%), mas não de forma única. A taxa de transferência não tem calibração válida: o RPL nesses fixtures transfere por relay, e o modelo de taxa do scout é outra física. Antes do modo substituto é preciso decidir entre (a) imitar o relay do RPL no scout (o link repassa a entrada da bacia de cima em vez de aplicar lei de vertedouro) ou (b) aceitar a física de vertedouro e comparar o comportamento de nível, sem esperar igualdade com o RPL.

## SCOUT2 etapa 4: gêmeo com física de vertedouro (sem repasse) — run 50614989472

Status: `PROPOSED / NOT_AUTHORIZED`, `HOLD_HUMAN_FLOW_REVIEW`, aceite humano `NOT_ISSUED`. Somente sombra: o gêmeo nunca escreve no RPL.

Decisão do usuário: o repasse (relay) do RPL existe para simplificar a criação de partículas e não faz sentido no link; o link usa lei de vertedouro e comparamos o comportamento dos níveis, sem esperar igualdade com o RPL.

Método: grafo persistente alimentado só pelo delta de `received_litres` das bacias de cabeceira do RPL; reconstrói quando revisão/topologia mudam (reinicia o estado); passo dt = Δtempo de simulação.

Resultados:
- Ledger exato em todas as amostras (rev7: 130, rev37: 70), sem erros; `step_ms` máx. 7,8 ms (rev7) e 5,9 ms (rev37).
- rev7 (bacia 52 → 66, após o último rebuild em 201,5 s): o gêmeo sobe a fonte de 0,325 m para 1,72 m em 268 s (RPL fica em 0,325 m), com excesso acumulando (13 186 L). O link debitou 7 707 L em ~66 s (≈117 L/s) contra ~400 L/s de entrada. A bacia 66 do gêmeo ficou com ~3 000 L contra 28 244 L no RPL.
- Causa identificada no código: `Link::channel_cap_lps` usa o placeholder `channel_cw=1,7`, `channel_depth_m=0,15`, largura mínima 1,5 m → ≈148 L/s, que limita a taxa antes da lei de vertedouro (que a ~1 m de carga daria >1 000 L/s). Ou seja, o nível alto do gêmeo vem do teto de canal placeholder, não da física do vertedouro.
- rev37 (43/99 → 98): o gêmeo só ganhou links em ~282 s (5 mouths após rebuilds por topologia), então a janela de comparação é curta: bacias ainda alinhadas ao RPL (b43 0,324/0,324; b98 −1,843/−1,843; b99 −1,588 vs −1,585), links com poucos litros em trânsito.
- Limites: fixtures únicas; rebuild zera o estado do gêmeo; sem modo substituição real; parâmetros de canal não calibrados.

Próximo passo proposto (precisa de decisão humana): substituir o teto de canal placeholder por um derivado da geometria do caminho (ou removê-lo e deixar só a lei da boca) e repetir o comparativo de níveis.

### Correção de critério (decisão do usuário, 2026-12-20)

O RPL antigo **não é fonte da verdade**: tem problemas de nível, busca de boca, saída de boca e erros de exploração. Portanto "o gêmeo difere do RPL" não é defeito; as comparações acima com níveis do RPL são apenas contexto. O RPL passa a ser usado só como gerador de entrada (litros recebidos nas cabeceiras) e de topologia.

Critérios próprios do gêmeo daqui em diante: ledger exato; nível da fonte converge para o ponto em que a lei da boca iguala a entrada (sem excesso crescendo indefinidamente); sem oscilação; receptor coerente com a geometria do terreno; custo por passo limitado.

Mudança: `GraphParams::channel_cap_enabled` (padrão `true`, testes antigos intactos); o gêmeo usa `false`, então a taxa vem só da lei de vertedouro da boca. Testes locais SCOUT0/1/2 passam (-Werror). Execução na runner pendente.

## SCOUT2 etapa 4b: bacia 99 e extrapolação de 300 s do gêmeo — run 50626690334

Status: `PROPOSED / NOT_AUTHORIZED`, `HOLD_HUMAN_FLOW_REVIEW`, aceite humano `NOT_ISSUED`. Sombra apenas; o RPL não é referência (ver "Correção de critério").

Método: o gêmeo B segue além do fim da fixture (rev7 a partir de 255 s; rev37 a partir de 275 s), alimentando cada cabeceira com a vazão média dos últimos 30 s (rev7: bacia 52 ≈ 400,7 L/s; rev37: bacia 43 ≈ 400 L/s, bacia 99 ≈ 0,25 L/s). Ledger exato em todas as linhas (17 rev7, 16 rev37). Fixtures: rev7 PASS; rev37 mantém o portão conhecido `G21_HUMAN_CAUSAL_PROGRESS_NOT_PROVEN` (inalterado).

Resultados:
1. **Convergência com saída livre.** Enquanto o receptor está abaixo da soleira (≈0,16 m), a fonte converge: rev37 bacia 43 estaciona em y=0,616 m com excesso ≈2 108 L e entrega ≈400 L/s entre 60 e 120 s; rev7 bacia 52 fica em 0,58–0,66 m até ~60 s.
2. **Submersão.** Quando o nível do receptor passa da soleira (rev7 ~80–100 s; rev37 ~120–140 s), o carga efetiva passa a ser a diferença de níveis, a taxa cai para ≈200 L/s e a fonte volta a subir linearmente (~20 mm/s) junto com o receptor. Os dois sobem em bloco, com diferença quase constante (≈0,49 m na rev37).
3. **Causa da subida ilimitada:** o receptor do gêmeo é um tanque fechado (sem bocas próprias e sem extensão do reservatório — `PENDING_EXTENSION` só acumula `excess` com área de topo fixa). Com entrada de 400 L/s e nenhuma saída, o sistema enche; isso é limite do modelo de teste, não evidência contra a lei de vertedouro.
4. **Bacia 99:** não drena até a soleira; drena até igualar o nível do receptor (98): estabiliza em y≈−1,84 m, 17,3 mil L, com a taxa líquida ≈0 (vasos comunicantes), recebendo ≈0,25 L/s. Isso corrige a explicação anterior ("esvazia até a soleira").
5. Custo: passo do gêmeo ≤ 8,5 ms (etapa 4), extrapolação sem erros.

Limites: duas fixtures; vazão de entrada extrapolada como constante; receptor sem saída; submersão usa só a diferença de níveis (sem perda de energia); sem extensão automática de bacia.

Próximo passo sugerido (decisão humana): dar ao receptor uma saída/extensão real (ou sink) para testar o estado estacionário completo da cadeia fonte→receptor→saída.

## SCOUT2 etapa 4c: sink terminal virtual — run 50654032105

Status: `PROPOSED / NOT_AUTHORIZED`, `HOLD_HUMAN_FLOW_REVIEW`, aceite humano `NOT_ISSUED`. Sombra apenas; RPL não é referência.

Método: no gêmeo B (só extrapolação), todo receptor sem saída própria ganha uma boca virtual (soleira no nível cheio, largura 0,75 m, lei de vertedouro) ligada a um `Sink` sem capacidade (trânsito 5 s). Gêmeo A inalterado. Teste analítico local (`test_scout_link.cpp`, grupo 12): bacia cheia com entrada de 400 L/s converge para h=0,4610 m contra h_eq=0,4617 m, ledger exato (GCC/clang `-Werror`, ASan/UBSan).

Resultados:
- **rev7 (52 → 66 → sink), 300 s: regime estacionário atingido.** Fonte estaciona em y=0,6179 m (excesso 2 141 L) a partir de ~60 s e não muda mais; receptor estaciona em y=−2,932 m (excesso 4 622 L). Taxa do sink = 8 014 L por 20 s = 400,7 L/s, igual à entrada extrapolada (400,7 L/s). Carga de equilíbrio da fonte 0,4627 m (analítica 0,4627 m para 400,7 L/s). Ledger exato em todas as 16 linhas. Sem a submersão runaway da etapa 4b.
- **rev37: inconclusivo.** Nesta execução a topologia foi outra (bacias 15, 46, 47) e a vazão média das cabeceiras nos 30 s finais foi 0 L/s, então a extrapolação não tem entrada para testar o equilíbrio; só mostra drenagem lenta (sink 3 696 L em 300 s, ledger exato). A rev37 muda de topologia entre execuções e continua com o portão conhecido `G21_HUMAN_CAUSAL_PROGRESS_NOT_PROVEN` (inalterado). Não conclui nada sobre a lei.
- rev7 PASS.

Limites: sink é simplificação (não testa extensão de reservatório nem bocas próprias do receptor); entrada extrapolada constante; duas fixtures, uma válida.

Próximo passo sugerido: janela de taxa por cabeceira que ignore trechos com inflow 0 (ou usar a taxa máxima sustentada) e uma terceira fixture com cadeia de 3 bacias para o regime estacionário completo.

## SCOUT2 etapa 4d: cadeia de 3 bacias e entrada de pico — run 50679766445

Status: `PROPOSED / NOT_AUTHORIZED`, `HOLD_HUMAN_FLOW_REVIEW`, aceite humano `NOT_ISSUED`.

**Teste de cadeia A→B→C→oceano (sintético, `test_scout_link.cpp` grupo 13):** entrada constante de 400 L/s em A durante 1 200 s, scouts criam os links, sem teto de canal. Oceano recebe 400 L/s nos últimos 300 s; níveis estacionários B=7,881 m e C=3,881 m (carga analítica 0,3811 m sobre cada soleira); A=10,361 m (0,02 m abaixo do teórico por serrilhado de injeção — a bacia A está na curva certificada de 2 m²; tolerância 0,05 m). Ledger exato em todos os passos; GCC/clang `-Werror`, ASan/UBSan OK.

**Extrapolação com taxa de pico sustentado (janela ≥15 s):**
- rev7: taxa 402,1 L/s; fonte estaciona em y=0,619 m (excesso 2 152 L) e receptor em y=−2,931 m; sink recebe 24,1 mil L por 60 s ≈ 402 L/s (entrada). Ledger exato. Reproduz a etapa 4c.
- rev37: ainda inconclusivo. Nesta execução as cabeceiras (bacias 15 e 47) têm `received_litres` = 0 durante toda a janela, então não há entrada para extrapolar (taxa 0 L/s mesmo com pico); apenas drenagem lenta (sink 3,7 mil L em 300 s), ledger exato. Limite da fixture/observável (o RPL entrega água às bacias de outra forma que não `received_litres` nessas cabeceiras, ou a topologia desta execução não tem a cabeceira com vazão), não do modelo. rev37 mantém o portão `G21_HUMAN_CAUSAL_PROGRESS_NOT_PROVEN` (inalterado); rev7 PASS.

Conclusão parcial: a lei de vertedouro + trânsito inteiro + sink produz regime estacionário correto em teste analítico (1 e 3 bacias) e na rev7. Falta um caso real com entrada não nula e cadeia de 3 bacias.

## SCOUT2 etapa 4e/4f: link Unresolved nunca era refeito — runs 50850882929 e 50854211966

Status: `PROPOSED / NOT_AUTHORIZED`, `HOLD_HUMAN_FLOW_REVIEW`, aceite humano `NOT_ISSUED`. Sombra apenas.

**Achado (run 50850882929, rev37):** o histórico de entrada sobrevive às reconstruções (corrige taxa 0); taxas de pico: 525,7 L/s (cabeceira A) e 397,3 L/s (cabeceira B). A cadeia B→receptor→sink estabiliza, mas a cabeceira A sobe até y≈18 m (excesso 179 mil L): seu link tinha ficado `Unresolved` (receptor vazio, 0 L debitados). O scout foi lançado com carga ≈0 acima da soleira (velocidade de saída mínima 0,3 m/s), caiu no pé da parede onde nenhuma bacia é certificável, e o link `Unresolved` nunca era refeito, apesar de a carga crescer metros. No probe de sombra (bacia cheia + 2 000 L) o mesmo scout acha o receptor (`rpl:basin:46`). Defeito do grafo, não da fixture.

**Correção:** `Link::scouted_head_m` registra a carga no momento do scout; `Graph::retry_unresolved()` (início de `step`) descarta links `Unresolved` (sem litros, ledger intacto) cuja carga atual passou de `max(2×, +0,1 m)` e deixa `schedule()` explorar de novo. Teste 14 (`test_scout_link.cpp`): carga mínima → `Unresolved`; +1 000 L → `Active` com receptor B. GCC/clang `-Werror`, ASan/UBSan, e os testes de adaptador e ponte passam.

**Resultado (run 50854211966):**
- rev7: taxa de pico 545,6 L/s; fonte estaciona em y=0,7221 m; sink recebe 32 738 L por 60 s (148 335−115 597) ≈ 545,6 L/s = entrada. Ledger exato em 130 amostras.
- rev37 (ids desta execução: 54, 72, 73): taxas de pico 529,9 e 679,0 L/s. Todas as bacias estacionam: 54 em y=0,7103 m (excesso 3 047 L), 73 em y=0,0132 m, receptora 72 em y=−0,8674 m. Sink: (309 203−236 670)/60 = 1 208,9 L/s = soma das entradas (1 208,9 L/s). Carga de equilíbrio da bacia 54 = 0,557 m (analítica para 529,9 L/s), compatível com a soleira ≈0,153 m. Ledger exato em 69 amostras, sem erros.
- rev7 PASS; rev37 mantém o portão `G21_HUMAN_CAUSAL_PROGRESS_NOT_PROVEN` (inalterado, não relaxado). Godot simultâneo permitido nos workflows `scout2-*` por decisão do usuário (2026-12-21); apareceu apenas o aviso.

Conclusão: com lei de vertedouro, trânsito inteiro, retry de links não resolvidos e sink terminal, as duas fixtures reais (rev7: 2 bacias; rev37: 3 bacias, duas cabeceiras) chegam a regime estacionário com saída = entrada e ledger exato. Limites: entrada extrapolada constante (pico sustentado); sink virtual no gêmeo B apenas; ids de bacia da rev37 variam entre execuções; sem modo substituição real do RPL (continua não implementado e não autorizado).

## SCOUT2/3/4 etapas R2 a N3: água do grafo, edição local e visual (2026-12-25 a 2026-12-27)

Estado: `PROPOSED / NOT_AUTHORIZED`; `HOLD_HUMAN_FLOW_REVIEW`; aceitação humana `NOT_ISSUED`. Nenhum portão foi relaxado
(`G21_HUMAN_CAUSAL_PROGRESS_NOT_PROVEN` no rev37 e `REV7_FINAL_F10_CERTIFICATE_MISSING` no rev7 seguem como antes).

### Mudanças (todas no gêmeo `scout_rpl_twin.hpp` e no certificador `scout_pit.hpp`)
- **I1** recertificação local: cache de corpos por ponto de pouso, reutilizado se nenhuma edição tocou a caixa (+2 m).
- **I2/J1** bacia provisória quando a certificação é inconclusiva; **brecha**: corpo conhecido aberto por uma edição mantém a
  pegada e ganha spill no ponto da brecha.
- **K1** largura da crista medida no terreno; **K3** regra de fusão (ambas acima do rim comum); **K4** parede em falso rim;
  **K5** pacotes em voo entregues depois do rebuild; **K6** spill de brecha em bacia RPL.
- **L1/L2** log de rebuilds, ids estáveis `scout:pit:<x>_<2y>_<z>`, rebuilds de fusão agrupados (>= 3 s).
- **M1** absorção de bacias RPL que ficam acima do rim comum (anéis de bacias).
- **N1** bacia RPL e corpo scout no mesmo vazio (pouso a <= 6 m horizontal, 2,5 m vertical) viram um corpo só
  ("duas camadas de água").
- **N2** testemunha visual (`vis`: por que cada bacia tem ou não superfície), pools RPL absorvidos não são desenhados,
  parede de falso rim no máximo uma rodada a cada 8 s (acabou a tempestade de merges da sessão 3).
- **N3** busca de semente livre até 4 m e disco de reserva de 3 m para bacias provisórias (água do grafo nunca fica sem visual).

### Resultados (replay de 4 sessões de edições reais, regressão pareada rev7/rev37)
| Sessão | Rebuilds | Ids | Excesso máx. (L) |
|---|---|---|---|
| 1 (200 s) | 36 | 7 | 44 828 |
| 2 (200 s) | 14 | 5 | 30 098 |
| 3 (390 s) | 38 | 35 | 125 553 |
| 4 (600 s) | 30 | 8 | 53 234 |

Livro-caixa exato em todas as amostras (257 na regressão), `lost_litres` 0, nenhuma bacia scout > 2 000 L sem superfície.

### Aberto
- Sessão visual M1: só 2 de 3 aberturas de lago apareceram no grafo (instrumentação `ops` adicionada para ver o estado de
  cada abertura do RPL).
- Sessão 3 ainda é a mais pesada (35 ids, excesso máx. 125 k L).
- Certificação acima da primeira boca (reservatório que sobe acima da boca) ainda não implementada.
- R6 (mover o RPL antigo para `legacy/`) só após aceitação visual humana.
