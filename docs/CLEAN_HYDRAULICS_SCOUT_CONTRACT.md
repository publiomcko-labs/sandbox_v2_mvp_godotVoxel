# SCOUT-0 — contrato proposto
Base LEDGER: ba06f4ad0b20315e002cbd3e384c2eafad995a1c.
Status: SCOUT-0 aprovado pelo proprietário; SCOUT-1A–D PASS informado pelo executor local MSVC.

## Escopo
Explorador genérico de massa zero, por evento de boca certificada/revisão/receptor. Não possui saldo, não debita LEDGER, não cria reservatório nem link. Mods fornecem parâmetros físicos validados; nenhuma identidade de fluido hardcoded. Sem oceano implícito. Resultado observacional até integração.

## Inventário
Consultados na branch exp/v3-scout-transfer-links: docs/V3_4_DFL_SCOUT_TRANSFER_PROPOSAL.md, docs/V3_4_DFL_SCOUT0_RESULTS.md, início de native/src/fluids/scout_link.hpp e scout_terrain_adapter.hpp. Reutilizar conceitos de balística, deslizamento, eventos, retomada, telemetria. Não importar headers RPL, Graph, AABB como receptor, critério de poço plano, leis provisórias de vazão ou chaves incompletas. Shadow histórico rev7 encontrou receptor em 108 passos/958 consultas, 16,30 m, 22,4 s, largura 1,5 m, ~8,3 ms; não é comparação de equivalência nem baseline Clean. Consultados na branch Clean path.hpp, geometry.hpp, dependencies.hpp: SegmentProof em grade 1/16 m, caixas fechadas e classificação trilinear conservadora, dependências de raízes. SegmentProof certifica segmento reto, não arco balístico nem volume de canal; ampliar prova antes de usar nesses casos.

## Contratos
- Estado explícito Running, PendingUnknown, Stale, ResourceLimit, ClosedMouth, ReceiverCandidate, PitCandidate, SinkCandidate, Unresolved. Orçamento de chamada esgotado significa Running, não falha terminal. Candidatos não autorizam transporte.
- Partida em boca e normal fornecidas por certificado válido; posição, velocidade, gravidade e parâmetros finitos e limitados. Passo espacial determinístico, independente de frame dt; candidato inicial 0,25 m. Balística analítica; provar envelope do arco, incluindo erro de quantização e curvatura, não apenas corda. Não aceitar caminho se envelope inconclusivo; refinar até limite e suspender/concluir inconclusivo.
- Contato: localizar intervalo conservador de primeiro contato; normal derivada do interpolante com guarda de degeneração, projetar gravidade e velocidade tangencial, atrito configurável. Não atravessar sólido/MIXED. Deslizamento exige caminho livre certificado com margem; repouso gera apenas PitCandidate, nunca poço fechado. Piso plano aberto, saliência e fissura exigem controles negativos.
- Receptor: domínio certificado, pertencimento real e nível compatível, excluir origem; verificar primeiro encontro ao longo do caminho, não apenas endpoint. Sumidouro explícito autorizado externamente. UNKNOWN bloqueia progresso e resultado utilizável.
- Registrar todas as raízes SDF consultadas, inclusive contatos, normais, sondas laterais e provas negativas, com halo implícito nos oito cantos. Revisão global conservadora, disponibilidade independente; antes de retomar após descarga revalidar dependências anteriores; alteração de bytes invalida mesmo na mesma revisão. Sem publicação obsoleta.
- Medir comprimento, tempo modelado, velocidade e seção inferior certificada. Folga SDF pontual não prova largura; seção requer provas de conectividade/área. Sem lei de vazão nesta fase.
- Limites iniciais propostos: 400 m, 20000 passos, 32768 raízes por trabalho, 4096 operações por chamada, meta 2 ms/frame compartilhada, 128 MiB global, 16 ativos/256 pendentes compartilhados com DOM; validar limites e escalonamento, sem garantia global antecipada. Nenhuma consulta recorrente em repouso.

## Sequência
SCOUT-1: tipos, parâmetros, estados e prova incremental de caminho reto/envelope; testes sintéticos de parede fina, diagonal, UNKNOWN, revisão, quantização e orçamento.
SCOUT-2: balística, primeiro contato, deslizamento, desprendimento e candidatos de repouso; testes analíticos e controles negativos.
SCOUT-3: receptor/domínio, sumidouro explícito, seção conservadora e dependências completas; sem autorização de links.
SCOUT-4: agendamento por evento, suspensão/revalidação, limites, telemetria e determinismo entre budgets.
SCOUT-5: adaptador real GEO/DOM, executor automatizado isolado, fixtures Clean e medição temporal; nenhuma alteração hidráulica ativa.
SCOUT-6: certificação consolidada e checkpoint; integração física posterior.

Aceite: zero caminho falsamente livre nos controles, zero avanço em UNKNOWN, zero resultado utilizável obsoleto, zero alteração de massa, mesmos resultados para budgets distintos, limites e métricas explícitos. Não repetir GEO/DOM/LEDGER sem dependência alterada. Testes C++20 MSVC e GCC quando disponível; não afirmar dual sem execução. Nenhuma mudança DLL até adaptador real.

## SCOUT-1 fechamento parcial
A–D aprovados por feedback local. C corrigido em d7d8778 (extremos quadráticos); D abf671b4 subdivisão limitada. Sem logs agregados ou GCC. Provas não autorizam transporte; retomada após UNKNOWN exige revalidação externa ainda pendente. SCOUT-2 inicia cinemática sem integração ativa.


## SCOUT-2F14 R1 — fechamento sintético
PASS 29/29 compiler=cl.exe conforme saída local fornecida pelo proprietário. Executor corrigido em 03ea8e40de6a28556b30a2abe830deb7ff18f215 para stderr nativo. Evidências locais worlds/scout_certifications/20261219_153637_044; recibos e logs ainda não publicados, GCC não executado. Preservar limitações do pré-fechamento: recuperação aproximada a partir de âncora livre, suporte planar intrarraiz, desprendimento sem trajetória integrada completa. Não há autorização de transporte nem integração ativa. Próxima ação SCOUT-3A: receptor/domínio certificado, exclusão da origem e primeiro encontro ao longo do caminho; depois 3B sumidouro explícito, 3C seção conservadora, 3D dependências completas, 3E consolidação. Não repetir SCOUT-2 sem alteração de dependência.


## SCOUT-3E — fechamento sintético
PASS 36/36 compiler=cl.exe conforme saída fornecida pelo proprietário. Evidências locais worlds/scout_certifications/20261219_172034_770; logs e recibos não publicados, GCC não executado. Preservar limitações SCOUT-3A–D: candidatos observacionais, fronteiras numéricas não certificadas, seção axial local, ordenação conjunta e integração obrigatória das dependências pendentes. Próxima ação SCOUT-4 conforme contrato, sem LINKS ou alteração de massa.


## SCOUT-4E — fechamento sintético
PASS 40/40 compiler=cl.exe conforme saída do proprietário, worlds/scout_certifications/20261219_172805_232. Logs locais não autenticados remotamente; GCC não executado. Próxima etapa SCOUT-5: integrar controlador, GEO, DOM, dependências e orçamento; corrigir excesso de pendentes na suspensão, identidade de reservas, bypass booleano e compartilhamento efetivo de recursos antes de certificação final. Preservar mod-first, massa zero e ausência de autoridade de transporte. Não antecipar LINKS.


## SCOUT-5 — arbitragem e progresso
Ambiguidade de precedência receptor/sumidouro não equivale a ausência de destino. Refinar intervalos temporalmente em ordem crescente, preservar cursor entre frames, distinguir indisponibilidade de geometria de limite computacional e ambiguidade residual. Não publicar candidato posterior enquanto anterior for possível. Retomar por evento relevante ou orçamento disponível, sem polling infinito; esgotamento definitivo registra diagnóstico e conserva massa na origem. Testar encontro simultâneo, destinos separados, desconhecido anterior, retomada e ausência de starvation. Recuperação aproximada não autoriza transporte. Esta política é requisito de implementação, não evidência de funcionalidade já integrada.
