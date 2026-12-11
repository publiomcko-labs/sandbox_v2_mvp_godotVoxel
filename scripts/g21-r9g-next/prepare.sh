#!/usr/bin/env bash
set -euo pipefail
actual="$(git -c safe.directory="$(pwd -W)" rev-parse HEAD)"
test "$actual" = "$EXPECTED_SHA"
git -c safe.directory="$(pwd -W)" diff --exit-code HEAD --
mkdir -p r9g-next-evidence
printf '%s\n' "$actual" > r9g-next-evidence/checkout.txt
g++ -v 2>r9g-next-evidence/compiler.txt
python scripts/g21-r9g-next/overlay.py
echo R9G_OVERLAY_PREPARED
