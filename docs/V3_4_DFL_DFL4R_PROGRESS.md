## T4 — Core R5 e DLL instrumentada confirmados (2026-12-01)

Fonte native `67afe13242d7ef242b3da7f5eb48ba6a9d0647ce` — Native Action [46659028471](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46659028471), job `142683205961` **PASS** (compilação de DLL, A5, V3 mods/SQLite, DFL1 headless). Artefato imutável `15495140279` extraído e DLL `godot/bin/sandbox_native.windows.template_debug.x86_64.dll` de 1537024 bytes teve SHA-256 real **`0EA1B5764A7758C0E5D468D15FD96B3FDEE9724F93B3E6DD56AAE46EBB0358E2`**; engine pinado `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`. Job GPU genérico `142690774417` ainda em progresso; **workflow Native geral ainda não considerado concluído**.

Core amplo [46659780649](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46659780649): GCC/Linux PASS; Windows cancelado por timeout geral de 5 min após comprovados FIFO full cut 2394L, parcial 400L, fechamento/drenagem e split child 16945L / merge e múltiplos spills. Campanha focal [46660909530](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46660909530) **MSVC Windows PASS**, com markers `DFL4R_FIFO_FULL_CUT_ATOMIC_AND_REOPEN_PASS`, `DFL4R_FIFO_PARTIAL_SDF_REFUGE_ATOMIC_PASS`, `DFL4R_FIFO_CLOSED_SOURCE_DRAINS_PASS`, `DFL4R_SDF_SPLIT_CONSERVATIVE_PASS`, `DFL4R_SDF_REJOIN_SAME_OWNER_PASS`, `DFL4R_MULTI_SPILL_DISJOINT_B_C_PASS`, `DFL4R_UNKNOWN_NO_EDIT_RESUME_PASS`. Base core `61c6c81e...`, não houve alteração em `native/src/fluids` desde runtime 94de4c86. Essas provas NÃO fecham split GPU real.

**Próxima ação**: após o job GPU genérico do Native não ocupar mais a mesma máquina, publicar pin do workflow R5-T4 para run `46659028471`, artefato `15495140279` e hash DLL acima; executar GPU real com 3 construções originais, prova de footprint molhado pré-CSG, split/rejoin e FIFO. Se CI permanecer ativo, documentar WAITING_CI. Não T5/DFL5/main. Estado T4 `WAITING_GPU_CAMPAIGN`; R5 não PASS.

## T4 — checkpoint durável Native CI / preparação GPU (2026-12-01)

`T4=WAITING_NATIVE_CI` (não R5 PASS). Native Action [46659028471](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46659028471), commit fonte `67afe13242d7ef242b3da7f5eb48ba6a9d0647ce`, job `142683205961`, em execução no build DLL; nenhum artefato novo lido ainda. Instrumentação native estritamente opt-in `DFL4R_R5_TRACE=1`: extrai o footprint antigo das `domain_slices` revisionadas abaixo do head, sem mutação. Teste GPU `godot/tests/r5_t4_harness.gd` e runner `scripts/r5-t4-windows.ps1` no commit `150b4064052d99a1574d2f800eaeb2b035631394`, ainda **NÃO disparados**; incluem prova de old-wet e BFS 6-face SDF antes do muro de 3 construções originais, espera certificação e split/rejoin/FIFO. Proximidade física da barreira preservada, nenhuma água criada. **Próxima ação**: verificar fim do Native `46659028471`, extrair DLL SHA-256 real do artefato, configurar pin workflow GPU de R5-T4, publicar e observar a campanha. Se old-wet não demonstrado, investigar volume/head sem alterar posições; se dois lados molhados e nenhum child, diagnosticar/corrigir partição. Sem T5/DFL5/main.

## T4 — footprint pré-barreira, instrumentação fonte (2026-12-01)

Estado `T4=IN_PROGRESS` — primeiro passo de implementação, ainda **sem gate GPU R5**. HEAD verificado `e262442b998b352513afab1cc9282c9c2ef96ebf` (1 commit documental após 215dc332); Actions remotos sem execução T4 pendente. A lacuna T3 é inequívoca: expansão da capacidade certificada 52209→83476 L não demonstra ocupação molhada do braço lateral; T3 pós-CSG identificou 2 células possíveis na direita, mas não provou sua presença no footprint pré-CSG. Instrumentação nativa opcional `DFL4R_R5_TRACE` em `dfl3_snapshot()` expõe exatamente `route.domain_slices` abaixo de `receiver.head()`, revisão e passo, sem alterar solver/terrain/ownership, para leitura read-only na GPU real. Ao concluir Native CI, atualizar pin por hash REAL da DLL e instrumento R5 para **esperar old-wet em ambos os lados e SDF conectado sob o head** antes de construir no MESMO lugar; recertificar pós-brush antes de assert de split. Se mesmo assim dois volumes comprovadamente molhados não gerarem child, corrigir algoritmo por evidência concreta. Após split/rejoin validar demais R5 com testes Core/GPU relevantes. Não declarar PASS antecipadamente, não iniciar T5/DFL5/main.

## Checkpoint final T3 — diagnóstico causal delimitado / R5 não aprovado (2026-12-01)

Action GPU T3 [46645713188](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46645713188) executou no commit `7dfbb0c2`; Action `failure` por **erro do pós-validador PowerShell `.Contains`**, após Godot com marker diagnóstico e artifact [15486339307](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46645713188/artifacts/15486339307) íntegro (JSON). Correção do wrapper publicada sem repetir CI. Fonte/DLL `94de4c86`/`A85770CA6DEFEEC31701D889EB7ECA4D524F50416AA18CD8B254D57F344C53F8` PASS. Original R5 foi finalmente repinado à mesma DLL/artefato 15484976172. 29=29 SDF/domain e `capacity_dirty=false` após 801ms; 5313 probes autoritativos SDF, 0 UNKNOWN; parede sólida na seção y−6…1.5; principal 24 células abaixo do head, lobo lateral separado com 2 células, mas footprint molhado anterior/ownership lateral **não demonstrados**. B 6731/55676L, FIFO 4269L, detached 0. A ausência de child não se explica apenas pelo assert prematuro; requer conferir old-wet vs partição para distinguir ilhota seca de defeito algorítmico. `T3=DIAGNOSIS_COMPLETE_WITH_LIMITS`; `T4=READY` somente em outra interação, sem aprovação R5 nem DFL5. Diagnóstico detalhado: [T3_DIAGNOSIS](V3_4_DFL_DFL4R_T3_DIAGNOSIS.md). Nenhuma segunda campanha CI.

## T3 — campanha única de diagnóstico SDF GPU (2026-12-01; CHECKPOINT WAITING_CI)

HEAD anterior `21f2e85038fbffd753d37980619a4fc5548830f6`; instrumentação independente, somente teste/harness/launcher e workflow `dfl4r-r5-t3-diagnostic.yml`. Runtime e DLL inalterados: fonte `94de4c86e1278c2b9ebd8bb2955c398801ebdcea`, Native PASS `46639021857`, artefato `15484976172`, hash DLL `A85770CA6DEFEEC31701D889EB7ECA4D524F50416AA18CD8B254D57F344C53F8`; Godot `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`. R5 original `46638941270` apresentou rev29 com receptor rev28, `capacity_dirty=true`, `capacity_shrink_pending=true`, 5996L em B, 4269L no FIFO, zero child: assert prematuro, insuficiente para alegar falha algorítmica. Instrumentação reproduz exatamente as 19 escavações, 7 laterais e 3 construções originais, espera convergência de revisão, congela somente o caller hidráulico, mede SDF via `dfl4_sdf_probe` autoritativo com grade 0,75m/arestas entre células e seção transversal da parede; coleta capacidade/volumes e ownership. Não executa rejoin nem link cut/T4; nenhum R5 PASS é atribuído à campanha diagnóstica. 

**Estado WAITING_CI**: instrumentação publicada no commit `7dfbb0c2a2f360c7ffc51e3add6380d0e6355e27`; Action T3 **`46645713188`**, job **`142636272393`**, GPU Windows in_progress (após checkout/download, verificando fonte/DLL), **sem artefato/resultado ainda**. A execução em andamento usa imutavelmente esse commit. Não disparar outra campanha. Se relatório capturado, classificar causa por `recertification_synced`, `wet_components`, `air_components`, clearance e limites UNKNOWN; registrar T3 PASS_DIAGNOSIS/FAIL_DIAGNOSIS e encaminhar T4 somente em interação posterior. DFL4 IN_PROGRESS, main/DFL5 proibidos.

# DFL4-R — estado de implementação

## Checkpoint vigente — T1 PASS funcional; T3 READY (2026-12-01)

Avaliador confirmou HEAD 57d5e4533d6cfe0cb07bc5b3d9e637774e9e7f68, Action R4 46643051723/job 142626936546 PASS, executado e73e2c3d, identidade runtime 94de4c86/Native 46639021857/artifact 15484976172/DLL A85770CA6DEFEEC31701D889EB7ECA4D524F50416AA18CD8B254D57F344C53F8 validada no log. Artefato R4 15485548353 baixado, JSON e ambas PNGs efetivamente inspecionados. 65 brushes planejados, 61 aceitos, 4 no_effect; última abertura rev61, nenhuma admissão prematura e nenhum edit subsequente. B certificado 72258/72282L, centro (101.25,-5.25,27), head 2.24913, soleira 1.225; C certificado separado 1036/46120L, centro (128.25,-9.375,27), head -9.2009, 1036L entregues pelo spill autônomo de B. Ledger exato. T1 PASS no escopo hidráulico, T2 SKIP; não repetir R4 para investigar falha já resolvida. R4 visual/ramificação e demais critérios aplicáveis permanecem sujeitos a validação final, não PASS global.

Limitações concretas para T6: as duas PNGs da cadeia estão totalmente oclusas por rocha, sem prova visual de água. F9 contém 65 comandos, hashes internos runtime/native/engine vazios (identidade externa provada pelo workflow); primeira admissão/publicação da rota A 21.738ms em métricas por rota (entrega B 3250.124ms, distinta), mas spill autônomo foi indevidamente associado ao brush 45 preparatório com 66535.57ms/66586.202ms de admissão/publicação desde aquele brush. Não tratar esses valores como latência de abertura humana; corrigir origem causal de evento autônomo e preencher hashes no harness/F9. Renderer reporta 1 pool visível para 2 receptores certificados; verificar visibilidade/residência/oclusão, não inferir bug de geometria apenas disso. Incorporar em T6 sem reabrir T1.

Próxima tarefa T3 exclusivamente: diagnóstico R5 com SDF pós-CSG, runtime 94de4c86 pinado pelo hash acima; manter barreira original, verificar dois componentes molhados e causa do não split. T4 somente após diagnóstico. DFL4 IN_PROGRESS, sem DFL5/main, sem alteração funcional pelo avaliador. Nenhuma campanha nova nesta interação.

## T1 — revalidação R4 GPU no runtime 94de4c86 (2026-12-01)

Estado final da interação **`WAITING_CI`**. Action exclusivo GPU R4 [46643051723](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46643051723) no commit `e73e2c3d072c0e84391d69f896d6e09188558f94` (job `autonomous` 142626936546) verificado `in_progress`, etapa `Prove exact runtime identity`; artefatos R4 ainda ausentes. Não há resultado de gameplay, portanto R4 NÃO PASS. Próxima ação: readback do Action, job/log, evidência JSON/PNG e classificação PASS/FAIL; T2 apenas em interação própria se R4 FAIL. Não reenviar campanha enquanto viva. Estado inicial `DISPATCHING_CI` na publicação do pin dedicado. Fonte nativa `94de4c86e1278c2b9ebd8bb2955c398801ebdcea`; Native PASS `46639021857` / ZIP `15484976172`; DLL interna `godot/bin/sandbox_native.windows.template_debug.x86_64.dll` tem 1.530.368 bytes, SHA-256 real `A85770CA6DEFEEC31701D889EB7ECA4D524F50416AA18CD8B254D57F344C53F8`. HEAD-base `d6c9761e` difere da fonte apenas em docs e um teste Core; native, third_party.lock, godot/scripts, godot/scenes, godot/mods são imutáveis. Workflow R4 atualizado para esse pin e seu teste original intacto, sem modificar fixture/gate. Action ID/resultado serão anexados por readback no checkpoint seguinte. Outras tarefas não iniciadas.

## Checkpoint vigente — DFL4-R execução fracionada (2026-12-01)

Baseline `9dbbdb4396d4fb19152bc393772bc4aeb083bfe6`; runtime 94de4c86; Core 46639226936 PASS, Native/GPU 46639021857 PASS (artifact 15484976172). R4 GPU ainda não repetido após nova soleira; R5 GPU 46638941270 três sólidos aceitos, sem split. DFL4 IN_PROGRESS. Nenhuma run pendente observada. Plano normativo operacional [DFL4-R TASKS](V3_4_DFL_DFL4R_TASKS.md): T1 READY, T2 condicional, T3–T8 subsequentes. Uma tarefa por interação; checkpoint se CI ainda estiver em andamento, sem tratar isso como PASS. Próxima ação somente T1 (pin/execução R4 GPU). Preservar gates e não iniciar DFL5/main. Nenhuma alteração funcional pelo avaliador.

Baseline: `8156f5577da24a6ba3fa82246e37a116e7a383e1`. Nova arquitetura após FAIL humano; status **IN_PROGRESS**, nenhum gate R1–R7 aprovado nesta revisão.

## Checkpoint G2.0

- Substituída a escolha de rotas por pontuação de waypoint por proposta SDF local: apoio, descida, head presente, ocupação causal, UNKNOWN explícito.
- Novo segmento só pode nascer depois de molhar o anterior. O componente de descoberta não recebe/possui litros; Core mantém o ledger.
- Limite de 64 segmentos ainda presente no Core anterior; `gravity_continuation_required` é trabalho pendente, jamais resultado de equilíbrio. **G2 ainda não concluído.**
- G1 anexo, G3 bacia/spill autônomo, G4 topologia transacional e G5 render baseado em ocupação ainda não concluídos.

Next: compilar GCC/MSVC, revisar estrutura de reaches continuáveis, classificador de anexo/bacia, fill-spill-merge sem edições sucessivas, e renderer físico; validar R1–R7 em GPU antes de liberar launcher.

## Checkpoint G3.0 — eventos de soleira (a validar)

- O levantamento local exporta arestas de fronteira SDF certificadas, preservando interior/exterior. `FlowRuntime::wake_autonomous_spills` inicia reaches a partir de reservatórios finitos quando o head ultrapassa a soleira, sem editar terreno ou parear recipientes preexistentes. A adição é causal e sem volume inicial no novo link.
- Requer validação GCC/MSVC, core e GPU. Não afirmar R4 PASS antes do cenário A→B→C com mundo natural e bacias não pré-cadastradas.

## G1.0 — propriedade do anexo (implementação parcial)

`Core::absorb_provisional_annex` adiciona a transação de reabsorção do reach provisório ao reservatório conectado, com curva C(h) preparada, FIFO conservado, placeholder retirado e sem ticks estáveis. Teste independente GCC/MSVC cobre rejeição antes do commit e ledger exato depois. O classificador SDF conectado e a renderização contínua ainda não estão integrados; G1 e R1 permanecem pendentes.

## G1.1 — geometria do anexo (a validar)

Novo levantamento SDF de componente conectado, cercado por terreno, com conexão ao source sem varrer sua massa inicial, fail-closed em UNKNOWN, escape lateral/inferior, e delta de C(h) deduplicado por célula geométrica, sem litros locais. Contratos independentes adicionados GCC/MSVC. Ainda falta integrar com runtime/render, não há PASS humano.

## G1.2 — runtime físico de reabsorção (a validar)

No momento de estabilização de frente, o runtime tenta certificar por SDF a conexão fechada ao source, com deduplicação entre revisões e resize C(h) conservativo. O commit de absorção/retirada do link ocorre fora da iteração do mapa. Em caso de UNKNOWN/saída local a absorção é negada; não há criação de reservatório fantasma. **Ainda falta superfície e validação de gameplay.**

## G5.0 — superfície do anexo (a validar)

O owner original exporta malha de ocupação anexa: sondagem por célula geométrica certificada, triangulação apenas quando centro e quatro cantos estão em ar no nível atual, orçamento de 24 tiles por frame, cache por revisão/head e retirada imediata em mudança. Godot publica uma malha por owner, sem volume próprio. As seções de front/ribbon e o recorte exato solo–água ainda dependem de mais trabalho; não é G5 PASS.

## G2.1 — reaches continuáveis (a validar)

Em vez de parar no limite estrutural de 64 segmentos do FIFO, um reach completamente certificado recebe endpoint de trânsito finito, geometricamente limitado e inicialmente vazio; o próximo link causal começa em seguida, sem duplicar litros. O placeholder não referenciado é retirado. O relé não aparece como falsa bacia. Requer caso independente de mais de 47m com água real, regressão GCC/MSVC e GPU para validar desempenho/fairness; R2 ainda pendente.

## Contrato independente R2 parcial — terreno inclinado conhecido

`tests/v3/test_dfl4r_long_reach.cpp` usa corredor natural SDF de 115m, nenhuma lista de waypoints/receptores, verifica extensão além de 47m, continuidade de relés com no máximo 64 segmentos, apoio sob todo trecho horizontal, causalidade e ledger exato. Resultado PENDING até GCC/MSVC; o gate R2 exige ainda brush normal, plano, quedas e casos UNKNOWN + GPU.

## G1.3 — escavação direta sem link (a validar)

Preflight autoriza remoções monotônicas dentro da margem procedural mesmo antes de abrir um canal. O commit do terreno enfileira levantamento SDF local; se for anexo conectado/fechado, a C(h) do source original recebe delta deduplicado via TopologyPatch; sem recipiente ou link. UNKNOWN é reavaliado; saída aberta não é tratada como anexo. Falta cenário E2E com brush 1.5m, screenshot e orçamento R7.

## Contrato R1 parcial — brush natural 1.5m

Adicionado `test_dfl4r_direct_annex.cpp`: terreno de lago com perfil procedural monotônico, brush normal fechado dentro da margem original, sem recipient/link prévio, volume inicial preservado, C(h) cresce, nível do mesmo owner desce, link count zero e ledger exato. Evidência GCC/MSVC pendente e R1 visual/GPU ainda obrigatório.

## Regressão DFL3.1 — correção de fixture física

A fixture anterior definia `x<89` como ar positivo em qualquer profundidade, porém a C(h) do lago procedimental é cônica. Isso cria volumes de origem ficticiamente abertos, sem owner, no fundo do corredor e torna impossível provar se poça é anexo ou receptora. O teste de margem agora deriva o interior original conhecido do mesmo perfil 3D do owner, preservando os três brushes 1.5m, asserções de progressão, conservação e reclassificação. A mudança exige revalidação, não substitui R3 independente.

## G3.1 — prova de soleira física (a validar)

A pesquisa SDF ainda usa um raio de trabalho, mas não publica mais a borda arbitrária como portal. Quando o flood atinge esse raio, retrocede pelo componente 3D conectado e mede o cruzamento de uma crista sólida sob o canal de ar (amostras imediatamente acima/abaixo). Apenas essa aresta interna, com cota de soleira interpolada, é exportada. Travessias sem crista física mantêm `domain_horizon_without_physical_sill` e não certificam bacia. G3/R4 aguardam cenário A→B→C e resolução de múltiplos níveis reais; isto não é PASS.

## Infra CI — cache MSVC contaminado

Native Windows run 46531492678 falhou com `LNK1136 invalid or corrupt file` em um `godot-cpp gen/src/classes/*.obj` restaurado/gerado na cache SCons v1. O workflow passa a usar namespace de cache v2 sem fallback para v1, mantendo Godot e versões de compilador pinadas; primeiro build limpo obrigatório. Ainda não há DLL nem launcher validado nesta revisão.

## Port da regressão DFL3.1 — sem falsificar água de anexo

Com modo SDF DFL4-R ativado, duas escavações ainda desconectadas podem aumentar/representar água do mesmo source antes de abrirem qualquer saída. O teste exige zero outlets, zero massa admitida no FIFO e ledger exato, em vez de exigir zero geometria dinâmica/zero reservatórios. A terceira escavação e a progressão subsequente continuam sujeitas a todas as verificações de fluxo físico.

## Contrato independente R3/R4 parcial — mundo natural

Criado `test_dfl4r_autonomous_spill.cpp`: lago inicial, brush único 1.5m de margem, canal descendente e duas depressões SDF com soleira rochosa real. Não há destino artificial no Core; o teste exige formação de B e ativação de overflow de B sem outra edição por até 3.400 ticks, com auditoria de ledger exata. A execução é um gate efetivo: ainda PENDING até passar GCC/MSVC. Para R4 final faltam B→C completo e duas saídas concorrentes.

## G3.2 — source cut físico em B→C (a validar)

A sondagem de recipiente SDF remove o falso disco `recipe.radius` centrado na boca de qualquer transbordamento. Células certificadas de um owner B passam a identificar sua capacidade própria no nível, enquanto o lago procedimental utiliza a máscara física cônica. O reach de entrada conserva o acesso causal. Cache quantizado é apenas prova geométrica; não há atualização de litros por célula. Exige prova A→B→C e overlap zero.

## R6 parcial — diagnóstico de G1

O estado, revisão e quantidade de sondagens do último anexo SDF passam a ser publicados via `dfl3_snapshot` (`annex_last_state`, `annex_last_revision`, `annex_last_probes`), além do count e mesh; permite distinguir `connected_annex`, `annex_open_lower_or_lateral_boundary`, `annex_unknown` e reabsorção. Não representa aprovação R6 visual ou performance.

## G1.4 — integração geométrica da C(h) abaixo do piso inicial

Corrigida a ampliação de capacidade: cada célula SDF certificada contribui linearmente entre as cotas físicas inferior/superior, somando `Litres` inteiros determinísticos por camada. Anexos escavados abaixo do piso original mantêm C(h) inicial zero (sem exceção de primeiro knot positivo) e conservam volume; rerun idempotente não credita a mesma geometria duas vezes. Contrato independente foi estendido e aguarda CI atual.

## R4 segundo salto independente — A→B→C (novo gate)

`test_dfl4r_b_to_c.cpp` reutiliza o SDF físico do teste de único brush, sem introduzir outro edit, e exige B cadastrado, overflow disparado, criação do segundo owner C e pelo menos 1.000 L recebidos em C, com ledger exato em todos os ticks. O primeiro ensaio A→B e abertura autônoma de dois canais é PASS nos contratos GCC/MSVC anteriores, mas B→C permanece não comprovado até este teste passar.

A regressão DFL3.1 `test_dfl31_margins.cpp` passa a reconhecer que, quando o receiver anterior vira anexo fechado do source, a rota foi removida intencionalmente e a capacidade original cresceu, conservando os litros sem segundo owner. Caso ainda exista rota independente, os asserts históricos de portal, FIFO, receiver e conservação permanecem inalterados.

## G2.2 — fairness física de reaches (a validar)

O laço de descoberta deixa de reiniciar sempre no primeiro ID ordenado (starvation do downstream enquanto G5/refresh do root consume mais que o orçamento), usando cursor round-robin estável por frame entre reaches. Bloqueio de bacia conhecido também reabre se o head de origem ou a água na última seção muda, sem exigir revisão do terreno ou novo gesto; sem esses eventos, não desperta para sondar continuamente. O cenário B→C ainda está sob revalidação, não é PASS.

## G3.3 — busca progressiva de bacia até crista e fundo conhecidos

O survey antes limitado a raio de 11 células era falsamente interpretado como `domain_unbounded_at_floor` mesmo para C com fundo e parede reais no raio 17. O runtime agora aumenta somente os horizontes abertos (11→17→24 unidades SDF locais), com orçamento de 8.192 células e conservação; se o horizonte permanecer aberto/UNKNOWN, não inventa recipiente. No contrato A→B→C, `reach_relay` deixa de contar como C: só receptor certificado com `DomainFootprint` físico e litros concretos passa. Essa extensão ainda não resolve um componente real de tamanho superior ao orçamento, que deve permanecer HOLD até levantamento segmentado. Não é R4 PASS até execução.

## Regressão DFL3.1 — reclassificação assíncrona de annex

O teste de margem verificava a remoção legítima da rota só imediatamente após os três strokes. Uma reabsorção assíncrona G1 durante um dos 40/550/300 ticks posteriores apagava a rota, causando `std::out_of_range map::at` apesar de conservação. Contrato atualizado: a ausência da rota apenas é aceitável se fonte conserva a quantidade original inteira, head reduzido por C(h) expandida, nenhum outlet ativo, mapa vazio, ledger exato e annex_count positivo. Não é aprovação R3 de fluxo independente quando a cavidade é um anexo fechado.

## G5.1 — recorte local de superfície com malha contígua

Novo `dfl4r_surface.hpp` cria triângulos a partir de cinco amostras de SDF por tile conhecido, recortando onde o sólido cruza bordas, sem renderizar pixels na região SDF-negativa, emitindo `Unknown` sem criar água. Tiles adjacentes compartilham exatamente a aresta de grade em vez de lacuna de 10%; winding é Y positivo. Apenas células anexadas com piso abaixo do head geram superfície, sempre subordinadas ao único owner material Core. Teste GCC/MSVC independente cobre 0,75m sem fissura, margem parcial, normal para cima, UNKNOWN e rocha. Ainda faltam unificação do lago/reaches e visual GPU: G5 não aprovado.

## Regressão DFL4-C — substituir geometria infinita sem piso

A fixture antiga `test_dfl4_domain_runtime.cpp` modelava um cilindro de ar procedural aberto até menos infinito, sem piso ou crista física, mas ainda exigia um reservatório separado após escavações. Era um contrato impossível sob a nova definição G3. Agora o ensaio de resize/edição de receiver usa `NaturalDepressions`, mesmo terreno SDF natural com piso e soleira do teste A→B→C, um brush normal e water head verdadeiro, mantendo asserções de domínio certificado, aumento de capacidade, Core audit e CSG de corredor independente. A classe de fixture suporta edições molhadas reais subsequentes; nenhum receptor preinjetado. A revalidação é obrigatória.

## Gate GPU R1 — anexos submersos com evidência visual independente

Adicionado `-Scenario annex` ao driver Godot e ao script pinado Windows, executado como etapa separada antes da suíte legada (que continua sem aprovação). Doze escavações reais raio 1,5m só podem passar como G1 se resultarem em owner único, curva C(h) com capacity > litros, head reduzido, ledger exato, nenhuma saída ou receiver fantasma, malha SDF publicada, >=8 triângulos amostrados na rocha sem intersecção, duas câmeras realmente validadas pelo Voxel Tools e duas screenshots GPU. Native exporta `annex.owner_litres` e `owner_capacity_litres` para a checagem externa. Teste não é substituto de R2–R7 nem aprovação humana.

## DFL4-R retomada — caso de certificação B e edição molhada

Checkpoint de retomada: HEAD documental `79d594da4a96ccbb927221ed86a9422a33835ffc`, último runtime `97ee8866`. Core 46536967949 falhou ao exigir um receiver físico em uma coluna de ar sem piso em `test_dfl4_wet_add.cpp:57`; GPU 46537184649 confirmou 9 anexos do mesmo owner e nenhum receiver no cenário de 13 brushes. As imagens GPU foram inspecionadas e mostram uma malha de anexo visivelmente diferente da água estática (R6 pendente); os eventos de anexo não constituem uma bacia B.

A fixture `test_dfl4_wet_add.cpp` agora mantém a coluna sem fundo como caso negativo **não certificado**, mantendo ledger auditado, e exige positivamente SDF real com piso, bacia B certificada, cheia e uma construção sólida de raio 1,5m afastada do link, com transação de topologia e conservação. `NaturalDepressions` ganhou apenas operação de construção e SDF sólido para esse teste, sem alterar casos aprovados A→B→C. Status: IN_PROGRESS, teste GCC/MSVC aguardando. DFL4-R R1–R7 e launcher ainda não concluídos.

## Correção isolada de pin GPU — 46537184678

O run GPU isolado 46537184678 não era uma falha hidráulica: a workflow reutilizava DLL de `d1403e73` (run 46498744199), verificava `git diff` contra código antigo e rejeitava corretamente a revisão DFL4-R. O artefato `15434472078`, run Native 46537184649, contém a DLL C++20 de `97ee8866d3ac095f3395f0023bb09d754c878375`, SHA-256 `C707C8276866F3E2A46AB7164CD96E64B414308490E94AE2369729193B1001A6`; calculado diretamente dos bytes extraídos do ZIP, e confirmado que o job native-headless teve sucesso. A workflow isolada agora pinou esse run, SHA de código e hash; mudanças posteriores em native/Scripts/Godot/módulos forçarão rebuild nativo, sem reutilizar DLL incompatível. Falha funcional de receiver em cenário chain/base continua em aberto, não renomear para PASS.

## G5.2 — eliminação de sobreposição visual no lago

Evidência gráfica inspecionada: capturas reais `15434452733`, `dfl4_annex_oblique.png` e `dfl4_annex_bank.png`; a faixa azul muito mais clara era a malha dinâmica do anexo desenhada SOBRE pixels já cobertos pelo lago DFL1, com material `(0.02,0.57,0.91,0.89)` diferente do lago `(0.06,0.47,0.75,0.86)`. Implementação: `v3_runtime.gd` passa a **mesma instância** StandardMaterial3D do lago para `dfl_dynamic_layer.gd`; `clip_annex_to_exterior` elimina triângulos contidos no círculo original e recorta a faixa de margem a 0,75m usando distância ao contorno, sem criar volume. A superfície permanece derivada do SDF e head do mesmo owner. Contrato independente acrescentado para ausência de overlay, faixa de interseção e triângulos exteriores. **Pendente** confirmação visual GPU com DLL nativa atualizada e benchmark; não declarar G5/R6 PASS antes da inspeção.

## R1 GPU viewport e primeira entrega ao novo B — rastreabilidade física

No ensaio E4 GPU (run 46545597835), a DLL moderna e o engine compilaram, mas R1 rejeitou as câmeras por `DFL4R_G1_SDF_CAMERA_UNPROVEN`. As duas PNGs foram inspecionadas: mar com material visual agora unificado, porém vista encostada em paredão não provado, com margem preta/fissuras ainda presentes. O alvo de câmera herdado era centróide da superfície recortada (clearance ~0.16m) e tipicamente entrava no terreno; driver agora busca primeiro alvos de água aberta no lado do lago e faz prova de raio em toda trajetória antes de capturar, nunca trata fallback como evidência. Workflow GPU isolado troca a DLL antiga pela do run 46545597835, código `e4d0f78a...`, hash `7C74BF7859CAE18C0C764AFDE652D9EB19CC71FF9D52D81692EAE0D97D5DA8AA` medido nos bytes do ZIP, e executa annex seguido do cenário de receptor/chaining.

Core `test_dfl4_wet_add` separa a **certificação física de B** do primeiro litro entregue por FIFO. A observação `receiver.litres=0` imediatamente após certificar B é admissível; o contrato mantém chegada >0, conservação exata, build sólido seguro e revisão topológica. Não é relaxamento da exigência de receptores, mas validação causal correta.

## Contratos independentes R2 UNKNOWN e R4 água insuficiente (a validar)

`test_dfl4r_unknown_resume.cpp`: terreno inclinado SDF 0,75m com um bloco de dados indisponíveis `x∈[100,114]`; a frente não pode publicar pontos além de UNKNOWN. Ao restaurar os dados na **mesma revisão** e sem nova edição, deve avançar a x>108 e conservar ledger integral. `test_dfl4r_scarce_spill.cpp`: único brush inicial forma B no terreno físico com crista real. Uma condição contábil explícita de volume reduzido remove a massa de A uma única vez via `Core::drain`, que registra `drained`; água FIFO restante deve chegar a B e ficar abaixo da soleira, com zero spill autônomo e ledger exato ao longo dos ticks. Esses dois testes não substituem GPU nem equivalem por si a R2/R4 completo. GCC/MSVC PENDING.

## R5 wet-add — massa e suporte antes de construir parede parcial

Run Core GCC `46546357459`: o B foi certificado e recebeu 27L depois de 4 ticks, validando a diferença entre ownership e primeira entrega; quatro probes posteriores de construção em fundo `head~-0.999` rejeitaram com `link full barrier requires split remap`/ `FIFO cut transaction required`. Essa rejeição é correta e não foi afrouxada. O teste agora espera atingir `max(5000L, Cmax/4)` de água física em B e pesquisa uma lista fixa de posições laterais do terreno SDF fora do reach de entrada e spill, exigindo preflight, transação atômica, zero violação de conservação. Cabe ao Core GCC/MSVC confirmar; se persistir o bloqueio, R5 permanece FAIL e requer divisão transacional genuína.

## CI timeout R1 e compilação R4 — reparos operacionais

O run GPU isolado `46546357360` passou na identidade imutável DLL `7C74BF...`, recebeu todos os 12 strokes, mas ficou 200s sem PNG/metadata. `stderr.txt` do artefato `15438554663` confirmou `SCRIPT ERROR: Trying to assign an array of type Array to Array[float]` em `_capture:420`; não era stall do solver. O script troca ternário tipado por Array ordinário e o PowerShell observa SCRIPT/SHADER/PARSER ERROR a cada 2s, falhando imediatamente em vez de mascarar como TIMEOUT. Contrato R4 escassez falhou apenas na compilação: `flow.core()` retorna leitura; o test fixture aplica o único drain via const_cast de objeto originalmente mutável, sem expor API insegura ao gameplay nem alterar a semântica do Core. Necessário revalidar os dois.

## Correção estrutural R5 — bacia com soleira aberta é válida

Run Core `46547202342`: após confirmar B físico (46.118L, Cmax~184k, fifo 8.970L), todas as construções laterais eram indevidamente rejeitadas por `post-CSG basin unresolved domain_spill_known`, mesmo com `DomainCertificate::physical_sill=true`. A causa está no predicado `!next.certified() || next.open_boundary`: uma bacia com soleira física aberta *necessariamente* possui `open_boundary=true`, porém `certified()` permite essa abertura **somente** se a crista é SDF-certificada. Substituído pelo predicado normativo `!next.certified()`, sem afrouxar UNKNOWN/saída sem soleira, e mantendo proteção de FIFO cheio/interceptado, refugios e conservação do TopologyPatch. G1–G5 e R5 aguardam validação de preflight real.

## G5.3 — eliminação física de triângulos atravessando rocha

A observação humana das duas PNGs do run GPU real `46547202437` mostrou um triângulo aquático protrudindo para a margem, apesar de 14 sondagens válidas em centróides: o recorte anterior amostrava só centro e 4 cantos de cada tile 0,75m, permitindo atravessar uma crista SDF sub-tile. `sample_water_surface_tile_refined` agora divide a célula *geométrica* em 4×4 subtiles de 0,1875m, testa todas as amostras SDF dos 5 pontos de cada subtile e quatro amostras interiores por triângulo, nunca publica água em rocha nem UNKNOWN, e só calcula no evento de revisão/head. O solver/Core e ownership de litros permanecem inalterados. Novo teste independente contra saliência de rocha que escapava do recorte grosseiro; GCC/MSVC e GPU visual ainda PENDING. O custo de sondagem extra deve ser medido no orçamento R7, não ignorado.

## R5 transação split/merge independente em solo real (a validar)

A fixture antiga `test_dfl4_runtime_split.cpp` criava um cilindro aberto sem fundo `r<radius−1.45, y<head`, e esperava um receiver certificado; isso contradiz G3 e causou `assert(outlet_count==1 && certified)` no run 46547848413 depois do positivo R5 wet-add. Foi substituída integralmente por uma depressão B com piso físico e soleira certificada (mesmo SDF independente do A→B→C). Um brush de margem abre o fluxo, aguarda 45.000L efetivamente entregues antes da soleira, aplica até sete brushes sólidos normais de 1,5m em um muro mediano (cada um exige preflight + TopologyPatch), exige filhos finitos com massa e slices independentes, ledger exato, depois escava *somente* os sólidos construídos e exige rejoin SDF com único owner. É teste estrutural, sem waiver de split/merge e sem receiver fabricado; GCC/MSVC PENDING.

## R3/R4 prova física de ownership e diagnóstico do SDF GPU

A antiga regressão `test_dfl4_runtime_spill.cpp` reutilizava uma coluna de ar até −infinito e exigia até três receptores naturais de perfis sem piso, incompatível com G3. O contrato foi reescrito sem dispensar ownership: cenário natural A→B→C real com um brush; exige 2 spill outlets SDF, FIFO >0 simultâneo em ambos, B e C certificados separadamente e C >=1000L, zero interseção entre células geométricas certificadas B/C, material compatível e ledger inteiro exato. Caso não satisfaça, falha efetiva em GCC/MSVC. Complementarmente, o driver GPU histórico, caso continue em `INITIAL_RECEIVER_NOT_CERTIFIED`, exporta 90 pontos *read-only* do SDF autoritativo no exterior do rim (distâncias 1,5–12m, profundidades 1–9m, z±2m) junto à evidência; esses probes são diagnóstico e jamais waypoints. Assim será possível decidir onde um brush normal pode formar realmente B, sem atribuir o erro VoxelTools a uma fixture sintética.

## GPU pin R6 — native refinado 4×4

O run Native Windows `46548141827`, job `native-headless` PASS, produziu artefato `15439821151` (`v3-native-integration-evidence`) contendo DLL compilada de `31a3335d2db07f7dc8b9098df766344587bd9e50`, SHA-256 dos bytes ZIP `39E4AFC6AF25C3C65C511832B283DC15C4E9D53611D71F44C4E8CECBFAA1E2D6`. Esse código inclui a subdivisão física de 4×4 tiles SDF da G5.3, a correção da soleira aberta R5 e o material idêntico da água. O downstream GPU padrão desse run permanece FAIL da antiga `INITIAL_RECEIVER_NOT_CERTIFIED`; o isolated runner agora pinou o novo artefato, recusa qualquer modificação nativa posterior e executa annex real + chain com perfil SDF na eventual falha. Esse pin não declara aprovação do jogo.

## R3 GPU independente — bacia verdadeiramente escavada e não anexo

O perfil VoxelTools real extraído do run `46548914088` mostra que o roteiro histórico abre ar somente até x≈94, z≈27, y≈0 e **todo o espaço x≥98, y∈[−4,4] permanece rocha (SDF negativo)**. Logo `INITIAL_RECEIVER_NOT_CERTIFIED` nesse roteiro é a classificação física correta, não bug de solver. Adicionado cenário `-Scenario basin` com 19 brushes VoxelTool de raio 1,5m, inicialmente escavando volume distal x≈104/y≈−4, depois corredor descendente real em sentido reverso até abrir a última boca da margem; nenhum waypoint é entregue ao solver. O gate real exige proprietário finito **distinto** (rota original non-spill certificada, C(h)>litros>1000), amostra de SDF conhecida e aérea na superfície, conservação durante todos os ticks, duas câmeras comprovadamente livres e duas PNGs GPU. `INITIAL_RECEIVER_NOT_CERTIFIED` legado permanece FAIL até ser portado ou satisfeito pelo novo cenário. O novo gate R3 está PENDING. O escoamento sem segundo gesto após a boca deve ser medido, não assumido.

## R5 split — serialização da revisão SDF e respeito ao FIFO de entrada

O run `46548804411` chegou ao gate de split físico após passar 2 plataformas GCC/MSVC nos contratos G1–G4 e wet-add. No primeiro muro a x98.1 houve transferência/capacity PASS, mas o próximo preflight foi corretamente bloqueado porque `capacity_dirty` ainda aguardava reclassificação do SDF pós-CSG. Em seguida os muros centrais interceptavam a rota FIFO (x≈96), produzindo rejeição conservativa `link fully severed`. O teste desloca o muro para x98.85, **fora** do caminho de entrada conhecido, e aguarda o novo `domain_revision==terrain.revision && !capacity_dirty` por ticks auditados antes de editar de novo; não reduz assert de split/rejoin, não dá edit no link molhado. A incapacidade física de formar dois domínios com o muro resultará em FAIL real documentado, sem declarar sucesso.

## Split físico — corrigida posição do muro por cobertura geométrica

Run 46549649406 com muro x=98.85: sete brushes sólidos foram ACEITOS, Core epoch avançou de 0 para 14 e todos os litros foram conservados, mas detached_count=0 (o teste falhou corretamente). Causa geométrica provável: no envelope SDF B entre x≈94.5 e 100.7, cada esfera de raio 1.5m centrada em x98.85 ocupa até x100.35, sobrando somente 0.35m de ar a jusante, inferior a um voxel de levantamento (0.75m) — não há segundo componente com C(h) real. Mudado o centro para x97.75, que oferece ≈1.5m de largura em ambas as bandas molhadas e mantém >1.5m de distância do inlet certificado x96. A configuração é uma barreira física completa construída por brushes normais (não injeta água nem muda asserts de split/rejoin) e segue sendo executada em GCC/MSVC. R5 permanece PENDING até dois owners efetivamente existirem.

## G5/R6 — queda como fluxo volumétrico de seção física, não fita plana

Evidência visual real da bacia independente (artefato 15439943403 do GPU run 46549509228, duas PNGs inspecionadas): um painel azul vertical retangular aparece no canal de entrada, apesar da C(h)=52.209L, dos 1.350L reais em B e da conservação PASS. Em `dfl_dynamic_layer.gd::_geometry`, todos os reaches — inclusive quedas quase verticais — eram desenhados como uma fita planar de quatro vértices. Um trecho descendente com componente vertical >55% do comprimento agora é emitido como malha prismática arredondada de oito faces, usando SOMENTE os dois raios locais já certificados por SDF do FlowRuntime e os spans de FIFO realmente molhados; trechos horizontais continuam com superfície aberta. O mesmo material do lago cobre ambos, sem novos litros/células de solver. Gate de geometria no driver GPU exige 16 vértices, 48 índices e raio <=0.181 para uma seção real 0.18m, rejeitando a antiga fita plana. Ainda requer inspeção de PNG na GPU atual: não declarar R6 PASS pela asserção sintética.

## R6 — as duas câmeras GPU precisam ser independentes

A análise do artefato 15439943403 revelou um falso positivo de evidência gráfica: os screenshots receiver/lateral têm SHA-256 idêntico e ambos os registros de camera_viewpoints contêm exatamente eye=(102,-1.664323,27.125), target=(100.75,-4.364323,27.125), embora os raios SDF sejam válidos. O driver selecionava a mesma mediana da malha e a mesma câmera pelo escore máximo em ambos os casos. Corrigido: escolha de triângulo do primeiro e último quarto da superfície, segunda câmera exige eye separado ≥1.25m do primeiro e linha de visada certificada; gate GPU de B exige ainda PNGs com hashes distintos. Se não existir vista segura distinta, o gate falha explicitamente, nunca produz duas provas idênticas. Pendente revalidação GPU e inspeção visual do stream 8 faces.

## GPU pinado — queda física volumétrica e duas câmeras independentes

A compilação Windows/native-headless do run 46550386959 (fonte c6246a5bce108ec50f1a6c187385a4270d9741b4) passou, e o artefato nativo 15439658368 foi inspecionado. A DLL tem SHA-256 real 8F3B8F34286E7E6B3D63930AFB07B52B5CA7389DF4828301BB7C23D72E4FF6D3. O workflow GPU isolado troca o pin para essa fonte e DLL, que contém o stream físico de 8 faces para quedas verticais. A revisão de godot/tests posterior inclui prova de duas câmeras SDF com viewpoints e hashes de PNG distintos. Mudanças em native/Godot runtime depois do pin bloqueiam a reutilização. G5/R6 ainda dependem de inspeção da GPU executada nesse artefato; não usar status de compilação como aprovação visual.

## Split B: provar fundo e continuidade 3D do muro

Run 46550293211 com centro horizontal x97.75 permitiu de novo sete construções com ledger exato, mas não separou ownership. A inspeção da sequência revela que a cota Y do centro de cada brush era recalculada a cada tick usando o head crescente (0.393→1.633m). O brush central em Y~1.01m, raio1.5m, termina em Y~-0.49m, acima do piso SDF físico de B em -1m. Isso deixa passagem por baixo do muro, então o sistema fez corretamente um resize sem split. O ensaio agora mantém TODOS os centros de construção na mesma cota física Y~0.393m, permitindo cobrir do piso~−1.0m até acima do nível molhado, e audita independentemente o partition SDF pós-CSG e amostras verticais do muro. Os asserts de duas ownerships finitas e rejoin não são flexibilizados. Caso a inspeção pós-CSG indique 2 componentes mas o runtime tenha 1 owner, isso será prova de bug algorítmico em preflight/partição a ser corrigido.

## R5 — implementação de corte integral conservativo (2026-12-01)

Base remoto 1288f8cf, Core `13c14547`, descoberta/preflight `6aad123e`. `TopologyPatch::LinkSeal` agora identifica um intervalo SDF realmente seccionado do link ocupado, apenas quando os dois subcorredores são pós-CSG KNOWN/air, e as duas extremidades possuem refúgios finitos de mesmo material e capacidade. `Core::prepare_topology` avalia cada parcela FIFO em cópia local, classificando-a segundo lado do corte e progresso no segmento; transfere litros inteiros sem atravessar a barreira, sela a admissão e invalida o FIFO antigo como uma transação única no epoch. O controlador não altera o Voxel Tools antes de `validate_topology`. Falta qualquer refúgio, dados UNKNOWN, capacidade ou congruência entre linhas gera rejeição atômica; `set_portal_open` não pode reativar link selado. Edição de remoção só reabre o corredor após prova SDF por revisão. Teste novo `test_dfl4r_fifo_cut.cpp` cobre preparo, injeção de falha pré-commit, exatidão, bloqueio de novos débitos, evento reabertura e operação causal posterior. **Status ainda não aprovado**: ações GCC/MSVC, split/rejoin real e GPU pendentes.

## R5 — pós-divisão e reunificação: erro de ordem CSG + soleira (checkpoint)

Run Core 46615201466 demonstrou **split físico real**, seis brushes sólidos aceitos, child=1, 16.945L em filho, epoch=12, massa conservada; falhou apenas no rejoin. A fixture NaturalDepressions aplicava todos os MAX de escavação ANTES dos MIN da construção, por isso escavar de volta os mesmos solids não removia a barreira; agora executa operações CSG cronologicamente exatamente como o VoxelTool (incluindo carve pós-build), sem enfraquecer assertions. `try_merge_detached` também rejeitava indevidamente qualquer domínio com `open_boundary`, mesmo o certificado físico `domain_spill_known`; passa a confiar em `measured.certified()`, que exige crista SDF conhecida, tal como o preflight de edição já corrigido. Gate R5 rejoin continua exigindo `detached_count()==0` e ledger exato GCC/MSVC; ainda pendente confirmação.

## R5 diagnóstico causal do rejoin (2026-12-01)

As novas transações FIFO e o teste de rollback passaram no Core GCC/MSVC (run 46615556622, 2.394L cut). O split anterior produziu um filho com 16.945 L, mas o rejoin persiste falhando em 46615994044 apesar de replay cronológico CSG e da soleira aberta certificada. Foi adicionado estado diagnóstico `merge_last_state` (sem mudar decisão/conectividade): parent, altura de levantamento, SDF não certificado com razão física, não inclusão de child, insuficiência de C(h), e MERGED_CONSERVATIVE. O teste de rejoin imprime motivo e revisão; próximo trabalho é sanar a causa comprovada sem enfraquecer assert.

## R7 incremental benchmark GPU — quatro pares fisicamente alinhados

O benchmark histórico estava pinado a runtime DFL4 de antes do redesign e exigia receptor separado dos 13 brushes que só criavam um anexo, invalidando sua comparação. Agora `dfl3_game_driver.gd` aceita `DFL4_BENCH_CASE=static|basin`: STATIC nenhuma edição, ACTIVE exatamente 19 brushes 1,5m que formaram B na GPU real; comparações OFF/ON mantêm mundo, seed, input, 12s+34s e GL 1080p. Redutor exige amostragem de frames, ledger exato, B>=1000L no ON ativo, custo solver/publicação, limites FPS/p95/p99. O relatório explicitamente classifica este teste como **incremental DFL4-vs-DFL3**; baseline integral DFL-off continua uma pendência distinta e não pode ser implicitamente aprovado. Native pin remete ao build Action 46615994099, aguardando hash final da DLL para fechar workflow e rodar.

## F9 R6 — diagnóstico sempre ativo e status causal do corte

F9 passa a capturar os 128 últimos comandos hidráulicos por padrão, sem variável especial; inclui ID/posição/raio/op/revisão/status, UTC, relógio monotônico, duração e reason. Exporta runtime hashes, último step, snapshot nativo com `sealed_by_terrain`, `portal_open`, quantidade de segmentos FIFO e `merge_last_state`. Os timings completos específicos de cada abertura (aceitação→primeiro litro/primeira malha) ainda exigem instrumentação própria; esta melhoria parcial NÃO aprova R6.

## R5 rejoin — correção da falsa exclusão pelo centroide

Core Action 46616751196 falhou com diagnóstico preciso `SDF_no_connection_to_child_component`, após split de 16.945L. O algoritmo antes considerava o reservatório-filho dentro do novo domínio apenas se uma célula distasse até 1,20m do seu centroide (que pode estar em **rocha** ou fora da sub-bacia irregular). O teste de reunião agora exige uma célula volumétrica comum nas footprints SDF certificadas de pai e filho, em x/y/z quantizados a 0,75m, e reamostra o SDF real dessa célula no revision atual para confirmar ar. Só então, se capacidade C(h) comportar a soma inteira das duas massas, executa transferência+aposentadoria em epoch atômico. Isso é prova física de conectividade estritamente melhor, não autorização por proximidade geométrica. GCC/MSVC pendentes.

## Launcher Windows técnico, sem homologação

O antigo launcher exigia `stage.status=PASS` e impedia o proprietário de executar a avaliação que antecede o aceite. Adicionado modo explícito `-EvaluationCandidate`, permitido apenas quando DFL4-R é uma reabertura autorizada em progresso; lê `docs/V3_4_DFL_DFL4R_EVALUATION_PIN.json`, confirma branch, source diff, ausência de alterações nativas locais, Action pinado, SHA real DLL, Godot exato, GPU interativa e relógio de preflight. O modo de release **continua bloqueado** até contrato/aceite PASS. A candidata técnica c9922d19, Native Action 46617634330, DLL SHA256 B037E559..., pode ser iniciada com `scripts/launch-dfl4-visual.ps1 -EvaluationCandidate`, informando explicitamente `TECHNICAL_CANDIDATE_NOT_APPROVED`; smoke workflow ainda pendente. Re-pinar se houver qualquer mudança de runtime. NÃO declarar aprovação humana.

## R5 merge — usar volume BFS, não camadas de superfície

GCC/MSVC Action 46617634198 mostrou que o overlap de `DomainFootprint::centers_xz` ainda produzia `SDF_no_connection_to_child_component`. Revisão do código normativo `survey_local_domain`: `slices` contém somente a superfície da camada mais alta de cada passo e **não** todos os voxels conectados visitados. O vetor `DomainCertificate::wet_connected_cells` é a prova volumétrica BFS 6-vizinhos + SDF de cada meio-segmento. O rejoin agora converte esse volume inteiro em centros mundiais SDF 0,75m, exige que alguma célula remanescente do filho esteja no MESMO componente BFS, novamente amostra ar nessa célula na revisão atual e só então permite transferir/aposentar com `C(h)>=massa`. Não insere nenhuma água, não aumenta horizonte arbitrariamente e preserva FAIL quando os componentes não se tocam de fato. GCC/MSVC PENDING.

## G1/R3 — separação física obrigatória entre fixture legada e verdadeira B na GPU

O fluxo histórico de 13 escavações de raio1,5m nunca removeu rocha distal x≥98 nos perfis VoxelTools do Actions 46548914088/46617634330. A falha `INITIAL_RECEIVER_NOT_CERTIFIED` era a **classificação correta** para aquele terreno, mas o antigo job exigia o impossível e bloqueava toda Native GPU. Acrescentado cenário `legacy_annex` como gate NEGATIVO: 13 escavações reais sem receptor finito, owner anexado, mínimo 18 amostras SDF DISTAIS realmente sólidas, zero falso B, superfícies SDF e duas câmeras GPU físicas. O job Native agora exige também separadamente `basin` POSITIVO, com 19 escavações reais, B finita e >1000L recebidos e duas evidências visuais não idênticas. A antiga suíte `chain` continua no driver e deve ser reespecificada para A→B→C com cavidades SDF; não equivale a PASS R4/R5 enquanto pendente. Sem afrouxar a existência real de B, apenas impedir que uma fixture fisicamente sem B declare falha de runtime.

## R5 reconexão e Native Windows — isolamento de falhas reais

Core 46619542820 GCC/MSVC: na revisão 13, após carve de todos os seis sólidos, SDF do centro da parede = +0.356553 (ar conhecido). Mesmo assim `survey_local_domain` explorou só x=94.5..96.75, 76 voxels; filho centro x=100.09375, z=19.9375, mantendo `SDF_no_connection_to_child_component`. O código de merge marcava *centros da rota hidráulica como corte do componente*, apesar de não serem SDF sólido. A máscara da reunião foi restringida exclusivamente à área radial do lago proprietário a montante, mantendo todo o controle físico por BFS SDF e amostras de meio-aresta, sem busca por caminhos arbitrários, sem dispensar C(h)>=soma das massas. Gate continua FAIL até GCC/MSVC aprovarem a reconexão real.

Native Action 46619542667 falhou em `third_party/godot-cpp/gen/src/classes/gpu_particles_collision3d.cpp` por hierarquia de classe gerada ausente durante SCons; não é falha hidráulica. O cache `uncorrupted-v2` reutilizava indiscriminadamente bindings de SHAs anteriores; namespace de cache alterado para `uncorrupted-v3-no-fallback` e remoção de `restore-keys` cruzado. Isso força bindings de origem íntegra para esta revisão (cold build), preservando o engine/API e toolchain pinados. A inspeção da DLL/artefato e a GPU só podem ocorrer após compile PASS.

## R6 F9 — latências por abertura hidráulica efetiva

A amostragem no runtime após cada `dfl3_step` e `dynamic_layer.update_snapshot` agora mantém ring das últimas 128 rotas, separando ID de rota real, proprietário, se spill autônomo, primeira admissão de litros no FIFO, primeira entrega, e primeira malha VISÍVEL do mesmo ID de rota (não contador global). Quando um brush de terreno foi realmente ACEITO e está espacialmente associado ao início da frente hidráulica (centro do brush a até raio+2m do primeiro ponto da rota), registra comando aceito e latências monotônicas em ms desde esse evento. Caso contrário deixa latência `null` e `origin_proof=no_accepted_rim_match`, ou `autonomous_no_player_edit`; nunca atribui causalidade inventada. F9 exporta `opening_metrics_last_128`, com IDs e evidência. Ainda é necessário executar GPU, provar limites p95 contratados e inspecionar os screenshots; este código não constitui PASS final R6.

## R5 — não inversibilidade física CSG comprovada, abertura válida com brush normal

A causa mais profunda de `SDF_no_connection_to_child_component` foi reproduzida numericamente usando **a equação efetiva NaturalDepressions**, sem alterar parâmetros do solver: construir com `sdf=MIN(base,distance−1.5)` e depois escavar com `sdf=MAX(sdf,1.5−distance)` na exata posição NÃO restaura o antigo campo para pontos imediatamente fora da esfera (a escultura é irreversível). No trecho x=96.375, y=−0.425, z=20, o SDF pós-desconstrução vale ≈+0.10m, abaixo do clearance físico normativo +0.16m. O corte visual foi removido, mas uma garganta estreita persiste em toda a altura molhada; o survey SDF BFS a 0.75m recusa conexão real corretamente. Não abaixar cutoff nem alterar fixture para inventar ar.

O gate agora é **mais estrito**: exige que a remoção das seis construções mantenha um filho enquanto a garganta possui SDF 0<d<0.16, ledger exato; depois executa apenas DUAS escavações adicionais convencionais de raio1.5m, fixas nas duas bandas antes ocupadas por rocha (x96.8 e98.6 na altura real do muro), sem consultar waypoints do solver. Só permite merge após comprovar clearance SDF >0.16 em duas faces de garganta, conexão BFS, C(h) para soma e epoch conservativo, mantendo `detached_count()==0`. Não é afrouxamento de gate ou geometria artificial: representa um jogador realmente alargando a abertura que a reversão MIN/MAX deixou parcialmente obstruída. GCC/MSVC PENDING.

## R7 — retomada do benchmark estático/ativo com baseline integral (2026-12-01)
Runtime validado `ca874bf322a36aa599f4fbc84151e89737c99bdf`, Action 46620982873, artefato nativo 15473636191, DLL SHA256 `9F2B02AEF573535A2098058BF7A6000D29289C9C946D9962B7DD81E9848847BE` verificado pelos bytes independentes da DLL. A execução 46618147135 usou driver anterior, cujo `static off` acusava falso FAIL por ausência física de receptor sem edits. Driver atual não requer receptor na variante STATIC. Script de R7 agora faz 6 séries reais GL 1080p/GTX 1050 Ti, 12s warmup +34s; dois cenários (STATIC sem edits e ACTIVE com 19 brushes 1,5m), três variantes: DFL_OFF (solver+água visual desativados), DFL3 ativo com classificadora DFL4 off, DFL4 completo on. Preserva mesma receita de terreno/seed/SDF+edits em todos os braços. Exige FPS/Δp95/Δp99 contratual (10%/4ms/8ms baseline completo), incremental estático mais estrito 5%/2ms/4ms; ativo ainda requer B>=1000L, solver/publicação p95<=2ms, e ledger exato dos modos ativos. **Sem aprovação antes dos logs/artifacts GPU.** O modo DFL_OFF carrega receita de terreno para assegurar mundo idêntico, mas não instancia solver nem malha de água; explicitado como limitação.

## Launcher técnico pinado — ca874bf3 (2026-12-01)
O artefato Windows Native Action 46620982873 / #15473636191 foi baixado e a DLL extraída; SHA-256 real `9F2B02AEF573535A2098058BF7A6000D29289C9C946D9962B7DD81E9848847BE`. O pin técnico `EVALUATION_PIN.json` e o workflow launcher usam esta única fonte compilada e o engine 4AA32DE..., com `-EvaluationCandidate` e preflight negativo de release enquanto contrato ainda IN_PROGRESS. O Action de preflight é obrigatório antes de disponibilizar o launcher como validado; F9/latências, R2/R4/R5 GPU, R6 visual e R7 ainda não fechados.

## R4 GPU — ensaio físico independente pré-escavado (2026-12-01)
Novo `godot/tests/grav_gpu_harness.gd` em GPU interativa real, runtime ca874bf3 imutável e artefato 15473636191: C e passagem elevada até B escavadas antes do B, então escava o corredor A→B e a ÚLTIMA operação rompe o rim. Sem cadastro hidráulico de destinos/waypoints ou qualquer nova edição após abertura; todos os brushes reais 1,5 m. O gate exige ausência de admissão antes da abertura, ledger exato, dois owners SDF distintos, B→C causal >0, C>=1000L abaixo de Cmax, duas capturas e exportação diagnóstica F9. Não substitui R4 até log e proof GPU; se a conexão física real não se formar, falha aberta com causa e metadata.

## R7 e launcher técnico — provas GPU encerradas (2026-12-01)

- **R7 estático/ativo na GPU PASS em 6/6**: Action [46627042830](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46627042830), artefato #15477406362, native runtime `ca874bf322a36aa599f4fbc84151e89737c99bdf` (fonte invariável), Action de compilação #46620982873, DLL SHA256 `9F2B02AEF573535A2098058BF7A6000D29289C9C946D9962B7DD81E9848847BE`, Godot `4AA32DE0...`. 1920×1080 GL, GTX 1050 Ti, warmup12s/medidos34s, 2039 frames por caso. STATIC 0 brushes; ACTIVE 19 brushes normais 1,5m aceitos em cada variante e B finita 16.791L, ledger exato, solver p95=0,0233ms, publicação p95=0,185ms. DFL4 versus DFL-off (sem solver nem malhas de água; mesma receita SDF de terreno): STATIC FPS perda 0,000359%, Δp95 +0,076ms, Δp99 +0,273ms; ACTIVE perda −0,000121%, Δp95 +0,522ms, Δp99 +1,196ms. DFL4 versus DFL3 incremental: STATIC perda −0,000150%, Δp95 −0,006ms, Δp99 −0,008ms; ACTIVE perda −0,000120%, Δp95 −0,045ms, Δp99 +0,029ms. Todos abaixo limites; ressalva: intervalos entre inícios de frames, não present efetivo de DXGI. Não extrapolar para outras GPUs.
- **Launcher técnico preflight PASS** Action [46627336095](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46627336095). Manifesto `DFL4R_EVALUATION_PIN.json` pinado a ca874bf3/run46620982873/artefato15473636191, DLL 9F2B02AE..., engine 4AA32DE.... Suporte somente `-EvaluationCandidate` enquanto DFL4 IN_PROGRESS, sem aprovação humana.
- **R6 visual NÃO PASS**: inspecionadas 4 PNG reais do artefato GPU #15472739953. Duas vistas externas do anexo mostram conexão com lago; as duas vistas da bacia B mostram parede/caverna ocluindo a maior parte da água e uma seção azul de geometria abrupta; não certificam superfície aberta nem ausência de cortes. Exigem novas vistas reais e auditoria reach/quedas.
- **R4 GPU não comprovado** até execução do teste real independente `grav_gpu_harness.gd` workflow R4; Core A→B→C comprovado e preservado. R2/R5 GPU e F9 por abertura permanecem pendentes. DFL4/contrato global permanecem IN_PROGRESS; sem DFL5.

## R6 F9 teste GPU de tecla real — candidato (2026-12-01)
Modo estrito `DFL4R_REQUIRE_F9=1` na bacia positiva de 19 brushes VoxelTool injeta evento de teclado `KEY_F9` pelo dispatcher Godot; exige `ed_dfl4_diagnostics_2` em disco com ≥19 edits, rotas, associação de comando aceito ao início real e marcas não nulas de admissão e publicação da MESMA abertura. Erro físico/latência não será escondido: gate falha quando não há causalidade registrada. Ainda falta medir explicitamente <=250/500ms a partir de SDF disponível, que não deve ser confundido com cronômetro do primeiro de 19 brushes. Executar Action F9 antes de marcar PASS.

## Workflow fast GPU legado — pin obsoleto isolado (2026-12-01)
A antiga suíte `dfl4-fast-gpu.yml` era disparada por qualquer alteração em `godot/tests/dfl4*.gd`, mas ainda exigia DLL c6246a5b, Action 46550386959 e cenário chain pré-redesign. Esse conjunto causa FAIL por **source lease**, não por defeito do código atual, e repete provas aprovadas. Foi convertido em workflow_dispatch apenas, re-pinado a ca874bf3 / Native 46620982873 / SHA 9F2B02AE..., escopo manual limitado a `legacy_annex` negativo e `basin` positivo. R4 autônomo GPU está isolado no Action 46628014024; no primeiro ciclo houve 34 edits aceitos, B 88.616L, conservação exata, sem B→C nem segundo owner (status `fewer_than_two_eligible_finite_owners`); não atribuir sucesso a esta fixture ou alterar gate. Documentado para análise física do SDF.

## R4 GPU 46628014024 — falha física identificada e segunda topologia (2026-12-01)
O primeiro ensaio foi **funcionalmente FAIL** após 34 escavações todas aceitas: A→B entregou 88.616L, B chegou ao Cmax 88.616L e head=3.75m, C=0 e apenas 1 owner; spill state `fewer_than_two_eligible_finite_owners`, spill head reportado 4.919m (superior ao head de B e ao nível quase limite da fonte 4.985m). O canal B-C anterior estava escavado abaixo de uma soleira fisicamente separadora, portanto parte do mesmo componente de ar de B, incapaz de provar segunda propriedade. Não alterar solver, massa, thresholds ou certificar C fictício. Segunda topologia do TESTE escava C remota a 27m de B (além do survey horizontal de 18m), shaft vertical até o saddle e corredor suspenso em rocha com fundo intacto sob y=head_lago−2,3m, portanto B só pode alcançar C acima da soleira real depois de encher. Escavações continuam todas normais 1,5m e sem gesto após romper rim; posição de player muda apenas para streaming, não determina escavação nem waypoint de solver. Resultado GPU ainda pendente.

## R5 integração GPU positiva de split/merge (2026-12-01)
Foi criado `split_gpu_harness.gd` e Action dedicado com fonte/DLL pinadas. Em uma única sessão VoxelTools/WorldCore, escava B com as 19 operações reais aprovadas, exige B certificado e água física, abre um braço lateral de 7 brushes normais com C(h) aumentada, constrói barreira molhada de até 3 brushes e exige **child com litros positivos**, desfaz a construção com carves normais e dois alargamentos antes de exigir **rejoin**; testa ainda edição em seção FIFO ocupada: ou selo integral conservativo com zero in-flight ou rejeição sem mutação por falta de refúgio. Todas operações e ledger exato ficam no artefato de evidência. Não declara PASS se a prova SDF for insuficiente. Foi isolado do Core já aprovado para evitar repetir GCC/MSVC.

## F9 GPU causal por abertura — PASS e limitações (2026-12-01)
Action 46629019592 PASS, artifact 15477098225 (`dfl4r-f9-evidence`), ambiente 1920×1080 GPU real. Mesmo teste B real 19/19 brush 1,5m, 1.360L em C(h) física de 52.209L, ledger exacto. Tecla F9 injetada por `Input.parse_input_event(KEY_F9)`; JSON `ed_dfl4_diagnostics_2` gravado; 19 comandos recentes com UID/revision/utc/monotonic, 1 rota com `origin_proof=rim_brush_spatial_match`, `edit_to_first_admission_ms=51.718` e `edit_to_first_surface_ms=51.718` (ambos não nulos, mesmo route-id), demais rotas autônomas sem comando humano devem reter null e provenance. PASS da instrumentação de latência e dos limiares de <=250ms/<=500ms para primeira admissão/publicação no Godot; **não é frame apresentado por DXGI** nem prova visual de margem.

## R6 — diagnóstico complementar não substitutivo de água isolada (2026-12-01)
Após as duas capturas normais da bacia B fisicamente certificada e do evento real F9, o gate GPU `dfl4r-f9-gpu.yml` também exporta duas vistas da **mesma malha** com VoxelLodTerrain e RockManager temporariamente ocultos apenas no render, sem alterar terreno SDF, ownership, câmera do jogador ou solver. As capturas `dfl4r_water_only_oblique.png` e `dfl4r_water_only_overhead.png` são rotuladas explicitamente como **diagnóstico de geometria sem oclusão, não prova de gameplay**. Permitem identificar se as formas azuis abruptas nas quatro PNG anteriores vieram da malha hidráulica ou de rocha/oclusão/câmera. Exige inspeção humana das novas duas antes de alterar shader/volume. R6 normal continua IN_PROGRESS.

## R5 GPU #46630291035 — remediação de defer legítimo, geometria inalterada
Primeira prova: B real inicial 52.209L, 7 brushes laterais elevaram C(h) a 83.476L, todas aceitas, ledger exato; 1º brush sólido da barreira aceito, novo C(h) conservativo 69.035L, revisão27. 2º stroke foi deferido por `DFL4_B: wet construction awaits current SDF domain` — **não é rejeição física**, e a fixture abortava sem aguardar a atualização por revisão. Corrigido runner para aguardar e tentar o MESMO centro e raio até 25s, sem reposicionamento, sem remover guardas e sem tocar no Core aprovado. Revalidação GPU iniciada; split/rejoin ainda não demonstrados.

## R4/R5 retomada funcional — corrige origem do spill e envelope vertical (2026-12-01)

Artefato R4 15477463924, run 46629778105: B 72.282L/72.282L, head 2,25m; C erroneamente criado 0,75m distante de B, com C(h) 121L e head max -4,125m, embora a soleira física reportada para C fosse -3,526m. O domínio usava a **primeira crista interna** da trilha BFS como início do novo spill, em vez de usar a **aresta de saída SDF real do horizonte**, gerando um falso filho dentro do próprio B e deixando sem exploração a galeria até o C distal. A seção de spill agora nasce na aresta EXTERNA SDF-conectada com crista apenas para calcular soleira. O início da seção requer piso confirmado pelo SDF ao lado externo, amostras da seção e soleira efetiva baseada no piso/na crista, impedindo água de ser admitida acima da sua carga real. Não há waypoint de teste ou criação manual de reservatório. Necessário validar Core e GPU ainda; nenhum PASS de R4 declarado.

Artefato R5 15477484480, run 46631298202: expansão 52.209→83.476L, dois sólidos aceitos e terceiro deferido indevidamente via guarda genérico `DFL4_REQUIRED`. `preflight` considerava apenas `abs(edit.y-receiver_inlet.y)<radius+2m`, ignorando a extensão vertical física da C(h). Commit 682bd722 faz o despacho G4 pela envoltória 3D C(h)/SDF (base, topo, raio), preservando transação conservativa, guardas UNKNOWN e preflight atomic. Pendente comprovar terceira construção, split/rejoin e links reais em GPU.

## Checkpoint R5/R4 — R4 experimental não validado revertido (2026-12-01)

Correções de spill e68c9984/7a854358 foram descartadas antes da execução GPU: Core e68 FAIL no caso de queda real por exigir piso sólido imediato, Core 7a FAIL em A→B→C com muitos relays intermináveis após substituir a origem pela aresta externa do horizonte. Mantido algoritmo anterior, Core previamente PASS; **R4 GPU segue FAIL** com micro-C de 121L, sem inventar C nem reconfigurar fixture. R5 mantém despacho G4 pela faixa 3D de capacidade certificada (682bd722) e passa a invalidar a curva no on_edit pela MESMA faixa 3D pós-commit; isso resolve a ausência de recertificação do terceiro sólido, se validado em GPU. Não alterar benchmark F9/launcher históricos. 

## R4 min-max soleira física (implementação preparada, aguarda execução)

Análise do ramo da certificação SDF mostrou que `survey_local_domain` guardava a *primeira* crista física do caminho BFS, depois escolhia a menor dessas cristas entre saídas. Isso é incorreto quando há duas cristas em série: o escoamento só transpõe a **maior crista requerida em cada caminho**. A operação física correta é min_{saídas} max_{cristas na saída}. Correção implementada em objeto Git temporário baseado em 637493a7fc6f (publicação depende do gate nativo R5): percorre a cadeia inteira, mantém o gargalo máximo e escolhe o escape de menor gargalo; adiciona prova adversarial de duas cristas em série ao teste SDF. Nenhum litro ou gate foi alterado. Ainda requer Core GCC/MSVC, GPU R4 e controle de C não duplicado; manter R4 não aprovado.
