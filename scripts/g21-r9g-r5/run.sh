#!/usr/bin/env bash
set -euo pipefail
e=r9g-r5-evidence
mkdir -p "$e"
test -s r9g-next-evidence/overlay-manifest.txt
test "$(cat r9g-next-evidence/checkout.txt)" = "$EXPECTED_SHA"
python scripts/g21-r9g-r5/instrument.py
flags=(-Wa,-mbig-obj -std=c++20 -O2 -Wall -Wextra -Werror -pedantic -I r9g-overlay)
t=test_g21_relay
echo R9G_R5_RELAY_START
g++ "${flags[@]}" -include r9g-overlay/fluids/r9g_phase_profile.hpp "tests/v3/$t.cpp" -o "$e/$t.exe"
sha256sum "$e/$t.exe" > "$e/executable.sha256"
echo 'rep,mode,elapsed_ms' > "$e/timings.csv"
echo 'rep,accepted,litres,remap' > "$e/direct-relay.csv"
for rep in 0 1 2; do
    if ((rep%2)); then modes=(1 0); else modes=(0 1); fi
    for mode in "${modes[@]}"; do
        prefix="$e/$t-$rep-$mode"
        before="$(date +%s%3N)"
        rc=0
        R9G_PROFILE="$mode" R9G_PROFILE_OUT="$prefix.phases.txt" "$e/$t.exe" > "$prefix.stdout.txt" 2> "$prefix.stderr.txt" || rc=$?
        if ((rc)); then
            echo "R9G_R5_RELAY_EXEC_FAIL rep=$rep mode=$mode rc=$rc"
            python -c 'import sys,pathlib;p=pathlib.Path(sys.argv[1]);print(repr(p.read_bytes()[-2048:]))' "$prefix.stderr.txt"
            exit "$rc"
        fi
        after="$(date +%s%3N)"
        echo "$rep,$mode,$((after-before))" | tee -a "$e/timings.csv"
    done
    python scripts/g21-r9g-next/compare.py "$e/$t-$rep-0.stdout.txt" "$e/$t-$rep-1.stdout.txt"
    python scripts/g21-r9g-next/compare.py "$e/$t-$rep-0.stderr.txt" "$e/$t-$rep-1.stderr.txt"
    grep -Fq 'G21_RELAY_CORE_PASS' "$e/$t-$rep-1.stdout.txt"
    python scripts/g21-r9g-r5/check.py "$e/$t-$rep-1.phases.txt" "$rep" "$e/direct-relay.csv"
done
python scripts/g21-r9g-r5/final.py "$e/direct-relay.csv"
echo R9G_R5_EFFECTIVE_DIRECT_RELAY_PAIRED_PASS
