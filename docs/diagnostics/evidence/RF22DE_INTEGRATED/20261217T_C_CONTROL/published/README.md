# RF2.2-D/E Native integrated evidence

This package contains the final reports for both 95-edit real Voxel Tools runs (lossless gzip JSON), raw final-PID monitor and engine logs, R1 cache/build receipt, focused GCC/MSVC logs, and replay harness. `pair-summary.json` records observed results and gates; it does not promote NOT_REACHED to PASS. `SHA256SUMS` covers every package file except itself.

The top-level run folder is locally retained but ignored because it contains generated DLLs, executables, Godot user data and terrain databases. Their relevant SHA-256 values are in `pair-summary.json` and the R1 receipt. Earlier PID samples in the raw monitor came from prior attempts; resource summary filters on the final PID in each execution receipt.
