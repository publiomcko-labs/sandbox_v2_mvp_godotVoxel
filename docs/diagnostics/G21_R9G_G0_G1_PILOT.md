# G21.1-R9-G0/G1 — piloto inicial (2026-12-10)

Status: IN_PROGRESS / HOLD_ORCHESTRATOR_REVIEW. Baseline runtime 31f9c29ee7d364015e3baadf583bdc22ecad2033; HEAD inicial a7e69fa3a2b9e1b13aa2dd2e532d80bea0efd990; seis commits exclusivamente documentais; R9-F 48608249352 permanece FAIL (12/13 jobs). Nenhuma alteração em native, testes existentes, pin, DFL5, branches históricas ou gates oficiais.

## Inventário G0 (durações observadas via REST jobs da R9-F)

| Job | Host | Total s | Checkout/setup s (principais) | Compile+run s |
|---|---|---:|---:|---:|
| real-limit-gcc | T0U6S55 | 211 | 22+106 | 72 |
| causal-gcc | T0U6S55 | 1069 | 28+108 | 922 |
| causal-msvc | SAFGO15 | 420 | 7+4 | 395 |
| real-limit-msvc | SAFGO15 | 91 | 7+4 | 48 |
| core-msvc | SAFGO15 | 525 | 7+4 | 500 |
| previous-support | T0U6S55 | 241 | 27+17+103 | 83 |
| core-gcc | T0U6S55 | 1230 | 27+106 | 1086 |
| capacity-differential | SAFGO15 | 256 | 7+6+138 | 86 |
| integrated-differential | SAFGO15 | 535 | 6+6+5+139 | 353 |
| core-verified | SAFGO15 | 27 | 11 | 2 |
| Native | SAFGO15 | 651 | 6+4+1+10 | 599 build; 9 parser |
| GPU diagnostic | SAFGO15 | 1592 | 10+4 | 1556 replay |
| report | SAFGO15 | 50 | 11+10+1 | 5 report; 1+1 gates FAIL |

Tempo de jobs não é wall-clock total; fila por job não comprovada nesta leitura (REST não fornece created_at de job); compilações e testes agrupados no workflow antigo, não separar por estimativa. Log 149436723674 confirmou restauração e atualização de cache de pacotes MSYS2; não prova cache de compilação. Native e GPU continuam necessários na futura campanha. Não repetir agora.

## Piloto publicado

Workflow específico, um job GCC/UCRT64 Windows; usa grupo de concorrência existente, evita campanha integrada. Cache ccache local dedicado fora do checkout, limite 2G, compilercheck content, nenhuma sloppiness, fingerprint conservador de fontes versionados, flags, versão/target e executáveis compiler/backend/assembler. Objeto frio e quente devem ter SHA256 idêntico e hit comprovado; link e execução do teste oficial existente test_rpl1_motion em ambos os modos. Controles de source/header/fixture/flags/identidade externa de toolchain, sendo o último simulação de alteração da chave, não troca física do compilador. Tempos de compilação, link, execução separados. Nenhuma reutilização de PASS, binário histórico ou DLL; cache de objetos piloto apenas. Expiração, cache MSVC, equivalência de link/SDK/ABI completo, baselines históricos, grafo e fila ficam pendentes. Confirmar se ccache suporta opções GCC exatas, corrigir infraestrutura se necessário sem reduzir flags. Se falha ou ganho não demonstrado, não aprovar G0.

## G1 primeiro focal

MotionCore real com Core births, 1/64/128/512 slots em queda livre e corredor amplo; contato, rampa, túnel, parede fina, UNKNOWN e edição em 128/512. 50ms, stream growth ativo, 3 pares alternando ON/OFF, warmup 4 ou 20 e 12 ticks medidos, mediana/p95 por repetição; contadores existentes de motion, SDF misses/hits, colisões, bloqueios, narrowing e census por suporte/estado/volume; ledger e estado observado exato por tick entre pares e repetições. A flag controla contagem do sampler e censo extra do benchmark, NÃO desliga instrumentação Native R9-F. Custo de exportação do censo separado; serialização de equivalência fora da medição. SDF analítico, não acesso Voxel Tools. Não é replay R9-F, não prova custos internos de pressão/body_state/refinement/normal/morph nem relay/retention real, não prova overhead do exportador Native ou integrador completo. G1 permanece incompleta mesmo com piloto PASS: próximo focal instrumentação agregada por fase/parcela sem I/O por consulta e integração C2/E4/relay e bolsão; obter recibos por classe física, capacidade/admissão, idade/hops e diagnóstico Native ON/OFF em recorte. Só decidir G2 por medição.

## Retomada

Candidato: commit que contém este relatório. Verificar HEAD e Action do workflow g21-r9g-profile-pilot.yml; consultar logs, artefato, SHA, hit/miss, tempos e CSV; corrigir automaticamente falhas focais no escopo. Se execução interrompida, preservar status IN_PROGRESS, não chamar G0/G1 de PASS. Sem campanha longa, alteração física, pin ou DFL5.

## R1 — revisão estática do harness antes do primeiro resultado

Candidato inicial 631193d9f3b45f3c632c6c2e7cab1e8c679662d3, Action [48667127480](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48667127480), job 149583131288, último estado setup MSYS2 em curso; nenhum gate novo verificado. Detectados antes de executar: Core(512,512) permitiria mais de uma emissão por mouth nos workloads pequenos; limite de spawn passa a count sem elevar cap de 512, uma rodada de nascimentos; rampa em X chegava acima do head da fonte para x=124, corrigida para inclinação em Z que mantém todos os births abaixo de 3m. Nenhum assert ou workload removido. Controle de flags muda para -O1, evitando falso hit por macro não consumida no pré-processado. Config ccache local explícita sem remote storage. G0 e G1 agora steps independentes com saída/recibos próprios; G1 roda mesmo se G0 falhar após checkout, via build GCC direto com flags originais. Marcadores [r9g-g1-only]/[r9g-g0-only] permitem repetir só o gate afetado em correções futuras, reuso condicionado a inputs idênticos. O run inicial não pode ser cancelado via conector; grupo existente serializa o novo, sem concorrência. Não considerar G0/G1 PASS até ver logs/recibos. O perfil ainda é preliminar e não resolve as pendências listadas.

## R2 — falha real de infraestrutura, correção automática

Action inicial [48667127480](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48667127480), job 149583131288: MSYS2 setup SUCCESS, pacote ccache instalado, cache de pacotes criado (103939527 bytes); provisionamento Git FAIL antes de checkout: `ProgramFiles: unbound variable` (exit 1). Nenhum build, teste ou artefato foi produzido. R1 d231a5f0d64dc050e24d3b34ebc1cf6d7a12065d, [Action 48667608413](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48667608413) ainda pending na consulta anterior e contém a mesma causa. R2 usa linha exata do workflow E4 aprovado para fallback ProgramFiles, e fallback de RUNNER_TEMP para derivação de raiz a partir de GITHUB_WORKSPACE. Não modificar ambiente global, runtime ou gates. R2 deve executar G0/G1 porque nenhuma evidência de ambos existe. O conector não permite cancelar R1; os runs são serializados. Próxima ação: verificar novo run, logs do provisionamento e steps G0/G1 separadamente. Não repetir setup/campanha após evidência suficiente. HOLD_ORCHESTRATOR_REVIEW.

## Checkpoint de execução — R2 disparada

Estado observado: [{"id":48667792769,"head":"99263f59e6ebbe0878fb8b9e2a73c25bd8900927","status":"pending","conclusion":null},{"id":48667608413,"head":"d231a5f0d64dc050e24d3b34ebc1cf6d7a12065d","status":"in_progress","conclusion":null},{"id":48667127480,"head":"631193d9f3b45f3c632c6c2e7cab1e8c679662d3","status":"completed","conclusion":"failure"}]. R2 candidato 99263f59e6ebbe0878fb8b9e2a73c25bd8900927, Action [48667792769](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48667792769), workflow com correção Git. R1 permanece obsoleta para execução final; não reutilizar job falho. R0 FAIL confirmado. Nenhum gate G0/G1 novo verificado.

[Manifesto de evidência histórica](G21_R9G_HISTORICAL_EVIDENCE.json): comparação direta do runtime R9-F contra candidato R2; todos os paths alterados são documentação, workflow novo e scripts novos do piloto. Os 12 jobs SUCCESS permanecem evidência histórica para os inputs que efetivamente executaram; relatório R9-F FAIL permanece. Não importar binário, não declarar gate novo aprovado nem repetir Native/GPU nesta etapa. Antes de reusar em campanha futura, provar ambiente/flags e hashes necessários. Nenhuma mudança física, gate, fixture original ou pin.

Retomar conferindo R2, os logs/artefato de cada step e os controles; corrigir automaticamente falhas focais (marcadores de gate isolado após equivalência). G0 não concluída; G1 não concluída. Nenhum monitoramento em background foi iniciado.
