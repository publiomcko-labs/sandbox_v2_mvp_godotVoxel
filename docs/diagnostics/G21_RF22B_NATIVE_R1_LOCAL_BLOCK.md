# RF2.2-B Native R1 — bloqueio no preflight local

Atualizado: 2026-12-16 | Tarefa local: `RF22B_NATIVE_R1_LOCAL/20261216T131138Z`

## Resultado

O préflight autenticou os vínculos e parou antes do grafo SCons e do build. O fingerprint R1 aprovado não corresponde às entradas de build do candidato B. Não compilei, não executei o parser e não alterei o cache.

- Branch e HEAD no início: `exp/v3-reservoir-parcels`, `fe9b042ff3aeb97bc7f6668410eb6dfc858b7dac`, igual ao remoto.
- Runtime B `0052631a5733fff591c834237df249f750acc4e9` e fontes Godot/native permaneceram sem delta. A única fixture posterior a B é o blob publicado `6a829fe516cf27a56969621fa18551852f43fb4a`; bytes brutos e prova CRLF/LF coincidem.
- Veredito R2 `16937050759`: artifact ativo, digest e manifesto autenticados. As 59 linhas são idênticas ao veredito original: 51 PASS e 8 históricos autenticados. Foram preservados 6 focais reaproveitados, 2 PASS da fixture corrigida e as 2 falhas originais.
- Plano e veredito originais `16927799186` e `16932202312` foram baixados; SHA do manifesto, recibos e vínculo foram verificados.
- Prova R1 `16677288102`, execução `49117660606`: status `R1_FOCAL_PASS`, restauração original verdadeira, membro auditado SHA256 `b03aa8436afa8d242176ac33ff67f2f83037f0ed76cea20fbac3beb7d44e81cc`. Selftests de `r1_release` e contratos de `source_auth` passaram.
- Cache R1 `e71fb312e9f32011275dfb5cf0f553b16115aca91387e2e34f9bd4c8db728c03` validou depois da recusa; recibo SHA256 `fd7f0ad98c4b5e520116cd7e32d13e2aabaa36bc6f602d9a25ceaa0b7ff8e39e`. Nenhum lock de produção, clone ou escrita de build foi iniciado.

## Bloqueio de fingerprint

Com a venv fixada (Python 3.12.11, SCons 4.10.0), MSVC 14.44.35207 e Windows SDK 10.0.26100.0, o fingerprint estável calculado foi `234d72cfe6ebc18881f0dd96904fd6e65a52dfbbecb4f5ba99bcea614a15ecf4`, contra `f6128ec0f0dfe331a9264b05b99ea5b6384e04e8ba5a84e5fd09da61a539aac7` esperado pela prova R1. Os componentes do toolchain coincidem; as diferenças são entradas de build versionadas:

| Entrada | SHA256 da âncora R1 | SHA256 no B atual |
| --- | --- | --- |
| `native/SConstruct` | `27be8c41e064afef043cdc495af7b34f943f3c6d52bf79a84ab09245a228983b` | `38283b0b2254c273d28bdfc426968632b58ef9e05811177f2bdf70e9e9ff047b` |
| `scripts/bootstrap-windows.ps1` | `7f480b3cc35d81c1af46c20b81dccbcbe15a51a80cb406dfa2e99cca933f079d` | `4fcb0ff644868db228d8274438eb40120e27c60dd054103827d00ea55c8aeff5` |
| `third_party.lock` | `bba93c07c5cbd9b15e5b0bd1507fa9995918cf35fa830e20337d1e4427e8a0f1` | `90f0edd7b6167a821b7a13d9a8c7c587cb9b225976e9536573295ecb121cb71f` |

Esses três bytes já diferem na base B e não mudaram depois dela. O gate R1 os inclui no fingerprint; não há autorização para recalcular a âncora, trocar de cache ou fazer build frio. Por isso o grafo, compilação incremental e parser ficaram `NOT_RUN`.

## Evidências

Recibo, recibos R2/originais, plano, prova R1, log do gate e manifestos com tamanhos: [pacote local](evidence/RF22B_NATIVE_R1_LOCAL/20261216T131138Z/). SHA256 do recibo local `c4379cd6e3888b817324edbb69e1e8b2731635f3c6fbaa59eddec2aa13808d35`; SHA256 de `SHA256SUMS` `cb4af4c6f4c55885b018ec644f41c6f380b745171adee1ee6b8dbb36912e1d28`; SHA256 de `manifest.json` `57720a6a2eb2addce5043a96ba841f914afeabb2b87a42dc9ea79d813164362b`.

O checkout local usa `core.autocrlf=false` apenas neste repositório para manter os bytes R1 idênticos ao contrato Windows; nenhuma configuração global foi alterada.

Não foi disparada Action nova. Próximo passo: avaliação independente do bloqueio e definição de uma âncora/cache qualificada para as entradas de build B. Nenhuma etapa além do mandato foi iniciada.
