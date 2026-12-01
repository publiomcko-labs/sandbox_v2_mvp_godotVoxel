# DFL4-R T4 — execução funcional R5, provas e limite de cobertura

Data: 2026-12-01. Branch exclusiva `v3/fluid-layer`. **T4.a: PASS_GPU_REAL** (occupancy, split/rejoin, integral cut). **T4.b: CORE_PASS / GPU_PARTIAL_SDF_PENDING**; não declarar que toda T4/R5 passou em GPU. DFL4 continua `IN_PROGRESS`, sem iniciar T5/DFL5/main.

## Evidência e identidade

- Baseline funcional do solver: `94de4c86e1278c2b9ebd8bb2955c398801ebdcea`, Core anterior `46639226936` PASS.
- Nova instrumentação apenas de leitura (opção `DFL4R_R5_TRACE`): `67afe13242d7ef242b3da7f5eb48ba6a9d0647ce`, `dfl3_snapshot` publica os centros das `route.domain_slices` abaixo do head e a revisão, sem atribuir litros novos.
- Native PASS: [46659028471](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46659028471), `native-headless` job `142683205961` e GPU single-world PASS. Artefato Native `15495140279`, DLL 1537024 bytes, SHA-256 **`0EA1B5764A7758C0E5D468D15FD96B3FDEE9724F93B3E6DD56AAE46EBB0358E2`** calculado dos bytes ZIP; editor Godot `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`.
- Core GCC PASS no job `142685868570` do Action [46659780649](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46659780649). Core amplo MSVC cancelado por timeout de cinco minutos após os testes R5 terem passado; **não tratar run amplo como verde**. MSVC focal PASS [46660909530](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46660909530), job `142689861814`, inclui FIFO full/partial e rollback, split/rejoin, dois spills, UNKNOWN.
- GPU R5-T4 [46661765572](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46661765572), job `142692948711` PASS, commit `3e9328b9ace33acd05ed13e92415b736f13ba600`; artefato [15494252751](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46661765572/artifacts/15494252751), metadata.json e dois PNG inspecionados. O campo `source_commit=94de4c86` dentro da evidência original era literal histórico herdado do harness, não o pin do binário; proveniência externa pelo preflight/hash confirma `67afe132`. Corrigido o campo de metadata para campanhas futuras sem refazer a prova nem disparar outra campanha.

## Causa e correção do R5 anterior

No T3 a capacidade havia aumentado para 83476L, mas os 6731L em B estavam abaixo do patamar de conectividade molhada do braço lateral. O antigo harness construía o muro apenas após incremento de C(h), confundindo ar disponível com água já possuída. **Não havia comprovação de que a ilha lateral pertencia ao old-wet do mesmo owner**; por isso o FAIL anterior não provou algoritmo quebrado.

O novo ensaio usa o mesmo SDF VoxelTools e os mesmos 19 brushes de B + 7 de ampliação lateral. Não mexeu nas posições da barreira. Antes de construir, exige que o próprio `route.domain_slices` certifique água abaixo do head em ambos os lados e BFS de seis vizinhos com midpoint SDF `>0.16` na revisão corrente:
- terreno/domínio rev26, sem UNKNOWN; 51 células old-wet, 33 à esquerda e 6 à direita, uma componente conectada (46 células alcançadas), 15 sondagens de arestas e 0 UNKNOWN;
- B 13362L, head −3.344517m, capacidade 83476L antes da barreira (após expansão 52209→83476L), ownership único;
- primeira construção **original** `(x101,y−3,z30.7)` aceita na revisão 27, separou fisicamente enquanto ambos os lados já possuíam água. Nenhuma das outras duas construções foi necessária ou reposicionada; o teste interrompe o muro no primeiro split real, sem fabricar novos owners;
- parent 11670L, capacidade 11729L observada na revisão 27; um child detached `1745L`, ledger exato. A flag `capacity_dirty` do parent estava true imediatamente após esse edit e é normal trabalho de recertificação; o filho e a transferência já foram publicados atomicamente; não confundir status momentâneo de recertificação com perda de massa. Capacidade numérica do child não foi exportada no artefato, embora o teste exija volume real positivo e o Core exija curva de capacidade válida.

## Rejoin e link molhado

- Remoção normal do único sólido original e duas escavações de alargamento da fenda SDF não-inversível, aceitas rev28,29,30. `detached_basins=0` após reconexão; B final antes do link edit `14935L/83300L`, domínio rev30; ledger exato.
- Construção real sobre link ocupado, rev31: `SEALED_WITH_CONSERVATION`, **4349L em trânsito antes, 0 depois**, `sealed_by_terrain=true`, ledger final exato. Preflight protegido exige caminho/owners/refúgios finitos SDF; não é substituição por rejeição universal. O artefato não lista separadamente os litros acolhidos por cada refúgio, portanto não inventar essa repartição.
- Os dois PNG de split/rejoin foram abertos e inspecionados; mostram superfícies azuis angulares e muita oclusão pelo terreno, não comprovam correção visual da malha. Deixar R6/T6 pendente, embora o gate físico/contábil em GPU passe.

## Cobertura R5 complementar (Core, não confundir com GPU)

- GCC e MSVC focal: `DFL4R_FIFO_FULL_CUT_ATOMIC_AND_REOPEN_PASS`, 2394L, `DFL4R_FIFO_PARTIAL_SDF_REFUGE_ATOMIC_PASS` 400L realocado para dono finito adjacente, recusa atomicamente `NO_REFUGE`; `DFL4R_FIFO_CLOSED_SOURCE_DRAINS_PASS`.
- GCC: `DFL4_A_TWO_SHORES_PASS outlets=2 admitted=6807` (duas saídas do mesmo lago); GCC/MSVC: `DFL4R_MULTI_SPILL_DISJOINT_B_C_PASS` dois spills simultâneos, overlap 0, C 1014L.
- Core `DFL4R_REAL_B_WET_ADD_CONSERVATIVE_PASS` de construção em receptor molhado, e GPU B lateral 52209→83476L de capacidade antes do split.
- GCC/MSVC: `DFL4R_UNKNOWN_NO_EDIT_RESUME_PASS` mesmo revision sem novo edit; split/merge C++ `DFL4R_SDF_SPLIT_CONSERVATIVE_PASS` child 16945L + `DFL4R_SDF_REJOIN_SAME_OWNER_PASS`.
- **Limite de prova**: o remapeamento parcial de FIFO com refúgio é positivo no Core e a proteção SDF pré-edição é exercida pelo full cut em GPU, mas o cenário de **partial cut com refúgio SDF positivo no mesmo E2E GPU** não foi executado. Não afirmar que todos os subcasos têm equivalência de GPU.

## Continuidade restrita à T4

`T4.a=PASS_GPU_REAL`. `T4.b=PARTIAL_CORE_PASS_GPU_PHYSICAL_PARTIAL_PENDING`; `T4=IN_PROGRESS` até um caso real de corte parcial certificado em GPU, sem deslocar a barreira e sem testar por tentativa e erro. Próxima ação, somente numa interação autorizada: usar o footprint SDF e segmento FIFO existente para selecionar geometria parcial fisicamente conhecida, provar deslocamento do FIFO para owner com capacidade e manter o ledger; a recusa correta por UNKNOWN/sem refúgio permanece negativa. Não repetir R5 split/rejoin já aprovado sem mudança de fonte. Preservar T1 PASS, T2 SKIP, T3 diagnóstico. Não iniciar T5, DFL5, main nem declarar aceitação humana.
