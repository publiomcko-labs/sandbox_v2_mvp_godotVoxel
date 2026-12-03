# G20.2 — checkpoint de execução
objective: busca vertical adaptativa e capacidade sob demanda
branch: exp/v3-reservoir-parcels
baseline_approved: e9190c16f53031fb3b377c8da4cfa84d4645df78 (G20.1 focal)
candidate: commit que contém este registro
status: IN_PROGRESS
implemented: política de cotas inteiras, passos 10/20/40/80/100cm, bissecção descendente e ascendente, suspensão sem estreitar bracket por UNKNOWN/fronteira/CPU; ainda isolada do runtime.
verified: baseline remoto confirmado, G20.1 preservada. Checkout Windows do proprietário não acessível diretamente; container sem checkout e DNS GitHub indisponível. Escrita remota por fast-forward com lease, sem tocar working tree do proprietário.
pending_runs: workflow focal GCC/MSVC disparado pelo commit.
last_failure: dívida histórica cold/edit/topology/coalesce e GPU NO_EFFECTIVE_B_OUTFLOW, não reclassificada.
next_action: integrar política com prova geométrica revisionada e C(h) incremental, demanda de capacidade, diagnóstico F9/F10.
remaining_gates: todos os gates geométricos, integração, estabilidade/recertificação, comparação G19 e GPU real.
human_dependency: NONE comprovada.
launcher: pin histórico intacto; G20.2 não aprovado.

## Checkpoint geometria isolada
Vertical policy 47119045739 GCC/MSVC PASS. Implementada prova 3D adaptativa com resolução XZ 0,375m e bandas Y independentes, cursor de aresta, reutilização de prefixo fechado, prova de escape com subida de leito e queda exterior, integração amostrada conservativa, teste de depressão rasa/alta/UNKNOWN/caverna. Ainda não conectada ao runtime; aguarda focal GCC/MSVC. Próxima ação: corrigir focal e integrar à criação, demanda, recertificação, emissão e F9/F10. Precisão de terreno não equivale ao bracket numérico.

## Geometria focal comprovada; integração em andamento
Action 47120365028 GCC/MSVC PASS: shallow 6:7, 103L, 11.483 queries; ascending 135:136, 5 expansões, 67.127 queries e 136.837 hits; UNKNOWN/caverna PASS. Introduzida ponte G20RuntimeCertificate, leito conectado de baixa cota, seed histórico validado e extensão interior de carga para soleira (ainda não integrada ao owner e não validada). Próxima ação: conectar ReserviorSystem e testes de demanda/overflow, corrigir e compilar.

## Runtime candidato
G20.2 ligada à seleção temporal, criação de owner pelo primeiro prefixo, expansão somente saturada, mouth certificado por seção e carga, índice Y independente, recertificação até cota absoluta anterior e dormência. Ainda não aprovada: testes antigos que exigem expansão especulativa/soleira com 1L são semanticamente incompatíveis com demanda e serão requalificados com entrada real, sem reduzir gates físicos. F9/F10 e GPU focal ainda pendentes. Corrigido C4456 MSVC da geometria (47121430762).

## Diagnóstico, regressões e adaptação de fixture
Runtime a9bd7c77: cold 47122300028 PASS (300 ticks, 0 SDF/0 surveys, 1L); edit 47122300329 PASS (2732→14061→6029L, 1L conservado). Topologia 47122299933 FAIL linha68 (fixture antiga transfere lote acima da nova capacidade inicial por demanda); G20.3 permanece pendente. Coalesce 47122300077 FAIL histórico linha105, fora do escopo. Neste checkpoint F9 contém cortes/bracket/capacidade/custo por pesquisa, F10 mostra janela de investigação explicitamente não física, clip visual raso; corrigido move do certificado remap. Fixtures de expansão/soleira com 1L agora mantêm verificação do primeiro 1L e geram demanda por nascimentos RPL0 reais e ledger exato em vez de exigir pesquisa especulativa. Teste de absorção runtime independente e GPU ainda necessários.

## Teste de demanda física e comparação
Runtime 79f260be: GCC integrador PASS (47123012441), cold 47123012193 e edit 47123012434 PASS; MSVC e Native ainda em execução na consulta. Novo workflow separado testa absorção normal e overflow de depressão rasa, sem driver de saturação, compara G19 imutável e G20.2 no mesmo GCC/host com SDF e sequência idênticos. Reutilizar DLL produzida pelo Action 47123012441 se Native PASS; não recompilar por mudanças somente de testes. G20.2 ainda IN_PROGRESS.

## Core demand gate PASS
Action 47123652890 GCC 144314036528 e MSVC 144314035761 PASS: cap inicial 88L, final 826L, 2 expansões, 585L recebidos, 26L emitidos, parcela além do rim, ledger exato, SPILL_CERTIFIED, bracket 6:7. Benchmark mesmo host GCC/fixture/640 ticks: G19 forma/absorve em 1,05s, 3141 sondas até formação, 2032 durante survey, 1,73992ms CPU até formação, 1,53314ms absorvedor; G20.2 5,45s (gatilho temporal preservado), 14393/10915 sondas, 3,10938ms/2,6236ms. Tempo desde primeira pesquisa até formação 0 vs 0,30s. Total 39863 vs 47996 SDF, 23,73 vs 5,33609ms CPU, ambos 101L absorvidos, uma bacia, zero móvel. Uma execução host GCC, não benchmark GPU nem garantia de desempenho geral. Native 47123012441 em build, Core GCC/MSVC PASS. Fixture GPU focal por edits normais com rim menor criada; próxima ação usar DLL verificada do Native e executar fixture sem rebuild redundante.

## Checkpoint regressões de demanda
GPU focal 47124454477 depende do Native 47123012441, com comparação de árvore de runtime e pin de DLL/engine; sem recompilar por teste. Acrescentado gate geométrico canal 45cm fora do centro e UNKNOWN após prefixo fechado; fixture topologia mantém o alvo de 10kL por owner e todos asserts de merge/split, passa a alimentar capacidade real sob demanda (corrige incompatibilidade de fixture da linha68 sem alterar algoritmo de merge). Aguardar resultados.
