# G21.1-R9-G1 R6 — Native com coleta detalhada ON/OFF em terreno real

**Estado:** candidato focal, aguardando Actions; não constitui qualificação integrada R9-F.

## Objetivo e condições

Medição Native real em placa GPU interativa, cenário de margem escavada por 19 edições normais, script separado do repositório base para evitar alteração de física. Runtime fonte de R9-F `31f9c29ee7d364015e3baadf583bdc22ecad2033`, Native DLL histórica da Action 48608249352 / artifact 16459856382, SHA-256 `7822B352F17C463857FD425A6986B9B968897509A2B3C22FEE35995A399C41AD`; Godot custom `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`. Sem build novo ou replay Human37.

Fixture `scripts/g21-r9g-r6/native_trace.gd`: semente 20261119, karst natural, mundo temporário isolado por processo, 19 brushes reais sobre margem e canal, mesmo raio e ordem, curso de 10 segundos simulados após edições, escala10, camera perto de x102 z33. Duas repetições alternando OFF→ON e ON→OFF em mesmo host e binários. Cada modo consulta snapshot Native a intervalos de 0,25s simulados, ON usa snapshot detalhado + agregação de parcelas, OFF usa snapshot base; nenhum I/O por consulta de SDF, apenas JSON no fim. Contabiliza tempos da exportação de snapshot e da análise, medianas de motion/step/FPS, amostras SDF e contatos, classes, volume, headroom e rejeições exportadas, relay positivo se observado. Validação requer saída normal de processos, todos os marcadores, ledger exato em todas as amostras, >=12 brushes aceitos, emissão e partículas reais positivas, identidades e ordem de edições, horizonte similar.

**Limitações explícitas:** dinâmica GPU pode divergir em volume aos mesmos segundos mesmo com geometria/seed equivalentes; teste exige equivalência de entradas, não de estado exato. R9-F saturado a 512 slots só está evidenciado no artefato histórico e não é reexecutado aqui; primeira observação de ID não estabelece idade exata de nascimento. Um teste com relay=0 no pequeno recorte não reprova o relay positivo do R5 nem da R9-F. A falha R9-F integrada de 47L/5L internos não será relaxada. G0 MSVC cache ainda não qualificado. G2/pin/DFL5 não autorizados.

## Evidência
A preencher após execução e análise de artefato por SHA exato.

## R6 — evidência auditada da execução curta

Action 48779271979 no SHA b872abcbd74d116ccf7ad9b68558fb12cdc71734 / job 149963106011 SUCCESS. Artefato 16520680056, SHA256 ZIP f186e967f21c467e774a729a2073f26ceec2249f0bfcd4f5abb0b35bad469f0e, 19 arquivos, CRC PASS. Quatro sessões no mesmo GPU com 19 brushes normais e Native original; 39 observações por sessão, 10 s simulados de amostra pós-edições, todos ledger exato e fonte emitindo 5220–5800 L. Perfis OFF/ON se distribuem entre dois finais: no final drenado 0 parcelas, 2 owners, 5800 L, mediana motion 2.8385ms OFF e 2.6419ms ON; ainda móvel 47 parcelas, 1 owner, 5220 L, mediana motion 6.0097ms OFF e 5.7167ms ON. Pico 38–49 parcelas, FPS 60 mediana. As diferenças são bifurcações reais dos passos de streaming/tempo, não um efeito demonstrado da instrumentação. A resolução do replay R9-F 512 continua fora deste escopo.

Telemetria detalhada ON: 81/111 IDs vistos, não nascimento nativo; último snapshot com água móvel 47 ACTIVE, faixas de volume 7 de 1-5 L, 9 de 6-20 L, 31 acima 20 L. Motivos acumulados g20_intake_contact_rejected=51 no ramo móvel e 383 no drenado; r14_retained_capacity_saturated_ticks=20/71. Não são rejeições únicas por parcela. Relay positivo em 6–9 amostras por cenário. Mediana amostrada de queries SDF-step 7417 no ramo móvel, 3371 no drenado. O teste possui 60 FPS, não representa saturação profunda da R9-F. A preparação R6 R0 48778971922 falhou exclusivamente ao consultar LASTEXITCODE antigo depois de bootstrap efetivamente bem-sucedido; R1 PASS.

## R6b — diferencial Native no mesmo tick

Adição diagnostica PAIR: mesmo processo e instante simulado executam rpl2_snapshot(false) e rpl2_snapshot(true), alternando ordem ON/OFF, sem yield, medindo microsegundos. Exigir estados idênticos em revisão, tempo simulado, massa, source, owner count, parcel count e ledger; sem alteração Native. Limita conclusão à sobrecarga de exportação/snapshot detalhado, não overhead completo da série R9-F nem idade real desde emissão. Um cenário físico reutiliza mesmo runtime/engine/DLL, sem campanha longa. Relatório de R6b pendente.
