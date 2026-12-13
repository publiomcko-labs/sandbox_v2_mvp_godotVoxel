"""Reuse exactly the successful G2f Core/regression jobs; no tests rerun."""
import json, os, subprocess
from pathlib import Path
import native as n
import evidence as e

BASE="84b60ca5ecbd3072167f2349f710e9b22a2bab7f"
RUNS={
 49120586275:{151100753443:"core (ubuntu-latest)",151100753716:"core (windows-2022)"},
 49120586154:{151100753286:"causal-gcc",151100753611:"causal-msvc",151106825468:"integrated-differential",
               151106825482:"previous-support",151106825483:"gcc",151106825500:"msvc",151106825564:"capacity-differential"},
 49120586130:{151100753353:"real-limit-msvc",151100753647:"real-limit-gcc"}}
ALLOWED={"scripts/ci-opt1/g2f_history.py",".github/workflows/g21-r9g-g2f-history.yml",
         "scripts/ci-opt1/r1_release.py","scripts/ci-opt1/stage_g2f.py","scripts/ci-opt1/g2f_reuse_gate.py",
         ".github/workflows/g21-r9g-g2f-recovery.yml"}
def api(path):return json.loads(e.gh("/repos/"+os.environ["GITHUB_REPOSITORY"]+"/actions/"+path))
def main():
    rev=os.environ["GITHUB_SHA"]
    n.require(os.environ["GITHUB_REF"]=="refs/heads/exp/v3-reservoir-parcels","wrong branch")
    n.require(subprocess.check_output(["git","rev-parse","HEAD"]).decode().strip()==rev,"checkout identity")
    paths=subprocess.check_output(["git","diff","--name-only",BASE,rev]).decode().splitlines()
    n.require(all(p in ALLOWED or p.startswith("docs/") for p in paths),"non-instrumental diff; cannot reuse prior tests")
    n.require(n.file_map(n.source_files(Path.cwd(),BASE))==n.file_map(n.source_files(Path.cwd(),rev)),"Native input identity")
    records=[]
    for run,expected in RUNS.items():
        w=api("runs/"+str(run))
        n.require(w["head_sha"]==BASE and w["status"]=="completed" and w["conclusion"]==("failure" if run==49120586275 else "success"),"prior run identity")
        jobs=api("runs/"+str(run)+"/jobs?per_page=100")["jobs"]
        for jid,name in expected.items():
            matches=[j for j in jobs if j["id"]==jid]
            n.require(len(matches)==1 and matches[0]["name"]==name and matches[0]["conclusion"]=="success","prior job not approved")
            records.append({"run":run,"job":jid,"name":name,"status":"PASS_REUSED"})
        if run==49120586275:
            failed=[j for j in jobs if j["id"]==151101517407]
            n.require(len(failed)==1 and failed[0]["conclusion"]=="failure" and
                any(x["name"]=="Incremental production only" and x["conclusion"]=="failure" for x in failed[0]["steps"]),"original failure not preserved")
    n.require(len(records)==11,"expected two Core and nine regression jobs")
    out=Path("reports/generated/g2f-reuse")
    out.mkdir(parents=True,exist_ok=True)
    result={"status":"PASS_REUSED","original_runtime":BASE,"consumer":rev,"changed_paths":paths,
            "jobs":records,"core_reexecuted":False,"regressions_reexecuted":False}
    n.write_json(out/"reuse.json",result)
    print("G2F_CORE_REGRESSION_REUSE",json.dumps(result),flush=True)
if __name__=="__main__":main()
