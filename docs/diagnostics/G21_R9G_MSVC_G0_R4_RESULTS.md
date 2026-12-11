# G21.1-R9-G0/G1 — MSVC SDK e capacidade, R4 (2026-12-11)

**Estado:** PASS focal nos testes executados; G0/G1 ainda IN_PROGRESS; cache MSVC não qualificado.

## Identidade e proveniência

- Branch: exp/v3-reservoir-parcels.
- Candidato: 1953e704e7758c9e5df9c6dfa705e8ed5db6ad2f.
- Action: https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48772354417
- Attempt 1 job 149939446259, SUCCESS, artifact 16517032539, SHA-256 ZIP 4b05e6e43bf0b2a8c8d28f15871574b76d3e76cd949322240fc63d8a750244d3.
- Attempt 2 job 149940799102, SUCCESS, artifact 16515793927, SHA-256 ZIP 5e8a5f7bf4a5542b99ffe9f5752439fdaf9749e6ded28e6bc928cb6a7a1eeff0.
- ZIPs baixados e verificados por hash e inspeção de arquivos. MSVC 14.44.35207; Windows SDK 10.0.26100.0; chave de fonte/CL/link/ambiente/flags 1CA47F618A7D1B243BCE7762225E877E06C4A386CED1A7AFF0B38650528CC2A6 nas duas tentativas.
- Primeiro run R4 48772181522 falhou por alias PowerShell (Measure-Object); corrigido por renomeação da função sem tocar runtime.

## Medições

| Etapa | Attempt 1 ms | Attempt 2 ms |
| --- | ---: | ---: |
| RPL1 compile | 16287.15 | 16079.68 |
| RPL1 link | 197.07 | 190.24 |
| RPL1 run | 275.32 | 248.65 |
| G20 capacity compile | 49609.74 | 49629.90 |
| G20 capacity link | 305.66 | 292.16 |
| G20 capacity run | 210.15 | 209.52 |

Os dois testes oficiais passaram com compilação fresca (/O2 /W4 /WX); capacity 88L→826L (2 extensões), received=589L, emitted=21L, departed=1, ledger exato.

## Cache — conclusão restrita

Tentativa 1: NO_PRIOR_OBJECT. Tentativa 2: VERIFIED_POTENTIAL_HIT de objeto anterior idêntico e idade ~0d. O objeto recompilado **não** foi bit-idêntico sob a mesma chave de identidade:

- RPL1: F8AAE39279BE685008E6A76ECB7489AEA0FE6441A16FE7AEB524D2D2D081F855 → 3C1C1365C5E2D2B2D2FB310095189063CBD2AA71AB1835EF1632F8BB64321D1C
- G20 capacity: BAE9736B1DAA9804E3976456C85924F72079B6BC8DE35707564770732C1914D4 → 41783AF120BE877B4664CF918C7C736A2393604890F68271861A56FC817AB980

Não concluir que o resultado de execução diferiu; ambos os testes passaram. Determinismo binário, fechamento transitivo completo dos headers MSVC/SDK, política de expiração e reuso seguro não foram provados. Nenhum objeto de cache foi empregado em teste oficial. Não registrar ganho de tempo MSVC. R9-F físico permanece FAIL original.

## Próximo passo permitido

G0: investigar diferenças de bytes entre MSVC objetos, eventual modo reprodutível diagnóstico sem alterar flags do gate, fechamento transitivo de dependências e expiração real. G1: perfil Native/trace ON/OFF curto em condições comparáveis, idade em trânsito por nascimento/hops, headroom e rejeição de contato/capacidade, relay real (>0 L) e correlação com R9-F. Preservar evidências GCC R0/R2 e fixtures R3; não repetir GPU prolongada sem intervenção causal. G2/pin/DFL5 não iniciados.
