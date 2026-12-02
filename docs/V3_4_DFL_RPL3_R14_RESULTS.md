# RPL3-R14 — execução e evidências de certificação geométrica adaptativa
Data: 2026-12-02. Branch exclusiva: `exp/v3-reservoir-parcels`.
Estado: `IMPLEMENTATION_AND_GPU_VALIDATION_IN_PROGRESS`. Sem aceite humano.
Especificação normativa: [V3_4_DFL_RPL3_BASIN_CERTIFICATION_PLAN.md](V3_4_DFL_RPL3_BASIN_CERTIFICATION_PLAN.md).

## Ponto de partida preservado
HEAD documental inicial `9a30e6d3e8379da8b53e5a6979fc29d52f8842cf`.
R13 runtime `e2d6738eb4b4c42cc4d5b9428edba4605412d8e3`, Native Action `46858689150` e stress 1x/10x `46860099057` **PASS históricos**. A avaliação humana rev36 não aprovou a R13: C emitiu 6300L, reabsorveu 5225L (82,9365%), microparcelas e possível falsa saída. Arquivo original de 36 edições: `docs/fixtures/rpl3_human_20261202_rev36_edits.json`, seed20261119, última observação humana 233s após edit36.

## Alterações R14 presentes
- Módulo SDF exclusivo de RPL: `native/src/fluids/rpl3_adaptive_certificate.hpp`, `native/src/fluids/rpl3_r14_domain.hpp`; a rotina ED-DFL compartilhada não foi modificada. Leito geométrico a partir da parcela, amostras abaixo e lateralmente com refinamento de interface, UNKNOWN distinto de rock e budget, cache por revisão e janela retangular expandida 12/18/24 células.
- Cada passagem física exige cadeia SDF, crista de controle e perfil do leito exterior medido a partir da própria crista (não borda retangular). Dois ou mais pontos externos devem demonstrar queda persistente além de incerteza. A cópia RPL da sondagem retém todas as soleiras candidatas em vez de descartar todos exceto a mínima de uma banda de 5cm, permitindo escolher a menor **externamente comprovada**.
- Curva de volume da primeira camada escapada é excluída da posse retida; capacidade adicional junto à soleira apenas por amostras SDF do interior conhecido, sem criar volume externo. Alterações físicas da bacia geram recertificação revisionada e renovação conservativa da capacidade; as saídas ficam posicionadas na garganta real, não no fim da janela. Falha de conhecimento preserva owner/litros como PENDING e impede saída falsa.
- Retorno: só classificar retorno externo após cruzamento orientado e trajeto SDF livre. Parcela que nunca saiu e cai de volta ao owner reentra contábil sem virar auto-retorno externo; repetição de recirculação interna sela a boca sem destruir água. F9 separa reabsorção interna, retorno legítimo e candidatos com razões e perfis.
- Replay real GPU: `godot/tests/rpl3_r14_human_replay.gd`, `scripts/rpl3-r14-gpu-windows.ps1`, `.github/workflows/rpl3-r14-replay.yml`, `docs/V3_4_DFL_RPL3_R14_EVALUATION_PIN.json`. Exigem 36 brushes normais, rev36, 233s de observação, F9, amostras SDF/head/retornos e quadro early/late; reproduzem seed/perfis, sem inventar D ou cavidade inundada. R13 1x/10x rodará separadamente na mesma DLL, não mudará o pin R13.

## Evidências e ressalvas
- GCC/MSVC focal R14: Actions `46871022990`, `46871605668`, `46871988295` **PASS**, testam leito SDF, queda real vs horizonte plano, trajetória bloqueada, UNKNOWN, limite/caches.
- RPL0/RPL1/RPL2 GCC/MSVC: Action `46872253147` **PASS** no estágio Core (Native em execução na última consulta). Ensaio focal de multi-soleiras em `test_rpl3_r14.cpp` Action `46872370632` deve ser consultado.
- Ações antigas de Native canceladas por supersedência de commits; não são evidência de FAIL funcional definitivo. R14 ainda **não tem** replay rev36 em GPU nem aceite humano.
- Continuar execução/testes sem falsear os gates; preservar R13 e status `NOT_ISSUED`. Se resultado R14 revelar geometria pendente, registrar motivo geométrico, ajustar e repetir apenas os gates compatíveis. Não promover até prova física integral.
