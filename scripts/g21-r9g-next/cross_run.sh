#!/usr/bin/env bash
set -euo pipefail
mkdir -p r9g-evidence
evidence="$(pwd)/r9g-evidence"
actual="$(git -c safe.directory="$(pwd -W)" rev-parse HEAD)"
test "$actual" = "$EXPECTED_SHA"
git -c safe.directory="$(pwd -W)" diff --exit-code HEAD --
printf '%s\n' "$actual" > "$evidence/checkout-sha.txt"
# Persistent, dedicated local cache; no external compiler-cache service.
if [[ -n "${RUNNER_TEMP:-}" ]]; then
  runner_root="$(dirname "$(dirname "$(cygpath -u "$RUNNER_TEMP")")")"
else
  runner_root="$(dirname "$(dirname "$(dirname "$(cygpath -u "$GITHUB_WORKSPACE")")")")"
fi
cache="$runner_root/sandbox-r9g-gcc-ccache"
mkdir -p "$cache"
export CCACHE_DIR="$(cygpath -m "$cache")"
export CCACHE_MAXSIZE=2G CCACHE_COMPILERCHECK=content CCACHE_SLOPPINESS=
unset CCACHE_DISABLE CCACHE_RECACHE CCACHE_READONLY || true
export CCACHE_REMOTE_STORAGE=
printf 'max_size = 2G\ncompiler_check = content\nsloppiness =\nremote_storage =\n' > "$cache/r9g.conf"
export CCACHE_CONFIGPATH="$(cygpath -m "$cache/r9g.conf")"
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
# Exact same checkout and fingerprint as R2. No warming before checking.
test "$actual" = 99263f59e6ebbe0878fb8b9e2a73c25bd8900927
expected_key=d5d418a45bc7a5af360c69b70afe0d6103c4b929e932fee4c4121bf8723c74dd
expected_object=51b0908dc651a7b847f9c0601ec238b1bb9c8ebb1469ff351d53facf43cacb67
key="$(sha256sum "$identity" | cut -d' ' -f1)"
test "$key" = "$expected_key" || { echo "R9G0_PERSISTENCE_IDENTITY_CHANGED key=$key"; exit 1; }
before="$(hits)"
timed cross_run_compile compile
after="$(hits)"
object="$(sha256sum r9g-evidence/motion.o | cut -d' ' -f1)"
printf 'origin=48667792769\nkey=%s\nobject=%s\nhit_delta=%s\n' "$key" "$object" "$((after-before))" | tee "$evidence/cross-run.txt"
test "$after" -gt "$before"
test "$object" = "$expected_object"
timed cross_run_link g++ r9g-evidence/motion.o -o r9g-evidence/motion.exe
timed cross_run_test r9g-evidence/motion.exe | tee "$evidence/motion-cross-run.log"
grep -q '^RPL1_MOTION_GCC_MSVC_FOCAL_PASS' "$evidence/motion-cross-run.log"
echo R9G0_CROSS_RUN_CACHE_PASS
