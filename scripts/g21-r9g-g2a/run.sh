#!/usr/bin/env bash
set -euo pipefail
mkdir -p g2a-evidence
g++ --version | head -1 > g2a-evidence/toolchain.txt
g++ -Wa,-mbig-obj -std=c++20 -O2 -Wall -Wextra -Werror -pedantic -I native/src \
 scripts/g21-r9g-g2a/differential.cpp -o g2a-evidence/differential.exe
g2a-evidence/differential.exe > g2a-evidence/differential.csv \
 2> g2a-evidence/differential-status.txt
grep -Fq 'R9G_G2A_CERTIFIED_FAST_SWEEP_PASS' g2a-evidence/differential-status.txt
for pair in \
 'rpl1_motion:test_rpl1_motion.cpp:RPL1_MOTION_GCC_MSVC_FOCAL_PASS' \
 'r14_channel:test_rpl3_r14_channel_motion.cpp:RPL3_R14_NARROW_FLOW_PASS' \
 'g21_relay:test_g21_relay.cpp:G21_RELAY_CORE_PASS' \
 'rpl2_basins:test_rpl2_basins.cpp:RPL2_BASINS_GCC_MSVC_FOCAL_PASS'
do
 IFS=: read -r name source expected <<< "$pair"
 g++ -Wa,-mbig-obj -std=c++20 -O2 -Wall -Wextra -Werror -pedantic -I native/src \
  "tests/v3/${source}" -o "g2a-evidence/${name}.exe"
 "g2a-evidence/${name}.exe" > "g2a-evidence/${name}-regression.log" \
  2> "g2a-evidence/${name}-stderr.log"
 grep -Fq "$expected" "g2a-evidence/${name}-regression.log"
 echo "R9G_G2A_ORIGINAL_${name}_PASS"
done
python scripts/g21-r9g-g2a/check.py g2a-evidence
sha256sum native/src/fluids/rpl1_motion.hpp scripts/g21-r9g-g2a/*.cpp \
 g2a-evidence/*.exe > g2a-evidence/source-executables.sha256
echo 'R9G_G2A_CPU_CERTIFIED_AND_ORIGINAL_REGRESSIONS_PASS'
