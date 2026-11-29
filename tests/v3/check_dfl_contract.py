import json
from pathlib import Path
c = json.loads((Path(__file__).resolve().parents[2] / "docs/V3_4_DFL_CONTRACT.json").read_text(encoding="utf-8"))
assert c["architecture"] == "ED-DFL"
assert c["branch"] == "v3/fluid-layer"
assert c["base"] == "1872e5dcd8d064ffc0881d5d191e662b695f5b4d"
assert [s["id"] for s in c["stages"]] == [f"DFL{i}" for i in range(7)]
assert c["gates"]["performance"]["warmup_s"] == 12
assert c["gates"]["performance"]["measurement_s"] == 34
assert c["gates"]["simulation"]["exact_integer_ledger"]
assert not c["execution"]["automatic_merge"]
assert c["next_stage"] == next((s["id"] for s in c["stages"] if s["status"] != "PASS"), None)
print("DFL_CONTRACT_PASS")
