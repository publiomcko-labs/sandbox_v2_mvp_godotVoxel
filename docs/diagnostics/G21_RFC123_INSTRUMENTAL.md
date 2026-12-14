# RF-C123 — coleta instrumental única (2026-12-13)

**IMPLEMENTATION_PENDING_PREFLIGHT.** Base autorizada 0d907621b3ca3d32acfe15828536175f5edf5e70; [protocolo](G21_RFC1_ARCHIVAL_PARCEL_SATURATION.md) §7. Opt-in RF_C123_TRACE_PATH, journal transações explícitas e censo independente por tick/material/owner/ID highwater, operações Motion e coortes (volume/relay/velocidade/região), gates agregados por ID/owner/coorte/janela, recibos de admissão/relay/departure/retention. Todos G2 OFF. Não alterar decisões hidráulicas, cap/quantum/dt, critérios ou CI-OPT-1-R1. Gates instrumentais ON/OFF de fixtures isoladas antes de Native/uma sessão; parser deve falhar em corrupção/truncamento, sem reexecutar física. Sem coleta ainda. Limites: timings instrumentados, regiões são bins, histograma log2, amostra de testemunho primeiro por janela não cada tentativa, SDF separado por contagens/fase e não timers por probe, proveniência mista não repartida artificialmente. 37 brushes, 883,1s/40min/256MiB, janela60s. Resultado material não inferido. G4/pin/launcher/DFL5 bloqueados.

Pré-flight: GCC/MSVC fixture de transações com trace OFF/ON e comparação exata; cobertura, sequência, truncamento, ledger e censo. Pipeline R1 incremental agrupado build/parser e autenticação da DLL antes do check-only do harness novo; sessão única run_attempt=1, sem repetição automática, avaliação offline com SHA/CRC. Para evitar término prematuro por proxy, teto histórico 882,95s no harness (máximo 883,1s por step), wall 40min e teto log; janela representativa julgada independentemente. Nenhuma alteração de física aprovada.


## Estado verificado — 2026-12-13, pré-flight aprovado

Runtime candidato `3aa830a58247a9605bf3e06786794b2f52025b9c`. Action [49159328138](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/49159328138): primeira compilação da fixture falhou por bloco solto na extração de grow; Native/collect/evaluate SKIPPED, zero sessão. Correção exclusivamente da fixture e comentário do workflow no candidato acima.

Action [49159431819](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/49159431819): GCC job 151224579045 e MSVC job 151224578652 SUCCESS, nove cenários por compilador, igualdade dos estados ON/OFF dentro de cada compilador, 17 classes de transação cobertas, ledger/censo/highwater, corrupção de sequência e truncamento rejeitados. Artefatos autenticados por download, SHA256 recalculado e CRC integral OK, 21 membros cada:
- GCC 16695620702: 8a50765de6e8bbb1befa7b786d1376c362634bfa8709caade409222b29cc4221.
- MSVC 16695725060: e0b4f8e483b3688f3d21036d91fab2ef4873b328e57b744d3caa7c0066ab83d2.

Não interpretar esses contratos como igualdade bit a bit entre compiladores, qualificação hidráulica real ou evidência de performance. Native R1 job 151224931380 QUEUED na última consulta; sessão real ainda não iniciada. Workflow de causalidade Core afetado 49159431716 disparado pelo filtro de paths, ambos jobs QUEUED na consulta. Nenhum novo build frio/qualificação CI solicitado. Próximo gate da Action já publicada: build incremental autenticado R1, parser e sessão única sob limites do protocolo, avaliação offline sem replay. Sem despacho de nova coleta ou nova Action para repetir sessão. Nenhuma correção física implementada. Não há novos dados materiais RF-C1/C2/C3; relatório causal e decisão de representatividade dependem do artefato real, não da fixture.

Hipóteses de trabalho, não propostas aprovadas de alteração: separar nascimento pequeno por crédito/target/halving da transição para pequeno por split/relay parcial; avaliar sobrevivência e custo por fase, piso, causa de exclusão de admissão/merge; identificar circulação secundária e retorno por ID/pose; separar gate fonte aos 282,75s de retenção interna e confirmed_departure. Só priorizar correção concreta após reconciliação real. Limitações: testemunhos e estados amostrados, contadores de gates agregados/overpostos, tempos instrumentados e overhead conservador; massa mista não ganha linhagem fictícia. G2 OFF, critérios/cap/pin/launcher/DFL5 preservados.


## Fechamento offline

Consultar [G21_RFC123_OFFLINE_CAUSAL_CLOSURE.md](G21_RFC123_OFFLINE_CAUSAL_CLOSURE.md). Sessão única executada; contratos/Native/collect/evaluate SUCCESS de execução, trace INCOMPLETE pelo teto256MiB, prefixo reconciliado760s, perfis completos750s, sem saturação representativa; gate original FAIL 67L, retorno interno FAIL80L. Nenhuma repetição ou correção implementada. AWAITING_ORCHESTRATOR_REVIEW.
