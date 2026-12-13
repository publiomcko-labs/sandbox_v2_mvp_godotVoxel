# G21.1-R9-G2e-5 — Native fair loan focal

Base autorizada ad6c374dfb6e6850eed5549a9e9e42ad4152fc2e. Core G2e4 PASS, CI-OPT-1 APPROVED. Contraste pré-declarado: G2e2 prefetch+early ON em ambos, profile ON, FAIR_LOAN OFF/ON isolado, demais G2a/b/c/d OFF. Flag R9G_G2E_FAIR_LOAN default OFF, requer prefetch. Core de empréstimo, guardas e budget 1800 inalterados. Perfil por owner/revisão: pressão de admissão, ready/current arrival, oportunidade loan, turnos de demanda/loan, espera consecutiva de demanda sem turno ordinário, publicações; vetos cumulativos sobrepostos. Sem inferir idade individual de parcela.

Cenário real: seed 20261119, 95 brushes históricos, 48 radiais norte/sul intercalados, duas pausas de alimentação real de 15s simulados antes dos índices 95 e 119, 90s pós-edits, mesmas posições e raio normal; nenhuma injeção de água ou geometria sintética. Seleção por histórico de pressão sustentada e múltiplos owners, interleaving/pausas permitem competição e desacoplam revisões durante alimentação. Não repetir G2e3 idêntica. Baseline requer física, ledger, cobertura, >=2 ticks loan possível, match pressão/oportunidade owner/revisão e pressão target pós-edits. ON só se oportunidade; insuficiência preservada como FAIL, sem relaxar guardas. Comparação exige loan e publicação real, mesma agenda, identidade e massa, proporção 7:1, zero violação de crédito, no máximo um turno owner/tick, redução estrita de pressão, exposição móvel e step, emissão/absorção não reduzidas, SDF e espera máxima peer não aumentados. Comparação observacional; sem Human37, pin/launcher/DFL5 ou G2f.

Etapas: build CI-OPT-1 produção (driver/chave inalterados), parser efetivo, coleta e avaliação separadas. Status candidato, não qualificado.

## Execução candidata

Commit 6567cc1a5d049e29164ef2ad562f331b383f9bdb. Action 49105449071 (gcc, msvc, native/contracts, native/build, native/smoke, collect, evaluate); regressões estruturais 49105449025 e geometria/relay 49105448986. Na consulta de implementação, native/contracts SUCCESS, focais e regressões em execução, build em fila. Não declarar resultado físico antes da coleta e da avaliação.

O cache de produção existente deve ter hit, nenhuma recompilação godot-cpp nem geração de bindings; alteração de header/CPP first-party exige relink e compilação afetada. Driver native.py e workflow CI-OPT-1 não mudados. A preparação autentica o ZIP por run/artefato/digest e guarda os bytes autenticados para avaliação independente; a etapa smoke do workflow reutilizável valida parser do mesmo DLL, e a coleta roda check-only do harness. Se a cadeia falhar, preservar artefatos parciais e corrigir/reexecutar somente estágio necessário; não repetir build se DLL/insumos idênticos. O gate pós-build detecta ausência do cache, mas o driver aprovado ainda pode inicializar um novo slot se chave incompatível; nenhum novo cold solicitado, se ocorrer, tratar como incidente de infra e não como ganho incremental. O contraste G2e2-only/fair é decisão explícita de desenho para isolar efeito do empréstimo, não medição do conjunto G2e contra OFF absoluto.

Limites: métricas de pressão são litros-tentativas antes do relay, não água perdida; espera é consecutiva em ticks de demanda scheduler, não tempo de vida de uma parcela nem tempo garantido até certificação. Vetos sobrepostos, possibilidade shadow não certifica uma banda publicável. Perfil por owner/revisão cresce com a exposição e inclui overhead nos tempos. Cenário novo não garante oportunidade. A evidência Core prévia não substitui esta validação Native. Aguardar resultados, manter OFF e não avançar G2f.

## Recuperação focal — Action original 49105449071

A Action original é FAIL, sem simulação: collect job 151061902111 falhou exclusivamente em `production incremental cache not used` e o step físico foi skipped. Core GCC/MSVC, contratos, build e smoke SUCCESS; regressões 49105449025 (2 jobs) e 49105448986 (7 jobs) SUCCESS. Reuso autorizado explicitamente pelo orquestrador: não repetir. Artefatos ZIP originais identificados no handoff, conclusão original não reclassificada. Recuperação não exige cache_hit no binário já aprovado, mas exige que a falha de eficiência real esteja registrada e que a diferença de chave seja exatamente o caminho informado. Não desabilita o gate de eficiência de novos builds.

### Causa do miss e investigação sem rebuild

A função native.py toolchain() agrega todos os diretórios de INCLUDE, LIB e LIBPATH com hash de inventário completo. A análise do orquestrador atribui a única diferença do build_base ao diretório C:\Windows\Microsoft.NET\Framework64\v4.0.30319. O log do MSVC confirma presença em LIBPATH, não em INCLUDE/LIB (reconciliação automatizada na recuperação). SConstruct local usa godot-cpp SConstruct, MSVC x64, C++20, bcrypt e objetos C++; bootstrap chama SCons e gera API usando editor fixado. godot-cpp tools/windows.py no commit 507ed9d840c01a3c5b2a39af8bb4000bfac30bf5 configura cl/link/mslib, /utf-8, /WX, /MT ou /MD, sem /clr nessa receita. A Microsoft documenta LIBPATH como caminho de metadados referidos por #using, e LIB como busca de bibliotecas nativas (https://learn.microsoft.com/en-us/cpp/build/reference/cl-environment-variables e https://learn.microsoft.com/en-us/cpp/build/reference/libpath-additional-libpath). Isso sugere excesso de invalidação pela árvore Framework, não demonstra acesso histórico a arquivos. A recuperação examina read-only PE CLR/imports, fontes e receitas fixadas, hash/inventário atual do Framework e registra divergência exata dos manifestos. Não havia inventário histórico individual dessa árvore nem trace de acesso. Não excluir diretório, não alterar chave/driver, não migrar namespace por hipótese. Em autorização futura, capturar linhas de comando efetivas (flags, response files, environment de SCons), resolução de include/import e acesso de cl/link/lib ao Framework via trace de arquivos, distinguir metadados/assemblies reais de caches/logs auxiliares, preservar arquivos efetivamente usados e identidade de ferramentas. Somente então considerar perfil de fingerprint específico de Native com ambiente realmente controlado (não apenas ignorar hash enquanto ferramentas ainda podem buscar ali) e plano de migração com testes adversariais; evitar cold não autorizado.

### Esperas entre jobs (UTC; primeiros/últimos marcadores do log)

| Job no DESKTOP-SAFGO15 | Início | Fim |
|---|---|---|
| real-limit-gcc 151052910969 | 11:44:52 | 11:48:40 |
| Native build 151052954411 | 11:48:50 | 12:01:20 |
| causal-msvc 151052911112 | 12:01:26 | 12:08:49 |
| real-limit-msvc 151052911249 | 12:08:55 | 12:10:06 |
| previous-support 151059973204 | 12:10:12 | 12:14:16 |
| Native smoke 151057739688 | 12:14:25 | 12:15:14 |
| consolidated msvc 151059973148 | 12:15:19 | 12:24:32 |
| capacity-differential 151059973174 | 12:24:39 | 12:28:59 |
| collect 151061902111 | 12:29:08 | 12:29:38 |

GCC/MSVC focais hosted terminaram 11:46:52 e 11:47:30; parte consolidada executou em DESKTOP-T0U6S55. Build→smoke ~13m06s dos quais ~12m37s de outros testes no mesmo host; smoke→collect ~13m54s dos quais ~13m32s ocupados. Não é possível atribuir todas as lacunas residuais a uma causa sem log de fila. O erro de cache fez gastar adicionalmente 613,013s de build. A recuperação reduz as reentradas Windows de três para uma, reusa provas de regressões em vez de disputar runner; hosted avalia separadamente. Mantém grupo sandbox-v3-native-ci-opt1, checagem do nome/session/Godot concorrente. Para novas campanhas, encaminhar Core puro para hosted/segundo runner só se contrato de toolchain e ambiente for equivalente; considerar build + parser como estágios separados dentro de uma reserva de runner, exportando recibos/artefatos e permitindo parser-only; manter coleta independente e avaliação hosted. Não fazer mudança abrangente de workflow que dispararia nova CI-OPT-1. 

### Recuperação em execução

Commit 1edb749d70355eccad0787257653c677b66f7fe7; Action 49112311457. Checkout real do SHA de runtime original, helper de recuperação por Git blob do SHA de orquestração, verificação de identidade original DLL/engine/API e parser ZIP/recibo, mesmos scripts de coleta e avaliação do runtime, apenas a exceção de eficiência explicitamente autorizada. Os três ZIPs (produção anterior, build, parser) são baixados uma vez e conservados para avaliação independente; retry de transporte aprovado, sem relaxar integridade. Nenhuma recompilação, simulação anterior repetida, parser standalone ou regressão repetida. ON somente se baseline original passar o screen. Sem Human37, G2f, DFL5, pin ou launcher. Resultado físico pendente, não declarar PASS antes de evidência.

## G2e-5 — correção instrumental da recuperação (2026-12-13)

Action 49112311457 falhou na leitura do helper Git por dubious ownership, antes de downloads, auditoria, parser ou simulação. Correção `26cc8e25c0d26d9b9cb9cf8afac1923345aebd99`: git -c safe.directory=<workspace exato> exclusivamente nessa leitura, sem configuração global. Nova [Action 49112498310](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/49112498310) collect/evaluate, mesmo runtime/DLL e todos os gates, sem compilação/regressões/parser repetidos. Substitui a primeira tentativa, não altera a disposição original de eficiência FAIL. G2f bloqueada até avaliação.

