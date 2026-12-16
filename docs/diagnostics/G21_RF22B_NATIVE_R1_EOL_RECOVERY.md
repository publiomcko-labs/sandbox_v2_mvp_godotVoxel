# RF2.2-B Native R1 — recuperação EOL local

Atualizado: 2026-12-16 | Tarefa: `RF22B_NATIVE_R1_EOL_RECOVERY/20261216T143426Z`

## Pré-veredito

**PASS para recuperação da representação EOL, build Native incremental e parser Godot; aguardando avaliação independente.** O resultado não é uma qualificação hidráulica integrada nem altera o runtime `0052631a5733fff591c834237df249f750acc4e9`.

## Causa confirmada no `git archive`

O checkout tinha `core.autocrlf=false` em `.git/config`, sobrepondo o valor global `true`. O `git archive` local, portanto, exportava os três scripts em LF. O caminho de produção CI-OPT-1 R1 define `core.autocrlf=true` e `core.eol=crlf` no ambiente do processo antes de chamar `git archive`; essa representação reproduz os hashes CRLF do artifact G2e5. A configuração foi aplicada somente ao processo de extração local, sem mudar configuração Git global nem editar os três arquivos.

| Caminho | Git blob SHA-1 | SHA-256 LF / archive `false` | SHA-256 CRLF / archive `true` | Hash do artifact R1 |
| --- | --- | --- | --- | --- |
| `native/SConstruct` | `1bcf54bcbe332718fee0b31f57b2d40e97d53bbf` | `38283b0b2254c273d28bdfc426968632b58ef9e05811177f2bdf70e9e9ff047b` | `27be8c41e064afef043cdc495af7b34f943f3c6d52bf79a84ab09245a228983b` | CRLF |
| `scripts/bootstrap-windows.ps1` | `bfbbe455d69f4623eb562b458719125fcbd8eaa7` | `4fcb0ff644868db228d8274438eb40120e27c60dd054103827d00ea55c8aeff5` | `7f480b3cc35d81c1af46c20b81dccbcbe15a51a80cb406dfa2e99cca933f079d` | CRLF |
| `third_party.lock` | `9c864a776b7a6a1aad14f07018949ead7f78dbea` | `90f0edd7b6167a821b7a13d9a8c7c587cb9b225976e9536573295ecb121cb71f` | `bba93c07c5cbd9b15e5b0bd1507fa9995918cf35fa830e20337d1e4427e8a0f1` | CRLF |

For all three files, CRLF→LF yields byte-for-byte equality with the Git blob and current LF archive. The authenticated original build artifact was `16673267111`, run `49105449071`, producer `6567cc1a5d049e29164ef2ad562f331b383f9bdb`; its ZIP SHA-256 was `b1c211235fb771833560bd18766cb32ad4b15ba09613833865887fd3cc2ad5a7`, CRC passed, and its `native_inputs` and `build_base.build_scripts` contain the CRLF hashes above. This explains the previous fingerprint drift as archive configuration/EOL representation, not a source or pin change.

Positive checks authenticated both exact representations, current working bytes, the three Git blob IDs, the archive outputs, and the original artifact fields. Seven negative cases per path were rejected: non-EOL byte mutation, isolated CR, BOM, extra line, unknown path, wrong Git blob ID, and wrong raw SHA in the manifest. The historical fingerprint remains `f6128ec0f0dfe331a9264b05b99ea5b6384e04e8ba5a84e5fd09da61a539aac7`.

## Gates e resultados locais

| Gate | Resultado |
| --- | --- |
| R2, regressões e focais | Reautenticados: 59 linhas preservadas (51 PASS, 8 históricos), oito focais preservados (seis reusados, dois fixture corrigido PASS), duas falhas originais preservadas. Nada reexecutado. |
| Prova R1 e contratos | `R1_FOCAL_PASS`; `r1_release.selftest` e `source_auth.contracts` PASS. |
| Toolchain e cache | Fingerprint estável idêntico à âncora R1; slot `e71fb312e9f32011275dfb5cf0f553b16115aca91387e2e34f9bd4c8db728c03` válido. Sem fallback frio. |
| Dry-run SCons | PASS em clone descartável; uma TU first-party (`src/v3_world_session.cpp`), zero compilações `godot-cpp`, zero bindings. Slot original restaurado e revalidado antes do build. |
| Build incremental MSVC | PASS em 99,432 s: uma TU first-party, zero compilações `godot-cpp`, zero bindings, um link. 1.163 membros binários de dependência mantiveram identidade. DLL SHA-256 `804ae253da9efb7084b3df49502d7394e046069969385bb79a460a4b3001cfaa`; API SHA-256 `4ac922f62abb7b323bfceb72fe020073edba9feb4c760eb6f0d476a787b838b6`. |
| Parser Godot | PASS; engine pinado `4aa32de020ef9aea9fd9bf5a3a22fa72bb55db3dac6bd1cf8ac45b775d7749c3`, exit 0, stderr vazio, sem erros de parser/extensão. A DLL foi idêntica à do build. Projeto em cópia temporária descartável. |

O recibo do cache passou de `fd7f0ad98c4b5e520116cd7e32d13e2aabaa36bc6f602d9a25ceaa0b7ff8e39e` antes do build para `10e8d038766081ae4953b842fa340bb7d892b09c7abcf7e214818edc8742b594` após build/parser, mantendo a mesma âncora e namespace de produção e validando depois do parser. A alteração do recibo corresponde à atualização incremental para os inputs/runtime B. O log registra o aviso MSVC D9025: `/std:c++17` substituído por `/std:c++20`; não houve falha associada.

## Escopo preservado

Runtime e lockfile permaneceram intactos. Não executei regressões, focais, física/hidráulica, benchmarks, campanhas, fases C/D/E ou Actions. A validação aqui cobre identidade de build/cache e parsing Godot; não prova comportamento físico integrado. O estado é entregue para revisão independente.

## Pacote

Pacote completo, incluindo dois ZIPs de reprodução do `git archive`, grafo SCons comprimido, logs integrais do build e parser, recibo, métricas e manifestos: [evidências](evidence/RF22B_NATIVE_R1_LOCAL/20261216T143426Z-eol-recovery/).

- SHA-256 `receipt.json`: `08bef6d400fa13ce89be2c1e8efb11b2b5911bd7a83b997633be83094b34eec3`
- SHA-256 `manifest.json`: `67046e2750e190e5e8316ef3ad2b2a17d7eae209285ad59308c2fccc5d3e75fc`
- SHA-256 `SHA256SUMS`: `3436c7a8199dcde6040e9700f30e475b9c55d0c7c7e46475b0a64ba8e03c23e0`
