#!/usr/bin/env bash
set -euo pipefail
actual="$(git -c safe.directory="$(pwd -W)" rev-parse HEAD)"
test "$actual" = "$EXPECTED_SHA"
git -c safe.directory="$(pwd -W)" diff --exit-code HEAD --
mkdir -p r9g-next-evidence
printf '%s\n' "$actual" > r9g-next-evidence/checkout.txt
g++ -v 2>r9g-next-evidence/compiler.txt
python scripts/g21-r9g-next/overlay.py
flags=(-Wa,-mbig-obj -std=c++20 -O2 -Wall -Wextra -Werror -pedantic -I r9g-overlay)
e=r9g-next-evidence
# Both modes are the same overlay binary. Actual solver predicates unchanged.
g++ "${flags[@]}" r9g-overlay/phase_motion.cpp -o "$e/motion.exe"
"$e/motion.exe" >"$e/motion.csv" 2>"$e/motion-phases.txt"
grep -q '^R9G1_MOTION_FOCAL_PASS' "$e/motion-phases.txt"
test "$(wc -l < "$e/motion.csv")" -eq 25
cat "$e/motion.csv" "$e/motion-phases.txt"
# Existing difficult-channel, E4 recovered-mouth/retention and relay fixtures.
# Keep original asserts and flags. Each has independent receipts.
for t in test_rpl3_r14_channel_motion test_g21_r9e_recovered_downstream test_g21_relay; do
    g++ "${flags[@]}" -include r9g-overlay/fluids/r9g_phase_profile.hpp "tests/v3/$t.cpp" -o "$e/$t.exe"
    sha256sum "$e/$t.exe" >>"$e/executables.sha256"
    for rep in 0 1 2; do
        if ((rep%2)); then modes=(1 0); else modes=(0 1); fi
        for mode in "${modes[@]}"; do
            prefix="$e/$t-$rep-$mode"
            start="$(date +%s%3N)"
            R9G_PROFILE="$mode" R9G_PROFILE_OUT="$prefix.phases.txt" "$e/$t.exe" >"$prefix.log" 2>"$prefix.txt"
            end="$(date +%s%3N)"
            printf '%s,%s,%s,%s\n' "$t" "$rep" "$mode" "$((end-start))" | tee -a "$e/fixture-times.csv"
        done
        cmp "$e/$t-$rep-0.log" "$e/$t-$rep-1.log"
        cmp "$e/$t-$rep-0.txt" "$e/$t-$rep-1.txt"
        grep '^R9G_PHASE_TOTAL ' "$e/$t-$rep-1.phases.txt"
        cat "$e/$t-$rep-1.phases.txt"
    done
    case "$t" in
        test_rpl3_r14_channel_motion) grep -q 'RPL3_R14_NARROW_FLOW_PASS' "$e/$t-0-1.log"; grep -Eq '^R9G_PHASE_TOTAL .* blocked=[1-9][0-9]*' "$e/$t-0-1.phases.txt";;
        test_g21_r9e_recovered_downstream) grep -q 'R9E4_RECOVERED_MOUTH_AUTONOMOUS_DOWNSTREAM_PASS' "$e/$t-0-1.log";;
        test_g21_relay) grep -q 'G21_RELAY_CORE_PASS' "$e/$t-0-1.log";;
    esac
    echo "R9G_FIXTURE_PAIRED_PASS $t"
done
echo R9G1_INTERNAL_PHASE_FOCAL_PASS
