#!/usr/bin/env bash
set -euo pipefail
flags=(-Wa,-mbig-obj -std=c++20 -O2 -Wall -Wextra -Werror -pedantic -I r9g-overlay)
e=r9g-next-evidence
# Existing difficult-channel, E4 recovered-mouth/retention and relay fixtures.
# Keep original asserts and flags. Each has independent receipts.
t="${1:?fixture required}"
case "$t" in
    test_rpl3_r14_channel_motion|test_g21_r9e_recovered_downstream|test_g21_relay) ;;
    *) echo "Invalid fixture $t" >&2; exit 2;;
esac
test -f "$e/overlay-manifest.txt"
test "$(cat "$e/checkout.txt")" = "$EXPECTED_SHA"
echo "R9G_FIXTURE_START $t"
    g++ "${flags[@]}" -include r9g-overlay/fluids/r9g_phase_profile.hpp "tests/v3/$t.cpp" -o "$e/$t.exe"
    sha256sum "$e/$t.exe" >>"$e/executables.sha256"
    for rep in 0 1 2; do
        if ((rep%2)); then modes=(1 0); else modes=(0 1); fi
        for mode in "${modes[@]}"; do
            prefix="$e/$t-$rep-$mode"
            start="$(date +%s%3N)"
            rc=0
            R9G_PROFILE="$mode" R9G_PROFILE_OUT="$prefix.phases.txt" "$e/$t.exe" >"$prefix.log" 2>"$prefix.txt" || rc=$?
            if ((rc!=0)); then
                echo "R9G_FIXTURE_EXEC_FAIL $t rep=$rep mode=$mode rc=$rc"
                python -c 'import sys; from pathlib import Path; f=Path(sys.argv[1]).open("rb"); f.seek(max(0,Path(sys.argv[1]).stat().st_size-4096)); print(repr(f.read()))' "$prefix.txt"
                exit "$rc"
            fi
            end="$(date +%s%3N)"
            printf '%s,%s,%s,%s\n' "$t" "$rep" "$mode" "$((end-start))" | tee -a "$e/fixture-times.csv"
        done
        python scripts/g21-r9g-next/compare.py "$e/$t-$rep-0.log" "$e/$t-$rep-1.log"
        python scripts/g21-r9g-next/compare.py "$e/$t-$rep-0.txt" "$e/$t-$rep-1.txt"
        grep '^R9G_PHASE_TOTAL ' "$e/$t-$rep-1.phases.txt"
        grep "^R9G_PHASE " "$e/$t-$rep-1.phases.txt"
        grep "^R9G_CLASS " "$e/$t-$rep-1.phases.txt" || true
    done
    case "$t" in
        test_rpl3_r14_channel_motion) grep -q 'RPL3_R14_NARROW_FLOW_PASS' "$e/$t-0-1.log"; grep -Eq '^R9G_PHASE_TOTAL .* blocked=[1-9][0-9]*' "$e/$t-0-1.phases.txt";;
        test_g21_r9e_recovered_downstream) grep -q 'R9E4_RECOVERED_MOUTH_AUTONOMOUS_DOWNSTREAM_PASS' "$e/$t-0-1.log";;
        test_g21_relay) grep -q 'G21_RELAY_CORE_PASS' "$e/$t-0-1.log";;
    esac
    echo "R9G_FIXTURE_PAIRED_PASS $t"

