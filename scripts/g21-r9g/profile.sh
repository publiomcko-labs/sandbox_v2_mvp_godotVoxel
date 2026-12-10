#!/usr/bin/env bash
set -euo pipefail
mkdir -p r9g-evidence
actual="$(git -c safe.directory="$(pwd -W)" rev-parse HEAD)"
test "$actual" = "$EXPECTED_SHA"
git -c safe.directory="$(pwd -W)" diff --exit-code HEAD --
printf '%s\n' "$actual" > r9g-evidence/profile-checkout-sha.txt
g++ -v 2> r9g-evidence/profile-toolchain.txt
git -c safe.directory="$(pwd -W)" ls-tree -r HEAD native/src scripts/g21-r9g/motion_profile.cpp > r9g-evidence/profile-inputs.txt
printf 'stage,elapsed_ms\n' > r9g-evidence/profile-timings.csv
timed(){
  local label="$1"; shift
  local begin end
  begin="$(date +%s%3N)"
  local rc=0
  "$@" || rc=$?
  end="$(date +%s%3N)"
  printf '%s,%s\n' "$label" "$((end-begin))" | tee -a r9g-evidence/profile-timings.csv
  return "$rc"
}
# Independent plain build: cache pilot failure must not block the G1 measurement.
timed profile_compile g++ -Wa,-mbig-obj -std=c++20 -O2 -Wall -Wextra -Werror -pedantic -I native/src -c scripts/g21-r9g/motion_profile.cpp -o r9g-evidence/profile.o
timed profile_link g++ r9g-evidence/profile.o -o r9g-evidence/profile.exe
sha256sum r9g-evidence/profile.o r9g-evidence/profile.exe r9g-evidence/profile-inputs.txt > r9g-evidence/profile.sha256
set +e
timed profile_execute bash -c 'r9g-evidence/profile.exe > r9g-evidence/profile.csv 2> r9g-evidence/profile-status.txt'
rc=$?
set -e
# Require both the native exit code and complete expected receipt.
cat r9g-evidence/profile-status.txt
cat r9g-evidence/profile.csv
test "$rc" -eq 0
grep -q '^R9G1_MOTION_FOCAL_PASS' r9g-evidence/profile-status.txt
test "$(wc -l < r9g-evidence/profile.csv)" -eq 109
