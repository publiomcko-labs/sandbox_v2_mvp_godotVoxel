# RF2.2 Native terrain evidence package

This package contains the frozen benchmark manifest, individual pair analysis and receipts, compressed raw reports and host samples, geometry preflights/failures, parser receipts, incremental R1 build logs and hash indexes. Every `.gz` entry is lossless and was verified by decompression SHA-256 against the original local input. The full original files remain in the sibling local `runs/`, `geometry/`, `builds/`, and `parser/` trees.

- `manifest-95-frozen.json` SHA-256: `ff32705edf82f35f9e4497bd9da4fc0e6edd9eb8ebe52dd8cf8ba01d4708ba66`
- `analysis.json` contains all 10 attempted pairs, all eligibility decisions, and individual R/V results.
- `compressed-source-index.json` records source and gzip hashes, lengths, and round-trip verification for each compressed report.
- `build-manifest-RV.json` contains both DLL hashes and incremental build/cache receipts.
- `SHA256SUMS` authenticates every file in this package except itself.
