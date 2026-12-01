## T5.a — defeito funcional de abertura gravitacional confirmado; correção nativa focada (2026-12-01)

Reteste [46683623005](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46683623005) FAIL, job `142771445222`, artefato `15507781232` baixado e duas metadata inspecionadas. Após corrigir o harness para usar o `wet_span` real, **persistiu violação física** na primeira seção molhada da margem: no caso basin x90.75 y4.5 z27, `wet_span=[0,1]`, `support_sdf=+1.0777`; caso flat x91.73 y4.5 z27, `wet_span=[0.6533,1]`, `support_sdf=+1.0134`. Ambos segmentos horizontalmente fora do pristine submerso, sem apoio rochoso 0.75m abaixo, apesar de 2099–2126L causalmente ocupados e ledger exato. Por isso R2 e R3 NÃO PASSARAM; não mascarar pelo ledger.

Causa no Core: `opening_ready()` comprime trecho inicial de ar horizontal seguido de queda vertical do SDF A* e `create_route()` admite esse trecho como FIFO horizontal inteiro. A certificação original prova SDF livre, mas não apoio; `discover_one()` prioriza gravidade somente depois. Correção isolada em `native/src/fluids/dfl3_flow.hpp`: quando o primeiro canto horizontal→vertical cruza o limite do lago e o SDF abaixo da margem certifica vazio, substituir o canto por um único segmento descendente **somente se todos os pontos intermediários da diagonal forem SDF conhecidos/livres**. Caso UNKNOWN ou rocha, não admitir; sem waypoint, receptor ou água artificial. Não muda fluxo distante nem score A*. Requer recompilação Native, Core GCC/MSVC, novo pin e revalidação GPU no runtime resultante; as provas T1–T4 anteriores não são automaticamente transferidas ao novo binário. T5=IN_PROGRESS/WAITING_NATIVE_CI; T6/DFL5/main proibidos.

## T5.a — primeira campanha GPU e correção da auditoria de segmento molhado (2026-12-01)

Ação [46683017256](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46683017256) **FAIL**, job `142769271194`; identidade native/DLL/Godot **PASS**. Artifact `15507710711` inspecionado (basin/flat JSON/stdout/stderr). Ambos os cenários realizaram edições normais aceitas (basin 19, flat 14), ledger exato, admissão causal 2099 L e rota fonte com 61 pontos, mas o harness acusou `SDF_SOLID_OR_HORIZONTAL_SUSPENSION` imediatamente. Não é prova suficiente de bug nativo: no caso flat a seção sob teste (`t=0.5`) estava **fora do wet_span real 0.053333–0.48**; basin `wet_span=0.12–0.546667`. O detector usava midpoint de todo o segmento geométrico, não o centro do trecho molhado, apesar da existência de `dfl3_snapshot.routes[].wet_spans` derivado do FIFO `visible_span()`.

Correção só no harness T5: auditar ponto no meio do `wet_span` efetivamente ocupado, logar identidade, fração, revisão, SDF, motivo e seção caso haja sólido ou suspensão. **Nenhum gate relaxado**: qualquer intersecção/suspensão realmente molhada ainda falha. Source `67afe132` e hash DLL inalterados. Segundo Action do mesmo workflow disparado pelo novo commit, resultado ainda não conhecido no momento deste checkpoint. Próxima ação: consultar run/job/log e ZIP de T5; se causa persistir, investigar ponto molhado e SDF físico, só então modificar runtime quando comprovado. UNKNOWN sem edição, cave isolada e >47m em GPU ainda pendentes. T5 IN_PROGRESS, T6/DFL5/main não iniciados.

# T5 — R2/R3 campanha GPU física (2026-12-01)

status: IN_PROGRESS
branch: v3/fluid-layer
baseline_approved: c18fe3e8f112a118b3187b60c718caa859c5cf25
runtime_source: 67afe13242d7ef242b3da7f5eb48ba6a9d0647ce
native_action: 46659028471
native_artifact: 15495140279
dll_sha256: 0EA1B5764A7758C0E5D468D15FD96B3FDEE9724F93B3E6DD56AAE46EBB0358E2

T1–T4 preservadas. Duas provas novas com GPU interativa, VoxelTool SDF revisional, EditController 1.5m, água efetivamente molhada e ledger por amostra, sem registrar destino/trajetória/água artificiais. O teste de 115m Core e o de UNKNOWN no Core são evidência independente, mas ainda não de GPU. O antigo R4 GPU já comprova A→B→C no runtime compatível, mas não todos os gates R2/R3.

PENDENTE: resultados Actions/JSON dos dois cenários, confirmação de recuperação de UNKNOWN sem nova edição em GPU, caverna isolada seca em GPU, causa física de interrupção e extensão >47m quando o cenário permite. Não promover campanha focal a T5 global PASS. Não iniciar T6, DFL5 nem alterar main.
