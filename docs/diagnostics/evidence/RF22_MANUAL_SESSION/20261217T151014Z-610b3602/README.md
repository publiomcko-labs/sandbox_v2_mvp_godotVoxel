# Sessão manual instrumentada RF2.2

Sessão manual local, sem roteiro automatizado, no Sandbox V3 / Godot 4.7.2 / Voxel Tools.

- Início: 2026-12-17 15:10:15 UTC; fechamento: 15:17:07 UTC.
- Seed: 20261119; 180 snapshots periódicos, 6.517 chamadas RPL2 gravadas (7.432 ticks), 18 edições aceitas.
- Ledger: exato em todos os 180 snapshots.
- DLL realmente carregada: SHA-256 FC21DC854A344F5EB9652ACB1A036505D0087DF65178DE48F0095F2F2B664A5F.
- Relatório estruturado: session-report.json; identidade: runtime-identity.json; métricas de host: host-metrics.jsonl.gz; trace nativo: simulation.jsonl.gz.
- O manifesto lista hashes dos pacotes e dos dados descomprimidos. SHA256SUMS cobre os arquivos publicados exceto a si próprio.

## Resultados observados

- RF2.2-A: 6.430 tentativas, zero aceitações.
- RF2.2-B: 1.690 tentativas, zero aceitações; 1.581 sem testemunho local e 109 sem prova do corpo.
- RF2.2-C: houve admissões/absorções. Os contadores das bacias ainda vivas no fechamento somam 80.457 observações de intake aceitas; isso é contagem de observações, não litros.
- RF2.2-D: até 8 reservatórios vivos. A bacia 54 atingiu limites provisórios antes de a capacidade reportada aumentar; entre snapshots 69 e 70, passou de 56.466/56.466 L para 66.000/119.553 L.
- RF2.2-E: não exercitada. Nenhuma interface virtual/física apareceu e as transferências G20/G21 permaneceram em zero.
- Entre snapshots consecutivos de dois segundos, o volume do reservatório subiu 7.934 L enquanto o volume móvel caiu exatamente 7.934 L. Uma chamada nativa reportou absorção de 8.334 L. Isso demonstra transferência conservativa em lote; não demonstra criação de água.
- No fechamento, várias parcelas estavam imóveis com centenas de ticks bloqueados em coordenadas subterrâneas. A lista e os estados estão em mechanism_analysis.stationary_blocked_particles_at_close.

## Limites de interpretação

Esta coleta observacional não foi um teste controlado nem uma comparação baseline/candidato. A expansão da capacidade foi observada após saturação de limites anteriores; não comprova pré-alocação. RF2.2-E não foi alcançada porque não houve interface hidráulica. Os snapshots de dois segundos não resolvem sozinhos a causalidade fina dos eventos. A sessão não aprova os mecanismos integrados A-E e não altera o estado de RF-FIX-3 HOLD.
