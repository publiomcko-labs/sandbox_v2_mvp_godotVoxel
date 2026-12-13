# CI-OPT-1 — fechamento focal de produção

Base avaliada b4beb2b93e37acf91c45bf77bd079e1882bc25bc. Qualificação 49028947081 aprovada: frio 610,026s, quente 23,867s, incremental 26,286s, zero godot-cpp nos dois últimos; setup/fingerprint 94,2s. Artefato Native 16640840728 digest 8330d25fd3924b1052d094b2ef9a82381c3a940aaaa64185f9aa10f2b6a16c23, parser 16641290284 digest 35ab084d3403f6f2a8e85018079212c5862e834e9e0af8613f6b42f9d1a13df4. Não repetir qualificação, parser ou simulação.

Fechamento: duas Actions independentes, primeira initialize (cache de produção somente se inexistente), segunda verify após checkout clean:true com sentinela ignorada. O driver aprovado native.py permanece byte a byte idêntico; wrapper closure.py mede tempo de ponta a ponta, toolchain, inventários, validações e SCons, e proíbe cold após inicialização. Verificação exige recibo de produção preservado, zero compilações/links, DLL/fingerprint iguais, SHA consumidor distinto, arquivo autenticado da primeira Action e rejeição efetiva por chave incompatível, objeto corrompido e alteração de header/build em commits Git locais isolados. Fixtures não alteram o cache nem a branch. Aguardando resultados. G2e-5 bloqueada.

## Execução e critérios de aceite

| Etapa | SHA | Action | Estado |
|---|---|---|---|
| Inicialização condicional | 7bc38bb3cb02d4ff3d6e410b3302d7d060ad8bcc | 49031057972 | Pendente de conclusão |
| Persistência e invalidação | f6ff98c4b4a92c2571bfb0de91c2017538c40007 | 49031080073 | Pendente de conclusão |

A segunda Action tem dependência explícita sobre sucesso e artefato da primeira. Job hosted espera a dependência; não reserva GPU nem compila enquanto espera. O mesmo grupo de concorrência Native serializa os jobs Windows. Se a primeira falhar, a segunda não executa Native. Se a segunda detectar cache ausente, incompatível ou inválido, falha antes de rebuild. O driver native.py, SConstruct, lock, engine, fontes hidráulicas e critérios de avaliação não foram modificados.

Ação aprovada 49028947081: job build 150808105860 e smoke 150812586692 SUCCESS. DLL 0606f57ab7165948bc926ed2e0418539b8f47d336203b91ecd4741ce681b2fbe; API 4ac922f62abb7b323bfceb72fe020073edba9feb4c760eb6f0d476a787b838b6; fingerprint fd54c20a6a637c853c08b0e1a3f9721a72cc9e6f13d77b22874001e9f9f4950c. Não confundir esse DLL da qualificação isolada com eventual DLL novo de produção.

### Evidências a revisar no fechamento

- Recibos closure.json e step-timing.json de ambas as Actions, métricas e logs SCons; conferir o digest API do ZIP e os bytes. A primeira pode reportar cache_hit=false somente se inicialização necessária; a segunda deve reportar true.
- Segundo checkout: logs CI_OPT1_SENTINEL_PRESENT_BEFORE_CHECKOUT / CI_OPT1_SENTINEL_REMOVED_AFTER_CHECKOUT e git clean -ffdx; receipt_sha256_before da segunda igual ao receipt_sha256_after da primeira, slot/key idênticos, zero cpp/first-party/bindings/links, DLL e fingerprint iguais; SHA consumidor distinto do publicador.
- cross-commit-reuse.json e changed_inputs_rejected: verificador real de ZIP/manifesto e dois commits locais não publicados (header e SConstruct). Rejeição antes de substituir bytes do DLL. Não se exige recompile de fixtures.
- fixtures: verificador real recusa chave e objeto corrompido de uma fixture parcial isolada (rejeição anterior ao gate de dependência); cache completo positivo validado na produção. Não confundir com auditoria de resistência a comprometimento da conta do runner ou recuperação de desastre.
- Tempo recorrente: native_total_seconds cobre leitura das fontes, fingerprint, lock, inventários, verificação, SCons, publicação e cópia de engine. toolchain_seconds e inventories discriminam custo; cache_validations incluem inventário e checks de dependência (não somar intervalos sobrepostos). total_step_seconds inclui setup Python/SCons e fixtures extras; job wall inclui checkout/actions/upload/cleanup; fila e espera da dependência separados. Não comparar 23,867s isolados com wall completo.

## Procedimento permanente para próximas fases

1. Use o workflow reutilizável .github/workflows/g21-ci-opt1-native.yml via workflow_call com mode=build para candidato que realmente exige Native, no SHA autorizado da branch. Não editar o driver apenas para disparar um build: push que modifica esse workflow/driver dispara qualify, reservado a mudança de infraestrutura autorizada. Cache externo LOCALAPPDATA/SandboxV3CI/native-v1 e venv-py312-scons410 persistem no runner DESKTOP-SAFGO15; não apagar, mover ou substituir manualmente. Workflows podem usar checkout limpo; fonte Native vem do git archive do SHA exato. Não concorrer com benchmark GPU.
2. Reutilize artefato build existente quando Native e driver equivalentes. Registre ID de run, artifact ID, digest SHA256 do ZIP, SHA produtor, publicador e consumidor, fingerprint, hashes API/DLL/engine; verifique via evidence.py candidate --artifact ID --run RUN --publisher SHA --digest HEX64. Nunca reutilize só pelo nome da DLL, timestamp ou sucesso de uma Action. Use mode=smoke se parser do candidato efetivo estiver pendente; se nenhum parser do mesmo DLL/engine e contrato GDScript existe, deve executá-lo antes de coleta. Não atribuir a um DLL recompilado o PASS do parser anterior.
3. Para nova coleta autorizada, usar estágio separado que autentique DLL, preserve preflight e flags, cenário e seed, e publique telemetria OFF/ON, logs, manifestos e FAIL. O workflow g21-ci-opt1-g2e3-stages.yml é referência conservadora que exige SHA exato por contrato histórico; não executá-lo nesta intervenção. Para G2e-5, definir separadamente contrato de identidade produtor/consumidor e cobertura de cenário, somente após aceite. Não alterar critérios ou tratar skip como PASS.
4. Checker-only: autenticar ZIP de coleta e avaliar exclusivamente evidência compatível, preservar FAIL e registrar PASS_REUSED apenas da verificação reutilizada. Mudança de checker sem telemetria adequada exige coleta focal autorizada, não repetição indiscriminada de build. Usar scripts/ci-opt1/impact.py para classificar impacto; headers compartilhados/unknown exigem regressões afetadas, checkpoints G3/G4 completos. Docs-only não dispara Native; quatro focais históricos continuam dispatch explícito.
5. Mudança de chave por toolchain/engine/API/ABI legítima: revisar e autorizar novo namespace frio uma vez, preservar os anteriores. Corrupção real: quarentenar conforme driver e investigar, nunca promover binário duvidoso; fechamento focal não autoriza rebuild automático após inicialização. Sem alteração global no Git ou serviços Windows. Rollback: reverter commits de infraestrutura na branch sem apagar cache existente; não mexer em outros projetos. Não modificar pin/launcher/DFL5.

Limites: hashing integral da toolchain/objetos pode dominar wall time; não otimizar via timestamp ou cache de hash sem novo contrato de invalidação. Artefatos têm retenção 21 dias; preservar IDs/digests/recibos para auditoria. O cache é confiável apenas dentro da conta Windows dedicada/confiável; não é assinatura contra comprometimento local. Nenhuma nova qualificação de física, parser ou performance nesta intervenção. Aceite depende dos resultados das duas Actions e revisão pelo orquestrador.

## Fechamento focal concluído — recuperação archival (2026-12-12)

| Action | Disposição | Evidência |
|---|---|---|
| 49028947081 | SUCCESS, qualificação aprovada, não repetida | Native 16640840728 / parser 16641290284 |
| 49031057972 | SUCCESS, inicialização necessária e única | 16641407128, SHA256 692a75fb6ff879f0d8289cce0ae272fd507a3561751a8bb53bb2e2d8a5f83618 |
| 49031080073 | FAIL_NETWORK_NOT_RELABELLED; resultados anteriores à falha recuperados | 16641606876, SHA256 e0a0417fe2d06977a8d9e63df2f2c692df6303481b95edec64e555e4dd865f03 |
| 49049395602 | FAIL instrumental, token do workflow não acessou log histórico; contratos retry PASS | sem artefato |
| 49049506555 | FAIL instrumental, representação LF de git archive não coincide com produtor Windows; ZIPs preservados | 16648209792, SHA256 f04b0a97bf508d4371c48f0102503c1a461e7565b45cbcf195bb68707ef710ca |
| 49049647092 | SUCCESS, todos os gates focais restantes | 16649165280, SHA256 502b78f00ed171939f964ce993a1903e87a5cea5e0ad016ca45009b99c86529f |

A primeira recuperação baixou os originais, mas não os publicou antes de falhar na leitura do log; a segunda precisou recuperá-los uma vez e publicou os bytes autenticados. A terceira reutilizou o envelope da segunda: uma transferência ZIP externa, zero downloads dos originais. Cada arquivo interno foi reautenticado pela API (origem, SHA produtor, conclusão original, validade, digest), bytes SHA-256, CRC e segurança dos nomes. O log histórico foi inspecionado pelo conector GitHub e marcadores não sensíveis registrados em scripts/ci-opt1/closure-original-log-receipt.json; reconciliados com metadados live do job e recibos de ambos os arquivos. O token Actions não conseguiu baixar o log histórico, portanto o extrato é evidência derivada, não uma segunda autenticação de bytes do log bruto. Nenhum erro de hash/CRC/identidade é elegível para retry. Três tentativas totais apenas para falhas transitórias, timeout cliente 90s, backoff 2/4s. Testes mocked: timeout seguido de sucesso, limite de três, 404 sem retry, digest incorreto sem retry. Nenhuma repetição de campanha archival G2e3; seu workflow agora somente dispatch explícito.

### Gates

- PASS_REUSED: checkout clean:true removeu sentinela, log git clean -ffdx, mesmo runner DESKTOP-SAFGO15, cache hit, zero recompilações godot-cpp/first-party, bindings e links. PASS_EXECUTED na reconciliação: receipt_sha256_after de inicialização igual a receipt_sha256_before da segunda Action, slot e chave iguais, ambos recibos positivos da segunda; DLL e API idênticas por bytes, fingerprint igual, publicador/produtor 7bc38bb3cb02d4ff3d6e410b3302d7d060ad8bcc e consumidor f6ff98c4b4a92c2571bfb0de91c2017538c40007 distintos.
- PASS_EXECUTED: a mesma função real validate_cache rejeitou chave incompatível e alteração de bytes em DLL real de produção arquivada, em inventário parcial isolado. O cache Windows não foi lido nem alterado na recuperação. Limite: fixture de membro DLL, não objeto .obj específico nem teste de recuperação de desastre; gate de inventário é genérico e se aplica a ambos.
- PASS_EXECUTED: verificador real candidate_from_archive recusou alteração isolada em native/src/content_registry/caves.hpp e native/SConstruct via commits locais não publicados; nenhuma substituição da DLL, API ou recibo anteriormente aceito. As duas mutações foram rejeitadas pela desigualdade de insumos antes de qualquer execução.
- PASS_EXECUTED: git archive com core.autocrlf=false/core.eol=lf não coincidiu em 47 arquivos por revisão; core.autocrlf=true/core.eol=crlf reproduziu TODOS os hashes do produtor, publicador/consumidor e recuperação, com diff Git raw vazio. Política limitada ao processo de validação, não alteração global ou normalização de hash. Em futuros verificadores hosted, reproduzir política exata e exigir igualdade; se nenhuma política reproduzir os hashes, recusar o artefato.

### Métricas efetivamente observadas

| Métrica | Inicialização produção | Recorrente |
|---|---:|---:|
| SCons / etapa build registrada (s) | 596,949 | 24,191 |
| Native total com fingerprint, inventários e publicação local (s) | 625,283 | 56,596 |
| Fingerprint toolchain (s) | 13,646 | 13,721 |
| Inventários de produção somados (s) | 10,970 | 15,520 |
| godot-cpp / first-party / bindings / links | 1162 / 3 / 1 / 2 | 0 / 0 / 0 / 0 |

Redução Native total 90,95% (11,05x); redução etapa build 95,95%. O total recorrente de 56,596s inclui os custos acima e outros overheads, não somá-los novamente. Tempo de ponta a ponta do step com as verificações extra e publicação GitHub não disponível porque 49031080073 falhou antes de escrever step-timing.json; a medição da execução Native foi concluída antes do timeout. A qualificação isolada anterior teve fingerprint de 94,2s; custo observado varia por estado do host. Recuperação hosted 4,617s (tempo medido do script; não wall do job). Sem novas medições físicas nem garantia estatística de performance.

### Identidade e uso permanente

Cache key adc18e344b51a7e15367eb35ac9c6cf6841101f4cf377d7bfed2e23a89487f7e; fingerprint fd54c20a6a637c853c08b0e1a3f9721a72cc9e6f13d77b22874001e9f9f4950c; DLL 4da3e4bec966abd7df045e105542df8e7db6939fa56294b51b99f1315e61fa82; API 4ac922f62abb7b323bfceb72fe020073edba9feb4c760eb6f0d476a787b838b6. O parser da qualificação anterior é de OUTRA DLL; não herdar PASS automaticamente. Próxima fase autorizada deve usar mode=build somente se Native mudou, reaproveitar ZIP autenticado se insumos iguais, e executar parser apenas se não houver prova compatível para o binário efetivo. Baixar cada ZIP uma única vez por processo; chamar candidate_from_archive somente com ZipFile já autenticado por archive; usar retries limitados para transporte; guardar os ZIPs já autenticados e recibos intermediários caso falhe gate posterior, sem reexecutar build/coleta. Para falhas puramente de checker, reexecutar só a avaliação. Não usar artefato expirado, não promover FAIL/NOT_RUN e não editar cache de produção manualmente.

**Disposição: CI_OPT1_FOCAL_CLOSURE_PASS / AWAITING_ORCHESTRATOR_APPROVAL.** Gates de infraestrutura satisfeitos dentro dos limites acima. Não repetir as Actions de build ou qualificação. Nenhum SCons, build frio, parser, simulação, Human37, alteração física, pin, launcher, DFL5 ou G2e-5 na recuperação. G2e-5 aguarda aceite expresso.

## Incidente de eficiência G2e-5 (2026-12-13)

Action 49105449071 cache_hit=false por diferença de hash Framework64/v4.0.30319 em LIBPATH, conforme comparação do orquestrador. Build e parser válidos, coleta original falhou no gate de eficiência antes de física. Nenhuma requalificação CI-OPT-1 ou alteração de driver/chave autorizada; reuso do DLL aprovado somente na recuperação focal G2e-5, registro FAIL_CACHE_EFFICIENCY_PRESERVED. Investigar dependência efetiva sem exclusão prematura, relatório docs/diagnostics/G21_R9G_G2E5_NATIVE.md. Atrasos entre jobs ocupados por regressões no mesmo runner; recuperação somente collect Windows + evaluate hosted. Não extrapolar os 56,596s recorrentes CI-OPT-1 para a Action G2e-5. 

## CI-OPT-1-R1 — política estreita candidata, G2e-5 encerrada (2026-12-13)

G2e-5 INSUFFICIENT_BASELINE_OPPORTUNITY conforme Action 49112498310, recibo docs/diagnostics/G21_R9G_G2E5_FINAL_RECEIPT.json e evidências preservadas; G2e OFF. CI-OPT-1-R1 exclusivamente infraestrutura, relatório docs/diagnostics/G21_R9G_CI_OPT_1_R1.md. Auditoria autenticada 49116483279 SUCCESS / 16677371604: dois logs NGen na raiz Framework64; excluir somente esses caminhos de diagnóstico da projeção da chave, todos os demais arquivos e dependências mantidos. Nenhuma prova retrospectiva de quais bytes mudaram no primeiro incidente; política conservadora não omite assemblies. Produção focal 49116770790 contracts PASS, Windows em execução; anchor e71fb312... validado obrigatoriamente, cópia isolada no mesmo caminho absoluto, grafo SCons e incremental first-party, sem cold ou publicação de DLL sintética, restauração do slot/receipt original. Contratos release 49117064773 SUCCESS; workflow permanente explícito preparado (build+parser em uma reserva ou isolados), ativação só após aceite e prova autenticada. Não alterar native.py legado, não repetir CI-OPT-1 integral, G2e-5, parser aprovado ou física. G2f bloqueada; R1 não qualificada enquanto prova Windows pendente. Pin/launcher/DFL5 intactos.

