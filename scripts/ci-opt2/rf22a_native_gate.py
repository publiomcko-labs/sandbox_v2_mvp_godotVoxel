"""RF22A Native-only release. Replay authentication, never execute Core cases."""
import hashlib,json,os,copy
from pathlib import Path
from unittest.mock import patch
from plan import Snapshot
from operational import ancestor,documentation
import rf22a_closure_core as core
import rf2_native_only as r1
from rf2_gate import save
AUTH="946e4d15a42f09c552b360370835822233c396c7"
PRODUCER="dbe441a34210302fc637f30cf15f7b57429bfbec"
RUN=49557756539
PLAN=(16886248268,"9b16b9272d53969e018fec3705302e705c7ec19e13ce71401f96501e05b96488")
VERDICT=(16893875018,"f7dffcbff538bc8e5e0d51a12e34c4626c93ea42fdf313c418080ac392418876")
POLICY={".github/workflows/g21-rf22a-native.yml","scripts/ci-opt2/rf22a_native_gate.py"}
BLOBS={"native/src/fluids/rpl1_motion.hpp":"5905114c6c9898ba654670912d6aa18df6145b2c","native/src/fluids/rpl2_basins.hpp":"1cbe0f12722ed2a41b9b155709b5f1a3d064f0d9","native/src/v3_world_session.cpp":"51b6c2ec0c6c036682c66fa7fa438d36661ae704","native/src/fluids/rf2_refinement.hpp":"481f08148296346cf6348b1221b5ce2e1305f92a"}
def req(ok,m):
    if not ok:raise RuntimeError(m)
def delta(a,b):
    return {p for p in a.files.keys()|b.files.keys() if a.files.get(p)!=b.files.get(p) and not documentation(p)}
def scope(head):
    req(os.environ["GITHUB_REPOSITORY"]==core.REPO and os.environ["GITHUB_REF"]=="refs/heads/exp/v3-reservoir-parcels" and ancestor(PRODUCER,AUTH) and ancestor(AUTH,head),"authorization")
    a,b,c=map(Snapshot,(PRODUCER,AUTH,head))
    req(not delta(a,b) and delta(b,c)==POLICY,"unexpected runtime/CI change")
    req(all(a.files[p][2]==b.files[p][2]==c.files[p][2]==v for p,v in BLOBS.items()),"qualified runtime blobs")
    return c
def ids(p,v):
    expected={core.cid(x) for x in p["cases"] if x["group"] not in ("capacity-differential","integrated-differential")}
    reused=[x["case"] for x in v["reused"]]
    new=[c["case"] for q in v["new_receipts"] for c in q["cases"]]
    req(len(expected)==59 and len(reused)==15 and len(new)==44 and len(set(new+reused))==59 and set(new+reused)==expected,"functional coverage")
    req(v["reused"]==p["reused"] and v["focals"]==p["accepted_focals"] and v["blocked"]==p["blocked"] and not v["missing"],"material binding")
    req(v["result"]=="RF22A_FUNCTIONAL_COMPLETE_NATIVE_TEMPORAL_PENDING" and v["covered_functional"]==v["functional_required"]==59 and len(v["new_receipts"])==11 and len(v["blocked"])==2 and {x["group"] for x in v["blocked"]}=={"capacity-differential","integrated-differential"} and v["native"]==v["benchmarks"]==v["rf22bcd_rf3"]=="NOT_AUTHORIZED","scope/verdict")
    req(all(c["result"]=="PASS" and c["exit_code"]==0 for q in v["new_receipts"] for c in q["cases"]) and all(x["result"]=="PASS" for x in v["reused"]),"non-PASS")
    req(len(v["focals"])==4 and {x["artifact"] for x in v["focals"]}=={16886636775,16885893365,16887242000,16888295645},"focal evidence")
    return expected
def selftest(p,v):
    ids(p,v)
    for key,value in (("covered_functional",58),("missing",["lost"]),("benchmarks","AUTHORIZED"),("blocked",[]),("focals",[])):
        q=copy.deepcopy(v);q[key]=value
        try:ids(p,q)
        except RuntimeError:continue
        raise RuntimeError("negative accepted: "+key)
    q=copy.deepcopy(v);q["new_receipts"][0]["cases"][0]["exit_code"]=1
    try:ids(p,q)
    except RuntimeError:pass
    else:raise RuntimeError("negative exit accepted")
    q=copy.deepcopy(v);q["reused"][0]["case"]=q["new_receipts"][0]["cases"][0]["case"]
    try:ids(p,q)
    except RuntimeError:pass
    else:raise RuntimeError("overlap accepted")
    print("RF22A_NATIVE_GATE_NEGATIVE_CONTRACTS_PASS 7",flush=True)
def main():
    head=os.environ["GITHUB_SHA"];scope(head)
    run,j=core.run_job(RUN,152617943999,PRODUCER,core.WORKFLOW,"success")
    req(run["status"]=="completed" and run["conclusion"]=="success" and j["name"]=="disposition","functional run")
    _,pj=core.run_job(RUN,152588818011,PRODUCER,core.WORKFLOW,"success");req(pj["name"]=="plan","plan job")
    pa,_,pz=core.archive(*PLAN,RUN);va,_,vz=core.archive(*VERDICT,RUN)
    pm,vm=core.manifest(pz),core.manifest(vz)
    req(core.sha(pz.read("plan.json"))=="76e89da1dda9d6845e60e0fc7a2a37b452462e1b7ce084e6c3cc2476042e31bb" and core.sha(vz.read("receipt.json"))=="b9be084c6485e326f2db1b181b3b244f8f6f52d4d88c10a576af80ba0ced683a","sealed payload hashes")
    p=core.unique_json(pz.read("plan.json"));v=core.unique_json(vz.read("receipt.json"))
    req(p["head"]==v["head"]==PRODUCER and v["run"]==RUN and v["attempt"]==1 and v["plan_artifact"]==PLAN[0] and v["plan_digest"]==pa["digest"],"plan/verdict producer")
    ids(p,v);selftest(p,v)
    # Reconstruct the admitted historical planner and consumer under their
    # ORIGINAL identity. All operations are read-only artifact authentication;
    # no test executable, workflow dispatch, compiler or benchmark is run.
    with patch.dict(os.environ,{"GITHUB_SHA":PRODUCER,"GITHUB_RUN_ID":str(RUN),"GITHUB_RUN_ATTEMPT":"1"}):
        rebuilt=core.build()
        req(rebuilt==p,"reconstructed functional plan mismatch")
        core.consume()
    reconstructed=core.unique_json(Path("ci-opt2-verdict/receipt.json").read_bytes())
    req(reconstructed==v,"reconstructed functional verdict mismatch")
    proof=r1.authenticate_r1(core.get);r1.verify_policy(head)
    receipt={"result":"RF22A_NATIVE_R1_AUTHORIZED","head":head,"authorization":AUTH,"qualified_producer":PRODUCER,"functional_run":RUN,"functional_verdict":VERDICT[0],"functional_digest":VERDICT[1],"functional_manifest":vm,"plan_artifact":PLAN[0],"plan_digest":PLAN[1],"plan_manifest":pm,"covered_functional":59,"new_functional_executions":0,"focals_preserved":v["focals"],"accepted_gcc_pairs":13,"accepted_msvc_pairs":13,"blocked":v["blocked"],"runtime_blobs":BLOBS,"proof":proof,"native":"AUTHORIZED_NOT_EXECUTED","producer_focal":"PENDING","benchmarks":"NOT_AUTHORIZED","rf22bcd_rf3":"NOT_AUTHORIZED"}
    save("rf22a-native-preflight","receipt.json",receipt)
    with open(os.environ["GITHUB_OUTPUT"],"a",encoding="utf-8") as f:f.write("native_authorized=true\n")
    print("RF22A_NATIVE_PREFLIGHT_PASS 59/59 + focals preserved; zero regressions",flush=True)
if __name__=="__main__":main()
