# Protocolo de execução focal RF22B Native

- Engine Godot 4.7.2, SHA-256 `4aa32de020ef9aea9fd9bf5a3a22fa72bb55db3dac6bd1cf8ac45b775d7749c3`; renderer `gl_compatibility`; NVIDIA GeForce GTX 1050 Ti.
- Cena: `res://scenes/v3_rpl2_main.tscn`; seed `20261119`; spawn `90,22,20`; mundo `rf22b_producer_reachability`; raízes de mundo separadas por modo.
- Comando por modo: `<godot.exe> --path <isolated-project> --rendering-method gl_compatibility --script res://tests/rf22b_native_producer_reachability.gd`. O wrapper usou `Start-Process -PassThru` e persistiu `$proc.ExitCode` depois de `WaitForExit`.
- Ambiente fixo: `V3_MOD_ROOT=examples/v3/mods`, `V3_WORLD_ROOT=<isolated-root>`, `V3_WORLD_ID=rf22b_producer_reachability`, `V3_WORLD_SEED=20261119`, `V3_GEOLOGY_PROFILE=earth:temperate`, `V3_CAVE_PROFILE=karst:natural`, `V3_CAVE_SPAWN=90,22,20`. Flags experimentais R9-G2a–G2f foram removidas do ambiente. Só a execução diagnóstica definiu `RF22B_NATIVE_TRACE_PATH`; o arquivo não foi criado porque não houve demanda local.
- Fixture A: sequência física de 95 edições esféricas ordinárias do smoke RPL2: 93 aceitas, 2 sem efeito; revisão final 93. Passos de 50 ms, 45 s simulados depois da última edição.
- Fixture B: mesma sequência mais uma edição esférica ordinária de raio 1,5 m no centro `(105.0, 2.3, 28.7)`; 94 aceitas, 2 sem efeito; revisão final 94.
- Sem setter de parcela, litros, ID, velocidade, retenção ou grant; sem chamada direta ao callback; sem mudança de flags, geometria certificadora ou runtime. Cada variante foi executada com a DLL aprovada e a DLL diagnóstica, usando raízes isoladas.
- Os relatórios integrais por passo estão em JSON gzip lossless; stdout/stderr foram publicados com apenas o prefixo de workspace local substituído por `<WORKSPACE>`. O arquivo `diagnostic-trace-summary.json` registra ausência de trace/eventos em cada par.
