# RF2.2 — classificação de testes históricos

Decisão do proprietário, 2026-12-17. Prevalece sobre autorizações anteriores de benchmark.

| Objeto | Estado | Uso permitido |
|---|---|---|
| Percurso de 95 edições, seed 20261119, e variantes de cortes/alturas | DEPRECATED | Somente reprodução expressamente autorizada; não usar como default ou gate integrado A–E |
| Campanha C/V RF22DE_INTEGRATED | OLD (resultados); DEPRECATED (procedimento integrado) | Consulta histórica, análise offline |
| Campanha R/V RF22_NATIVE_TERRAIN_001 | OLD (resultados); DEPRECATED (percurso e pilotos executados) | Comparação histórica limitada; preservar piora medida |
| Protocolo G21_RF22_NATIVE_TERRAIN_BENCHMARK | DEPRECATED como autorização de execução | Reutilizar princípios de medição somente em novo plano autorizado |
| RF-C123 e buscas históricas B sem ativação | OLD; DEPRECATED para repetição automática | Diagnóstico offline |
| Focais Core, regressões aprovadas, provas Native modulares e R1/parser | OLD quando históricos, válidos no escopo original | Reuso autenticado; não equivalem a PASS integrado |

OLD não invalida evidência. DEPRECATED proíbe seleção automática, repetição ou adaptação dos cenários acima por agentes, inclusive como fallback. Exigir autorização explícita do proprietário para reexecução. Esta é uma regra operacional documental, não um bloqueio implementado nos scripts. Preservar todos os arquivos autenticados, hashes, resultados negativos e histórico. Nenhuma mudança em runtime, flags, testes focais ou workflows.

Próxima atividade: preparar sessão manual livre instrumentada com otimizações qualificadas e RF2.2 A–E, sem experimentos G2 desqualificados. Não executar campanha automática. Usar dados manuais para orientar futuros cenários independentes. RF-FIX-3 HOLD; integração A–E incompleta.

Referências: [fechamento D/E](G21_RF_FIX2_2_DE_CLOSURE.md), [resultados R/V](G21_RF22_NATIVE_TERRAIN_RESULTS.md), [protocolo anterior](G21_RF22_NATIVE_TERRAIN_BENCHMARK.md). Evidências originais fixadas em 7c2d1818 e 424f18f4.
