# V3.4 — encerramento das linhas anteriores (histórico)

Decisão de desenvolvimento 2026-11-29: abandonar as abordagens anteriores como linha ativa de V3.4 e abrir ED-DFL diretamente da V3.3. Não se declara que todos os seus componentes falharam: os testes de conservação, persistência e escoamento demonstraram progresso, mas a solução integrada não atingiu experiência e custo desejados. Observação humana: ~15s para aparecer água no início e atraso no início do preenchimento pós-edição; sem perfil causal dessa sessão.

| Linha | SHA final preservado | Referência histórica | Estado |
|---|---|---|---|
| Celular (v3/development) | 50beeefd3270835dbacd138d420ac6a8f88582ac | history/v3-4-cellular-20261126 | RETIRED; custo/escala |
| Volume Graph (v3/hydraulic) | ab3500f6d61bca0e71eb1d90a5de48485fd7892f | history/v3-4-volume-graph-20261129 | RETIRED; geometria e redistribuição |
| Híbrida (exp/v3-hydraulic-hybrid) | 5d2990e20c5247b2c296354b91d4105dc67a75cf | history/v3-4-hybrid-20261129 | RETIRED_WITH_FUNCTIONAL_EVIDENCE; performance/latência/qualidade visual |
| ED-DFL (v3/fluid-layer) | base 1872e5dcd8d064ffc0881d5d191e662b695f5b4d | branch ativa | PLANNED |

Históricos preservam commits, resultados, handoffs e testes; artefatos Actions podem expirar conforme retenção. Não mesclar nem promover essas branches; não continuar experimentos nelas. As refs antigas podem permanecer por limitação da API de gestão de branches: status lógico fechado, não confundir com exclusão. Nenhum PR hidráulico estava aberto no levantamento. Não tocar em main, checkpoints V3.0–V3.3, Bevy ou diagnósticos A6–A8 (escopo anterior de MVP, já fechado funcionalmente com ressalvas). Para exclusão posterior dos aliases, primeiro verificar SHA exato e refs history; nunca apagar os históricos.

Referências:
- [Histórico híbrido e handoff geral anterior](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/blob/5d2990e20c5247b2c296354b91d4105dc67a75cf/docs/SANDBOX_PROJECT_EVALUATOR_HANDOFF.md)
- [Handoff hidráulico anterior](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/blob/5d2990e20c5247b2c296354b91d4105dc67a75cf/docs/V3_4_HYBRID_EVALUATOR_HANDOFF.md)
- [H14](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/blob/ab3500f6d61bca0e71eb1d90a5de48485fd7892f/docs/V3_4_HYDRAULIC.md)

O último runtime híbrido estável foi 2d102808, regressão Core/Native/GPU aprovada após rollback; gate de encerramento não cumprido. Não importar suas metas específicas nem sistema de cold owners, VP multicamada, certificação oceânica por busca inicial. Reutilizar somente conceitos genéricos (conservação, revisão, portais, massa em trânsito, segurança). O novo módulo tem seu próprio contrato de saída.
