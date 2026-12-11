#!/usr/bin/env bash
set -Eeuo pipefail
e=r9g-next-evidence
mkdir -p "$e"
trap 'rc=$?; printf "R9G_PREPARE_ERROR line=%s rc=%s\n" "$LINENO" "$rc" | tee -a "$e/prepare-status.txt"; exit "$rc"' ERR
mark(){ printf "%s\n" "$*" | tee -a "$e/prepare-status.txt"; }
mark R9G_PREPARE_START
# Use the Git selected before actions/checkout, rather than an MSYS Git with different configuration.
git_exe="$(cygpath -u "${R9G_CHECKOUT_GIT:?checkout Git path required}")"
test -x "$git_exe"
git_cmd=("$git_exe" -c "safe.directory=$(pwd -W)")
"${git_cmd[@]}" --version | tee "$e/git-version.txt"
printf "%s\n" "$git_exe" > "$e/git-path.txt"
actual="$("${git_cmd[@]}" rev-parse HEAD)"
printf "%s\n" "$actual" > "$e/checkout.txt"
test "$actual" = "$EXPECTED_SHA"
mark R9G_PREPARE_SHA_EXACT
# Same clean tracked-tree gate, without writing potentially huge patches to the Actions log.
if "${git_cmd[@]}" diff --quiet --no-ext-diff HEAD -- 2>"$e/git-diff-error.txt"; then
    mark R9G_PREPARE_TRACKED_TREE_CLEAN
else
    rc=$?
    "${git_cmd[@]}" diff --name-status --no-ext-diff HEAD -- >"$e/git-dirty-files.txt" 2>>"$e/git-diff-error.txt" || true
    "${git_cmd[@]}" status --porcelain=v1 --untracked-files=no >"$e/git-status.txt" 2>>"$e/git-diff-error.txt" || true
    mark "R9G_PREPARE_TRACKED_TREE_FAIL rc=$rc"
    python -c 'from pathlib import Path; import sys; p=Path(sys.argv[1]); print(repr(p.open("rb").read(4096)))' "$e/git-dirty-files.txt"
    python -c 'from pathlib import Path; import sys; p=Path(sys.argv[1]); print(repr(p.open("rb").read(4096)))' "$e/git-diff-error.txt"
    exit "$rc"
fi
g++ -v >"$e/compiler.txt" 2>&1
mark R9G_PREPARE_COMPILER_OK
rc=0
python scripts/g21-r9g-next/overlay.py >"$e/overlay-prepare.log" 2>&1 || rc=$?
python -c 'from pathlib import Path; import sys; p=Path(sys.argv[1]); f=p.open("rb"); f.seek(max(0,p.stat().st_size-4096)); print(repr(f.read()))' "$e/overlay-prepare.log"
if ((rc!=0)); then mark "R9G_PREPARE_OVERLAY_FAIL rc=$rc"; exit "$rc"; fi
test -s "$e/overlay-manifest.txt"
mark R9G_OVERLAY_PREPARED
