# G21.1-R9-G1 R7 — fecho causal focal e decisão de prioridades G2

**Estado:** AWAITING_R7_ACTIONS / COMPLETION_CANDIDATE. Último HEAD verificado b4ce52a1b0c5117079a24020ea6dc3a54c37a795 antes de publicar o candidato. Escopo autorizado: encerrar G1 e dispensar G0 remanescente.

## Contratos e evidências obrigatórias

G0: operador decidiu não prosseguir com refinamentos da infraestrutura CI, incluindo cache MSVC transitivo, TTL e benchmarking frio/quente. Estado `CLOSED_BY_OWNER_SCOPE_REDUCTION`, **não significa MSVC cache qualificado, não habilitar reutilização**.

G1 Histórico R9-F: Action 48608249352, runtime fonte 31f9c29ee7d364015e3baadf583bdc22ecad2033, artifact 16462147664, ZIP SHA256 e4b7dd03f7440ca10d6b9ca00a3d2bdf3f525b9d4e10261e6b049e476b3969d1. O arquivo end-snapshot.json contém 512 parcelas em revisão 37 com ledger exato, 21 owners e contadores de rejeição; series.jsonl 291 linhas; r9f-trajectory.jsonl 1562 linhas. A interpretação exige diferenciar contadores acumulados por tentativa, passos amostrados, e retenção g20_retention_s versus idade real de nascimento.

G1 R7 Core: arquivo scripts/g21-r9g-r7/lifecycle.cpp; inclui diretamente o Core + MotionCore reais (headers pinned `79187d11eb8cb953dff859b3aa2c774ab4ae5f0b` e `10673be68970c01f50b11a7663e353ddfe81bb2a`), 512 nascimentos num tick de 50ms, 12 ticks de carga cheia e absorção **sintética controlada** apenas sob contato+suporte no plano SDF conhecido e capacidade suficiente. IDs de nascimento e recibo terminal amarrados a mesmo tick simulado, volume e owner sink; censura explícita de IDs sem terminal. Não confundir com mecanismo completo de RPL2/RPL3 ou replay de 512 em caverna. Se não houver absorção positiva, o gate deve falhar em vez de imputar idade fictícia.

G1 R7 verificação: 3 pares alternados de trace OFF/ON, estados físicos exatamente comparados dentro de cada par, 512 estáveis por 12 ticks, massa conservada e todos 512 IDs classificados; parse do histórico real não pode exigir nascimento por ID sem evidência. Critérios de G21/R9-F, GPU e geometria não serão rebaixados.

## Evidência consolidada preexistente

- R9-F dados integrados (já falhou requisitos 47L e 5L internos): 512/512 parcels, 25094L em trânsito, 398 ACTIVE, 112 SETTLING_UNCERTIFIED, 2 TERRAIN_CONFLICT; 214 parcelas até 5L, 133 de 6-20L e 165 acima de 20L. Último tick: 462 blocked contacts, 464 collisions, 89 coalesce attempts, zero coalesces, 73550 SDF queries, motion 58.9209ms/total 69.0854ms. Fluxo primário B retomado, mas simulação degrada em 42→3 FPS em carga diferente.
- Contagem acumulada do snapshot R9-F `g20_intake_contact_rejected=62994484` operações de contato recusadas. Candidatos por motivo por owner exibem milhões de motivos `height` e `footprint`. Não é número de parcelas distintas, tampouco taxa normalizada por segundo. **Headroom nominal dos 21 owners 67186L**, dos quais 6 com capacidade numericamente cheia; capacidade livre global não equivale a espaço espacialmente certificado para qualquer parcela. Níveis insuficientes, geometria/footprint e contato explicam recusa mais diretamente do que um suposto esgotamento global uniforme.
- Estados finais: mediana de blocked_contact_ticks acumulados por parcela 3552.5, p95 7415, mediana g20_retention_s 190.15s e p95 ~372.1s. `g20_retention_s` mede idade da história de retenção, sujeita a reset; **não** é idade de emissão. Não usar esses valores como latência birth→absorbed.
- R5 relay físico direto 302 L/7 aceites, R6 Native positivo (pico 49 parcelas) e R6b medição same-tick: snapshot básico 612us, detalhado 789us, mediana da diferença 120us em 39 amostras; isso mede só exportação, não a instrumentação por fase do replay completo.
- G1 pré-qualificação 512 em scripts/g21-r9g/motion_profile.cpp cobriu free flight, cave, contact, slope, tunnel, thin_wall e unknown/edit, com comparações ON/OFF determinísticas e três repetições por workload. A R7 reafirma 512 sob carga e complementa nascimento/debito controlado e as razões reais históricas.

## Resultado da R7, decisão e limites

A preencher após Actions e análise de artefatos. Estado G1 só poderá ser `COMPLETE_WITH_LIMITATIONS` se R7 passar e os limites de proveniência permanecerem expressos. A conclusão precisa oferecer ordem para G2 sem iniciar G2.
