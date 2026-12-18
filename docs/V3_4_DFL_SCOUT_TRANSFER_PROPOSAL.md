# V3.4 — Proposta: bacias, links de transferência e explorador gravitacional

Data: 2026-12-17. **Estado: PROPOSED / NOT_AUTHORIZED.** Documento de proposta, sem alteração de contrato e sem promoção. Existe um protótipo isolado (`native/src/fluids/scout_link.hpp`, `tests/v3/test_scout_link.cpp`) com resultados em [V3_4_DFL_SCOUT0_RESULTS.md](V3_4_DFL_SCOUT0_RESULTS.md); ele não integra com a RPL. Não substitui RPL3-R14, G21 nem o contrato DFL; só passa a ser norma se o proprietário autorizar explicitamente uma unidade de implementação.

> **Procedência e limites.** Escrito a partir da leitura dos documentos de `exp/v3-reservoir-parcels` (V3_4_FLUID_HISTORY, V3_4_DFL_RPL_PROPOSAL, RPL3_R14_RESULTS, RPL3_R14_G21_PLAN, RPL3_R14_HUMAN_REVIEW) e de uma conversa de projeto com o proprietário. **O código C++ (`rpl0_core.hpp`, `rpl2_basins.hpp` etc.) não foi lido.** Estimativas de custo abaixo são hipóteses a medir, não resultados. Onde este documento afirma o que a RPL "faz", vale o que está nos documentos citados; confirmar no código antes de implementar.

## 1. Problema

Relato do proprietário (2026-12-17): o formato atual não se comporta como líquido deveria, falha em desempenho, e o custo se concentra na **busca por bocas de vazão** e no **vazamento** (transporte da água depois que a boca é encontrada).

Evidência registrada nos documentos:
- G21 (§1): bacia B recebe 80666 L, armazena 79468 L = capacidade certificada, e passa a descartar/limitar absorção; duas bocas em `PARCEL_BUDGET_OR_SPATIAL_BACKPRESSURE`; passo de movimento 38,6 ms e 42179 consultas no tick final.
- Histórico (V3_4_FLUID_HISTORY): ~15 s até aparecer água e atraso no início do preenchimento pós-edição.
- RPL_PROPOSAL §1: o custo da RPL menor que o do DFL4-R "NÃO demonstrado"; a complexidade migra para colisões, ocupação/pressão e formação de bacia.

**Hipótese deste documento:** quatro linhas aposentadas e a RPL pedem a uma única representação que cumpra três papéis com requisitos diferentes — água parada, transferência/transbordamento e aparência do fluxo — e por isso cada linha acertou um papel e quebrou outro. Na RPL as parcelas são donas da massa, então conservação e física da água passam a depender do orçamento de movimento (backpressure por parcelas).

## 2. Princípio: três papéis, três contratos

| Papel | Dono da verdade | Custo em repouso | Granularidade |
|---|---|---|---|
| **Água parada** | Reservatório (ID, V inteiro, C(h), h=C⁻¹(V), domínio certificado, revisão) | zero | volume/nível |
| **Transferência e transbordamento** | Link entre reservatórios (taxa Q + fila de trânsito) | O(links ativos) | litros inteiros em fila |
| **Aparência do fluxo** | Camada cosmética (fita/partículas) | só perto da câmera | não possui massa |

Reaproveita sem mudar: certificação de bacia (R14), C(h), soleiras, merge/split (G20.3), dormência (G20.4), ledger inteiro exato, invariante "UNKNOWN não é ar", Voxel Tools como única autoridade de SDF.

## 3. Os três caminhos de um reservatório

Quando um reservatório recebe volume (fonte, link de entrada, edição):
1. **Nível sobe dentro do domínio validado:** só atualiza V e h. Sem busca, sem SDF.
2. **Nível se aproxima do máximo validado** (margem configurável, ex.: último nó de C(h) menos uma banda): agenda a **ampliação de certificação** em fila com orçamento, antes de o nível chegar ao limite. Receber nunca é descartado: se a ampliação ainda não terminou, o volume excedente permanece no reservatório como volume acima do último nó, em estado explícito `PENDING_EXTENSION`, e a taxa de ampliação é que fica atrasada, não a conservação.
3. **Nível alcança uma boca certificada (soleira aberta, carga positiva):** cria/atualiza um **link de transferência** (§5) e a água passa a sair por taxa.

## 4. Explorador gravitacional (scout)

Entidade de **volume zero**: sonda que descobre o caminho e o receptor de um link. Não entra no ledger, não é parcela.

**Quando:** uma vez por boca aberta e por revisão relevante do terreno (criação da boca, edição que intersecta o caminho, mudança do receptor). Nunca por tick.

**Movimento (passo em metros, não em tempo — determinístico e independente de dt):**
1. Partida na boca certificada, v0 pela carga (mesma fórmula C_v·√(2g·Δh) já usada na RPL_PROPOSAL §3), direção da normal de saída.
2. Trechos balísticos analíticos até o primeiro contato SDF.
3. Em contato: escorregamento pela projeção da gravidade no plano tangente (gradiente do SDF), com atrito/perda configuráveis; passo espacial fixo (candidato inicial 0,25–0,5 m).
4. Em queda livre: novo trecho balístico.

**Término (exaustivo):**
| Fim | Resultado |
|---|---|
| Entra no domínio certificado de um reservatório existente abaixo da sua superfície | link para esse reservatório |
| Para em mínimo local sem saída conhecida | **novo reservatório** semente V=0 nesse ponto, certificado uma vez, com orçamento; depois segue o fluxo normal da §3 |
| Atinge oceano (y=0) ou sumidouro definido | link para o sumidouro |
| Entra em região UNKNOWN / não carregada | `PENDING_UNKNOWN`: link sem débito; retoma quando a região for conhecida |
| Excede orçamento de passos por quadro | suspende e retoma incrementalmente (estado serializável) |
| Excede comprimento/tempo máximo | `PENDING_UNRESOLVED`, sem débito, diagnóstico F9 |

**Poços no caminho** viram reservatórios intermediários; o explorador para no primeiro. Quando esse reservatório enche, ele próprio dispara seu explorador. A cascata emerge um elo por vez.

**Medições obrigatórias durante o percurso:** comprimento, velocidade integrada (tempo de trânsito), **folga mínima do SDF** (seção do canal) e lista de blocos/chunks SDF tocados com seus carimbos de revisão.

## 5. Link de transferência

Estrutura (rascunho, não é ABI):
- `source_reservoir`, `source_mouth`, `receiver_id` (ou sumidouro), `revision`
- `path`: polilinha de pontos (e tubo/cápsulas de bounding para invalidação)
- `transit_time`, `channel_capacity` (de seção mínima), `state` (`ACTIVE`, `PENDING_UNKNOWN`, `PENDING_UNRESOLVED`, `INVALIDATED`, `MERGED`)
- `transit_queue`: fila FIFO de `(litros_inteiros, instante_de_chegada)`

**Vazão efetiva:** `Q_link = min(Q_soleira(h), Q_canal(seção_mínima))`, onde `Q_soleira` usa o vertedouro/orifício já definido na RPL_PROPOSAL §3. O que a boca não consegue escoar **permanece na origem e eleva o nível** — consequência física, sem backpressure por contagem de parcelas.

**Conservação:** na origem, débito atômico de litros inteiros com resíduo fracionário determinístico (como já na RPL0); na chegada, crédito atômico no receptor. Entre os dois, a água existe apenas como item de fila, com dono único (o link). Soma exata por material em todo instante (origem + filas + receptores = constante, exceto sumidouros e fontes declaradas).

**Receptor cheio:** não descarta. Ou o receptor estende sua certificação e sobe (§3, caminho 2), ou transborda adiante por um link próprio, ou, se o nível dele alcança a cota da boca de origem, ocorre **merge** (os reservatórios viram um, o link some, itens em fila entregues ao reservatório fundido).

## 6. Invalidação por edição

- Cada link guarda o tubo do caminho e os carimbos de revisão dos blocos SDF tocados. Edição que não intersecta o tubo **não** refaz nada.
- Edição que intersecta: link vai a `INVALIDATED`, um novo explorador é agendado (orçamento). **Itens já na fila terminam no receptor antigo** (já estavam em trânsito); itens novos seguem o caminho novo. Conservação preservada nos dois lados.
- Edição que fecha a boca: o link cessa; o reservatório de origem volta ao caminho 1 (nível sobe) sem inventar saída.
- Edição que cria boca nova ou rebaixa soleira: nova busca de boca (§7) e, se houver, novo link.

## 7. Busca de bocas incremental (Priority-Flood)

A busca por bocas foi citada como custo dominante. Proposta de investigação (a validar contra a certificação adaptativa R14 existente, que não foi relida no código): em vez de recomputar cortes de SDF a cada faixa de nível, manter por reservatório uma **fila de prioridade da borda** ordenada pela cota do fundo (ideia do Priority-Flood; ver Fill-Spill-Merge, Barnes et al. 2021, 2D). A próxima boca candidata é o ponto mais baixo da borda cujo vizinho desce para fora do reservatório. A borda é expandida de forma incremental quando o nível sobe e só é invalidada por edição dentro da área molhada ou da borda. Limite conhecido: a literatura é sobre mapa de elevação 2D; cavernas e saliências exigem a extensão 3D que a certificação R14 já aborda, e a compatibilidade precisa ser verificada no código.

## 8. Camada cosmética

- Fita/spline sobre a polilinha do link, largura crescente com √Q, shader com rolagem; trechos de queda livre como lâmina/gotas; respingo no receptor na chegada dos itens da fila.
- Quantidade de elementos visuais derivada de Q e da distância da câmera. **Nenhum elemento visual possui litro.**
- Opcional, fase posterior: **promoção perto do jogador** do trecho do link a parcelas físicas reais (padrão do A4 para rochas: promover perto, congelar longe), com rebaixamento ao se afastar. Fora de escopo da primeira unidade.
- A superfície do receptor é desenhada a partir do nível real do reservatório, não do link (hipótese para evitar a água "suspensa na margem" observada em ED-DFL; a verificar).

## 9. Relação com linhas existentes

- **ED-DFL (reaches/FIFO):** semelhante na fila de trânsito. Diferença proposta: o caminho vem de um explorador sobre o SDF real, não de descoberta de regiões/reaches; o receptor é sempre um reservatório certificado, e a superfície é desenhada pelo reservatório. Risco: repetir o problema visual do ED-DFL. Mitigar com o teste de §10.
- **RPL:** reaproveita emissor, Q de orifício/vertedouro, certificação de bacia, merge/split, dormência, ledger. Muda quem é dono da massa em trânsito (link, não parcela) e dispensa o transporte contínuo de parcelas em campo distante.
- **G21.1-R (retransmissão volumétrica):** atende o mesmo objetivo (absorção contínua sem teto rígido); este documento propõe a fila de trânsito e o link como mecanismo, e deve ser reconciliado com a §3.7 do G21 antes de qualquer implementação.

## 10. Validação proposta (antes de integrar)

Unidade **isolada**, em C++20 puro sem SceneTree, com SDF analítico, no estilo dos testes `tests/v3/`:
1. Fixtures sintéticas: queda simples, rampa, poço intermediário, canal estreito, boca fechada, UNKNOWN no caminho, oceano.
2. Propriedades: ledger exato sempre; determinismo (mesma seed → mesmo caminho); invalidação só quando o tubo é intersectado; merge ao igualar cotas; nenhum descarte em receptor cheio.
3. **Comparação com a RPL** na fixture gravada `docs/fixtures/rpl3_human_20261203_rev7_edits.json` (e rev36 como regressão): identidade do receptor, tempo de chegada dentro de tolerância a definir, consultas SDF totais, custo em repouso (alvo: zero), latência até a primeira água visível.
4. Só depois: integração real mínima, F9 estendido (estado de links, filas, explorador) e ensaio humano. PASS Core não substitui aceite humano.

## 11. Riscos e perguntas em aberto

- Um único caminho representa a linha central. Fluxo grande que se divide numa crista ou espalha numa laje fica simplificado; aceitar na primeira unidade e avaliar um segundo explorador só diante de ambiguidade real de gradiente.
- Escolha do passo espacial, do atrito e da velocidade de trânsito afeta o tempo de chegada; calibrar pela comparação com a RPL, não por ajuste visual.
- Certificação do reservatório novo criado por poço no caminho pode virar o novo custo dominante; precisa de orçamento e de medição própria.
- Reconciliação com G21.1-R e com o estado `HOLD_HUMAN_FLOW_REVIEW` do ED-DFL.
- Persistência de links e filas em trânsito não é tratada aqui.
- Rios de vazão constante (regime permanente) podem ser links sem fila ativa, com custo zero além da renderização; a formalização fica para depois.

## 12. Não escopo

Sem implementação, sem mudança de contrato DFL, sem promoção de branch, sem mexer em `main`, checkpoints V3.0–V3.3, Bevy ou diagnósticos A6–A8, sem DFL5. Aceite humano permanece `NOT_ISSUED`.

## 13. Referências

- [V3_4_DFL_RPL_PROPOSAL.md](V3_4_DFL_RPL_PROPOSAL.md), [V3_4_FLUID_HISTORY.md](V3_4_FLUID_HISTORY.md)
- [V3_4_DFL_RPL3_R14_G21_PLAN.md](V3_4_DFL_RPL3_R14_G21_PLAN.md), [V3_4_DFL_RPL3_R14_RESULTS.md](V3_4_DFL_RPL3_R14_RESULTS.md)
- Barnes, Callaghan, Wickert (2021), *Fill-Spill-Merge*, Earth Surface Dynamics 9, 105: https://esurf.copernicus.org/articles/9/105/2021/
- Dagenais et al. (2018), *Extended virtual pipes for small-scale shallow water* (já explorado na linha híbrida): https://diglib.eg.org/items/18a6249d-843a-46a7-8f65-54b7baf81405/full
