# RF2.2-C — contato, armazenamento e admissão

## Resultado e alcance

Resultado local: `RF22C_FOCALS_CORE_AND_NATIVE_MODULAR_PASS / INTEGRATED_NOT_RUN`. O patch corrige o falso negativo de contato observado na banda parcial de `C(h)` e cobre a admissão parcial e a conservação em focais Core. A confirmação integrada B→C — evento natural, fila, retenção, formação/absorção e armazenamento no runtime hidráulico — continua `NOT_RUN`, conforme transferência para os testes finais. A validação Native abaixo exercita exclusivamente o produtor real com terreno Voxel Tools, fora da simulação hidráulica.

## Causa reproduzida

O caso preservado no diagnóstico B/C usa receptor com capacidade de 36 L, armazenamento de 1 L, fundo em `0.55168106199802336 m` e nível `0.56834772866469008 m`. A curva física interpolada dá `C(h)=1 L`. A primeira footprint certificada por litro inteiro está em `0.75168106199802343 m`, diferença `0.18333333333333335 m` acima do nível atual. O produtor regular só visita seções até `head + 0.15 m`; portanto excluía essa seção antes de consultar o SDF e retornava `Footprint` com zero probes.

Isso é um falso negativo geométrico do produtor: o nível não está vazio, a capacidade não está cheia e a consulta não demonstrou obstrução. Não classifica como recusa física legítima. O handoff B/C já registra construção/absorção de 1 L no mesmo `C(h)`, head e bacia, fornecendo evidência independente de que o estado parcial é representável. A prova Native reproduz a mesma distinção com SDF real.

Os cinco IDs históricos com contato aceito e `available=0` foram reutilizados conforme [diagnóstico causal G21](../G21_RF_FIX2_2_CAUSAL_DIAGNOSTIC.md): `10753`, `13242`, `14711`, `15108` (owner 148) e `13974` (owner 151). O recibo mostra saturação operacional nas tentativas observadas; owner 148 estar 2 L abaixo do limite apenas no snapshot final não contradiz limites anteriores. Os demais IDs daquele conjunto não são tratados como falsos negativos de admissão sem receptor elegível.

## Contrato preservado

- **Contato:** requer parcela dentro da distância existente, seção conectada certificada e caminhos conhecidos sem sólido. A nova prova usa a interface `head ± g20_cut_margin`; não trata footprint seca acima da água como contato.
- **Capacidade e nível:** head deriva da curva `C(h)` existente; fundo/nível vazio, capacidade cheia e headroom parcial seguem as mesmas regras. Nenhuma capacidade ou nível foi alterado.
- **Conectividade e geometria:** exige índice conectado já certificado e prova de SDF para parcela→água, água→testemunha, testemunha→seção certificada e fechamento da interface. UNKNOWN/rocha continuam recusas.
- **Origem e retorno:** nascimento continua debitando a origem transacionalmente; retorno existente e não confirmado retêm exatamente os 2 L da parcela. A bateria `RF_FIX0` embutida passou GCC/MSVC; não houve alteração dessas regras.
- **Admissão e conservação:** limite de admissão continua derivado do sill pendente e da capacidade física. Focal cria parcela de 2 L, admite somente 1 L de headroom, deixa 1 L na parcela, eleva receptor de 1→2 L e mantém ledger exato antes/depois.
- **Margens:** `0.5 m`, `0.15 m`, `g20_cut_margin` e amostragem de caminho permanecem inalterados. O fallback considera apenas seções já conectadas acima do filtro regular e prova a interface hidráulica real.

## Validação funcional Core

`test_g20_contact.cpp`, `test_rpl2_basins.cpp` e `test_g20_capacity_runtime.cpp` compilaram e passaram em GCC e MSVC, isoladamente. O focal novo cobre contato parcial positivo; nível vazio (`Footprint`); interface sólida (`Solid`); interface desconhecida (`Unknown`); admissão parcial; cheia sem headroom; origem/retorno e ledger. Regressões afetadas de basins e capacity runtime também passaram. GCC focal final foi recompilado contra a fonte final.

Os executáveis foram usados localmente e não são incluídos; hashes e logs por caso estão nos recibos. Não houve Actions, campanha ampla nem benchmark.

## Native Voxel Tools real (modular)

Foi autorizada e executada uma compilação incremental diagnóstica R1: grafo de 1 TU first-party e 1 link; efetivo de 1 compilação + 1 link, zero TUs de dependência/bindings. Usou clone protegido do slot R1 autenticado e foi restaurado ao final. Fingerprint estável `f6128ec0f0dfe331a9264b05b99ea5b6384e04e8ba5a84e5fd09da61a539aac7`; receipt do cache antes/depois SHA256 `10e8d038766081ae4953b842fa340bb7d892b09c7abcf7e214818edc8742b594`; cache validada novamente. DLL de produção preservada SHA256 `804ae253da9efb7084b3df49502d7394e046069969385bb79a460a4b3001cfaa`. Engine 4.7.2 SHA256 `4aa32de020ef9aea9fd9bf5a3a22fa72bb55db3dac6bd1cf8ac45b775d7749c3`.

Harness escreveu 560 voxels numa bacia controlada 3×3 m, em LOD0 real. Preflight de cinco posições conhecidas antes da decisão (mínimo SDF `+0.00694296 m`). Head `6.011 m`, `C(h)=99 L`, primeiro slice `6.2 m`, 18.9 cm acima e fora de `head+0.15 m`. O produtor aceitou a parcela de 1 L após 20 consultas SDF reais. Controles determinísticos: vazio→`Footprint`; abaixo do leito→`Solid`; revisão obsoleta→`Unknown`. Tick e revisão permaneceram em zero, `rpl2_step=0`, sem inserção de corpo ou chamada ao consumidor. É uma validação modular do produtor; não prova admissão integrada.

Parser Godot passou com a DLL diagnóstica. O primeiro lançamento Native foi recusado pelo estado de sessão `session_pending` preexistente no root padrão; a recusa ocorreu antes de qualquer tick. A recuperação usou roots novos dentro do pacote de evidência, sem tocar no mundo anterior. Um aviso Voxel Tools de cascata de bloco LOD1 ausente foi preservado no stderr; o resultado Native aplica-se ao LOD0 residente.

## Gates e limites

| Gate | Resultado |
|---|---|
| Causa de falso negativo de contato | PASS |
| Contato SDF modular, Core e Native | PASS |
| Negativos vazio, sólido, desconhecido e stale revision | PASS |
| Capacidade parcial/cheia e conservação Core | PASS |
| Origem/retorno anterior sem regressão | PASS |
| Desconexão/edição/UNKNOWN em focais afetados | PASS/reused nos recibos GCC/MSVC anteriores |
| Produtor Native com certificado local mas sem leito | REUSED: `Certified`; comprova que certificado local não é storage |
| Recusa integrada por ausência de leito | NOT_RUN |
| Regressões Core afetadas GCC/MSVC | PASS |
| R1 incremental + parser + Voxel Tools modular | PASS |
| Cadeia integrada produtor→fila→consumidor→storage | NOT_RUN |
| Validação independente | PENDENTE |

Não foram repetidos testes integrados B, 59+8 anteriores, Actions, build frio, benchmark ou etapas D/E/RF3. Rejeição do consumidor integrado sem leito continua `NOT_RUN`; a prova Native B que aceita um certificado local sem leito não é evidência de storage e não foi repetida. Sugestão mínima ao validador: revisar o diff localizado, conferir recibos/hashes e executar a validação integrada final já transferida, incluindo recusa de bacia cheia/sem leito e ledger.
