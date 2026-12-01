# DFL4-R — plano de execução fracionada para encerramento

Autorização operacional do proprietário em 2026-12-01: substituir a exigência de uma interação longa por tarefas pequenas e sequenciais, devido ao limite de duração dos agentes. Esta divisão prevalece apenas sobre a disciplina de execução contínua da seção 6 da especificação DFL4-R e sobre a regra de uma etapa por interação do protocolo geral. **Não reduz nenhum gate R1–R7, não cria etapas arquiteturais novas e não autoriza DFL5/main.** Nenhuma homologação humana nova.

## Baseline verificada

- HEAD de avaliação anterior: 9dbbdb4396d4fb19152bc393772bc4aeb083bfe6; código nativo mais recente 94de4c86e1278c2b9ebd8bb2955c398801ebdcea, artefato 15484976172, Native/GPU 46639021857 PASS. HEAD funcional de teste ed3dddb920d7445cbbb3b61f5ee679af269a750e (diferença pós-build somente teste sill).
- Core GCC/MSVC 46639226936 PASS: serial saddle, A→B→C, UNKNOWN, escassez, reach longo, FIFO cut, split/rejoin. R1/R3 GPU positivo, legacy negativo PASS. R4 GPU último FAIL 46629778105/15477463924 (micro-C 121L), anterior à correção da soleira. R5 GPU último FAIL 46638941270/15485015151: três sólidos aceitos, nenhum child.
- Benchmark 46627042830, F9 46629019592/46630901666 e launcher 46627336095 são PASS históricos do runtime ca874bf3. Alterações nativas posteriores exigem verificação de impacto e revalidação pertinente. Pins R4/R5/launcher ainda devem acompanhar o runtime novo.
- Nenhum Action pendente na avaliação; contrato DFL4 IN_PROGRESS.

## Unidade de trabalho e handoff

Uma tarefa por interação, sem começar a próxima ao concluir a atual. Apenas um executor ativo na branch. Cada tarefa tem uma unidade decisória: validar um cenário ou diagnosticar/corrigir uma causa focal. Em caso de falha complexa, criar subtask Tn.a (diagnóstico), Tn.b (correção/publicação), Tn.c (readback da validação), sem cadeia ilimitada de campanhas. No máximo uma campanha principal de CI nova por interação, salvo correção trivial de infraestrutura dentro do tempo disponível; não disparar duplicatas. Reutilizar artefatos imutáveis somente com prova de fonte/hash.

Ao iniciar: confirmar HEAD, ler este plano, handoff, contrato, spec normativa e trecho relevante de PROGRESS; consultar runs vivos antes de editar. Se existir Action pendente da tarefa, não iniciar outro: ler status e, quando concluído, conferir logs/artefatos. Quando a campanha demandar mais tempo do que a interação comporta, finalizar a interação com checkpoint persistido **antes** de depender do resultado. GitHub Actions pode continuar no serviço próprio; o agente não continuará trabalhando fora da interação. Não esperar indefinidamente, não aguardar múltiplas campanhas em uma só sessão. Se PASS, marcar tarefa e sua evidência; se FAIL, registrar causa imediata, hipótese e próxima subtask; se pendente, marcar WAITING_CI, não PASS. Não afirmar bloqueio humano por limite de tempo. Não avançar automaticamente após FAIL/WAITING_CI. Proprietário/avaliador aciona a próxima interação.

Checkpoint obrigatório em PROGRESS e neste plano (atualizar tabela de estado com SHA, run, artefato, resultado/pendência e próximo comando/ação). Handoff e CONTINUATION devem apontar para o estado vigente. Commit docs-only [skip ci] se não alterar código. Leitura após publicação, sem sobrescrever trabalho concorrente. Evitar longos relatórios de investigação quando não mudam decisão. A tarefa pode acabar com resultado FAIL diagnosticado, sem que DFL4 esteja concluída.

## Tarefas sequenciais

| ID | Estado inicial | Objetivo / saída |
|---|---|---|
| T1 | DISPATCHING_CI | Atualizar pin de R4 para runtime 94de4c86/artifact 15484976172; extrair DLL SHA256 real, confirmar compatibilidade de árvore, disparar **somente** GPU R4 e obter status/ID. PASS só com B→C causal real, dois owners físicos distintos, C >=1000L, ledger exato, sem novos edits após a abertura e provas normativas; se CI pendente, próximo agente lê resultado. |
| T2 | BLOCKED_BY_T1 | Se R4 falhar: uma investigação focal do artefato (C(h), gargalo/soleira, geometria de saída, head, progresso e ownership; distinguir micro-C de B), hipótese comprovável e correção isolada. Fracionar diagnóstico/correção/validação se necessário. Se T1 PASS, SKIP. Não modificar cegamente fixture/timeout. |
| T3 | PENDING | R5 diagnóstico em GPU com pin novo, usar barreira original (três sólidos passaram rev27/28/29) e dados SDF 3D pós-CSG: comprovar fundo, continuidade vertical/lateral, dois componentes realmente molhados, respectivas capacidades e litros, revisões/footprint. Saída é causa verificável (barreira fisicamente incompleta, água insuficiente, recertificação pendente ou bug de partição). Não exigir correção nesta interação. |
| T4 | BLOCKED_BY_T3 | Corrigir causa comprovada de R5 e validar split/rejoin real, corte integral e parcial com refúgio certificado, múltiplas saídas/edições/fechamento/drenagem e UNKNOWN conforme R5. Usar subtask T4.a split/rejoin e T4.b edição/links se necessário. Não substituir corte viável por mera rejeição. |
| T5 | PENDING | R2/R3 provas restantes em GPU: terreno plano/declive/queda, avanço causal apoiado, caminho longo quando água/geometria permitem, retomada UNKNOWN sem edit, poça e caverna isolada seca. Dividir T5.a aberto/queda e T5.b UNKNOWN/isolamento se necessário; aproveitar provas anteriores da mesma árvore. |
| T6 | PENDING | R6: inspecionar PNGs normais e água isolada (debug não substitui gameplay), auditoria SDF reaches/quedas/bacias, material/continuidade após estabilizar, F9 e latência 250/500ms por abertura efetiva, input/commit/SDF disponível/primeira admissão/publicação. Uma correção visual focal por interação se necessária. Não exigir pixel perfeito; não confundir publicação com DXGI. |
| T7 | BLOCKED_BY_RUNTIME_FREEZE | Revalidar provas impactadas pela versão final: Core GCC/MSVC e Native/GPU conforme diff, benchmark 6 séries pareadas 12+34s 1080p, DFL-off integral e incremental, oito reaches +6000 estáticos, zero ticks em repouso, limites do contrato. Separar T7.a Core/Native e T7.b benchmark caso necessário. Se provas válidas no SHA/árvore final, referenciar sem repetir. |
| T8 | BLOCKED_BY_GATES | Encerramento documental e pin final: relatório, contrato, BLUEPRINT/ADAPTERS, PROGRESS, CONTINUATION, handoff, launcher técnico/preflight com fonte/DLL/engine/hash/artefatos exatos. PASS automatizado apenas após R1–R7 normativos e provas aplicáveis. Entregar comando para revisão do proprietário, DFL5 proibida até aceite explícito. Separar preflight de consolidação se o Action permanecer pendente. |

Tarefas T1–T6 têm ordem prioritária; T2 condicional. Após resolver cada, marcar explicitamente evidência, não status de etapa DFL4. Não iniciar T8 enquanto algum gate normativo permanecer não demonstrado. A revisão humana é posterior e não pode ser declarada pelo executor.

## Prompt reutilizável de execução

Execute somente a tarefa indicada no plano `docs/V3_4_DFL_DFL4R_TASKS.md`, seguindo o regime fracionado. Confirme HEAD e status remoto, leia a especificação DFL4-R, handoff, contrato e checkpoint. Preserve provas válidas e invariantes. Não inicie outra tarefa. Uma campanha principal por interação; ao publicar, registrar commit, run, artefato e próximo passo antes de qualquer espera. Se CI estiver em andamento ou surgir falha complexa, persistir checkpoint e encerrar com WAITING_CI/FAIL e subtask objetiva. Não marcar PASS sem evidência. DFL5/main proibidos.

## Próximo passo

T1 — DISPATCHING_CI. O pin R4 foi atualizado na campanha única desta interação: runtime `94de4c86e1278c2b9ebd8bb2955c398801ebdcea`, Native PASS run `46639021857`, artefato `15484976172`. SHA-256 da DLL extraída dos bytes ZIP: `A85770CA6DEFEEC31701D889EB7ECA4D524F50416AA18CD8B254D57F344C53F8`; comparação de árvore produção desde runtime: nenhuma alteração. O push do workflow dedicado `dfl4r-remaining-gpu.yml` aciona exclusivamente o GPU R4; aguardando identificação do Action e evidência. T2 e demais tarefas não iniciadas.
