# LEDGER-0 — contratos propostos
Base congelada: a0fe9d1c484f6a6f20feb60cf8a01c1bc7f9f72d (DOM7).
Status: aprovado pelo proprietário; LEDGER-1 autorizada.

## Modelo
- Volume inteiro int64 em mL, não negativo; material e proprietário identificados explicitamente. Sem conversão implícita entre materiais.
- Proprietários distintos: estoque de domínio, trânsito, pendência de redistribuição. Reserva é restrição sobre estoque, não proprietário adicional nem massa duplicada.
- Fontes e sumidouros explícitos e auditáveis. Por material: estoque inicial + entradas externas - saídas externas = soma de todos os proprietários. Soma e operações verificadas contra overflow.
- Capacidade geométrica não é massa. Capacidade comprometida do receptor = estoque + trânsito destinado ao receptor + reservas de admissão ainda não convertidas em trânsito, sem dupla contagem. Reserva de débito não reduz massa; conversão para trânsito é atômica.
- Geometria UNKNOWN/stale bloqueia novos compromissos e débitos hidráulicos; massa existente permanece contabilizada. Excesso após edição fica com proprietário original ou pendência explícita por transação, nunca descartado. Política física de destino e trânsito em edição fica para integração.
- Transações determinísticas, validação integral antes de mutação, rejeição sem alteração de estado, identificadores estáveis, repetição de comando não reaplica efeito. Não usar floats para saldos; resíduo fracionário futuro pertence ao cálculo de vazão, não cria massa.
- Registro monothread inicialmente, sem Godot/RPL. Nenhum processamento recorrente em repouso. Persistência e concorrência são gates posteriores.

## Sequência e aceitação
1. LEDGER-1: tipos, contas por material/proprietário, fontes/sumidouros explícitos, soma verificada, testes zero/negativo/overflow/isolamento.
2. LEDGER-2: transferências atômicas, lotes, rejeição sem mutação, idempotência e testes de conservação por material em sequências determinísticas.
3. LEDGER-3: reservas, trânsito, capacidade comprometida, cancelamento e entrega sem dupla contagem, bloqueio de novos débitos por validade geométrica.
4. LEDGER-4: divisão/fusão/redistribuição contábil, excesso e pendência sem perda; não implementar descoberta física.
5. LEDGER-5: campanha C++20 GCC/MSVC estrita, testes focais, sequências pseudoaleatórias com seed fixa, limites e relatório. Zero discrepância de massa, zero saldo negativo, zero mutação em rejeição. Medir custo de transação; não afirmar orçamento global antes da integração.

Não alterar DLL, baseline seco ou DOM certificada. Não implementar SCOUT, LINKS, leis de vazão ou visualização. Limites de contas, tamanho de lote e histórico de idempotência devem ser definidos antes da implementação correspondente; sem descarte silencioso. Publicação ativa de domínios, eventos reais completos, orçamento concorrente e persistência continuam gates posteriores.

## Esclarecimento obrigatório do proprietário
O núcleo de baixo nível conhece somente fluidos genéricos e identificadores de material; água não é tipo privilegiado nem constante do runtime. Água, óleo, lava e propriedades físicas são definidos pela camada de mods. Nenhuma mistura ou conversão implícita. LEDGER-1 PASS confirmado pelo proprietário; limites iniciais 65536 contas simultâneas e 256 materiais históricos, acumuladores verificados. Próxima etapa LEDGER-2.

## LEDGER-5 — resultados informados pelo proprietário
MSVC consolidado 9/9 PASS, execução 20261219_144754_029, GCC indisponível no executor. 3D 65536 ciclos e 4C 2048 ciclos aprovados. Benchmark 5B 94000 operações PASS: média/P99/máximo em us: reserva 0.338887/0.4/119.6; despacho 1.03237/1.6/199; entrega 0.975117/1.5/148.3; redistribuição 1.20547/1.4/102.8. Sem otimização adicional agora. Limitações: dois domínios, monothread, histórico finito sem reciclagem, idempotência de entradas/saídas externas ainda não implementada, validade geométrica booleana sem tokens reais, capacidade por material sem arbitragem física multimaterial, persistência e orçamento integrado pendentes. GCC permanece gate não executado; não afirmar certificação dual. Evidências locais aguardam publicação e checkpoint.
