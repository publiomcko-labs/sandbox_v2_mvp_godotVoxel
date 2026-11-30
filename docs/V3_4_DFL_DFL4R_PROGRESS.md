# DFL4-R — estado de implementação

Baseline: `8156f5577da24a6ba3fa82246e37a116e7a383e1`. Nova arquitetura após FAIL humano; status **IN_PROGRESS**, nenhum gate R1–R7 aprovado nesta revisão.

## Checkpoint G2.0

- Substituída a escolha de rotas por pontuação de waypoint por proposta SDF local: apoio, descida, head presente, ocupação causal, UNKNOWN explícito.
- Novo segmento só pode nascer depois de molhar o anterior. O componente de descoberta não recebe/possui litros; Core mantém o ledger.
- Limite de 64 segmentos ainda presente no Core anterior; `gravity_continuation_required` é trabalho pendente, jamais resultado de equilíbrio. **G2 ainda não concluído.**
- G1 anexo, G3 bacia/spill autônomo, G4 topologia transacional e G5 render baseado em ocupação ainda não concluídos.

Next: compilar GCC/MSVC, revisar estrutura de reaches continuáveis, classificador de anexo/bacia, fill-spill-merge sem edições sucessivas, e renderer físico; validar R1–R7 em GPU antes de liberar launcher.
