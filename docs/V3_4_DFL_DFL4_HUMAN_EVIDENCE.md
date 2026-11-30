# DFL4 — evidência humana de reprovação, 2026-11-30

Fonte: relato e duas capturas do proprietário na conversa de avaliação; ZIP `dfl4-human-20261130-214203-956.zip`, SHA-256 `42c8fdbe4303f3892bb5488405ba0e03cae73449b70970c6d53de95e9b29cb09`, F9 `dfl4-hydraulic-2026-11-30 21-44-22.json` (schema ed_dfl4_diagnostics_1). Extrato conferido diretamente pelo avaliador. ZIP original permanece fora do Git; não publicar DLL, SQLite, arquivos da máquina ou caminhos locais. Runtime confirmado em metadata.json: d1403e73d1b60ff362ab5aed4f3327f8bf6be0c3, native run 46498744199, DLL 6CD48BC959DC65BD090A62FBDEC2C50AFC384529C0EED9D78F5276D699802759, Godot 4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3. Seed 20261119, revisão 32.

## Relato e imagens

1. Cavidade que deveria ser anexo ao lago: água avançou, porém com cor distinta parecendo link.
2. Remoção ampla de parede: faixa azul muito longa, aparentemente suspensa/fora do terreno, depois estagnação.
3. Abertura com desnível: água desceu parcialmente e não continuou a vazar apesar de desnível observado.

Imagem aérea mostra três aberturas e linha estreita azul que cruza longo trecho de terreno; imagem lateral mostra água angular na abertura e linha projetada no ar. A observação humana reprova a funcionalidade, não apenas estética. Não há histórico de posições dos 32 comandos no F9 (edits_last_128 vazio); não atribuir inequivocamente cada ID à ordem das três escavações nem fingir replay exato. Hashes internos F9 vazios; metadata externa confirma runtime.

## Estado final verificado

Lago head 4.98601976097708m, V=26298660L. 3 saídas; admitido 84686L, entregue 33848L, trânsito 50838L, ledger_exact=true. Último tick admitiu/entregou 0L; pending_openings=0; spill_last_state=no_local_geometric_pair, spill_last_probes=0, revisão 32.

| Route | Admitido / entregue / trânsito L | Capacidade / head / spill m | Estado |
|---|---|---|---|
| 0 | 33014 / 0 / 33014 | sem receptor | bounded_path_limit, certified=false, flow=0; 62 pontos, 61 segmentos, 47.25m todos y=4.5; de (85.5,4.5,44.25) a (129,4.5,48) |
| 6 | 22169 / 11684 / 10485 | 11684L / 4.75 / 4.92 | certified_geometric_receiver, cheio, flow=0, 16 segmentos 15m; revisão de domínio 24 |
| 34 | 29503 / 22164 / 7339 | 22164L / 4.25 / 4.92 | certified_geometric_receiver, cheio, flow_lps=2660 reportado mas último tick global 0 admitido/entregue; 12 segmentos 10.5m, queda de y=4.5 a 0.75; revisão de domínio 32 |

Portal sill=2.5m nos três. As duas bacias certificadas atingiram Cmax antes de seus spill heads registrados. O head nominal de uma bacia e o cap computacional não demonstram a menor soleira física real. F9 edit_to_first_transfer_ms=33.267 e render edit_to_first_surface_ms=68.787 são valores agregados do estado, não prova de latência de cada escavação. Shutdown volátil esperado; não é causa dos sintomas.

## Causa no runtime anterior

Leitura direta em d1403e73:
- native/src/fluids/dfl3_flow.hpp create_route (1132+): endpoint fixed-head provisório na ponta, débito antes de receptor real; seção inicial/apendida 0.70m².
- discover_one (2165+): cap 62 pontos, grade 0.75m; procura ar abaixo de recipe.head, privilegia deslocamento/radial/edição e queda, sem exigir apoio horizontal; permite subida e termina por bounded_path_limit. A linha de 47.25m é compatível com esse mecanismo; não inferir suporte SDF em cada ponto pelo snapshot sozinho.
- certify_local_receiver (1868+): raio procedural+0.8m, condições relacionadas a recipe.head, survey_local_domain com upper=recipe.head-0.08, raio 11 células, spacing 0.5/0.75. Capacidade e soleira podem divergir como observado.
- dfl4_domain.hpp: levantamento por fatias e abertura no limite de busca, sem levantamento progressivo persistente suficiente.
- discover_local_spills (627+): somente pares de receptores existentes (1.5–16m, perto da última edição, diferença head>=0.18), disparo por spill_dirty após edição (step 589); não cria C autônomo por atingimento de soleira. Seção de spill fixa 0.12m².
- transport_core.hpp (889+): cálculo por C_d*A*sqrt(2g*delta_h), volume e FIFO conservativos. A contabilidade é válida nos testes mas não prova que a geometria do fluxo seja física.
- godot/scripts/dfl_dynamic_layer.gd (23+): material azul unshaded distinto e ribbon derivada de visual_points/wet_spans. A cor distinta e linha longa são coerentes com essa representação.

Conclusão: FAIL humano exige revisão estrutural da descoberta, classificação, criação de bacias, spill e renderização. Os Actions PASS anteriores são históricos, não autorização de DFL5. Ver especificação DFL4-R.
