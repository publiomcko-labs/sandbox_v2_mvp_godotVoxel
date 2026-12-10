# G21.1-R9-A — focal espacial do terreno rev37

Estado IN_PROGRESS; baseline R8 0dcebc9a96887aaab9d8e9ef98ed71d42c3649e5; input histórico raw 16341134472, Native 16342473138, fixture blob b2c72692da9df0f9263993838c07d1080e977727. Instrumentação anterior 4974a3453f752c6b3e2ea08d010d74985a257d68 aprovada 11/11 jobs. Reutilizar DLL e engine R8, sem compilar Native, sem avanço hidráulico e sem alteração dos headers/runtime.

As duas rotas finais possuem 104/75 pontos, terminam perto X133.9798 Z57.63715/59.13715; cristas -0.62130919/-0.61633535 m. Contato físico conhecido B/C final (107.9551,-0.634398,43.46794), separado espacialmente das saídas. Diagnóstico final de B mixed_drop_trial=true, candidates=105, peer_rejected=0, profile_rejected=0, guard_limited=false; não prova ausência de vetos anteriores. Extrator retém contagens do horizontal_frontier e candidatos em cada geração.

Focal: reconstruir SDF autoritativo dos 37 edits, zero ticks; verificar fixture, DLL/engine, comparar 10 testemunhas de piso de cada sufixo com helper de produção (3 mm para arredondamento). Testar corpo isolado de 1 L na altura original e alternativas abaixo do head com scaffold de capacidade observada, sem emitir. Medir grafo regional 3D, XZ=.375/Y=.05 e amostras SDF nas arestas; recibos por banda, regiões dos endpoints e células baixas alcançadas ao elevar head. UNKNOWN separado e fronteira explícita; o grafo não é C(h), domínio certificado, ou owner histórico. Não inventar índices, câmera ou footprints ausentes. Não atribuir caverna à rota apenas por proximidade.

Workflow .github/workflows/g21-r9-a-spatial-focal.yml, runner Windows interativo qualificado, artefato g21-r9-a-spatial-evidence. Sucesso diagnóstico exige correspondência geométrica dos dois sufixos; exit headless registrado separadamente. Resultado pendente. Próximo: avaliar recibos e guardas, identificar limites; se footprint histórico irrecuperável, declarar limitação e focal representativo R9-B. Não repetir GPU longo, nem promover pin/DFL5.

## Complemento histórico verificado antes do focal

Série raw 16341134472, 295 amostras B (revision 37): 66 amostras apresentam mixed_drop_peer_rejected >0; são observações de contadores de trabalho, não 66 eventos distintos. Primeira observação 427.15s: 244 rejeições e 0 candidatos internos; 429.25–431.35s reset a zero; 433.45–559.15s 63 amostras com 244 rejeições e 0 candidatos internos. Em 693.95–696.00s duas amostras com 76 rejeições. Nenhuma amostra com mixed_drop_guard_limited ou mixed_drop_profile_rejected. Não somar contadores repetidos nem inferir coordenadas dos ramos vetados.

| sim s | geração | Cmax L | massa B L | móvel global L | peer_rejected |
|---:|---:|---:|---:|---:|---:|
|425.05|8|163297|163297|34118|0|
|427.15|8|163297|163297|35775|244|
|441.80|8|163297|163297|47315|244|
|443.90|9|288835|163297|48968|244|
|445.90|9|288835|210838|2997|244|

A primeira publicação com candidato externo aceito ocorre em 443.90s, mas não havia boca operacional. Em 2s estoque B +47541L, móvel global -45971L (não igual porque fonte/interfaces também atuam). A guarda de ramos de peer atuou antes e durante a expansão; não está provado que o mesmo corte vetado foi instalado nem que a caverna corresponde às colunas vetadas. A ação deve separar ambiguidade hidráulica e autorização de retenção. O contato de peer final está a distância considerável das duas bocas externas; os dados não atribuem responsabilidade ao AABB por si.

Action [48442761106](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48442761106), SHA 1d0b1660484f23b963566eb0b912a559e1dc7f01, job 148798478426. Último estado observado: in_progress / Rebuild local authoritative SDF headless (no hydraulic ticks). Diagnóstico ainda sem resultado. Sem Native novo e sem teste GPU prolongado.
