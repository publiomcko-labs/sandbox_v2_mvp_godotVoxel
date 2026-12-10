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

## Resultado verificado — R9-A focal espacial

Action [48442761106](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48442761106), job 148798478426 SUCCESS, candidato 1d0b1660484f23b963566eb0b912a559e1dc7f01. Artefato [16352981146](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48442761106/artifacts/16352981146), ZIP SHA256 6dd780bc637e039ac4a556db85001008ff988d64ca83fc5fbaf8815932eff184, CRC íntegro; 11/11 arquivos publicados do manifesto com SHA256 coincidente, focal.exe omitido intencionalmente. Identidade runtime 0dcebc9a96887aaab9d8e9ef98ed71d42c3649e5, runner DESKTOP-SAFGO15, Native 16342473138, raw 16341134472. 37/37 edits aceitos na revisão correspondente, seed 20261119, sim_s=0, ledger=true, 8448 cantos conhecidos, zero UNKNOWN no recorte amostrado. Headless exit=0. Oito mensagens LOD1/LOD2 Destination block not found em stderr: não confundir com ausência total de erro; equivalência SDF comprovada nos caminhos pelos perfis, não em toda geometria renderizada.

### Geometria e nascimento

| Rota | Testemunhas | Erro máximo de piso m | Corpo original | Corpo em head-.015 | Corpo em head-.05 |
|---|---:|---:|---|---|---|
|0|104/104|0.000307327679|FREE|SOLID|SOLID|
|1|75/75|0.0000135205153|FREE|SOLID|SOLID|

Todas as 179 testemunhas coincidem em <=3 mm, incluindo 20/20 sufixos. O corpo de 1 L original passa isoladamente, mas ambas poses originais estão acima do head observado de -0.506036832991 m. Reduzir a altura mantendo XZ para -0.521036832991 ou -0.556036832991 recusa o corpo em ambas bocas. Isso demonstra incompatibilidade geométrica dessas poses verticais, não impossibilidade de uma pose lateral/inclinada alternativa, nem identifica a primeira guarda do helper histórico. Os testes de corpo usam scaffold de capacidade com head/massa observados; não inventam índices ou provam wet-band/ownership.

### Conectividade geométrica regional

| Head m | Nós alcançados | Novos nós | Novos abaixo de -0.671309 m | Próximos ao terminal 0/1 | Fronteira / arestas desconhecidas |
|---:|---:|---:|---:|---:|---:|
|-0.671309|64883|64883|64883|0/0|814/205|
|-0.596309|77599|12716|6898|623/463|2217/325|
|-0.506037|80656|3057|0|623/463|2296/363|
|-0.369398|90345|9689|0|623/463|2538/488|

Ao elevar o corte de 5 cm abaixo da crista menor até 2.5 cm acima dela, o componente geométrico passa a alcançar 6898 nós em cotas inferiores ao corte inicial e as duas regiões terminais. Isso é evidência espacial de que um flood de retenção baseado somente em conectividade de ar/sublevel pode anexar depressões inferiores depois de cruzar um controle gravitacional. Não é volume integrado nem autorização de armazenamento, e não atribui as 6898 células à caverna filmada ou aos owners históricos. O grafo ampliado tem 490945 nós, dos quais 67977 UNKNOWN fora do recorte efetivamente conhecido; há contato com bordas. Não provar inexistência de caminhos alternativos. A topologia do runtime tem regras adicionais e não se confunde com esse grafo diagnóstico.

### Parecer e transição

R9-A: focal diagnóstico PASS, reconstrução geométrica positiva nas duas rotas; causalidade histórica exata e identidade da caverna INCONCLUSIVE (não há footprints por geração, poses completas, nem câmera/ownership de triângulos). Não repetir replay longo apenas para os mesmos dados. Evidência já justifica uma correção estrutural localizada R9-B: distinguir certificado de retenção de um componente recém-alcançado por crista/queda, preservar controle externo mesmo sem nascimento, não converter rejeição/UNKNOWN em prova Closed. A guarda de ramos peer atuou no salto histórico (244 rejeições), mas não foi demonstrado falso negativo específico por AABB; manter fronteiras e vetos de peer até prova 3D positiva. R9-C deve tratar a incompatibilidade de pose original alta vs corpo bloqueado ao baixar, sem reduzir limiar SDF nem simplesmente deslocar a boca verticalmente. Testar no microcenário representativo e depois em campanha integrada única. Não promover pin/DFL5. HOLD_ORCHESTRATOR_REVIEW.
