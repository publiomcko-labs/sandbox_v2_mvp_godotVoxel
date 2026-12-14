# CI-OPT-2 — candidato de infraestrutura em shadow

Base documental dbf903151ab7ad341d59482df7b5edc066316ba2. Escopo exclusivamente CI. Nenhum PASS hidráulico novo, nenhuma alteração R1/G2 ou autorização RF-FIX-1.

## Inventário e política
59 casos Core (56 compilações unitárias + 3 protocolos diferenciais) e 2 estruturais. Inventário explícito em scripts/ci-opt2/inventory.json: compilador, flags, workflow, baseline fixo, protocolo e focais históricos. Os protocolos diferenciais permanecem distintos mesmo quando usam a mesma fixture; não deduplicar a prova negativa histórica com o teste positivo.

O seletor compara árvores Git de SHAs exatos, percorre includes transitivos em ambos os lados e registra fingerprint de entradas. NOT_AFFECTED não é PASS nem aprovação de etapa. Dependências incertas, scripts/configuração não classificados, alterações de workflow ou checkpoint exigem execução. Pré-requisitos causais não são omitidos sem receipt. O verificador de receipts rejeita falha individual, ambiguidade, expiração, incompatibilidade de ambiente, divergência SHA256/CRC e produtor/job não aprovados. Receipts históricos sem fingerprint integral não são convertidos em PASS. A autenticação requer metadados REST obtidos pelo consumidor e pin independente; contratos sintéticos não são evidência histórica autenticada.

## Histórico observado
- RF-C123: 49159328043 e 49159431716, sete jobs SUCCESS cada; diff exclusivamente workflow focal e test_rfc123_trace.cpp. Segundo: causal GCC 1105s, causal MSVC 494s, integrado 492s, MSVC 605s, capacidade 253s, GCC 1251s, previous-support 255s; total 4455 runner-seconds (74m15s), 1607s em DESKTOP-SAFGO15. Não equivalem a redução observada.
- RF-FIX0: 49262792503 e 49262792228 SUCCESS, 49262792324 FAIL preservado, 49264375803 SUCCESS de recuperação (10m47s). GCC admission_control 1413/1412 permanece falha de portabilidade conhecida. R1 permanece intocada.
- Compatibilidade hosted MSVC demonstrada para adaptive_emission, rpl2_basins, relay no focal RF-FIX0; não inferir equivalência de todo Core. Linux GCC não equivale automaticamente a UCRT64. Benchmarks e protocolos sensíveis mantêm host/compilador original até qualificação.

## Estado
SHADOW_CANDIDATE_PENDING_CONTRACTS. Novo workflow somente hosted e somente contratos/planos históricos, sem executar regressões. Gatilhos e execução legados permanecem intactos durante a avaliação; seleção e reutilização ainda não governam produção. Não se declara redução real de fila. Próximos gates: conferir contrato e plano histórico, integrar receipts com coleta REST e identidade de toolchain, qualificar migração MSVC por caso, ativar gate central e remover disparos amplos sem desproteger manual/reusable/checkpoint. Não repetir campanha para medir. Reancorar prova R1 antes de 2027-01-03 mediante decisão separada. 
