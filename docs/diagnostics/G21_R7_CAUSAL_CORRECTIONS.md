# G21.1-R7 — execução corretiva em estágios

Base 2aa42bbcb26b02a27439930ffa0cb83a85e7344f. Referência causal: [revisão Human37](G21_R7_FLOW_HUMAN37_48193474222_CAUSAL_REVIEW.md). HOLD_ORCHESTRATOR_REVIEW. Todos os gates abaixo exigem candidato identificado; não promover o pin.

## A — interface e pressão de capacidade (candidato publicado, testes pendentes)

- `g21_wet_owned_top`: usar topo certificado exclusivo, limitado pelo nível real do chamador; manter clamp legado pela crista quando não houver reserva exclusiva.
- Selecionar sementes de seção por boca submersa corrente; outras bocas secas/pendentes não vetam a seção. SDF/índices/revisão continuam obrigatórios. Uma única transferência conservativa por par em cada turno evita duplicar débitos; ainda não agrega vazões de seções físicas múltiplas comprovadamente disjuntas. Contatos sem boca nomeada seguem o caminho existente. Nenhuma transferência por passagem seca.
- Receptor cheio: provar seção molhada antes de solicitar trabalho de expansão, sem creditar massa. Manter demanda de survey enquanto o par/revisão/gerações/massas permanecem iguais; revalidar se mudarem. Dormência sem repetição de sondagens no estado estável. A prova do novo volume permanece indispensável.
- Veto hidráulico barato por boca antes do relay: revisão, selo, UNKNOWN, seção/rota, crista, afogamento e diferença de nível. Não remover as guardas finais de MotionCore. Não cachear falhas de pose ou SDF como permanentes.
- Focais em test_g21_micro_publication: seções acima da crista com reserva exclusiva; pares com boca alta seca e pendente + boca baixa molhada, ambos sentidos, barreira e UNKNOWN; demanda de receptor cheio, sono sem sondagens repetidas, retomada após liberar room. Preservar regressões anteriores; Core e estrutural disparados pelo push. Não confundir liberação de room no fixture com expansão geométrica natural.
- Limite: não resolve ainda a publicação estagnada de C em terreno real; investigar cursor/owner-bracket com provas de invalidação antes de alterar política de reset. Não relaxar geração, exclusividade, SDF, volume nem limiares.

## B — seção de emissão adaptativa (pendente)

Implementar recertificação local da seção, crista invariável, diante de mudança de domínio/pose internalizada; validar aproximação molhada, trajetória 3D e envelope da parcela, travessia externa com prova de geração e contato real. Manter identidade/proveniência e testemunha por parcela; impedir reuso de pose invalidada. Testes de emissão normal sustentada, retorno interno/externo, chegada e absorção parcial. Evitar mera elevação Y e teleportes.

## C — fronteira hidráulica interna e caverna (pendente)

Reproduzir primeiro duas depressões conectadas por soleira seca dentro do mesmo raio de busca. Introduzir separador hidráulico na expansão, não parede artificial ou limite arbitrário de raio. Só formar dono a jusante por chegada física e certificado; liberar conexão submersa e fusão justificadas. Testar região desconhecida, caverna isolada e cavidade realmente comunicante. Recuperar coordenadas/footprints do cenário real antes de atribuir mudança volumétrica ao túnel.

## D — qualificação integrada (pendente)

Tratar dívida de frontier e custo residual com métricas e testes causais; GCC/MSVC, estrutural, Native uma única vez no runtime final, Human37 GPU único. Gate oficial inalterado. Não executar GPU enquanto A/B/C não tiverem testes suficientes. Nenhuma aceitação automática.

### A — follow-up after 48285834587 / 48285834618

Structural GCC/MSVC PASS; causal MSVC PASS including mixed wet/dry/pending passages 45 L in each direction, solid/UNKNOWN 0 L, full receiver sleep/wake 100 L, cold probes 0, exact ledger. GCC causal compile stopped at -Werror=misleading-indentation in new test; no runtime result. Five dependent jobs skipped. Corrected only the formatting of the offending return statement. Dedicated retry runs causal GCC and all previously skipped jobs from the unchanged Core workflow, verifies exact diff plus prior MSVC and structural successful receipts. Push marker suppresses duplicated standard Core/structural jobs because this dedicated campaign covers the complete outstanding gate. No Native or GPU. Stage B must start only after retry PASS, with fresh HEAD verification. HOLD_ORCHESTRATOR_REVIEW.

### A — segundo retry: recibos sem checkout local

Action 48289792184: causal GCC 148253933395 PASS (45 L em cada sentido, solid/UNKNOWN 0, full wake 100 L e cold probes 0, horizontal normal 2878 L acima da crista e 1 L emitido, ledger exato; todos cinco focais PASS). Job de recibos 148253932756 FAIL por Git dubious ownership, antes de qualquer validação de recibo, não reprovação física. Cinco dependentes skipped. Novo workflow usa GitHub REST para confirmar diffs exatos e os quatro jobs PASS (dois causais, dois estruturais) sem checkout/Git local no gate. Executa apenas cinco regressões pendentes, com checkout do candidato e358c034fff01efc104393d7c6156e2701b5871e. Nenhuma alteração funcional/teste. Não afirmar expansão natural de C comprovada. HOLD_ORCHESTRATOR_REVIEW.

## A gate approved; B first local candidate

A 48292810482 PASS 6/6, candidate e358c034fff01efc104393d7c6156e2701b5871e, orchestration 863e58245e354ba11e2d43490feeb8cc46172750. Four causal/structural receipts revalidated. User authorized focal-only intermediate validation; full Core/structural deferred until B/C/D integrated. B candidate implements bounded local reposition after internal seal or renewed internalization of an already adapted pose. Fixed crest and Q width, same outlet ID; local SDF and wet owned approach, conservative wet-prism/body check at actual birth and stream growth; original terminal witness preserved per parcel with pose version, no cross-version coalescence, old returns cannot seal new pose; adapted birth velocity respects available head. Retry on revision/generation/pose/head change or UNKNOWN cadence, no remote teleport. Limitations: first implementation only reacts to observed seal or adapted pose, does not proactively recertify all original mouths; no proven full C arrival or natural expansion; current test is synthetic, actual route/arrival and per-tick evidence remain pending. Historical edit revisions conservatively cannot use an older immutable witness for a new departure. Focal MSVC only, full gate deferred; no Native/GPU. HOLD_ORCHESTRATOR_REVIEW.

## B focal approved; C1 internal drop candidate

Action 48301008371 PASS on fa3ffd6: 302 L emitted, local exit +0.266667 m, original sill .4 m, ledger exact, solid/UNKNOWN controls. Four historical workflows also passed; full Core/structural deliberately deferred. C1 now profiles newly connected lower columns inside a completed nonvirtual, nonjoint trial before admitting more radius or publishing a larger retained C(h). The prior connected cut must exist; the downstream column must be new and reach >=5 cm below that cut. Use actual parent route and measured SDF bed crest at/above prior cut (5 mm tolerance), actual lower witness at the end of the route, no extrapolated 1.5 m ray and no synthetic wall. Same bounded G20 exterior proof/refinement, separate queue so hydraulic candidates are never admitted as computational frontier edges. Once proved, normal physical-open bracket and spill-volume integrator preserve upstream prefix and only extend its columns. Existing full raised-path and minimum-birth guards remain; no proof relaxation. Ordinary communicating geometry already in lower prefix and joint/virtual geometry remain unchanged. Focal MSVC only (four controls: finite internal depression, communicating floor, rock separator, UNKNOWN). C1 scope: first-cut shallow controls, same-XZ vertically stacked pockets, roofs preventing full raised path, exact cave geometry, autonomous downstream formation and multi-mouth dedup remain to qualify. No actual C arrival claim. Full runtime regression, native and GPU deferred to end of B/C/D. HOLD_ORCHESTRATOR_REVIEW.
