# Protocolo local — RF22B Native predicate diagnostic

- Autorização/handoff: `3bd268fe4f99acf99e946985d98dc522f55b2516`; runtime `0052631a5733fff591c834237df249f750acc4e9`.
- Engine Godot 4.7.2 SHA-256 `4aa32de020ef9aea9fd9bf5a3a22fa72bb55db3dac6bd1cf8ac45b775d7749c3`; renderer `gl_compatibility`; NVIDIA GeForce GTX 1050 Ti.
- DLL baseline R1 `804ae253da9efb7084b3df49502d7394e046069969385bb79a460a4b3001cfaa`; DLL diagnóstico `831fa5a14ec65c1820b8a9483da30cd09b23d1c7a663af354d26d7ec8e1ef7fa`.
- R1 fingerprint `f6128ec0f0dfe331a9264b05b99ea5b6384e04e8ba5a84e5fd09da61a539aac7`; anchor `e71fb312e9f32011275dfb5cf0f553b16115aca91387e2e34f9bd4c8db728c03`; receipt antes/depois idêntico `10e8d038766081ae4953b842fa340bb7d892b09c7abcf7e214818edc8742b594`.
- Build: Python pin `venv-py312-scons410`, SCons 4.10.0, VS 2022 x64. O primeiro launcher com Python global encerrou antes do dry graph (`ModuleNotFoundError: SCons`); não iniciou build. A chamada repetida pelo Python pinned passou preflight e fez um único build incremental isolado. Dry graph = 2 comandos (compile + link), 1 TU first-party, 0 dependências/bindings. Build: uma compilação first-party e um link, 101,222 s.
- O patch foi aplicado somente a cópia descartável do overlay da execução diagnóstica anterior. Harness: `test/rf22b_native_predicate_diagnostic.gd`; trace bounded em `diagnostic-trace.jsonl`, máximo 50.000 linhas, sentinel em limite, sem consultas SDF adicionadas.
- Comando Godot por modo: `<pinned godot.exe> --path <isolated-project>/godot --rendering-method gl_compatibility --script res://tests/rf22b_native_producer_focal.gd`. O wrapper `run_pair.ps1` usa `Start-Process -PassThru`, aguarda e grava `$proc.ExitCode` real.
- Ambiente idêntico: `V3_MOD_ROOT=examples/v3/mods`, `V3_WORLD_ID=rf22b_producer_reachability`, `V3_WORLD_SEED=20261119`, perfis `earth:temperate` e `karst:natural`, spawn `90,22,20`; roots baseline/diagnóstico isolados. Flags experimentais R9-G2 removidas. Apenas diagnóstico define `RF22B_NATIVE_TRACE_PATH`.
- Cenário reutilizado: 95 brushes ordinários do smoke RPL2; 93 aceitos e 2 sem efeito, revisão 93; passos de 50 ms e mesma sequência/espera de 45 s simulados. Nenhum setter de parcela, massa, ID, velocidade, retention ou grant, chamada direta ao callback, mudança de flag ou alteração de terreno.
- Relatórios Godot preservados sem perda como JSON gzip. Stdout/stderr e recibos sanitizam o prefixo local do workspace para `<WORKSPACE>`.
- Regressões antigas, 8 focais, Actions, build frio, benchmarks e C/D/E não executados.
