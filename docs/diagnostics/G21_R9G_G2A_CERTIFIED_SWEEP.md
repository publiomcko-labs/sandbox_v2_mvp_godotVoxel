# G21.1-R9-G2a — primeira frente: sweep rápido apenas com prova positiva do envelope

**Estado:** CANDIDATE / AWAITING_FOCAL_ACTION. Branch exclusiva `exp/v3-reservoir-parcels`. Baseline documental 2815e812fa185ed46bc884ddfcfeecb2dd7b2992. Runtime histórico 31f9c29ee7d364015e3baadf583bdc22ecad2033; G1 fechada com limitações, G0 dispensada pelo proprietário. Nesta interação autoriza-se somente G2a, não G2d ou outras subfrentes.

## Causalidade e implementação

G1 atribuiu ao Motion 75.053ms de 87.030ms step na carga mediana 511 parcelas, com SDF 287.770,5 consultas amostradas e 462 contatos bloqueados no fim de F9. G2a primeiro incremento: método opcional `MotionCore::FreeSweepCertificate` recebe a parcela completa, segmento varrido, mesma margem do solver e revisão. **Free somente se autoridade prova** volume preenchido pelo elipsoide em todos os centros entre os endpoints, inclusive bounds/erros de interpolação e cobertura residente de todos os chunks/tile relevantes. A validade de uma amostra no centro, a interpolação assumida 1-Lipschitz, ou uma chave apenas por revisão **não são** certificados suficientes.

A rotina não permite atalho com suporte, forma de canal locked, deslocamento curto, callback ausente ou resultado Solid/Unknown. Respeita budget 256, 50ms, cálculos energéticos, estados de colisão, atualização de forma, retenção, pressão/owner e nascimentos que ocorrem depois do movimento. Fallback executa o loop original exatamente. Parcela aprovada traduz ao mesmo endpoint sem deformar e soma os substeps físicos devidos; já se conhece por certificado que nenhuma posição intermediária poderia detectar SDF Solid ou UNKNOWN.

O adaptador Voxel Tools vigente **não implementa ainda** um envelope positivo de cobertura/gradiente com invalidação de tiles. Logo em execução real G2a está desabilitado por falta de callback, mantendo custo e física originais. O foco autorizado nesta rodada é **a primeira implementação de núcleo e contrato**, e prova de eficiência CPU em geometrias analíticas. Não alegar ganho integrado antes de prova de residência real.

## Focal e critérios de aprovação

Script `scripts/g21-r9g-g2a/differential.cpp` reutiliza Core e MotionCore reais e a fixture `scripts/g21-r9g/motion_profile.cpp`, em 7 classes de cenário, 1/64/128/512 conforme cada classe, 3 repetições e alternância ON/OFF. SDF analítico é fonte geométrica primária. Em free_fall constante e wide_cave com clearance de raio esférico conservador, a função é prova positiva; na transição unknown_edit invalida por epoch/revisão; em contact, slope, tunnel, thin_wall, não há prova para o atalho. Nada é declarado sobre a residência do streamer real. Comparar trajetória/estados de todas as parcelas, energia, ledger, origem, colisões, pressão e contadores físicos sem diferenças; contadores diagnósticos SDF são, por design, distintos. Verificar redução de misses nos casos positivos e nenhum bypass em solo/túnel/parede/UNKNOWN.

Gates independentes originais: `tests/v3/test_rpl1_motion.cpp`, `test_rpl3_r14_channel_motion.cpp`, `test_g21_relay.cpp`, `test_rpl2_basins.cpp`. Todos `-O2 -Wall -Wextra -Werror -pedantic`, sem alterar testes, orçamento e critérios. CI `.github/workflows/g21-r9g-g2a-certified-sweep.yml` com SHA exato, checkout limpo, artefatos CSV/JSON/sha256 e regressões. Nenhum build Native Windows ou execução Human37 prolongada nesta rodada.

## Resultado e próximos gates

A preencher somente após Actions e verificação de artefatos; candidato `IN_PROGRESS`. O G2a integrado **não está qualificado** enquanto Voxel Tools não fornecer a prova conservadora de cobertura e versão de residência; não começar G2d ou outras frentes sem novo aceite. R9-F física segue FAIL e segue sendo gate de aceitação posterior. Não relaxar critérios nem promover pin/DFL5.
