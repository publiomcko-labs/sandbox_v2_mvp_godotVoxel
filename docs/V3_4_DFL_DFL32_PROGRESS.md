# DFL3.2 — checkpoint de implementação em andamento

Estado: **IN_PROGRESS / NÃO VALIDADO**. Objetivo autorizado: corrigir descoberta geométrica e visibilidade de líquidos no ramo exclusivo `v3/fluid-layer`. Base aprovada DFL3.1 `fb2432bdef10bcafa9f9477c864a288ad87514ad`; não iniciar DFL4/DFL5; V3.4 geral continua IN_PROGRESS. Este documento é ponto de retomada durável para interrupções.

## Diagnóstico reproduzível por leitura do código

- A certificação DFL3.1 usava stencil radial 8x6 rígido; a extensão usava deslocamento radial fixo de 1,5m/-0,45m e distância arbitrária 24m; piscina usava 58.000L e fita de largura derivada exclusivamente da garganta, sem SDF lateral. Por isso escavação válida podia não ativar ou não publicar geometrias coerentes. Resultado manual do proprietário é autoridade superior à aprovação da fixture anterior.
- `RevisionedVoxelProbe` fazia `floor()` de coordenadas sem interpolação; foram substituídas por amostragem trilinear de 8 cantos com cache local limitado (24 tiles 10^3 por chamada/frame), fallback 2x2x2 e UNKNOWN em regiões indisponíveis. Nenhum segundo streamer.

## Alterações ainda em validação

- `native/src/fluids/dfl3_flow.hpp`: abertura por busca A* 3D em vizinhança local com SDF autoritativo no nó e na aresta, seis vizinhos conexos, limite explícito de trabalho; extensão vertical/lateral/tridimensional, seções e soleira do portal por componente conectado e raio/capacidade de receptor por cortes SDF amostrados (não 58k fixos). Parcelas/livro contábil continuam no `transport_core.hpp` original.
- `native/src/v3_world_session.cpp`: publica vértices de visualização certificados, larguras locais e raio físico do receptor.
- `godot/scripts/dfl_dynamic_layer.gd`: malha por larguras locais e tangentes compartilhadas, raio de receptor derivado da geometria. Visual ainda exige prova por screenshot sem oclusão e medição real.

## Riscos conhecidos e próximos passos obrigatórios

1. Rodar GCC/MSVC e corrigir erros de compilação; não interpretar a passagem de testes históricos presos a geometria fixa como prova de generalidade.
2. Adicionar testes geométricos independentes (curto, curva, queda, ângulos, ampliação, barreira parcialmente aberta), confirmar zero fluxo antes de SDF conectado, conservação e receptor real. Ajustar o algoritmo se falharem — **não** adaptar fixtures às expectativas do solver.
3. GPU 1080p GL Compatibility com controlador normal 1,5m; capturas desobstruídas da fita/queda/piscina, telemetria por fase, benchmark ON/OFF, investigar stutter se recorrente. Repetir somente gate afetado.
4. Se passar tudo, atualizar contrato, relatório, continuidade, handoff e launcher com SHA/DLL/Godot/artefatos aprovados e preflight Windows; submeter à revisão humana. Se não, registrar HOLD factual, jamais PASS antecipado.

```yaml
objective: DFL3.2 adaptive geometric discovery
branch: v3/fluid-layer
baseline_approved: fb2432bdef10bcafa9f9477c864a288ad87514ad
status: IN_PROGRESS
verified: DFL3.1 historical run 46333339518 only; DFL3.2 NONE
pending_runs: NONE at time of this record
last_failure: Human reported visually static water after arbitrary shoreline digging
next_action: Compile new adaptive implementation and run independent 3D geometry tests
remaining_gates: GCC/MSVC, diverse GPU gameplay, mass, latency, FPS, unobstructed images, launcher
human_dependency: NONE
launcher: existing DFL3.1 pin; NOT approved for DFL3.2
```
