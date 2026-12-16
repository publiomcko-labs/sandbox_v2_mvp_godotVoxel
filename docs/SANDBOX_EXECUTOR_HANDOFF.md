# Sandbox V3 — handoff canônico do executor local
Atualizado: 2026-12-16 | Protocolo LOCAL-FIRST v1 | Branch exclusiva: `exp/v3-reservoir-parcels`
Repositório: https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel

Leia primeiro [SANDBOX_ORCHESTRATOR_HANDOFF.md](SANDBOX_ORCHESTRATOR_HANDOFF.md): é a autoridade para escopo, decisões e critérios. Este arquivo é o snapshot do executor, não uma autorização. Os handoffs históricos do orquestrador e avaliador estão vinculados naquele documento e permanecem intactos.

## 1. Estado de entrada
**RF22B_FOCAL_FIXTURE_RECOVERED_AWAITING_INDEPENDENT_EVALUATION / LOCAL_NATIVE_R1_NOT_STARTED.**
Base documental `73f18c2076779949cc11b2730d607718f148e25b`; candidato B `0052631a5733fff591c834237df249f750acc4e9`; A `dbe441a34210302fc637f30cf15f7b57429bfbec`. Nenhuma alteração local ou teste executado por esta migração.

Entrega online histórica a preservar:
- [Action 49658621102](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/49658621102) R2 SUCCESS, produtor `0c78e7cbb2677db1932be7e2d1f1f0657051ebf8`; 59/59 regressões (51 executadas anteriormente, 8 históricas), 8/8 focais adicionais (6 reuso, 2 correções), conforme [recibo individual](diagnostics/evidence/RF22B_RELAY_RECOVERY_RECEIPT.json). Veredito 16937050759 e SHA/manifesto definidos no handoff do orquestrador. Documento indica 12 ZIPs e 85 hashes verificados pelo executor anterior; não equivale à nova avaliação independente.
- Preflight 16935755726; GCC 16937300368 / MSVC 16935556263; veredito anterior 16932202312; plano 16927799186 (cadeia histórica). A Action 49657844374 R1 e falhas originais foram preservadas.
- Fixture antiga `tests/v3/test_g21_r7_retention_relay_focal.cpp:76` falhava tanto em A como em B. Domínio exclusivo retém storage120810 L mesmo com sill reduzindo retention109027 L, portanto fila0 legítima; controle independente seco não exclusivo tem storage109027 e fila1, sem forjar estado/molhar overlap. Largo0 SDF/estreito9 SDF, 9 tentativas, zero débito e ledger exato. Fixture corrigida publicada no caminho original com blob `6a829fe516cf27a56969621fa18551852f43fb4a`, compilada no harness de mesmo conteúdo, não recompilada depois da cópia; fora das 59 closures. Raw SHA + equivalência canônica somente CRLF→LF contra blob Git; mudanças reais recusadas.
- [Relatório de recuperação](diagnostics/G21_RF_FIX2_2_B_RELAY_RECOVERY.md); [diagnóstico B/C/D](diagnostics/G21_RF_FIX2_2_BCD_FRONTIER_DIAGNOSTIC.md). C/D transferidos NOT_PASSED, temporal/E/RF3 bloqueados. Nenhum Native B concluído. 
- Não interpretar fixture corrigida, parser ou aceites focais como validação integrada ou autorização de mudança de pin.

## 2. Próxima tarefa local
Executar exclusivamente **RF2.2-B Native incremental R1 LOCAL**, sob pré-condições e limites da seção 4 do handoff do orquestrador. Pré-flight de identidade 59+8 e prova R1 antes do build; autenticar o candidato e preservar cache/fingerprint. Adaptar contratos/gates A ao transporte local sem Actions. Build incremental + parser somente. Não executar focal produtor, regressões aprovadas, campanhas, temporal, C/D/E ou RF3. Se cache/fonte/contrato não for confiável, parar antes do build; sem fallback frio.

## 3. Procedimento permanente de execução local
1. Receber mandato do orquestrador e registrar SHA/identidade exata. Verificar status Git, branch, fetch e HEAD remoto; preservar alterações do usuário, usar checkout/worktree e diretórios próprios quando necessário. Evitar misturar fontes não autorizadas no build. Não iniciar trabalho a partir de conversa antiga que contradiga o mandato vigente.
2. Consultar somente arquivos necessários. Reutilizar scripts existentes, provas históricas e dependências CI-OPT-2. Antes de alteração, produzir hipótese e repro mínima; para cada delta, mapear closures e contratos afetados. Validar falhas esperadas e controles positivos/negativos; não relaxar invariantes para obter PASS.
3. Executar no computador diretamente (CPU e GPU conforme a tarefa), sem agendar runners ou Actions. Usar toolchain aprovada e cache incremental CI-OPT-1/R1, sem limpeza indiscriminada ou alterações do fingerprint. Registrar hashes brutos e blob Git, tolerando apenas EOL nos contratos que o permitem. Reaproveitar evidência apenas com dependências/identidades verificadas. Se identidade falhar, registrar e delimitar fallback; nunca declarar reuso válido sem prova.
4. Paralelizar tarefas CPU independentes, com diretórios/output/TEMP isolados e carga monitorada. Evitar disputa de GPU, Godot, SCons/cache e artefatos; não interromper serviços, processos alheios ou suspender runners sem consentimento. Benchmarks, quando autorizados, obedecem isolamento computacional monitorado RF2_MONITORED_V1 e rodadas pareadas; medir CPU/memória/carga concorrente e invalidadores.
5. Dentro do mandato, diagnosticar e corrigir falhas, reexecutando somente o trecho afetado. Guardar todos os negativos, abortos e evidências. Pré-avaliação local deve interpretar resultados, reconciliar contagens/ledger, separar causas provadas de hipóteses, impacto físico de temporal, identificar regressões/efeitos colaterais e recomendar próximos passos; não se autoconceder gate ou avançar fase.
6. Publicar GitHub privado em fast-forward e confirmar o SHA remoto. Usar `[skip ci]` nas publicações locais para não disparar Actions de push; não alterar arquivos de solicitação de workflow nem acionar workflows manuais por padrão. Checar runs inesperados se houver. Não reescrever branch, modificar arquivos alheios ou publicar credenciais, tokens, caminhos privados desnecessários ou dados sensíveis. Não mudar o handoff do avaliador. 
7. Encerrar com atualização compacta deste handoff, commit e evidências acessíveis. Aguardar a decisão independente, salvo recuperação no mandato explicitamente autorizada.

## 4. Contrato de entrega local
Uma rodada é identificada por task ID único e SHA do mandato. Separar SHA runtime qualificado, SHA produtor (código/harness) e commit de entrega de evidências; não inventar run/job do GitHub Actions para execução local. Publicação preferencial sob `docs/diagnostics/evidence/<task-id>/<local-run-id>/` e relatório em `docs/diagnostics/`; diretórios de build grandes ficam fora do Git. Manter caminho existente se o contrato específico já definir outro.
- **Recibo JSON legível no GitHub:** task/run ID local, autorização, runtime/produtor, branch, data/hora, hardware e fingerprint toolchain/cache, comandos exatos, parâmetros, fixture/seed, flags, resultados por caso (PASS/FAIL/NOT_RUN/NOT_REACHED/REUSED + origem autenticada), exit code, duração, dependências/fechamento de seleção, hashes de inputs/outputs e limitações. Para cada reuso, vincular evidência original e motivo de identidade.
- **Evidências:** logs relevantes integrais em texto/JSON/JSONL, métricas brutas e comparativas, relatório causal, manifesto SHA256 com caminhos únicos e tamanhos; se ZIP, hash externo/CRC/layout/manifesto e local de download acessível ao avaliador. Arquivos grandes podem ficar em artefato privado durável acessível, com pin/hash e representação compacta legível no repo; não entregar apenas caminho local, screenshot, resumo sem dados, ZIP inacessível ou artefato efêmero sem alternativa. Não publicar binários/cache massivos desnecessariamente. Manter resultados FAIL e lacunas.
- **Pré-avaliação:** quadro de gates, resultado observado, causa e contraprova, métricas, tradeoffs, riscos, cobertura não atingida, limites de extrapolação, próximos testes mínimos sugeridos. Dizer explicitamente quando algo não foi executado/reautenticado. Native parser não é prova física; Core não é terreno real; benchmarking focal não implica FPS; massa exata não basta para completar hidráulica.
- **Entrega:** neste arquivo, atualizar estado, autorização, versão fonte, status dos gates, URLs/caminhos/SHAs, pré-veredito e bloqueios. O histórico de versões fica no Git e relatórios imutáveis. Expor apenas informações suficientes para a avaliação; o orquestrador pode pedir evidência focal adicional sem repetir tudo.

## 5. Modelo da próxima atualização (substituir pelo resultado real)
- Tarefa e autorização (SHA do handoff):
- Fonte candidata / baseline / produtor / commit(s) de entrega:
- Runtime mudou? (quais arquivos):
- Execuções novas, reusos autenticados, negativos preservados:
- Resultados do preflight / build incremental / parser (se autorizados):
- Métricas e comparação / tempo / cache / fingerprint:
- Evidências no GitHub (relatório, recibo, manifesto, logs, hashes):
- Pré-veredito: EXECUTOR_PASS_AWAITING_INDEPENDENT_EVALUATION / EXECUTOR_FAIL / BLOCKED, com justificativa:
- Causas, aprendizados, limitações e proposta focal seguinte:
- Etapas proibidas não executadas / eventuais desvios:
