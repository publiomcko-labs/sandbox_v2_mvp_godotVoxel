"""Execute a deliberately failing non-hydraulic test; require incomplete coverage."""
import hashlib,json,os,subprocess,sys
from pathlib import Path
from plan import Snapshot,digest
from coverage import authenticate_current
def req(c,m):
    if not c:raise RuntimeError(m)
def main():
    s=Snapshot(os.environ["GITHUB_SHA"])
    rows=[]
    for p in ("scripts/ci-opt2/smoke_fail.cpp","scripts/ci-opt2/smoke_a.cpp"):
        deps,unknown=s.closure(p)
        rows.append({"group":"smoke-failure-contract","test":p,"fingerprint":digest({"deps":deps,"scope":"EXPECTED_FAILURE_ONLY"}),"uncertain":bool(unknown),"baselines":[]})
    entry={"id":"failure-contract","compiler":"msvc","hosted":False,"cases":rows}
    env=dict(os.environ,CI_OPT2_ENTRY=json.dumps(entry),CI_OPT2_JOB_NAME="CI-OPT-2 expected failure contract",CI_OPT2_REUSE_PINS="[]")
    p=subprocess.run([sys.executable,"scripts/ci-opt2/execute.py"],env=env)
    req(p.returncode!=0,"real failing executable was accepted")
    m=json.loads(Path("ci-opt2-evidence/receipt.json").read_text())
    req(len(m["cases"])==1 and m["cases"][0]["result"]=="FAIL" and m["cases"][0]["exit_code"]!=0,"expected original FAIL and incomplete group")
    c=m["cases"][0];log=Path("ci-opt2-evidence/logs")/(hashlib.sha256(c["case"].encode()).hexdigest()+".txt")
    req(b"unexpected return 7" in log.read_bytes(),"wrong real failure")
    print("CI_OPT2_EXPECTED_REAL_FAILURE_AND_INCOMPLETE_GROUP_PRESERVED",flush=True)
if __name__=="__main__":main()
