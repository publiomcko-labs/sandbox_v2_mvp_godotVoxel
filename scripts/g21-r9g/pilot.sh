#!/usr/bin/env bash
set -euo pipefail
mkdir -p r9g-evidence
evidence="$(pwd)/r9g-evidence"
actual="$(git -c safe.directory="$(pwd -W)" rev-parse HEAD)"
test "$actual" = "$EXPECTED_SHA"
git -c safe.directory="$(pwd -W)" diff --exit-code HEAD --
printf '%s\n' "$actual" > "$evidence/checkout-sha.txt"
# Persistent, dedicated local cache; no external compiler-cache service.
runner_root="$(dirname "$(dirname "$(cygpath -u "$RUNNER_TEMP")")")"
cache="$runner_root/sandbox-r9g-gcc-ccache"
mkdir -p "$cache"
export CCACHE_DIR="$(cygpath -m "$cache")"
export CCACHE_MAXSIZE=2G CCACHE_COMPILERCHECK=content CCACHE_SLOPPINESS=
unset CCACHE_DISABLE CCACHE_RECACHE CCACHE_READONLY CCACHE_REMOTE_STORAGE || true
ccache --version | tee "$evidence/ccache-version.txt"
ccache --print-stats > "$evidence/stats-initial.txt"
flags=(-Wa,-mbig-obj -std=c++20 -O2 -Wall -Wextra -Werror -pedantic -I native/src)
identity="$evidence/build-inputs.txt"
{
  printf 'flags=%s\n' "${flags[*]}"
  g++ -v 2>&1
  g++ -dumpmachine
  for program in g++ cc1plus as; do
    if [[ "$program" = g++ ]]; then p="$(command -v g++)"
    else p="$(g++ -print-prog-name="$program")"; fi
    if [[ ! -f "$p" ]]; then p="$(cygpath -u "$p")"; fi
    if [[ ! -f "$p" ]]; then p="$(command -v "$program")"; fi
    sha256sum "$p"
  done
  git -c safe.directory="$(pwd -W)" ls-tree -r HEAD native/src tests/v3 scripts/g21-r9g
} > "$identity"
export CCACHE_EXTRAFILES="$(cygpath -m "$identity")"
sha256sum "$identity" | tee "$evidence/build-inputs.sha256"
# Separate compilation and fresh linkage. No gate is imported from a cache.
printf 'stage,elapsed_ms\n' > "$evidence/timings.csv"
timed(){
  local label="$1"; shift
  local begin end
  begin="$(date +%s%3N)"
  "$@"
  end="$(date +%s%3N)"
  printf '%s,%s\n' "$label" "$((end-begin))" | tee -a "$evidence/timings.csv"
}
stat(){
  ccache --print-stats | awk -v k="$1" '$1==k{print $2; found=1} END{if(!found)exit 1}'
}
hits(){ echo "$(( $(stat direct_cache_hit) + $(stat preprocessed_cache_hit) ))"; }
compile(){
  ccache g++ "${flags[@]}" -c tests/v3/test_rpl1_motion.cpp -o r9g-evidence/motion.o
}
# Force a real cold compile, then identical warm inputs and verify object bytes.
timed cold_compile env CCACHE_RECACHE=1 ccache g++ "${flags[@]}" -c tests/v3/test_rpl1_motion.cpp -o r9g-evidence/motion.o
cold="$(sha256sum r9g-evidence/motion.o | cut -d' ' -f1)"
timed cold_link g++ r9g-evidence/motion.o -o r9g-evidence/motion.exe
timed cold_execute r9g-evidence/motion.exe | tee "$evidence/motion-cold.log"
grep -q '^RPL1_MOTION_GCC_MSVC_FOCAL_PASS' "$evidence/motion-cold.log"
before="$(hits)"
timed warm_compile compile
after="$(hits)"
warm="$(sha256sum r9g-evidence/motion.o | cut -d' ' -f1)"
printf 'cold=%s\nwarm=%s\nwarm_hit_delta=%s\n' "$cold" "$warm" "$((after-before))" | tee "$evidence/object-receipt.txt"
test "$cold" = "$warm"
test "$after" -gt "$before"
timed warm_link g++ r9g-evidence/motion.o -o r9g-evidence/motion.exe
timed warm_execute r9g-evidence/motion.exe | tee "$evidence/motion-warm.log"
grep -q '^RPL1_MOTION_GCC_MSVC_FOCAL_PASS' "$evidence/motion-warm.log"
sha256sum r9g-evidence/motion.exe > "$evidence/executable.sha256"
# Isolated cache-key controls. Mutations never touch tracked files.
mkdir -p r9g-evidence/key-probe
pushd r9g-evidence/key-probe >/dev/null
printf '#define VALUE 7\n' > probe.hpp
printf '#include "probe.hpp"\nint probe(){return VALUE;}\n' > probe.cpp
printf 'fixture-A run=%s\n' "$GITHUB_RUN_ID" > extra.txt
export CCACHE_EXTRAFILES="$(cygpath -m "$(pwd)/extra.txt")"
probe(){ ccache g++ -std=c++20 -O2 "$@" -c probe.cpp -o probe.o; }
expect_miss(){
  local label="$1"; shift
  local before after
  before="$(stat cache_miss)"; probe "$@"; after="$(stat cache_miss)"
  printf '%s,miss_delta=%s\n' "$label" "$((after-before))" | tee -a ../invalidation.txt
  test "$after" -gt "$before"
}
expect_miss initial
before="$(hits)"; probe; after="$(hits)"; test "$after" -gt "$before"
printf '#include "probe.hpp"\nint probe(){return VALUE+1;}\n' > probe.cpp
expect_miss source
printf '#define VALUE 9\n' > probe.hpp
expect_miss header
printf 'fixture-B run=%s\n' "$GITHUB_RUN_ID" > extra.txt
expect_miss fixture
expect_miss flags -DKEY_CONTROL=1
# Simulates changing external toolchain identity; not a second installed compiler.
printf 'fixture-B run=%s\ntoolchain-identity-B\n' "$GITHUB_RUN_ID" > extra.txt
expect_miss toolchain_identity -DKEY_CONTROL=1
popd >/dev/null
export CCACHE_EXTRAFILES="$(cygpath -m "$identity")"
ccache --print-stats > "$evidence/stats-final.txt"
ccache -s | tee "$evidence/cache-summary.txt"
echo R9G0_CACHE_PILOT_PASS | tee "$evidence/g0-status.txt"
# G1 preliminary, same toolchain/flags, independent of existing official gates.
timed profile_compile ccache g++ "${flags[@]}" -c scripts/g21-r9g/motion_profile.cpp -o r9g-evidence/profile.o
timed profile_link g++ r9g-evidence/profile.o -o r9g-evidence/profile.exe
sha256sum r9g-evidence/profile.o r9g-evidence/profile.exe > "$evidence/profile.sha256"
timed profile_execute bash -c 'r9g-evidence/profile.exe > r9g-evidence/profile.csv 2> r9g-evidence/profile-status.txt'
cat "$evidence/profile-status.txt"
grep -q '^R9G1_MOTION_FOCAL_PASS' "$evidence/profile-status.txt"
