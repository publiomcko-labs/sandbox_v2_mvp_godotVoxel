# ED-DFL — continuidade

Estado: DFL0 **PASS**; próxima etapa **DFL1**, ainda PENDING. Branch `v3/fluid-layer`; base direta V3.3 `1872e5dcd8d064ffc0881d5d191e662b695f5b4d`. Candidato funcional validado `9798eb5efda2331163441bef2ed967bea72eecf8`. Nenhum merge para main/branches históricos.

Evidência: Core GCC/MSVC PASS 46279902440; nativo (A5, V3.1-3.3, Voxel Tool, SQLite reopen) PASS 46281151045; GPU real GL 1080p PASS 46281151075 (artifact 15318391199). Referência V3.3 com água legada desligada: 12 s warmup/34 s medição, 2036 frames, 59.878 FPS por intervalos, p95 17.568 ms, p99 18.203 ms, 6/6 edições aceitas, clean close/revision 6/backlog 0, captura PNG após medição. Logs e metadados sem falha. Ver `V3_4_DFL_DFL0_RESULTS.md` e `V3_4_DFL_ADAPTERS.md`.

Limites: baseline **V3.3 no-water** não é comparação DFL ON/OFF na mesma nova receita; nenhum líquido DFL foi criado. Não reivindicar present-time, PERF60 nem cobertura 360°; startup de água e latência de fluxo seguem pendentes. Só iniciar DFL1 em interação posterior após revisão do proprietário. DFL1: mesma receita bacia/água, lago/ilha/caverna seca/costa, visual independente de LOD0, determinismo e GPU, primeiro patch após terreno, pareamento ON/OFF. Preservar arquivo do benchmark e checkpoint.
