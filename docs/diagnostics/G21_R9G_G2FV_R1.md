# G2f-V-R1 — rodada única focal visual

Base 5964fde3fa699d7b6d374508547b7804529fe9ac. R1 de apresentação, não CI-OPT-1-R1. Reusa Action 49128602405 e 49129930698 como evidência histórica; não requalifica Native/CI/hidráulica. Candidata R9G_G2FV_VISUAL OFF default. Modificação única produção: rpl2_diagnostic_layer.gd.

(A) Identidade de footprint exato comparada só na entrada de snapshot (revision global/local, generation, knots, spacing, margin, slab, células); domínio e token imutáveis entre snapshots iguais. Caminho estacionário somente se prova correspondente, head apresentado == físico, world ready e ROI resident fresco: nenhuma varredura, deep copy, clip, probe, mesh submit. Perda de residência invalida prova e plano local; fallback existente. (B) Plano por célula construído ao adquirir prova: SDF trilinear é afim na vertical dentro do slab; centro e quatro cantos positivos nos dois extremos (margem +1e-5) certificam retângulo do recorte discreto; centro negativo ou todos cantos negativos nos extremos certificam vazio. Outros pontos usam interpolação e clipping original, sem relaxar tolerância. Células estáveis não são reclipadas, mas buffer de malha ainda é integral quando polígono muda. Não declarar upload parcial. Não interpolar contorno parcial em head inferior sem certificado de footprint/conectividade nesse head: rpl3_surface_cells expõe somente footprint da altura física, prova SDF pontual não substitui conectividade hidráulica. Mantém snap de segurança/contrato; se continuidade ou ganho líquido insuficientes, OFF e encerra. Sem mudar nível físico ou geometria Native.

Custo: identity, residency (chamada is_area_editable), contour incl. construção plano, probe, mesh submit e CPU total; contagem fast path e células estáveis/dinâmicas. Fixture afetada testa equivalência referência, contorno, invalidade, zero stale, fast path/plano. Replay focal real existente em mundo descartável para comparar alterações, não repetir campanha hidráulica G2f. Três variantes OFF original, ON igual número de snapshots, ON final 3x frames em série controlada. Não confundir baseline OFF stale com segurança equivalente; custo residência separado. Novo harness câmera ortográfica junto a triângulo real, SDF de clearance e testemunho de pixels água ON vs oculta; aguarda 8 frames, não confundir witness diferencial com aceite humano ou prova de LOD. Fotos podem permanecer insuficientes. Focal gates: equivalência, segurança, benefício líquido e continuidade ordinária; coleta SUCCESS não implica qualificação. Nenhuma nova rodada automática, G3/G4/DFL5/pin/launcher bloqueados.


## Encerramento focal — 2026-12-13

**G2FV_R1_FIXTURE_PASS / G2FV_R1_REAL_COLLECTION_PASS / G2FV_R1_GEOMETRY_SAMPLED_PASS / G2FV_R1_NET_BENEFIT_FAIL / G2FV_R1_CONTINUITY_NOT_QUALIFIED / G2FV_CLOSED_OFF / AWAITING_ORCHESTRATOR_REVIEW.**

Runtime c8443956b46e640b37eeba7af298627b09b103a0, [Action 49131358262](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/49131358262) SUCCESS job 151134951146, [artefato 16683486681](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/49131358262/artifacts/16683486681), ZIP 3.586.461 bytes, SHA256 8bae900ec0d95c2b097d8a47ecb6da7751f598e3ee97eace246cbe91b944ea24 recalculado e igual API/log, CRC integral PASS, 37 membros: 28 PNGs, fixture.json, real.json, reuse receipt, seis logs. Marcadores G2FV_SNAPSHOT_PASS, G2FV_R1_SUMMARY, G2FV_REAL_RESULT reconciliados. DLL PASS_REUSED artifact 16680094850, SHA256 5524dad02a23097df5e21eb2291f60ac439dd1b46b0b3e668ae9fabeecbddf5b, producer 50d3e0c811a4016499e6ed5f39cf4ea771101129, fingerprint 880c9d8642c712c010a9239260ebdc013e9bc306194c7a0f1ddfbcc3c8c149f1, engine 4aa32de020ef9aea9fd9bf5a3a22fa72bb55db3dac6bd1cf8ac45b775d7749c3. Inputs Native iguais; sem compilação, CI-OPT-1-R1 ou regressões hidráulicas. Fixture carregou script modificado; parser novo harness PASS. Run 62s (16:01:23–16:02:25 UTC), reuso 12s, fixture/parser/coleta 23s. Não reexecutar campanha física G2f.

### Fixture afetada

29.852 verificações, zero falhas, 334 amostras. Rebuilds 99→26, SDF 4062→824, CPU 37276→20608µs (-44,7%) com 113→341 updates. Plano estável CPU 24477→7553µs, 60→1 rebuild, 2460→72 SDF. R1 171 idle hits, 489 reutilizações de célula estável/72 células dinâmicas (contagens de operações, não células únicas). Erro área zero; head máximo 0,0200000286102294m, overshoot numérico 1,3113021890554e-8m, delta contínuo máximo 0,00400001454353338m; dentro dos limites preexistentes. 35 snaps adversariais preservados. Pico ON 897µs vs OFF 693µs. Prova de recorte discreto, não continuidade universal. Comparação com fixture histórica ON 30823µs é apenas descritiva entre execuções.

### Terreno real: três variantes na mesma sessão

37 edits aceitos; 96 ledger checks, 135 linhas e 135 linhas complementares R1, 36 snapshots Native (3 subidas, zero descidas naturais), 32 inputs controlados congelando Native, 64 no-tick, 2 residência, 1 edição. 133 superfícies visíveis da apresentação final e 69 auditorias da variante igual = 202 observações de geometria; todas parciais, zero full slab. 550 pares SDF frescos, erros área, contorno, SDF, head e overshoot zero. Não alegar descida natural ou cavidade. Campo head controlado é input visual, não água física. Mesma entrada/terreno para três variantes; não comparar trajetória de runs diferentes como se fossem idênticas.

| Métrica total | OFF | ON igual | ON final |
|---|---:|---:|---:|
| Updates |71|71|136|
| CPU update µs |94377|155049|159244|
| Rebuilds |19|33|33|
| SDF |6590|1478|1478|
| CPU probe µs |34035|12063|12710|
| CPU mesh submit µs |2269|3829|3953|
| Pico update µs |6548|18327|15523|
| Identity µs (ON) |—|1137|1163|
| Residency µs (ON) |—|218|464|
| Contour µs (ON) |—|110147|111322|
| Idle hits (ON) |—|37|101|
| Stable cell ops (ON) |—|1902|1902|
| Dynamic cell ops (ON) |—|3128|3128|

CPU +64,29% igual, +68,73% final, rebuild +73,68%, SDF -77,57%. Nas 36 updates Native: OFF 9274µs/3 rebuilds/510 SDF, ON igual 23327µs/4/248, ON final 22942µs/4/248. Excluindo residência/edição: OFF 94254µs, ON igual 134770µs, ON final 142014µs (68/68/132 updates). Portanto FAIL mesmo sem cobrar custo da segurança adicional, e em frequência equivalente. 64 no-tick em ON final: 2181µs acumulados, zero SDF/rebuild/submit; 71 updates com snapshot: 157057µs, mais 6µs advance pós-invalidação = 159244µs. Fast path elimina trabalho redundante no-tick; residência preservada em 135 checks final/71 igual. Custo contour 111322µs (69,9% CPU final), inclui preparo do plano e recorte, não isoladamente upload; 3128 operações dinâmicas vs 1902 estáveis. A otimização localizada de polígonos não elimina necessidade de rebuild integral quando contorno muda. Não ocultar essa limitação contabilizando updates como uploads parciais. OFF legacy usa tolerância existente e preserva mesh stale em unload; a candidata não relaxa recorte ou segurança. Nenhum GPU timing/FPS ou inferência estatística.

### Continuidade, invalidade e capturas

30 snaps (13 descent_no_overshoot, 13 partial_contour, 4 identity_or_slab_change); 3 Native e 27 controlados. Máximo 0,22315668202765m (mudança física Native); 5mm em subidas/descidas ordinárias controladas e salto abrupto 0,20m em descida. Delta contínuo zero no real porque zero full slab. A API rpl3_surface_cells só informa footprint atual, sem certificado de conectividade em head intermediário; não autorizada interpolação parcial. Resultado não atende continuidade solicitada. Invalidação real: 132 OFF retém 17,5599108200986m²/272 triângulos, ON limpa superfície/prova e referência confirma ausência; 133 retorna 17,5599108200986m²/272 triângulos; edição aceita 37→38 e limpeza imediata sem ressuscitar; equal também recebe sinal de invalidação. Não interpretar OFF stale como resultado seguro.

28 PNGs 14 pares indexados, 12/12 tentativas com clearance witness e diferença de pixels (1415–24958 amostras de pixel com passo 3 e limiar RGB, exclusão faixa superior). Inspeção de contact sheet: água visível nas 11 capturas pareadas Native/controladas, câmera próxima e ortográfica; 132/133/134 ainda fundo cinza/LOD incompleto, 132 OFF stale azul/ON ausente, 133 água restaurada em ambos. 7 mensagens de LOD destination block ausente, sem script error, parser e fixture stderr vazios. Testemunho de pixels mede ON vs ocultação no mesmo view, não compara todo frame OFF/ON nem prova mesh LOD completo. Câmera reposicionada entre amostras e sequência descontínua, não vídeo contínuo nem aprovação perceptiva; sem aceitação humana. ZIP original contém toda telemetria/PNGs.

### Disposição final

Encerrar a candidata **G2FV_CLOSED_OFF**, não iniciar R2 automaticamente. R1 resolve custo redundante estacionário mas não ganho líquido nem continuidade em recorte parcial. Não promover flag; manter evidências e código experimental OFF. Recomendar ao orquestrador que G3 seja apenas revisão/seleção de candidatas individualmente qualificadas, sem presumir G2f-V aprovada; G3 não executada. Não alterar Native/hidráulica, buffer, pin, launcher, R1 CI, G3/G4/DFL5. G2a-f OFF e fase2 suspensa; R9-F 47L/5L/512 FAIL preservado. Nenhuma nova rodada autorizada por este fechamento.
