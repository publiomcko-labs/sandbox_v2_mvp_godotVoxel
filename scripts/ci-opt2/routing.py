"""Route selected cases conservatively; never approve a blocked test."""
import argparse,json,os,re
from pathlib import Path
from plan import INV, make_plan, digest

def route(plan,label=""):
    if label and label != "sandbox-v3-cpu":
        raise ValueError("explicit exclusive non-GPU CPU label required")
    buckets={};blocked=[]
    for row in plan["cases"]:
        if row["disposition"]!="REQUIRED_EXECUTION":continue
        group=row["group"];compiler=row["identity"]["compiler"]
        hosted=not label and compiler=="msvc" and Path(row["test"]).stem in INV["hosted_msvc_evidence"] and group in ("causal-msvc","msvc")
        if group in ("capacity-differential","integrated-differential"):
            blocked.append({"group":group,"test":row["test"],"reason":"HOST_WIDE_BENCHMARK_EXCLUSION_NOT_QUALIFIED"})
            continue
        if not hosted and not label:
            blocked.append({"group":group,"test":row["test"],"reason":"NO_CONFIRMED_NON_GPU_CPU_LABEL"})
            continue
        stage="causal" if group.startswith("causal-") else "structural" if group.startswith("real-limit-") else "long"
        lane="hosted" if hosted else "local"
        key=(stage,group,lane)
        if key not in buckets:
            buckets[key]={"id":group+"-"+lane,"compiler":compiler,"hosted":hosted,
                          "runner":["windows-2022"] if hosted else [label,"cpu-only"],"cases":[]}
        buckets[key]["cases"].append(row)
    stages={k:[] for k in ("causal","structural","long")}
    for (stage,_,_),v in sorted(buckets.items()):stages[stage].append(v)
    return stages,blocked

def main():
    p=argparse.ArgumentParser();p.add_argument("base");p.add_argument("head")
    p.add_argument("--checkpoint",action="store_true");p.add_argument("--label",default="");p.add_argument("--out",required=True)
    a=p.parse_args();plan=make_plan(a.base,a.head,a.checkpoint);stages,blocked=route(plan,a.label)
    # Bind the execution implementation to each fingerprint, not just source includes.
    import hashlib
    root=Path(__file__).resolve().parent
    policy={x:hashlib.sha256((root/x).read_bytes()).hexdigest() for x in
            ("inventory.json","plan.py","routing.py","execute.py","reuse.py","rest.py","bootstrap.ps1")}
    policy["workflow"]=hashlib.sha256((root.parent.parent/".github/workflows/g21-ci-opt2-execution.yml").read_bytes()).hexdigest()
    for v in stages.values():
        for entry in v:
            entry["cases"]=[{"group":x["group"],"test":x["test"],"uncertain":bool(x["uncertain"]),
                             "fingerprint":digest({"source":x["input_fingerprint"],"policy":policy}),
                             "baselines":x["identity"]["baselines"]} for x in entry["cases"]]
    plan["routing"]=stages;plan["blocked"]=blocked
    Path(a.out).write_text(json.dumps(plan,indent=2)+"\n")
    if os.environ.get("GITHUB_OUTPUT"):
        with open(os.environ["GITHUB_OUTPUT"],"a",encoding="utf-8") as f:
            for k,v in stages.items():
                f.write(k+"="+json.dumps(v,separators=(",",":"))+"\n"+k+"_count="+str(len(v))+"\n")
            f.write("blocked="+str(len(blocked))+"\nrequired="+str(plan["required"])+"\n")
    print("CI_OPT2_ROUTE",plan["required"],len(blocked),{k:len(v) for k,v in stages.items()})
if __name__=="__main__":main()
