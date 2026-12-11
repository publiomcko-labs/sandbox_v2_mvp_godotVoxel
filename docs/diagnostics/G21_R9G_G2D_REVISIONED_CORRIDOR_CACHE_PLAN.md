# G21.1-R9-G2d — plano de cache revisionado de certificados de percurso

**Status:** DESIGN_READY / IMPLEMENTATION_NOT_STARTED. Preparado em 2026-12-11. Branch exclusiva `exp/v3-reservoir-parcels`. Depende do fechamento focal G2a; nenhuma execução, alteração física ou promoção é autorizada por este documento.

## 1. Objetivo e evidência de entrada

Reduzir repetições de provas SDF entre partículas próximas em queda, bocas de vazão e corredores conhecidos, principalmente quando 512 parcelas móveis concorrem pelo mesmo trecho. O replay real R9-F registrou mediana de 511 parcelas, aproximadamente 75,053 ms em Motion de 87,030 ms/step, 287.770,5 consultas SDF/step e queda de FPS; as recusas de admissão são numerosas, mas a fase de Motion, não intake, dominava a CPU. G2a forneceu prova conservadora de envelope varrido trilinear de célula por célula, por revisão/tile residente, com fallback integral. A rodada Native R2 do commit `7582a1f13f5486c29169697b725132598ffddb41`, Action 48806257113, comprovou prova positiva VoxelTool real, mas o focal curto de 49 parcelas não demonstrou aceleração em 512 reais. G2d deve reutilizar apenas provas completas já certificadas, não supor que o caminho de uma partícula seja automaticamente válido para as outras.

## 2. Unidade reutilizável e chave

Primeiro incremento recomendado: cache **de corredor/volume livre certificado**, não playback de trajetória. O primeiro sweep válido produz testemunho imutável do volume espacial coberto e de todos os dados necessários à prova G2a. Os seguintes podem reutilizá-lo **somente** se a AABB varrida completa da nova partícula (semieixos, início, fim, margem e erro originais) estiver geometricamente contida na região positivamente certificada — testar inclusão exata, não somente célula, centro ou hash de rota — e se a revisão da geometria, edição/streaming, residência e validade dos tiles forem atuais. Se a cobertura tiver forma composta, verificar cada subvolume; não inferir união livre a partir de segmentos separados. Nunca arredondar posições/semieixos/margem na direção que amplie o hit. Um cache `UNKNOWN`, `SOLID` ou parcial não constitui testemunho Free.

Chave/proveniência proposta: autoridade do mundo, identidade do conjunto de tiles LOD0, geração/epoch por tile e edição, revisão SDF, lista de células efetivamente cobertas, margem e erro numéricos, bounding-box conservadora, configuração da prova e hash da representação do certificado. Reuso entre partículas de volumes ou velocidades diferentes é admissível apenas se o NOVO envelope satisfizer inclusão e guardas; não reutilizar a decisão de `MotionCore::step` nem alterações de estado de outra partícula.

## 3. Invalidação e residência

Invalidação síncrona antes de qualquer leitura de cache no tick que observar edição local, remap/revisão, unload/reload, mudança de LOD/tile, UNKNOWN, configuração da autoridade ou falha de `is_area_editable`. A região afetada inclui a margem/halo de interpolação da prova; invalidação não pode depender apenas da posição central ou da colisão final. Se a API de VoxelTools não expuser epoch local forte e seguro, usar **epoch global da autoridade** que zera todo o cache na edição, ou limitar o cache à vida de um tick; é proibido supor que o mesmo índice de tile prova a mesma geometria após streaming. Revalidar a residência atual mesmo em hit de geração. Cache limitado por memória/bytes e número de certificados, com LRU ou ring de expulsão determinístico; nenhuma busca global por partículas e nenhuma alocação por tick sem teto conhecido.

## 4. Fronteira de escopo

Física, substeps, integração de posição/velocidade/energia, colisão/suporte, pressão, forma/owner, emissão, retenção, absorção, coalescência, scheduler, C(h), níveis de reservatórios, ledger e limites de orçamento ficam invariantes. A primeira partícula pode registrar testemunhos geométricos; as próximas executam o solver integral, economizando somente consultas à prova geométrica certificada. Não criar percurso por spline, teleporte, atalho no tempo ou cache de trajetória que ignore posição/velocidade corrente. Um percurso salvo é invalidado ou reprovado quando qualquer condição física/geométrica necessária mudar. O cache deve ser explicitamente opt-in, OFF por padrão, independente de `R9G_G2A_FAST_SWEEP` e impossível de habilitar sem prova G2a válida.

## 5. Implementação incremental quando houver autorização

1. **G2d-1, Core sintético:** implementar interface read-only de testemunho Free e cache limitado, sem alterar os resultados de `MotionCore`. Contabilizar lookups, hits certificados, misses, stale, evictions, SDF queries evitadas e custo de revalidação. Regressões em regiões constantes e corredores compartilhados, com 1/64/128/512 parcelas e 3 repetições; verificar estado físico ON/OFF byte a byte e ledger exato, inclusive trajetórias divergentes e formatos variáveis.
2. **G2d-2, Native/VoxelTool:** integrar a prova positiva G2a e a identidade de revisão/residência. Focal editar dentro da ROI, margem/canto, seam, unload/reload, UNKNOWN, alteração entre ticks e troca de shape: **zero hit stale**, fallback original; comparar o mesmo cenário sem cache / G2a / G2a+G2d e separar custo de lookup e prova.
3. **G2d-3, benchmark focal:** 512 parcelas em fixture CPU determinística e um GPU curto com edição real e documentação de hashes. Relatar SDF/step, motion_ms, step_ms mediana/p95, hit ratio e overhead de cache com mesmas entradas; não extrapolar FPS Human37. Somente depois decidir se é necessário teste 512 Native integrado em G3/G4.

## 6. Gates de aceite

- Identidade e integridade de HEAD, compilador, fixture, DLL e artefatos; regressões GCC/MSVC, quatro testes originais e ledger exato, SEM ajuste de thresholds.
- Prova positiva do cache em corredores livres, com redução real de consultas SDF no Core; em terreno Native real, hits certificados e redução mensurada onde a residência permite. Hit count sem redução de custo não é aprovação de desempenho.
- Estados físicos ON/OFF exatos em CPU determinístico; em GPU não determinística usar invariantes de volume, fluxo, revisão e ledgers e diferenciar diferenças de scheduling. Nenhuma prova pode transformar rocha/UNKNOWN em Free.
- Rejeições explícitas para variações de semieixo, endpoint, margem, edição, streaming, LOD, revisão e sobreposição parcial. Sem vazamento de memória ou trabalho não limitado.
- Se duas intervenções focais seguidas não gerarem redução útil, parar e revisar hipótese antes de ampliar o cache.
- R9-F integrada continua FAIL (47L, reentrada 5L e lag), pin/launcher inalterado, DFL5 NOT_STARTED. Nenhuma campanha Human37 longa antes da etapa integrada autorizada.

**Ponto de partida proposto:** `native/src/fluids/rpl1_motion.hpp`, `native/src/v3_world_session.cpp` (`RevisionedVoxelProbe::prove_free_sweep`), `native/src/fluids/rpl2_basins.hpp`, `scripts/g21-r9g-g2a/`. O código G2d ainda não existe; esta é uma especificação para a próxima autorização.

## G2d-1 — primeiro candidato Core publicado (2026-12-11)

Autorização do proprietário: implementar G2d-1 no Core, mantendo G2a focal concluída e os demais gates inalterados. O primeiro incremento fica isolado em `native/src/fluids/r9g_g2d_corridor_cache.hpp`, sem alterar `rpl0_core.hpp`, `rpl1_motion.hpp`, `rpl2_basins.hpp` ou `v3_world_session.cpp`. É um adaptador opt-in usado somente no teste Core; **não existe ativação Native, mudança de flag de jogo ou aprovação integrada nesta rodada**.

Implementação: ring limitado a 64 certificados Free positivos com caixa varrida integral, margem solicitada, revisão, edit_epoch, stream_epoch, ID do mundo e versão do contrato geométrico; revalidação de residência do volume completo em todo hit; invalidação por epoch e edit ROI+halo, com fallback Unknown em ausência ou dúvida. Não se pode alimentar o wrapper com callback que prova apenas elipsoide/centro: o produtor G2d tem de comprovar a caixa inteira. Medições: lookups, hits, misses, provas, evictions, invalidações, rejeições stale e custo de revalidação. Nenhuma trajetória/energia/posição armazenada.

Teste `tests/v3/test_g21_r9g_g2d_corridor_cache.cpp`: 24 pares de execução em 8 cenários×slots×3 repetições, incluindo open/floor/edit/UNKNOWN, 1/64/128/512, prova positiva por vértices em SDF analítico afim/constante, conservação de massa, igualdade exata de estados físicos Core ON/OFF, reprovações de margem/semieixo/endpoint/epoch/stream/schema/world/partial/UNKNOWN e ring limitado. Verificador independente `scripts/g21-r9g-g2d/check.py`; CI focal dedicado `.github/workflows/g21-r9g-g2d-core-focal.yml` com GCC e MSVC, não recompila restante do Core nem dispara GPU. Critérios de aceite permanecem os da §6.

**Status deste commit:** CANDIDATE / ACTIONS_PENDING; não considerar PASS até ambos jobs e artefatos inspecionados. 512 é carga CPU sintética, não a caverna real R9-F. 47L/5L e lag original continuam FAIL. G2d-2 Native exige autorização posterior.

### Fixture de corredores compartilhados — correção preventiva

O primeiro candidato distribuía 512 bocas a 4m umas das outras, distância superior à extensão de 0,9m do testemunho; um cache limitado a 32 entradas não poderia apresentar hits úteis, por desenho, antes da expulsão. A fixture focal passa a distribuir nascimentos não sobrepostos em malha de 0,85m, preservando 512 IDs e os mesmos volumes, velocidade, SDF analítico, critérios e ledger. Essa alteração testa precisamente a reutilização local da mesma região positiva por partículas vizinhas. Não modifica Motor/Native nem permite interpretar as consultas sintéticas como FPS Human37.
