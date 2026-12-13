"""Read retained authenticated G2e5 evidence; no build or simulation."""
import json,os,sys
from pathlib import Path
import evidence as e
import native as n
T=(16675044612,49112498310,"26cc8e25c0d26d9b9cb9cf8afac1923345aebd99","f39a40a6d2b6581fd064d66003793e1c67427cf728660c0a2b38d509de65e31b","failure")
z=e.archive(*T)
a=json.loads(e.read_one(z,"dependency-audit.json"))
c=json.loads(e.read_one(z,"cache-efficiency.json"))
f=a["current_framework_inventory"]
n.require(n.digest(f)==a["current_framework_digest"]==c["sole_key_delta"]["new"],"historical inventory not anchored")
print("R1_FRAMEWORK_FILES",json.dumps(sorted(f)),flush=True)
print("R1_FRAMEWORK_SUFFIX_COUNTS",json.dumps({s:sum(Path(p).suffix.lower()==s for p in f) for s in sorted({Path(p).suffix.lower() for p in f})}),flush=True)
print("R1_FRAMEWORK_VOLATILE_CANDIDATES",json.dumps({p:h for p,h in f.items() if any(x in p.lower() for x in ("log","temp","cache","ngen"))}),flush=True)
out=Path("reports/generated/ci-opt1-r1-audit")
out.mkdir(parents=True,exist_ok=True)
(out/"original-collection.zip").write_bytes(z.fp.getvalue())
n.write_json(out/"framework-inventory.json",f)
