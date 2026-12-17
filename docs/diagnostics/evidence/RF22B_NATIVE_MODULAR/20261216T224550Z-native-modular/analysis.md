# RF22B Native — validação modular do produtor

**Estado:** `MODULAR_NATIVE_PRODUCER_PASS / INTEGRATED_NOT_REACHED / AWAITING_INDEPENDENT_VALIDATION`  
**Base:** branch `exp/v3-reservoir-parcels`, HEAD `cbdc493c9d1dba2d4bef1db2f6c0a7e8ad244d3b`.  
**Runtime:** SHA-256 `0052631a5733fff591c834237df249f750acc4e9`. Nenhuma fonte de runtime foi alterada.

## Método e geometria

O seam descartável chama `RevisionedVoxelProbe::prove_local_floor` diretamente por uma ramificação somente na cópia diagnóstica de `V3WorldSession::dfl4_sdf_probe`. Cada processo criou um corpo controlado de 1 L e não o inseriu no `ReservoirSystem`. O runtime foi pausado antes de aguardar frames; `rpl2_step` não foi chamado e `completed_tick` ficou em 0 antes/depois.

Para eliminar a aliasing da esfera de 1,5 m contra a malha real, a fixture Core B foi amostrada em valores SDF de 1 m e gravada nos voxels LOD0 reais por `VoxelTool.set_voxel_f`: 448 escritas determinísticas, vale `f=(y-bed-4|x-xcrest|)/sqrt(17)` limitado por paredes laterais em Z. O produtor leu esses dados com o `VoxelTool.copy`/interpolador Native existente; não foi usado sampler mock nem certificado pré-fabricado. A fixture é sintética e controlada, não veio de trajetória natural nem do gerador de terreno.

Preflight medido antes do build:

- Testemunha de flanco: SDF alto `+0,0102611 m`; amostra 50 mm abaixo `-0,0012464 m`; `normal_y=0,234319`; bracket e célula válidos.
- Envelope de corpo: 8/8 cantos conhecidos; mínimo `+0,0022057 m`, acima do limite `0,002001 m` do teste.
- Coluna central: 6/6 pontos conhecidos e livres; rota descendente: 10/10 livres.
- Armazenamento: piso conhecido sólido abaixo do leito; 5/5 pontos interiores livres.

O log também contém o aviso Voxel Tools `Destination block ... not found when cascading edits on LOD 1`. A confirmação do preflight e do produtor é limitada aos dados LOD0 residentes que o Native realmente copia; não valida propagação de malha/LOD1.

## Controles Native executados

Os seis processos usaram raízes de mundo separadas e o mesmo corpo/fixture. Todos terminaram `PASS / MODULAR_NATIVE_CONTROL_PASS`:

| Caso | Resultado real do produtor | Evidência adicional |
|---|---|---|
| Positivo | `Certified`, 6 amostras, observação de piso presente | Corpo e revisão atuais; fixture física aprovada no preflight |
| Envelope bloqueado | `BodyUnproved`, 6 amostras | Mesmo apoio local, semi-eixo vertical expandido para 0,20 m |
| Revisão divergente | `Unknown`, 0 amostras | `body.terrain_revision != revision` |
| ROI não residente | `Unknown`, 0 amostras | Corpo deslocado para coordenada fora da área LOD0 residente |
| Epoch de edição alterado durante a prova | `Unknown`, 0 amostras | Brush Voxel Tools aplicado; epoch `0 → 1` entre construção do probe e decisão |
| Leito ausente | `Certified`, 6 amostras | SDF do voxel central sob o leito `+0,488296 m` |

O último caso é um controle negativo de elegibilidade física de armazenamento, não um resultado negativo que o produtor local deva gerar: RF22B Native certifica somente apoio local. O certificado permanece local mesmo quando a leitura real do leito mostra ausência; sem leito, armazenamento integrado não pode ser aprovado.

## Build, cache e identidade

Foi executado um build incremental R1 descartável: dry graph com exatamente `v3_world_session.cpp` + link, zero dependências, zero bindings. Execução: 1 compilação first-party, 1 link, 0 compilações C++ de dependências, 0 bindings; duração registrada `101,838 s`.

- DLL aprovada reutilizada e preservada: `804ae253da9efb7084b3df49502d7394e046069969385bb79a460a4b3001cfaa`.
- DLL diagnóstica: `2ecd6d8e1b19fca30c5dc98026fdf12301397867eeffc3a8cb19bffc89526401`.
- Fingerprint R1: `f6128ec0f0dfe331a9264b05b99ea5b6384e04e8ba5a84e5fd09da61a539aac7`.
- Receipt/cache SHA antes e depois: `10e8d038766081ae4953b842fa340bb7d892b09c7abcf7e214818edc8742b594`; cache validada e restaurada.
- Engine SHA-256: `4aa32de020ef9aea9fd9bf5a3a22fa72bb55db3dac6bd1cf8ac45b775d7749c3`.

O launcher Python global parou antes do dry graph por falta de SCons. O mesmo script foi então executado pelo Python R1 pinado; somente essa execução passou pelos gates e construiu a DLL.

## Fronteira da validação

**Validado modularmente:** geometria da fixture em LOD0, leitura real do produtor, observação/certificado positivo, rejeição do envelope, UNKNOWN por revisão/ROI/epoch e controle físico sem leito.

**Não validado integrado:** movimento natural, inserção/vida de parcelas, evento de demanda, fila computacional B, consumidor, retenção temporal, formação/absorção e conservação de massa hidráulica. O consumidor não foi chamado; `rpl2_step_calls=0`. Nenhum resultado modular promove RF22B físico integrado.

As 59 regressões e oito focais anteriores foram reutilizadas sem reexecução. Não houve Actions, build frio, benchmarks, regressões anteriores ou etapas C/D/E.

## Arquivos

`build-receipt.json`, `instrumentation.patch`, `prebuild_and_diagnostic_build.py`, harness e DLL estão neste pacote. `geometry-preflight.json`, `control-matrix.json`, `native-producer-trace.jsonl`, os seis relatórios/logs, recibo R1, dry graph comprimido e `SHA256SUMS` preservam a evidência para revisão independente.
