# G21.1-R9-A — reconstrução causal inicial (2026-12-09)

Estado: IN_PROGRESS / HOLD_ORCHESTRATOR_REVIEW. Não é PASS R9-A. Baseline R8 0dcebc9a96887aaab9d8e9ef98ed71d42c3649e5; HEAD documental e20535f5a732d22b715653c09edcbe200a77bbd5. Comparação: somente quatro arquivos documentais, 2 commits. Action 48407479453 conferida: 13/13 jobs success; nenhum run posterior observado antes deste checkpoint. Artefato 16341134472 baixado e verificado independentemente, SHA256 04a95ad6e6e0da6f639a8043eed1b97ed0929e4901d7e0b829e95914059a78d3, CRC íntegro; identity.json confirma runtime/engine/DLL; 295 linhas JSONL rev37.

## Reconstrução temporal e visual

| sim s | geração B | capacidade admitida L | massa B L | móvel global L |
|---:|---:|---:|---:|---:|
|282.75|7|119018|91185|2368|
|364.05|8|163297|151293|2577|
|443.90|9|288835|163297|48968|
|620.00|10|365127|337568|1439|
|718.60|11|384880|374339|928|
|755.50|12|387956|386432|886|
|769.85|13|391051|391051|4716|
|851.45|14|477820|416014|43749|

Sete mudanças de geração/capacidade sem emissão B. Comparação visual efetivamente inspecionada original-F10/end-F10: depressão escura à direita da piscina aparece parcialmente coberta pela superfície azul no final; evidência de mudança visual, não de ownership ou coordenadas mundiais de suas células. F9 não contém footprints completos por banda, somente diagnóstico de corte, candidatos, centros e curva resumida. Renderer declara connected_sdf_clipped_surface, 3 basins, 5058 triângulos finais; não identifica a autoria de cada triângulo.

Primeiro candidato externo aceito em 443.90s (exit X132.4798 Z58.76215, crista -0.553210353, queda 0.610183126, flow_area=0, birth=false). Variações posteriores para -0.46435559 e -0.61948397; em 769.85s head -0.6194, 391051 L, PENDING_G20_RELEVANT_OUTLETS. Em 851.45s SPILL_CERTIFIED, duas bocas com birth=true, C(sill)=390459 L mas limite usado=477820 L. Final 430256 L, head -0.506036833, full_storage_reserved=true; gargantas -0.48130919 e -0.47633535, ambas PHYSICAL_MOUTH_ABOVE_WATER e zero emit/relay. Os dois candidatos ficam no setor X~130–132 Z~57–59, mas não atribuir à caverna sem mapeamento 3D.

## Código e causalidade

- rpl2_basins.hpp baseline L92–109, L1985, L2447, L6243: g21_storage_limit retorna Cmax quando full_storage_reserved, não C(sill); intake e equalização usam esse limite. L3355–3362: a flag só prova disjunção de domínios, não retenção. Confirmado no F9; diferença 87361 L entre limite admitido e C(sill). 39797 L armazenados acima da crista final. Isto é um mecanismo confirmado, não prova que toda a massa acima da crista esteja na caverna.
- L2658–2730 e L3084–3126: extensão compatível do prefixo pode publicar capacidade mesmo com candidato externo aceito, sem mouth pronta; contador global independent_owner_capacity_extended aumenta junto a mudanças de geração B, mas não identifica owner por incremento histórico. L5703–5843: spill_resume também publica domínio e full_storage_reserved após veto de overlap, ainda com controle não afogado sob pressão. Não atribuir os saltos históricos ao spill_resume sem recibo por owner.
- g20_reservoir_certificate.hpp L305–424: seção de boca começa em crest+0.14; exige clearance de caminho e área, depois estende verticalmente colunas retidas. Não realiza flood lateral por si nessa extensão. Separar prova de crista/queda da pose. g20_cut_geometry.hpp L1100–1182: old_columns exclui XZ já vistos; halo/projeção peer ignora Y; pode produzir falso negativo. L1510–1599: LocalPartition/Closed integra volume quando não encontrou saída, inclusive após contato independente. Não comprovado qual veto atingiu caverna.
- rpl2_basins.hpp L6514–6604: rejeições agregadas de pose incluem pré-condição, head, distância terminal >.15, altura, wet band, approach SDF, corpo mínimo, interior/energia e budget; L6715–6719: retry observa revisão, geração, pose e diferença de head >=.05 (ou UNKNOWN a cada 20 ticks). Ambas bocas tiveram uma tentativa bloqueada; não é possível retrospectivamente apontar guarda interna específica. Head B desde instalação -0.5471 até -0.5060, variação observada <.05. Não reduzir clearance ou remover veto por isso.
- AABB/prisma atua na exclusão de ownership; não há evidência suficiente para causalidade primária. Uma negociação, interface preservada. A série não expõe footprint por camada nem o veto misto espacial relevante. Necessária reconstrução focal de SDF rev37, localização world-space e comparação de domínios; não repetir Human37 longo apenas para coletar os mesmos campos.

## Checkpoint instrumental

Este commit acrescenta contadores agregados por boca tentada (pré-condição, altura, wet band, approach, nascimento, interior, energia, budget) e por owner de publicação independente com/sem candidato externo. Não altera critérios de publicação, física, fixture, gate ou pin. O focal reutiliza regressões MSVC de pose, queda mista e micro; só testa instrumentação sintética, não comprova a caverna. A instrumentação é parcial: falta recibo espacial por geração/banda, contadores internos de branch/crest e focal terreno real. Sem aprovação enquanto faltarem.

Próxima ação: verificar Action G21 R9-A diagnostic guards focal; em seguida reconstruir localmente SDF do setor de candidatos, mapear câmera/footprints por banda e instrumentar guarda de busca/recibo de publicação com amostras limitadas. Só então R9-B/C. Não repetir campanha integrada antes da correção.
