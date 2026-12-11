# G21.1-R9-G1 R5 — retransmissão direta e persistência observada

**Estado:** FOCAL_PENDING / HOLD_ORCHESTRATOR_REVIEW, sem mudança de física.

## Causa dos hashes MSVC divergentes na R4

Comparei os arquivos originais das duas tentativas da Action 48772354417, ZIPs artifacts 16517032539 e 16515793927. test_rpl1_motion.obj (9.734.818 bytes) difere apenas em dois bytes nos offsets 8 e 9; test_g20_capacity_runtime.obj (22.324.280 bytes) difere em um único byte no offset 8. São campos de TimeDateStamp no cabeçalho bigobj/COFF; as versões EXE diferem apenas em timestamp PE e campo temporal duplicado de depuração (checksum permanece zero). Não há divergência nos demais bytes de objeto. Portanto a diferença de SHA-256 é metadata temporal, não mudança em instruções. Isso NÃO qualifica o cache: identidade de SDK/include transitivo e expiração/invalidadores ainda não foram verificados. Não alterar flags do gate para mascarar a diferença.

## Evidence R9-F, analisada offline sem repetir GPU

Baseline R9-F Action 48608249352, artifact 16462147664, SHA-256 ZIP e4b7dd03f7440ca10d6b9ca00a3d2bdf3f525b9d4e10261e6b049e476b3969d1. Arquivos series.jsonl (291 amostras) e r9f-trajectory.jsonl (1.562 linhas, sem truncamento) lidos diretamente. 522 IDs únicos na trajetória móvel monitorada, 438 deles em >=2 snapshots; intervalo entre primeira e última observação mediano 5,4s, p95 173,85s, máximo 440,85s. Este intervalo não é idade física exata desde birth; observação pode iniciar tarde e terminar antes da absorção. No regime final 650–883s: 112 amostras, relay positivo em 63, mediana 4L no step amostrado, parcela mediana 511. Não somar leituras como throughput global nem extrapolar a todas as parcelas. Script de reprodução: scripts/g21-r9g-r5/analyze_r9f.py, argumento ZIP histórico.

## R5: teste focal planejado

R3 mediu relay_attempts=0 pelo WorldReport em test_g21_relay embora a fixture exercite o método MotionCore::relay_at diretamente. R5 mede a fonte adequada: incremento somente após retorno efetivo RelayState::Accepted no método, com litros do candidato e contagem separada de topology remap. Garante que Unknown/Solid/Occupied/Internal/Invalid não aumentem aceites; o teste oficial original mantém seus próprios asserts de guarda e ledger. Overlay diagnosticamente aditivo e descartável, source pins do R3 mantidos, C++20 -O2 -Werror -pedantic, 3 pares alternados com comparação byte a byte do stdout/stderr fora do perfil. Exige accepted >=2 e litros >=33 conforme fixture existente, igualdade entre pares e testemunha no arquivo de perfil; não transforma WorldReport.relay_attempts=0 em rejeição física falsa.

Não prova por si só custo Voxel Tools/Native, idade desde birth ou end-to-end da caverna. G0/G1 incompletos, G2/DFL5/pin intocados.


## Resultado R5 — 2026-12-11

- Action [48775716814](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48775716814), SHA do candidato 51eb4466f319e9ebd6536443105fdb44173cbf24, job 149950946823 SUCCESS, todas as etapas necessárias SUCCESS.
- Artefato 16517979915, SHA-256 ZIP 43fda7133351ddc9bda79bc64150ae7d9581c204d996164a25e48efa7d8d5061, 1.288.516 bytes, 23 entradas, CRC PASS, hash conferido com API e log.
- Três pares alternados ON/OFF em test_g21_relay, stdout/stderr originais byte a byte idênticos nos seis processos (708 bytes stdout, stderr 0); prova direta em cada ON: 7 aceites de MotionCore::relay_at, 302L movidos, 1 remap. Arquivo direct-relay.csv contém exatamente [0,7,302,1], [1,7,302,1], [2,7,302,1]. O teste original incluiu guards UNKNOWN/Solid/Occupied/Internal e ledger. Só aceitações reais contabilizadas; não são contadores do WorldReport.rpl2 nem volume representativo do replay Human37.
- SHA256 overlay pós-instrumentação: phase profiler 5a299cade24704ad988f87acab3ffe5709e3c00406ea787aa8ca660a7190a4cc, MotionCore bb96152e8aef995bd4dfd48d33377cf3a6f79faba7af7d602007ffc3f2ce3652. Ambos descartáveis, nenhum header de runtime versionado modificado.
- Falhas resolvidas: R0 [48774029628](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48774029628) falhou no tracked-tree clean com conversão line-ending em runner, corrigido por ambiente Git core.autocrlf=false antes de checkout e no gate; R1 [48774734100](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48774734100) falhou após comparação ON/OFF já PASS por grep '^G21_RELAY_CORE_PASS' que não corresponde ao '\n' literal emitido por fixture, corrigido somente para substring literal como teste R3. R2 PASS. Não houve alteração de runtime, asserts ou critérios.
- Correção material de precisão G0: os executáveis R4 não diferiram em checksum (continuou zero); divergiram em timestamp PE e timestamp duplicado em metadata de depuração. Os objetos COFF divergiram somente no TimeDateStamp. Cache MSVC ainda não qualificado por dependência completa e TTL/invalidação.
- R9-F histograma adicional observado: dentre 438 IDs amostrados >=2 vezes, 419 com volume <=5L na primeira observação, dos quais 25 com span >=120s. Não são idades físicas reais e não cobrem relay de toda a descarga.
- Limite e próximo passo: G1 Native/trace ON/OFF curto em contexto representativo de terreno/recepção, nascimento→absorção e rejeição detalhada de contato/capacidade; G0 MSVC cache transitive includes/TTL; não repetir GPU Human37 10x antes de G2. G0/G1 IN_PROGRESS, G2/pin/DFL5 não iniciados.
