#!/usr/bin/env python3
"""Bound the CI-OPT-2 source plan by approving evidence outputs and the Native adapter.

The ordinary plan remains authoritative and is preserved separately. This
supplement shows Core dependency closure when docs/evidence outputs and the
R1-built V3WorldSession adapter are explicitly excluded from Core compilation.
"""
import json,subprocess,sys
from pathlib import Path

ROOT=Path(__file__).resolve().parents[6]
sys.path.insert(0,str(ROOT/"scripts/ci-opt2"))
from plan import make_plan
BASE="3c1aecdcfa6925216c8a99cbc097172500cb0b40"
HEAD=subprocess.check_output(["git","rev-parse","HEAD"],cwd=ROOT,text=True).strip()
changed=subprocess.check_output(["git","diff","--name-only",BASE,HEAD],cwd=ROOT,text=True).splitlines()
approved=[p for p in changed if p.startswith("docs/") or p=="native/src/v3_world_session.cpp"]
plan=make_plan(BASE,HEAD,approved_changes=approved)
plan["scope_note"]="Supplemental Core closure only; evidence outputs and native/src/v3_world_session.cpp (separately covered by R1 build) approved out of Core test impact. Benchmark rows remain unauthorized."
plan["approved_changes"]=approved
out=ROOT/"docs/diagnostics/evidence/RF22_MANUAL_CAUSAL/20261217T_RF22_CAUSAL_001/ci-opt2-affected-scope.json"
out.write_text(json.dumps(plan,indent=2)+"\n",encoding="utf-8",newline="\n")
print("CI_OPT2_AFFECTED_CORE_SCOPE",plan["required"],"unknown",len(plan["unknown_changes"]))
