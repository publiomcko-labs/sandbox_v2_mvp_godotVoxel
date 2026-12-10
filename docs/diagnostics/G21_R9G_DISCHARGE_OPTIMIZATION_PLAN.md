# G21.1-R9-G — otimização de movimento e descarga subterrânea

**Estado:** PLANO_DOCUMENTADO / HOLD_ORCHESTRATOR_REVIEW.  
**Branch:** `exp/v3-reservoir-parcels`.  
**Baseline de execução:** `31f9c29ee7d364015e3baadf583bdc22ecad2033`.  
**HEAD de planejamento:** `3c20dd280806f2a610c22d8d4c1bc2eeb88e0e99`.  
**Origem:** [R9-F diagnóstico](G21_R9F_48608249352_DISCHARGE_PERFORMANCE.md), Action 48608249352, artefato 16462147664; confirmação humana de emissão para a caverna seguida de travamento.  
**Regras CI:** [protocolo §5.1](../SANDBOX_PROJECT_ORCHESTRATOR.md#51-prioridade-de-eficiência-do-ci--determinação-do-proprietário-2026-12-10).

## 1. Objetivo e fatos

Manter a descarga recuperada E3/E4, conservar propriedade e massa, recuperar fluidez em queda livre, passagens confinadas e formação de reservatórios. Não reintroduzir crescimento indevido de B para mascarar a descarga. O usuário solicita documentar as otimizações de queda livre, agrupamento pós-passagem e contatos repetidos.

R9-F: recuperação aos 438.05s; emissão própria B 3870L e relay 239150L; retenção direta externa medida 3312L em dez owners vivos. Gate original 193229/193276L e 5L de retorno interno continuam FAIL. A localização exata de cada reservatório na caverna visível ainda não está certificada; o proprietário observou água entrando na abertura. Não promover pin nem DFL5.

| Mediana observada | Antes da recuperação (282–436s) | Regime final (650–883s) |
|---|---:|---:|
| FPS | 42 | 3 |
| Parcelas | 55 | 511 |
| Owners | 3 | 21 |
| Step | 23.75 ms | 87.03 ms |
| Motion | 15.37 ms | 75.05 ms |
| Survey | 4.58 ms | 7.06 ms |
| Consultas SDF exportadas | 29057 | 287770.5 |

Primeira saturação 512 parcelas aos 713.6s. Ao final 496 parcelas de B, 434 com relay_hops>0, 214 de até 5L (global), 112 settling uncertified. Último step: 464 colisões, 462 contatos bloqueados, 89 tentativas de coalescência, zero merges. Contadores acumulados de rejeição de coalescência não equivalem a parcelas únicas. SDF/step e SDF/frame não são métricas intercambiáveis. Comparar R9-D/R9-F com carga diferente não demonstra aceleração por si só.

**Hipótese prioritária:** custo por parcela aumenta com distância percorrida, contato e repetição de testes; excesso de pequenas parcelas amplifica custo. A causa quantitativa por classe (superfície, voo, caverna, contato, relay) ainda não foi medida. Não atribuir o problema exclusivamente ao target 1L, pois relay domina a descarga. Overhead dos diagnósticos R9-F é hipótese separada.

## 2. Leitura do mecanismo atual

- `native/src/fluids/rpl1_motion.hpp`, MotionCore::step: dt<=0.05s, pressão projetada por parcela, gravidade, limite energético, suporte e normal. A rotina de pressão é mais extensa quando há suporte. Sweep em segmentos de até .020m no modo stream growth; .015m no outro modo; >256 segmentos deferem trabalho. Cada body_state usa 17 amostras lógicas (centro, extremos e diagonais), margem e política Solid/Unknown. Um metro por tick implica 50 segmentos e cerca de 850 amostras lógicas na passagem normal, antes de refinamento, cache, suporte, energia, forma e retenção. Não confundir com 850 acessos físicos ao Voxel Tools. Refinamentos 2/4/8, reseating e narrowing aumentam custo junto ao terreno.
- body_state explicita que distância SDF não prova residência de chunks. Uma amostra conhecida no centro não certifica a região desconhecida. make_cached_sampler usa chave milimétrica+revisão, cache somente durante o tick; existe RevisionedVoxelProbe no adaptador Native com cache de tiles e métricas de aquisição. Não inventar um segundo terreno/streamer.
- `native/src/fluids/rpl2_basins.hpp`: MotionCore::step recebe guard de emissão adaptativa; formação usa candidatos de retenção em regiões, seleção limitada e provas geométricas. Coalescência local já rotativa, 6/20 merges e 24/88 tentativas conforme densidade, com checagens de material, origem, pose, velocidade e contato. coalesce_supported prova forma e sweep, energia e não sobreposição, com guardas de proveniência. Rejeição pode consumir trabalho repetidamente mesmo em pares equivalentes. Há conciliação de velocidade bloqueada após 12 ticks; não reimplementar ou eliminar essa física inadvertidamente.
- `native/src/v3_world_session.cpp`: tick físico 50ms; até 3 ticks/frame, backlog limitado a 150ms. Voxel Tools fornece amostragem real revisionada e halo. Reduzir dt efetivo ou esconder água não é solução de desempenho.

## 3. Arquitetura proposta

Classificação dinâmica, por parcela e passo, não pelo rótulo caverna/superfície ou distância da câmera:

1. **FREE_FLIGHT_CERTIFIED:** volume varrido comprovadamente em ar conhecido, sem suporte/confinamento e sem interação que exija tratamento detalhado; otimização de prova geométrica, não outro integrador.
2. **NEAR_TERRAIN / SUPPORTED:** usar solver existente, inclusive refinamento 17 pontos, energia e pressão.
3. **BLOCKED_CONTACT:** solver existente, com reuso seguro de provas e orçamento de tentativas dispendiosas; nunca congelar uma partícula fisicamente móvel por heurística.
4. **UNKNOWN / WORK_DEFERRED:** preservar estado, propriedade e política de suspensão/retomada. Não inferir vazio ou aceitar passagem sem residência.
5. **SETTLING / RETAINED:** processos de contato e certificação existentes. Somente volume comprovado e debitado atomicamente pode passar a estático.

Fluxo: nascimento/relay certificado → classificar → prova rápida se elegível, senão sweep atual → atualizar estado de movimento e retenção → considerar coalescência certificada quando há espaço → absorver/formar owner independente apenas com prova física → ledger. Nunca saltar contato, propriedade, absorção, energia, proveniência ou pose imutável para acelerar.

## 4. Ordem de execução e entregáveis

### G0 — reduzir custo do CI

Antes de outra campanha longa, executar protocolo §5.1: inventariar durações de fila/build/run, pin de compilador/SDK e flags; piloto cache local persistente limitado, binários de baselines históricos por hash transitivo, verificação de SHA-256 e manifests. Preservar worktree/runners, não criar custo pago, não executar limpeza destrutiva. Testar cache frio/quente e invalidação por fonte, header, fixture, flags e toolchain. Paralelizar apenas jobs realmente independentes e respeitar runner interativo. Repetir exclusivamente gates afetados; não importar PASS de inputs diferentes. Publicar relatório de economia medida.

### G1 — perfil causal focal

Instrumentar agregados de custo por fase com baixo overhead e feature flag ON/OFF (sem I/O por consulta); contadores SDF lógicas/cache misses/acesso voxel, body_state, refinamento, normais, pressão, morph, coalesce/reject, retenção, relay/birth, integração; tempo inclusivo/exclusivo sem dupla contagem. Classificar cada parcela por suporte, distância percorrida, clearance, contato, estado, volume em faixas (1–5/6–20/>20L), origem direta/relay e hops; correlacionar com quantidade e idade em trânsito. Separar caso aéreo e caverna por condição física, não pelo Y isolado.

Fixtures determinísticas CPU: queda vertical ampla (1/64/128/512 parcelas, isoladas de efeitos de fronteira), corredor amplo subterrâneo equivalente, gargalo curvo/estreito com bordas, plano inclinado, chão com contato repetitivo, mistura em túnel e bolsão receptor, teto/paredes finos, região UNKNOWN e edição. Usar C2/E4 já qualificados, fluxo direto e relay real em cenário integrado; o stress sintético não substitui terreno humano. Reproduzir 512 slots com carga igual e registrar a distribuição; não afirmar replay exato do estado R9-F a partir de snapshot parcial. Se dados completos de captura necessários não existirem, coletar apenas o recorte focal necessário com custo limitado.

Repetir pares de workloads idênticos no mesmo host e toolchain, aquecimento fixo, mediana/p95, ≥3 repetições propostas. Comparar diagnóstico ON/OFF com mesmos inputs; medir custo de exportação/trace separado. Emitir JSON/CSV agregados, logs e tabela de gargalos. G1 decide se ordem G2a/G2b/G2c deve mudar por medição, sem ampliar escopo.

### G2a — sweep rápido certificado em ar conhecido (prioridade inicial)

Preservar dt, integração gravitacional, pressão, energia, forma e política de eventos. Reduzir apenas provas geométricas redundantes. Uma possibilidade é demonstrar clearance conservador do corpo varrido por cápsula/esfera envolvente: R=max(semieixos) é limite geométrico quando forma não muda; para trecho de comprimento d a partir do centro conhecido c, exigir limite inferior de SDF em toda a região > margem. Se houver limite Lipschitz L verificável, basta demonstrar SDF(c) - erro - L*(R+d) > margem (ou prova por trechos equivalentes). Isso é hipótese de algoritmo, não declaração de que o SDF voxel interpolado é globalmente 1-Lipschitz. Para interpolação/quantização de Voxel Tools, derivar limite conservador verificável por célula/tile, por gradiente ou bounds de amostras, incluindo erro e seams. Se não houver prova útil, não usar o atalho. Exigir também cobertura residente de TODA a cápsula, revisão e geração/residência atuais, e compatibilidade com o tratamento de outras parcelas/owners/contatos do passo. A verificação deve ser obtida via adaptador da autoridade existente, não por amostras presumidas ou outro streamer.

Inicialmente limitar ao mesmo passo de 50ms, sem alongar o timestep, sem permitir ultrapassar guardas de orçamento >256 ou alterar ordem de eventos. O fallback usa exatamente o solver original se algum requisito não for comprovado (incluindo ausência de interface de cobertura no sampler). Manter validação de forma/energia/retention e endpoints; nenhuma alteração de geometria durante atalho. Não reutilizar normal de uma face para uma parede diferente. Não saltar sobre superfície fina, mudança de suporte, água/owner, fronteira de tile ou chunk UNKNOWN. Teste diferencial ON/OFF de trajetória, colisões, suporte, contato, chegada, ledger e energia; equivalência de estados discretos e tolerância numérica derivada da precisão, documentada antes da medição. Medir consultas evitadas, taxa fast/fallback e custo da própria prova. Implementar atrás de flag até qualificar.

### G2b — reduzir número de pequenas parcelas sem alterar passagem

Não elevar indiscriminadamente target 1L na boca estreita nem limite global 512. Medir geração por emissão direta, relay, split e vida pós-saída, identificar gargalo real. Após saída em região livre conhecida, priorizar pares compatíveis e em contato, usando broadphase existente; antecipar filtros baratos de material, source, pose/version, relay_origin, hops (quando relevante à proveniência), revisão, distância, velocidade, estado/energia, split lineage. Separar rejeições baratas de provas custosas. Investigar aproveitamento de `coalesce_supported` para parcels livres, sem presumir que merge apoiado serve para queda. Se for necessária forma de merge em voo, provar swept deformation desde ambos os pais, corpo resultante, espaço conhecido, não interpenetração, propriedade, volume inteiro e momento/energia conforme contrato; sem aumento de energia, sem teleporte, sem perder prova de origem. Não combinar proveniências incompatíveis nem criar contabilidade artificial de chegada. Confirmed_departure/receipts precisam conservar validade sob merge/split; não transferir prova de um pai ao outro sem justificativa.

Deduplicar candidatos, limitar tentativas por patch e manter justiça. Uma possível segunda intervenção, apenas se perfil indicar: lote de relay/emissão de volume maior, adaptado à clearance real e capacidade de débito sem excesso; prova de nascimento e rota mantidas. Não criar acúmulo oculto ou buffer sem proprietário, nem atrasar indefinidamente emissão. Volume emitido por tempo simulado e retido, água móvel e número de parcelas devem ser comparados conjuntamente. Testes em gargalo/túnel, queda ampla, mistura de origem, deformação, sobreposição, retorno interno, slot pressure; reduzir objetos sem perda de água ou vazão.

### G2c — evitar repetição improdutiva em contatos e SDF

Investigar chaves de provas negativas por revisão, residência/epoch, pose, eixos, deslocamento proposto, vizinhos/pressão, geração do owner e normal. Somente reusar quando todos os inputs relevantes ainda permitem a MESMA conclusão ou bound conservador. Chave milimétrica existente não autoriza extrapolação sem margem; considerar amostra exata ou limite conservador de quantização. UNKNOWN não vira definitivo: invalidar em carregamento/edição, revisão, movimento, alteração de pressão/forma/peer; fallback e oportunidade justa de retomar. Sem cache persistente de ponteiro de tile descarregado, sem leitura de dados obsoletos. Limitar memória, medir hit/miss e latência. Reutilizar cache/tile/certificate existente primeiro.

Adiar somente tentativas caras redundantes de morph/coalesce/reprobe com inputs demonstravelmente invariantes, não toda integração da gravidade. Separar bloqueio geométrico de falta de orçamento; reativar imediatamente por alteração relevante, com retry justo e limite verificável. Não alterar normal/pressão/velocidade para forçar idle. Preservar a conciliação de velocidade bloqueada já implementada. Testar partícula estacionária que se libera após edição, carregamento, deslocamento de vizinho, mudança de pressão ou nível; evitar starvation e água eternamente imóvel sem prova. Avaliar retenção e absorção somente se custo/idade medidos justificarem: reusar contatos e fila local sem relaxar geometria, idade, owner e ledger.

### G3 — qualificação focal combinada

Aplicar uma otimização isolada por vez, medir baseline/off/on com mesmos workloads, depois combinação (interações e regressões). Testes E3 capturado, E4 independente em aberto/túnel, adversariais de revisão/UNKNOWN/peer/fairness, Core relevante, narrow passage, energia, retenção e provenance. Ativar configuração candidata somente após PASS. Priorizar teste CPU e replay GPU curto e representativo; não repetir toda R9-F a cada alteração. Reuso de builds/gates segundo G0. Registrar qualquer diferença funcional; não esconder divergência sob média de FPS.

### G4 — validação integrada e aceite

Uma campanha integrada quando candidatos focais passarem: Core/estrutural, Native e Human37 GPU real, mesma fixture, seed, horários, stress10x, horizonte ≥882.75s, gate 193276L e critérios originais. Comparar também 1x representativo quando aplicável. Custo do CI e do runtime separados. Verificar capacidade de B e C, emissão própria e relay, chegada e retenção causal fora de B/C, identidade espacial da caverna, visual de fluxo, número/idade de parcels, saturação, SDF, frame time p95, simulado por tempo de parede. Investigar separadamente os 47L faltantes, 5L de retorno interno e confirmed_departure=0 (não confundir testemunha terminal de um parcel com retenção de outro). Nenhuma promoção com gates pendentes. Requer aceite humano.

## 5. Metas de engenharia propostas (não resultados nem novos gates normativos)

No regime de stress comparável: reduzir inicialmente em ≥50% consultas do sweep em casos amplos certificados; reduzir p95 de motion/step e quantidade/idade de microparcelas sem sacrificar débit ou retenção; no alvo combinado buscar evitar saturação sustentada de 512 e elevar FPS de 3 para ≥15, aspirando recuperar a ordem de 42 FPS pré-descarga. A meta de 15 FPS é intermediária diagnóstica, NÃO substitui PERF-60/critério original nem garante aceite. Medir tempo de simulação/parede e não apenas FPS, contabilizar custo de renderização e diagnóstico. Se trajetória, eventos, massa, energia ou segurança divergirem, rejeitar otimização mesmo com ganho. Ganhos quantitativos não estão demonstrados; ajustar priorização após G1, não relaxar gates.

## 6. Restrições e retomada

Core C++20, SDF Voxel Tools única autoridade, UNKNOWN nunca ar, revisão/residência/owner válidos, ledger inteiro exato por material, nenhuma sobreposição/duplicação, nenhuma perda ou teleportação, nenhuma alteração no dt/gate para aparentar desempenho. Manter a descarga E3/E4 e o agendamento justo, não aumentar limite de parcels como correção, não congelar água móvel por câmera. Documentar diffs, SHAs, artefatos, métricas e limitações. Não modificar main ou branches históricas, pin/DFL5.

Próxima execução: G0 e G1, medir e selecionar intervenção. Nenhuma modificação funcional ou Action iniciada por este plano. Esta etapa documenta propostas, não aprova desempenho. HOLD_ORCHESTRATOR_REVIEW.
