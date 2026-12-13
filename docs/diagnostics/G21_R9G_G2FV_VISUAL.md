# G2f-V — superfície visual com prova trilinear (2026-12-13)

Base 426046c3ee6631b0c2291760284966cf5a4b3607. Implementação candidata exclusivamente GDScript, flag R9G_G2FV_VISUAL=1 opt-in no runtime, OFF default. Nenhum Native, pin, launcher, CI-OPT-1 ou hidráulica alterado. G2f intake e demais G2 OFF, fase2 buffer suspensa, G3/G4/DFL5 bloqueadas.

## Causa e desenho

Original: threshold 5mm adaptativo/50mm legado, generation/revision/knots acionam rebuild inteiro. Posição.y segue head sem interpolação. _triangles é último rebuild. rpl3_surface_cells fornece footprint conectado atual mas não prova faixa vertical. rpl3_batch_probe usa trilinear dos voxels inteiros e área editável, UNKNOWN NaN. Não há epoch forte de streaming.

Candidata: chave por revisão global/local, geração, knots, footprint exato, spacing, margem, slab inteiro. ROI conservador contém todos centros/cantos, oito vértices da interpolação e vizinho +1 exigido pelo sample Native. Em cada apresentação verifica world ready e is_area_editable; sem autoridade ou orçamento (8192 amostras) recorta com probes frescos no head físico, nunca reusa valores inválidos. Lattice amostrado em vértices inteiros, interpola conforme Native (float32 final), sem hipótese de Lipschitz. Em slab com todos vértices positivos acima da margem +1e-5, convexidade multilinear certifica espaço livre de toda malha naquele slab; mesma footprint/identidade e residência permitem manter malha. Em contorno inclinado/cavidade recorta no head exato a partir de lattice válido; só reusa mesh se todos polígonos XZ idênticos ou se prova/plane inalterados. Não aumentar threshold; sem atraso de rebuild obrigatório. Fallback de prova parcial/UNKNOWN usa recorte existente, sem reaproveitar valores, preservando cobertura conhecida. Revisão/geração/knots/footprint/slab diferentes descartam prova; edição aceita limpa imediatamente e invalida snapshots; dirty/unknown/truncated/remove limpam superfície, sem manter nó visível removido. A revalidação por frame não é epoch forte; unload/reload entre verificações sem revisão depende da autoridade do terreno revisionado. Sem prova de pixels ou equivalência de geometria contínua fora do modelo discreto.

Apresentação só suaviza subida em slab inteiramente livre e identidade estável: max lag 2cm, taxa 0,24m/s, máximo ordinário 4mm/frame, convergência por dt; head físico autoritativo permanece intacto, sem overshoot. Descida, mudança de identidade/slab, recorte parcial ou salto que exceda orçamento de erro usam snap conservador e contabilizam motivo; segurança tem precedência sobre continuidade. Limites iniciais explícitos, não qualificação perceptual. No-tick frame só apresentação, sem advance do Native. Perfil CPU inclui update total, probe e commit/material/atribuição mesh (não timing GPU), por-owner motivos, erro, deltas, snaps, área e triângulos ativos. OFF continua algoritmo legado; apenas instrumentação.

## Validação focal

Workflow g21-r9g-g2fv: reuso DLL autenticado 16680094850 / Action 49125506707, identidade Native insumos/manifesto, engine pin, parse dos três scripts novos/alterados, sem build nem parser histórico repetido. Fixture headless usa mesmos snapshots e campo analítico trilinear: subida lenta/rápida, descida, pausas, slab, parede inclinada, cavidade, expansão/retração, perda de residência/UNKNOWN, edição, dirty, remoção/recriação. Compara malha/área/triângulos/vértices XZ com clipping de referência no head apresentado; massa/snapshot imutável, limites de erro, continuidade ordinária e redução estrita contagem global/flat. Compara OFF 20Hz snapshots e ON 60Hz apresentação; custo CPU e probes/mesh reportados, sem prometer ganho de FPS. Não usa terreno real nem simulação ou prova humana. Custo positivo e ausência de saltos perceptíveis ainda dependem de evidência real e avaliação do orquestrador.

Estado: G2FV_CANDIDATE_PENDING_FOCAL; não promover flag. Não repetir física G2f. Não implementar buffer nem avançar G3.


## Resultado focal autenticado — 2026-12-13

**G2FV_SNAPSHOT_PASS / G2FV_NATIVE_INPUTS_IDENTICAL / G2FV_VISUAL_NOT_FULLY_QUALIFIED / G2FV_OFF / AWAITING_ORCHESTRATOR_REVIEW.**

Candidato abe4de888daa3b3ab4bccfecc8c61df6da5877fc. [Action 49128602405](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/49128602405) SUCCESS, job 151126131970 SUCCESS, artifact 16682476024, ZIP 4086 bytes, SHA-256 recalculado 6616cfbadaf5352aea67a1d27d53b882090c5403a11be877bbd8b280075f420d igual à API, CRC PASS, dez membros. visual.json reconciliado com marcador G2FV_RESULT e G2FV_SNAPSHOT_PASS; os quatro stderr estão vazios. Reuso PASS_REUSED autenticado do build 16680094850 (publisher 50d3e0c811a4016499e6ed5f39cf4ea771101129, fingerprint 880c9d8642c712c010a9239260ebdc013e9bc306194c7a0f1ddfbcc3c8c149f1, DLL 5524dad02a23097df5e21eb2291f60ac439dd1b46b0b3e668ae9fabeecbddf5b, engine 4aa32de020ef9aea9fd9bf5a3a22fa72bb55db3dac6bd1cf8ac45b775d7749c3). Parser histórico não herdado: layer, runtime e fixture efetivos check-only PASS, execução fixture PASS. Native inputs idênticos, nenhum SCons/build, R1 preservado sem execução, nenhuma física ou regressão anterior repetida.

| Métrica | OFF | ON | Variação |
|---|---:|---:|---:|
| Rebuilds global |99|26|-73,74%|
| Consultas SDF global |4062|824|-79,71%|
| CPU update acumulado µs |37616|30823|-18,06%|
| CPU probe acumulado µs |990|224|-77,37%|
| CPU submit mesh acumulado µs |2298|583|-74,63%|
| Pico update µs |735|600|-18,37%|
| Updates |113|341|+201,77%|
| Rebuilds plano estável |60|1|-98,33%|
| SDF plano estável |2460|72|-97,07%|
| CPU plano estável µs |24626|11045|-55,15%|
| Updates plano estável |72|216|+200%|

29.849 asserts, zero falhas, 334 observações de cobertura. Área contra referência no head apresentado: erro máximo 0 m²; contagem triângulos e vértices XZ reconciliados dentro 1e-4m. Snapshot imutável (bytes), sem chamada de física. Erro máximo head 0,0200000286102294m, overshoot numérico 1,3113021890554e-8m; limites de teste 0,020001m/1e-6m. Delta ordinário 0,00400001454353338m, convergência em pausa e zero snaps durante subida lenta plana. 35 snaps contabilizados no conjunto adversarial, maior delta instantâneo 0,949999976158142m; não atribuir cada snap a causa específica sem decomposição por fase. 321 hits/9 misses de lattice, 334 checks de residência, 293 eventos mesh_reused, 15 mesh_revalidated; 4 fallback residency_or_budget, 3 invalid_geometry, 2 terrain_edit e remoção verificados. Final basin:2 8m²/16 triângulos, não soma temporal. Fixture 20Hz snapshots, candidata 60Hz apresentação, 2 frames sem snapshot por tick. CPU medida inclui update de parcelas/overlays (vazios na fixture), proof/footprint e render submit síncrono, não tempo GPU, não step Native, não comparação estatística de FPS. Probe fake analítico barato; medir custo efetivo Native/terrain em execução real. Três scripts parseados com engine/DLL reais, mas world/tool/session do focal são dublês; assinatura de is_area_editable(AABB) e get_voxel_tool confirmada no extension_api.json autenticado histórico. Não comprova custo/residência em terreno real, continuidade perceptiva nem ausência de saltos em contornos inclinados/cavidades: caminhos parciais usam head físico exato e podem saltar entre snapshots. Edições limpam todas as malhas opt-in imediatamente (conservador, não invalidação localizada), até novo snapshot, potencial flicker. Não alegar ganho Native, nem substituir avaliação humana. Comparação de cobertura é com o recorte discreto existente no head apresentado, não volume contínuo de água nem censo de pixels.

Tempo real: run REST 2026-12-13T15:35:11Z–2026-12-13T15:35:54Z; job 2026-12-13T15:35:14Z–2026-12-13T15:35:54Z. Reuso e identidade 2026-12-13T15:35:28Z–2026-12-13T15:35:39Z; parse+fixture 2026-12-13T15:35:39Z–2026-12-13T15:35:43Z. Sem fila de build/parser histórico.

**Disposição para avaliação:** aceitar prova focal de redução de rebuild/SDF e equivalência do recorte; manter flag OFF. Antes de qualificar G2f-V, propor uma validação visual focal curta com terrain real e sequência de snapshots compartilhados, medições separadas de custo Native probe/mesh/GPU, continuidade em paredes inclinadas/descidas e observação humana. Não repetir simulação G2f, não relaxar erro/segurança, não tratar snaps como continuidade plena. Se necessária suavização adicional de contornos, somente mediante autorização e prova geométrica. Nenhum buffer, hidráulica, pin, launcher, G3/G4/DFL5 alterado.
