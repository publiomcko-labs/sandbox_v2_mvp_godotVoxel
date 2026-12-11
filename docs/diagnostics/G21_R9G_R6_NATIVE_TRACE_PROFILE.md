# G21.1-R9-G1 R6 — Native com coleta detalhada ON/OFF em terreno real

**Estado:** candidato focal, aguardando Actions; não constitui qualificação integrada R9-F.

## Objetivo e condições

Medição Native real em placa GPU interativa, cenário de margem escavada por 19 edições normais, script separado do repositório base para evitar alteração de física. Runtime fonte de R9-F `31f9c29ee7d364015e3baadf583bdc22ecad2033`, Native DLL histórica da Action 48608249352 / artifact 16459856382, SHA-256 `7822B352F17C463857FD425A6986B9B968897509A2B3C22FEE35995A399C41AD`; Godot custom `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`. Sem build novo ou replay Human37.

Fixture `scripts/g21-r9g-r6/native_trace.gd`: semente 20261119, karst natural, mundo temporário isolado por processo, 19 brushes reais sobre margem e canal, mesmo raio e ordem, curso de 10 segundos simulados após edições, escala10, camera perto de x102 z33. Duas repetições alternando OFF→ON e ON→OFF em mesmo host e binários. Cada modo consulta snapshot Native a intervalos de 0,25s simulados, ON usa snapshot detalhado + agregação de parcelas, OFF usa snapshot base; nenhum I/O por consulta de SDF, apenas JSON no fim. Contabiliza tempos da exportação de snapshot e da análise, medianas de motion/step/FPS, amostras SDF e contatos, classes, volume, headroom e rejeições exportadas, relay positivo se observado. Validação requer saída normal de processos, todos os marcadores, ledger exato em todas as amostras, >=12 brushes aceitos, emissão e partículas reais positivas, identidades e ordem de edições, horizonte similar.

**Limitações explícitas:** dinâmica GPU pode divergir em volume aos mesmos segundos mesmo com geometria/seed equivalentes; teste exige equivalência de entradas, não de estado exato. R9-F saturado a 512 slots só está evidenciado no artefato histórico e não é reexecutado aqui; primeira observação de ID não estabelece idade exata de nascimento. Um teste com relay=0 no pequeno recorte não reprova o relay positivo do R5 nem da R9-F. A falha R9-F integrada de 47L/5L internos não será relaxada. G0 MSVC cache ainda não qualificado. G2/pin/DFL5 não autorizados.

## Evidência
A preencher após execução e análise de artefato por SHA exato.
