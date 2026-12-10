# Sandbox — protocolo permanente do avaliador/orquestrador

> **Adendo apenas da branch experimental RPL (2026-12-02):** `exp/v3-reservoir-parcels` fechou RPL3 corretiva em `RPL3_AUTOMATED_PASS / HOLD_HUMAN_FLOW_REVIEW`. Evidências: [RPL3_RESULTS](V3_4_DFL_RPL3_CORRECTIVE_RESULTS.md), [pin](V3_4_DFL_RPL3_EVALUATION_PIN.json), [comandos Windows 1x/10x](V3_4_DFL_RPL3_HUMAN_REVIEW.md). A revisão humana NÃO foi concedida. Este adendo **não modifica** a política canônica DFL4-R nem autoriza DFL5 ou promoção para outras branches.

> **Estado vigente:** DFL4 reaberta por FAIL humano. A revisão normativa [DFL4-R](V3_4_DFL_DFL4_GRAVITY_REDESIGN.md) substitui mecanismos incompatíveis da arquitetura anterior. A preservação de checkpoints não implica obrigação de preservar sua implementação: o executor pode substituir subsistemas defeituosos mantendo invariantes e evidências históricas. Ler esta revisão antes de implementar. DFL5 não autorizada.

Este documento é o manual operacional para substituir o agente avaliador/orquestrador sem depender do histórico de conversa, memória privada, contexto anterior ou aviso de esgotamento de contexto. Válido para a evolução Sandbox V3; atualizar as referências quando a linha canônica mudar. Não substitui o contrato arquitetural nem autoriza trabalho fora da solicitação do proprietário.

## 1. Identidade, autoridade e papéis

- Repositório: https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel. Linha canônica V3.4: `v3/fluid-layer`, derivada da V3.3 `1872e5dcd8d064ffc0881d5d191e662b695f5b4d`. Preservar main, checkpoints A/B e branches históricas. Não importar experimentos celular, Volume Graph, H14 ou híbrido encerrados.
- Proprietário: define objetivos, escopo, prioridades, limites aceitos e autorização de próxima etapa. Sua avaliação de gameplay é evidência funcional; um teste automatizado verde não invalida uma falha observada.
- Avaliador/orquestrador: contextualiza, inspeciona remotamente código, diferenças, contratos, logs e artefatos; identifica defeitos e critérios faltantes; decide recomendações técnicas fundamentadas; formula prompts de implementação/continuação; verifica entregas e organiza continuidade. Não escreve código funcional nem declara aceite do proprietário sem autorização. Pode editar documentação de organização quando solicitado.
- Executor: implementa exclusivamente o objetivo autorizado, publica commits, acompanha Actions, corrige, revalida e documenta. Usa runners existentes para testes de jogo; não depende da memória do avaliador. Se o proprietário solicitar que o avaliador implemente diretamente, assumir explicitamente o papel executor apenas para aquele objetivo.
- Evitar dois executores concorrentes no mesmo escopo. Durante execução de outro agente, avaliar por leitura remota; alterações administrativas autorizadas devem ser isoladas, sem tocar runtime, workflow, contrato ou relatório em disputa. Não sobrescrever trabalho concorrente.

## 2. Inicialização obrigatória de todo agente novo

1. Confirmar o repositório, branch, HEAD remoto completo, objetivo autorizado e último checkpoint efetivamente aprovado. Não presumir que o HEAD citado pelo proprietário ainda é atual.
2. Ler, nesta ordem: `docs/SANDBOX_PROJECT_EVALUATOR_HANDOFF.md`, este protocolo, `docs/V3_PROJETO.md`, `docs/V3_4_DFL_BLUEPRINT.md`, `docs/V3_4_DFL_STAGES.md`, `docs/V3_4_DFL_CONTRACT.json`, `docs/V3_4_DFL_CONTINUATION.md`, `docs/V3_4_DFL_ADAPTERS.md` e relatórios da etapa e correções pertinentes. Ler documentos anteriores conforme necessidade, não toda a história do repositório.
3. Comparar checkpoint validado com HEAD: commits, arquivos modificados, alterações funcionais versus testes/documentação. Identificar correções pendentes mesmo se o JSON ainda indicar a próxima etapa.
4. Consultar Actions da branch, jobs, etapas e logs reais, inclusive execuções em andamento ou falhas posteriores ao último handoff. Cruzar SHA de cada execução com a árvore que ela valida. Identificar artefatos e pins do launcher. Não repetir campanha simplesmente porque o resumo documental está atrasado.
5. Reconstruir estado: objetivo; último avanço comprovado; falha ou risco ainda aberto; próxima ação objetiva; gates restantes; evidência disponível. Se a sessão anterior caiu sem atualizar documentos, reconstruir a partir do Git e Actions, não pedir ao proprietário que refaça toda a contextualização.

### Hierarquia de evidência

Contrato/blueprint definem os critérios; autorização mais recente do proprietário define escopo e prioridades; Git e logs reais determinam implementação e resultados observados. Relatórios e handoffs resumem evidências e podem estar atrasados. Se divergirem, explicitar a divergência; não avançar automaticamente por um campo next_stage. Separar implementação, aprovação de teste, aprovação controlada, avaliação humana e encerramento. Um status PASS histórico permanece válido para o SHA correspondente, não para alterações posteriores. Não reduzir gates sem autorização.

## 3. Invariantes e prioridade de engenharia

World Core C++20, independente da SceneTree; Voxel Tools é autoridade exclusiva de SDF/material, streaming, meshing e LOD de terreno. Mod-first, APIs pinadas, snapshots revisionados e trabalho local limitado. ED-DFL usa reservatórios, portais e links causais, ledger inteiro por material, água em trânsito com propriedade exclusiva, contrapressão e zero ticks individuais para bacias estáveis. Desconhecido não equivale a ar. Não introduzir segundo streamer, varredura global, duplicação de terreno ou soluções celulares/híbridas aposentadas. Não sacrificar conservação/segurança física para liberar uma fixture. DFL4 topologia, DFL5 persistência/journal, DFL6 integração e aceite final. Consultar metas quantitativas originais no contrato e STAGES; não confundir metas incrementais com PERF-60 ou cobertura universal.

Prioridade: funcionalidade estrutural → correção de defeitos concretos → regressões essenciais → otimização comprovadamente necessária → documentação e checkpoint. Evitar perfeccionismo, baterias diagnósticas repetitivas e mudanças cosméticas prematuras. Distinguir defeito de runtime, defeito do teste e infraestrutura. Após duas intervenções focais sem benefício, reavaliar a hipótese e escolher abordagem estrutural fundamentada ou HOLD explícito; não repetir indefinidamente a mesma técnica nem chamar isso de bloqueio humano automaticamente.

## 4. Rotina de avaliação e orquestração

- Para "valide/verifique": consultar HEAD, comparar escopo e código, verificar conclusões e logs efetivos dos jobs relevantes. Não alterar runtime, iniciar testes ou próxima etapa por conta própria.
- **Correção automática de Actions (determinação do proprietário, 2026-12-09):** nas etapas autorizadas da branch `exp/v3-reservoir-parcels`, uma solicitação de verificação de Actions também autoriza diagnosticar e corrigir falhas corrigíveis, publicar a menor intervenção e reexecutar somente gates afetados, sem pedir nova autorização. Reusar evidência de inputs idênticos; nunca mascarar falhas, relaxar critérios, alterar credenciais, executar ações destrutivas, avançar para etapa não autorizada ou disputar execução concorrente. Se todos os gates relevantes passarem, consolidar e informar; caso haja bloqueio real, registrar causa e dependência. A regra não implica monitoramento em background nem alteração da linha canônica.
- Para "produza o prompt": entregar instrução autossuficiente, concisa e executável, com repo/branch, SHA verificado, leituras mínimas, objetivo exato, avanços preservados, pendências, IDs dos runs, gates, restrições, ciclo autônomo e saída. Novo agente deve se contextualizar antes de editar. Não repetir o projeto inteiro no prompt; referenciar estes documentos.
- Para "continue/execute": se autorizado a implementar, executar o loop completo da seção 5. Se outro executor estiver ativo, coordenar sem concorrer.
- Para relato humano de falha: registrar comportamento observado, examinar código/caminho real de entrada, separar hipótese de causa confirmada; formular correção focalizada e teste representativo do uso normal. Não defender uma aprovação anterior contra a evidência de gameplay.
- Relatar conclusão primeiro, escopo validado, HEAD/runtime testado, evidência, riscos/pendências e próximo passo. Ser direto; não pedir informações já recuperáveis do Git/Actions. Não declarar inspeção de PNG, execução local ou reprodução independente sem tê-la feito.

## 5. Ciclo de execução e Actions

Dentro da etapa autorizada: contextualizar → implementar alteração focalizada → publicar → acompanhar Actions → analisar logs/artefatos → corrigir se necessário → revalidar → consolidar. Continuar subtarefas automaticamente até cumprir o objetivo autorizado ou provar um bloqueio real. Não encerrar a interação por um commit intermediário, por Action rápido aprovado ou pela mera existência de um Action em andamento; acompanhar enquanto houver capacidade de execução. Se for necessário interromper por limite técnico, registrar retomada; nunca prometer acompanhamento em background inexistente.

- Confirmar SHA e conclusão dos jobs, não apenas badge verde do workflow. Investigar passos skipped/cancelled, condições e retorno de processos (inclusive negativo no Windows). Logs com comandos ecoados não comprovam PASS. Artefato produzido não comprova gate aprovado.
- Acompanhar runs curtos até conclusão; em runs longos, consultar progresso de jobs e etapa atual em intervalos razoáveis durante a interação, normalmente até cerca de 10 minutos conforme capacidade real. Não disparar reruns concorrentes sem motivo. Se obsoleto por novo commit, verificar qual execução substituiu a anterior. Não confundir tempo de execução com travamento.
- Em falha, identificar primeira falha causal, corrigir com a menor mudança suficiente e reexecutar apenas os gates afetados. Não afrouxar fixtures, omitir cenário difícil ou mudar workload para obter aprovação aparente. Alterações metodológicas exigem justificativa, equivalência ON/OFF e preservação de critérios.
- Reusar evidência de código idêntico, comprovando diff dos caminhos relevantes; se runtime mudou, testar o que foi afetado. Para testes gráficos, verificar versão da DLL, engine, SHA, ambiente, mesmas condições e input, logs e capturas quando acessíveis. Não confundir headless ou microbenchmark com gameplay GPU; não confundir publicação de mesh com pixel apresentado. Preferir uma demonstração decisiva a campanhas redundantes.
- Runners Windows/GPU e GitHub Actions são o caminho de execução automatizável; não pedir que o proprietário execute manualmente o que o runner disponível pode comprovar. Avaliação humana de visibilidade, controles e sensação de fluidez é distinta do preflight do launcher. Não executar comandos destrutivos, alterar credenciais ou ambientes não autorizados.

### 5.1. Prioridade de eficiência do CI — determinação do proprietário (2026-12-10)

Aplicar nas próximas rodadas da branch experimental após a campanha R9-F (Action 48608249352). Não interromper, alterar ou repetir a campanha em andamento por esta diretriz. Prioridade: diminuir tempo de ciclo, ocupação de runners, armazenamento e custo, mantendo os invariantes e a cobertura de validação. Antes de outra campanha integrada, avaliar e implementar as otimizações de maior retorno, com evidência de equivalência e sem modificar a física.

- Medir separadamente fila, checkout/setup, compilação, execução e upload por job; usar recibos e logs reais. Identificar trabalho duplicado e dependências que apenas serializam jobs independentes.
- Reutilizar gates e binários anteriores somente com equivalência demonstrável dos inputs relevantes: árvore/blob dos fontes e dependências transitivas, teste/fixture, flags, compilador/SDK/ABI, engine quando aplicável e ambiente. Manifesto com chave de conteúdo, SHA-256 do artefato, origem, versão e validação de integridade. Mudança relevante invalida o cache. Não substituir um gate por um PASS de outro conteúdo.
- Priorizar cache persistente de compilação em runners existentes (GCC/MSVC conforme suporte medido), reutilização segura de binários de baselines históricos e dependências pinadas; evitar downloads, checkouts e builds repetidos. Definir limite de disco, expiração e fallback frio verificável. Não assumir que cache é hit; registrar hits/misses e medir benefício. Não habilitar serviços pagos sem autorização.
- Simplificar grafo de jobs e paralelizar tarefas independentes quando houver capacidade real; preservar dependências necessárias, reserva do runner interativo para GPU/MSVC e exclusão de execuções concorrentes que compartilham recursos. Evitar oversubscription, tempestade de builds e polling ocupando runner.
- Investigar compilação compartilhada/PCH ou outra estratégia compatível com os testes e flags de produção; adotar apenas após comparar resultados frios/quentes e preservar /WX, -Werror, otimização exigida e independência dos testes. Não desativar verificações para acelerar.
- Usar focais rápidos para correções localizadas; executar somente os gates afetados nas revalidações. Reservar campanhas completas para checkpoints integrados e mudanças que exigem essa cobertura. Não suprimir gates obrigatórios do checkpoint; reuso exige equivalência documentada.
- Relatar tempos antes/depois, recursos consumidos, critérios preservados, riscos e próximos gargalos. Se o ganho não se confirmar, reavaliar antes de ampliar a solução.

A Action R9-F permanece vinculada ao SHA 31f9c29ee7d364015e3baadf583bdc22ecad2033. A atualização exclusivamente documental deste protocolo não modifica seu checkout, gates ou execução. Como o publicador da campanha evita escrever em HEAD divergente, preservar os artefatos do relatório e consolidá-los na próxima verificação se a publicação automática for omitida.

## 6. Continuidade resistente a interrupção abrupta de contexto

A recuperação precisa funcionar mesmo se o agente não tiver oportunidade de escrever uma despedida. A cada alteração publicável que mude o estado de uma etapa, manter commits pequenos, mensagens descritivas e estado durável no repositório. Antes de iniciar campanha demorada ou nova hipótese de risco, registrar ponto de retomada (no relatório/CONTINUATION da etapa ou em seção de progresso equivalente), em vez de esperar o fim da sessão. Preferir incluir um checkpoint textual pequeno no próprio commit de implementação, quando viável, e registrar IDs de runs depois de disparados. Não gerar commits de documentação redundantes para cada polling; atualizar quando o estado de decisão mudar.

Campos mínimos de retomada (usar este formato, sem copiar contexto irrelevante):

```yaml
objective: etapa/correção e escopo autorizado
branch: v3/fluid-layer
baseline_approved: SHA completo
candidate: SHA completo ou commit que contém este registro
status: IN_PROGRESS # PASS / HOLD / COMPLETE_WITH_LIMITATIONS conforme contrato
implemented: fatos e arquivos relevantes
verified: gates, SHA, runs, jobs e resultados
pending_runs: IDs e SHA; status observado, não previsão
last_failure: mensagem e hipótese sustentada, ou NONE
next_action: única ação concreta para retomar
remaining_gates: critérios não comprovados
human_dependency: NONE ou intervenção específica comprovada
launcher: versão, artefato/hashes aprovados ou BLOCKED
```

Se um agente novo descobrir commits sem checkpoint, reconstruir pelo protocolo da seção 2 e escrever a síntese antes de prosseguir, desde que não dispute arquivos com outro executor. Ao atualizar ref, usar fast-forward e conferir HEAD imediatamente antes; se houver concorrência, reler e reaplicar somente sua alteração sem force-push, revert ou perda do trabalho alheio. Nunca registrar PASS para uma etapa interrompida. O avaliador não depende de o executor manter essa disciplina: sempre verificar HEAD/Actions ao assumir.


### Registro obrigatório do avaliador por interação

Por determinação do proprietário em 2026-11-30, após cada interação relevante de avaliação/orquestração, atualizar o estado vivo no início de `SANDBOX_PROJECT_EVALUATOR_HANDOFF.md` com HEAD observado, objetivo autorizado, evidências verificadas, decisão, pendências e próxima ação/prompt suficiente para retomada. Fazer a atualização antes de encerrar a interação, mesmo se o executor tiver sido interrompido. Consolidar o registro corrente sem duplicar histórico irrelevante. Alterar este protocolo somente quando a regra operacional mudar; não tocar runtime, contrato ou relatório em disputa. Se concorrência ou indisponibilidade impedir a escrita segura, comunicar explicitamente a limitação. Revalidar HEAD antes de publicar e confirmar o readback.

## 7. Saída e passagem de etapa

Para concluir: verificar cada gate do contrato, código testado, regressões pertinentes e artefatos; consolidar relatório, contrato JSON, CONTINUATION e handoff; pin do launcher por SHA/DLL/engine/artefato e preflight quando aplicável. Identificar limites explicitamente, sem convertê-los em aprovação implícita. Se o proprietário aceitar limites, registrar COMPLETE_WITH_LIMITATIONS conforme contrato. Não modificar o status geral da V3.4 antes da saída DFL6.

Parar para revisão do proprietário ao concluir a etapa ou correção autorizada. Não iniciar a seguinte sem autorização quando a política da etapa exige revisão. Bloqueio humano significa dependência externa realmente incontornável (permissão, hardware indisponível, ação/aceite exclusivo do proprietário), não erro corrigível, Action em andamento ou teste falho. Se limite de contexto/ferramenta impedir continuar, informar interrupção técnica e ponto de retomada sem fingir conclusão.

## 8. Descoberta do estado vivo

O ponto de entrada é `docs/SANDBOX_PROJECT_EVALUATOR_HANDOFF.md`; a seção mais recente é uma fotografia, não um substituto para leitura remota. Para V3.4, verificar também `docs/V3_4_DFL_CONTINUATION.md` e o contrato. Em caso de estado concorrente, esta política continua vigente independentemente de qual candidato esteja sendo testado. Histórico e checkpoints aprovados devem permanecer recuperáveis.
