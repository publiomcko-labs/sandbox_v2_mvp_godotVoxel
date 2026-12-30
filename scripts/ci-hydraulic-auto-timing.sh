#!/usr/bin/env bash
set -euo pipefail
root=$(git rev-parse --show-toplevel)
cd "$root"
out="$root/ci-hydraulic-paired"
mkdir -p "$out"
base=3315243e7f0dac50b35d475229c0740b0c4282ac
candidate=$(git rev-parse HEAD)
git merge-base --is-ancestor "$base" "$candidate"
printf 'baseline=%s\ncandidate=%s\n' "$base" "$candidate" >"$out/source.txt"
uname -a >"$out/environment.txt"
g++ --version >>"$out/environment.txt"
lscpu >>"$out/environment.txt"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
curl --fail --location --retry 2 --max-time 100 -o "$tmp/godot.zip" https://github.com/godotengine/godot/releases/download/4.8-stable/Godot_v4.8-stable_linux.x86_64.zip
unzip -q "$tmp/godot.zip" -d "$tmp"
godot="$tmp/Godot_v4.8-stable_linux.x86_64"
"$godot" --version >>"$out/environment.txt"
sha256sum "$godot" >>"$out/environment.txt"
# Use minimal projects so the official engine never tries to load Windows DLLs.
# Both revisions run on the same machine, engine, flags and test entry points.
for tag in r8 r9; do
  rev=$base; [[ $tag == r9 ]] && rev=$candidate
  mkdir -p "$tmp/$tag"
  git archive "$rev" godot/scripts godot/tests native/src tests/clean_hydraulics | tar -x -C "$tmp/$tag"
  printf 'config_version=5\n' >"$tmp/$tag/godot/project.godot"
done
printf 'revision,phase,repeat,elapsed_ms\n' > "$out/timing.csv"
record() {
  local tag=$1 phase=$2 rep=$3; shift 3
  local start end
  start=$(date +%s%N)
  if ! timeout 60 "$@" >"$out/${tag}_${phase}_${rep}.log" 2>&1; then
    cat "$out/${tag}_${phase}_${rep}.log"; return 1
  fi
  end=$(date +%s%N)
  local ms=$(( (end-start)/1000000 ))
  printf '%s,%s,%s,%s\n' "$tag" "$phase" "$rep" "$ms" | tee -a "$out/timing.csv"
  if grep -Eq 'SCRIPT ERROR|Parse Error|HYD AUTO .*FAIL|HYD SCOUT BATCH FAIL' "$out/${tag}_${phase}_${rep}.log"; then
    cat "$out/${tag}_${phase}_${rep}.log"; return 1
  fi
}
for tag in r8 r9; do
  record "$tag" core_build 1 g++ -std=c++20 -O2 -Wall -Wextra -Werror -I"$tmp/$tag/native/src" "$tmp/$tag/tests/clean_hydraulics/test_hydraulic_variable_discharge.cpp" -o "$tmp/$tag/core"
done
# Alternate order on repeat two to reduce systematic cold-cache bias.
for rep in 1 2 3; do
  order=(r8 r9); [[ $rep == 2 ]] && order=(r9 r8)
  for tag in "${order[@]}"; do
    record "$tag" core_run "$rep" "$tmp/$tag/core"
    grep -q '^HYD VARIABLE DISCHARGE CORE PASS' "$out/${tag}_core_run_${rep}.log"
    for test in auto_network auto_session bank_recovery cut_recovery geometric_scout scout_batch; do
      record "$tag" "$test" "$rep" "$godot" --headless --path "$tmp/$tag/godot" --script "res://tests/test_hydraulic_$test.gd"
      case "$test" in
        auto_network) marker='HYD AUTO REVERSIBLE MERGE FOCAL PASS';;
        auto_session) marker='HYD AUTO ADAPTER FOCAL PASS';;
        bank_recovery) marker='HYD AUTO BANK SECTION FOCAL PASS';;
        cut_recovery) marker='HYD AUTO SUBBAND RECONCILIATION FOCAL PASS';;
        geometric_scout) marker='HYD GEOMETRIC SCOUT VALLEY PASS';;
        scout_batch) marker='HYD SCOUT BATCH MOTION FOCAL PASS';;
      esac
      grep -q "^$marker" "$out/${tag}_${test}_${rep}.log"
    done
  done
done
grep -q '^HYD VARIABLE LOWER POCKET CORE PASS' "$out/r9_core_run_1.log"
grep -q '^HYD AUTO RECIPROCAL PAIR FOCAL PASS' "$out/r9_auto_network_1.log"
grep -q '^HYD AUTO RETAINED DOM FOCAL PASS' "$out/r9_auto_session_1.log"
grep -q '^HYD AUTO LOWER CAPTURE FOCAL PASS' "$out/r9_bank_recovery_1.log"
grep -q '^HYD AUTO DEFERRED NOMINATION FOCAL PASS' "$out/r9_cut_recovery_1.log"
python3 - "$out" <<'PY'
import csv, statistics, sys
from pathlib import Path
p=Path(sys.argv[1])
groups={}
for r in csv.DictReader((p/'timing.csv').open()):
    groups.setdefault((r['revision'],r['phase']),[]).append(int(r['elapsed_ms']))
lines=['HYD CI PAIRED MEDIANS (ms; R9 includes additional assertions, not a fixed-workload speedup benchmark)']
for _,phase in sorted(k for k in groups if k[0]=='r8'):
    a=statistics.median(groups['r8',phase]); b=statistics.median(groups['r9',phase])
    lines.append(f'phase={phase} r8_ms={a} r9_ms={b} delta_ms={b-a}')
lines.append('HYD CI PAIRED FOCALS PASS (official Godot; no native binding/terrain runtime qualification)')
text='\n'.join(lines)+'\n'
(p/'summary.txt').write_text(text)
print(text,end='')
PY
