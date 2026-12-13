# G2f fase 1 — fechamento causal archival (2026-12-13)

**Executor: G2F_PHASE1_NET_BENEFIT_NOT_PROVEN / G2F_PHASE2_DEFERRED_INSUFFICIENT_CAUSAL_EVIDENCE / G2F_OFF / AWAITING_ORCHESTRATOR_REVIEW.** Não é autorização de G3. CI_OPT1_R1_PRODUCTION_PASS preservado.

## Escopo e proveniência

HEAD inicial 00e88000cf637f63fbabee4544c05504e116b6d1 na branch exp/v3-reservoir-parcels. Contexto: handoff, protocolo, plano R9-G, relatório G2f fase1, progresso G2a-e, fechamento CI-OPT-1 e R1. G2a redução SDF sem ganho temporal; G2b/c Native sem benefício; G2d corredor suspenso; G2e Core PASS mas Native sem oportunidade; todas OFF. R9-F 47L/5L/512 FAIL permanece. A análise material usa somente Action [49125506707](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/49125506707), coleta 16681570409 e avaliação 16681401841. Nenhum novo build, parser, checker, teste, replay, regressão ou qualificação; apenas leitura dos registros e aritmética descritiva.

- Run completed/failure; jobs reuse 151116222869, Native 151116359559, collect 151117616081 SUCCESS, evaluate 151118825310 FAIL exit 1 G2F_PHASE1_NET_BENEFIT_NOT_PROVEN. 11 recibos reutilizados conforme handoff e job; não requalificados.
- ZIP coleta 6079409 bytes, SHA256 recalculado 5f5e9e2cd855461b8b30e82decf134f4fc7669aea1b03bbcacb5ee93518ea0f3; avaliação 100852 bytes, SHA256 3b65e27c87fd9c24fe186461af0786cf6ff7584fda49e7074dbc08ae26ace95f. Ambos iguais aos digests REST, CRC integral PASS. Todos os hashes declarados em collection-receipt.json reconciliados; ZIPs internos build f26a877eab1b4903b1c009a6692363e44bf28501b71eb0453c870f193cde835e e parser 5095a424056df85d01f890ce4bf563dcaafba02e7fb955495372185af9c48f70 iguais aos digests REST. OFF/ON metadata, manifesto e recibo build-parser idênticos entre envelopes; baseline_screen difere em bytes mas JSON semanticamente igual.
- Runtime/publicador 50d3e0c811a4016499e6ed5f39cf4ea771101129; DLL 5524dad02a23097df5e21eb2291f60ac439dd1b46b0b3e668ae9fabeecbddf5b; engine idêntico em ambas as sessões, conforme metadata e manifesto.
- Mesmos 95 registros de edição (93 efetivos), seed, GPU, DLL, engine; flags outras OFF em todas as amostras, perfil ON em ambas, flag intake conforme variante. 555/481 verificações ledger declaradas; todas amostras ledger exact; massa total 26.383.346L em ambas. 1616/1622 ticks, 1201/1203 pós; primeira parcela amostrada 3,75s em ambas; primeiro owner 23,8/23,1s, IDs/posições/capacidades divergentes. Não é par contrafactual de trajetória fixa.
- evaluation.json contém exatamente 20 gates booleanos: 16 PASS e 4 FAIL (all/post step_ms_not_increased e parcel_ticks_not_increased). A menção anterior a 18 PASS não corresponde à cardinalidade do JSON; gates físicos/identidade prévios são distintos. Nenhum gate alterado.

## Decomposição quantitativa

| Métrica global | OFF | ON |
|---|---:|---:|
| Step ms/tick |22,095976|32,480492|
| Absorber ms/tick |0,414239|0,363935|
| Step menos absorber ms/tick |21,681736|32,116557|
| Parcel-ticks |112880|148348|
| Parcelas/tick |69,851485|91,459926|
| Litros móveis/tick |10401,203|9217,346|
| Litros/parcel-tick (razão de exposições) |148,904536|100,780159|
| Step/parcel-tick ms (razão agregada, não custo unitário causal) |0,316328|0,355134|
| Candidatos/tick |201,282|355,851|
| Limite/candidato |0,915326|0,009389|
| Absorber ms/candidato |0,002058|0,001023|
| Contato ms/tick |0,052874|0,067134|
| Probes/tick |58,790|48,827|
| Reuso real |0|6568|
| Contatos limitados |4626|4275|
| Zero headroom |4133|3945|
| Residual L-tentativas/tick |1512,035|160,144|
| Residual L-tentativas por evento limitado |528,20|60,76|
| Emissão L/tick |37,037|38,888|
| Absorção L/tick |29,327|32,663|
| Relay L/tick |6,210|14,572|
| Pós step ms/tick |25,626|39,605|
| Pós parcelas/tick |82,784|111,909|
| Pós litros móveis/tick |12604,966|11001,958|

Economia absorber 0,050304 ms/tick, aumento step 10,384516 e residual aritmético step-absorber 10,434821 ms/tick. Absorber representa 1,87%/1,12% do step. O ganho local é real; não pode explicar aumento do restante. Step/parcel-tick +12,3%, mas inclui outros subsistemas; sem perfil Motion/owner/stream/visual isolado, não estimar percentagem causal. Menos massa móvel (-11,4%) e mais parcelas (+30,9%) implicam menor volume médio ponderado (-32,3%), não aumento de estoque móvel. Pico amostrado 115/156, final 76/103 instâncias e 12460/10097L. Lista final parcels limitada a 16 registros (6104/5726L, não censo); medianas 100/87,5L, <=10L 0/4, retenção G20 mediana 0,75/0,025s apenas nessa amostra não representativa, não idade de vida. Sem ID/idade por tick, não estimar sobrevivência, residência ou fragmentação por mecanismo.

Janelas pós-edits aproximadas de 10s, calculadas por diferenças de cumulativos entre amostras mais próximas (início último edit, não redefinição do gate oficial). OFF parcelas/tick 67,47;85,89;100,90;78,10;81,37;80,18 vs ON 81,53;123,46;114,41;110,18;121,96;114,33. OFF step 24,96;27,39;30,23;23,75;23,68;23,66 vs ON 29,67;41,37;40,31;41,23;41,67;41,25. Excesso não se limita a pico isolado. OFF relay 0;5,30;10,10;8,25;8,60;17,37 vs ON 19,14;19,75;18,47;18,29;21,51;18,37 L/tick. Janelas não sincronizadas em tick exato; associação temporal, não causalidade.

## Relay, owners e streaming

Relay aceito/local birth 93→335, ocupado 3378→4. Soma relay 10036→23635L; final openings registra 861→1764 parcelas emitidas (672→674 pelas duas bocas primárias, 189→1090 por overflow), 93→335 relayed parcels. Quatro vs seis bocas finais (duas primárias em ambos; duas vs quatro de overflow). Maior parte do relay ON 22934L em basin:10 perto de (106,2,27), comparável espacialmente mas não por ID ao OFF basin:169 (8078L). OFF basin:10 é outro local perto de (114,-2,51), ON correspondente aproximado basin:3: 27878/56735L vs 49177/56026L, ambos PENDING_G20_DEMAND. OFF basin:213 perto de (123,1,28) 18797/18797L PENDING_G20_BRACKET; ON basin:69 próximo em XZ porém head -1,143m e 20/258L, não equivalência de owner. Não parear IDs entre sessões. Maior emissão secundária e relay tornam plausível churn de parcelas menores, mas contadores de emissão/relay não fornecem genealogia de split/merge/removal nem contrafactual; ocupação pode ser efeito e causa de trajetória. Residual antes relay não é massa acumulada nem água perdida. OFF residual 2239298/2443448 L-tentativas concentrado em basin:169; ON residual distribuído principalmente basin:3 119352 e basin:70 103492. Zero headroom ainda ocorre apesar do ganho de custo; parcela fisicamente sem espaço não pode ser admitida por buffer não certificado.

Survey reasons finais: r14_component_turns 1114→1514, capacity_pressure_owner_turns 166→329, pending_owner_fair_turns 221→435, retained_capacity_saturated_ticks 221→435, retained_owner_resumes 146→421, retained_contact_pending 774→65, capacity_extended 9→7. SDF cut dos 5 sobreviventes 164819→192133, attempts 131→114; relay_sdf_queries final 12819→13925. São contadores/snapshots, não tempos nem censo completo de owners retirados. Evidência de maior atividade owner/scheduler, não prova de que buffer reduziria trabalho. Contato G2f unknown/suspended zero no perfil observado não certifica residência global. Logs stdout registram somente duas publicações DFL1 (1 e 32 tiles) em ambas, sem série de misses/residência/halo, backlog ou tempo streaming; stderr idêntico, seis erros de destino LOD ausente em cascata de edição. Não atribuir diferença a streaming nem descartá-lo; não confundir ausência de UNKNOWN contato com ausência de evento global. GPU/frame logs máximos amostrados 137,494/144,674ms, sem percentis comparáveis ou isolamento de CPU/GPU.

## Visual

190→1107 rebuilds (+482,6%), 72250→122675 consultas SDF (+69,8%), 875→4 triângulos finais (snapshot), 3917→3010 samples de head, erro máximo mesh reference+translation 2,20e-10/2,33e-10 m. Razão SDF/rebuild 380,3→110,8, não custo temporal. Evidência de churn de superfície e forte diferença de geometria/cobertura final; não há por-owner/tick rebuild reason, área molhada, timings de mesh/render, imagens ou pixels no pacote. Não afirmar falha visual específica ou que rebuild explica o step Native; pode haver custo indireto de wall-clock/streaming. Não qualificar suavização nem deslocar geometria por head sem certificar volume.

## Decisão e condição de reabertura

Suspender fase2 por insuficiência de evidência causal, não declarar impossibilidade teórica. Core já debita/crédita imediatamente após contato e folga. Fase1 economiza pouco do step e não melhora parcelas; a pressão residual reduziu muito mas churn cresceu. Não existe prova de que a água remanescente esteja em compartimento exclusivo certificado com folga, ou que armazenamento transitório reduza parcel-ticks e relay sem alterar vazão/soleira/pressão. C(h) investigado/certificado não equivale a compartimento buffer disjunto. Não usar espaço futuro, estoque invisível, head atrasado, bypass de UNKNOWN/solid/retorno, nem dupla contagem. Para reabrir, evidência nova autorizada deve medir coorte de parcelas por origem/idade/tamanho e criação/relay/merge/split/remoção, motivos de recusa e prova espacial de compartimento exclusivo por revisão/residência; separar timings Motion, owner, relay, streaming, rebuild/render. Demonstrar benefício líquido causal e conservação com head de massa real e spill/retorno/edição/UNKNOWN intactos antes de autorizar fase2. Não repetir par idêntico.

Recomendar ao orquestrador encerrar G2f OFF e preparar G3 como revisão de qualificação/seleção com baseline flags OFF, **nenhuma combinação ON** sem candidato qualificado individualmente. Se nenhum candidato apto, explicitar ausência e priorizar proposta de instrumentação causal focal/retomar problema hidráulico R9-F mediante autorização distinta. Não iniciar G3/G4/DFL5, Human37 ou nova física neste fechamento. Pin/launcher e guardas preservados por diff apenas documental.

## CI-OPT-1-R1

Recibo autenticado: cache hit produção, 0 godot-cpp, 0 bindings, 1 TU v3_world_session.cpp, 1 link. SCons 95,032s incluindo dry graph 22,006s; fingerprint 14,348s; cache validation 7,310s; script wall 166,965s; build+parser REST 224s, parser 14s, intervalo build→parser 7s, Native→collect 2s, collect REST 210s (169s step coleta); reuse gate→Native 3s. Tempos REST do infrastructure-timing.json prevalecem sobre aproximações de logs no handoff (5s/206s). Run 15:05:53–15:13:55Z, 482s total. Não somar tempos sobrepostos. Aprovação R1 anterior preservada, sem universalizar comparação com cold 613,013s; nenhuma alteração de chave, anchor, workflow ou cache.

**Encerrado para avaliação, sem autorização de avanço.**
