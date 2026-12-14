"""Recover only the unexecuted RF-FIX-0 focal regressions. No physics replay."""
import argparse, hashlib, io, json, os, pathlib, subprocess, time, zipfile
ROOT=pathlib.Path.cwd()
OUT=ROOT/"evidence-recovery"
OUT.mkdir(exist_ok=True)
REPO="publiomcko-labs/sandbox_v2_mvp_godotVoxel"
BASE="42f761a7c3f5a2a03ba3539f04dbd7e8ce05e809"
CANDIDATE="068bb5d55dd29fe7489de0c6dfa09ffe4ada1714"
RUN=49262792324
def require(x,msg):
    if not x:raise RuntimeError(msg)
def gh(s):
    return subprocess.run(["gh","api","repos/"+REPO+"/"+s],capture_output=True,check=True,timeout=90).stdout
def js(s):return json.loads(gh(s))
def git(*args):
    return subprocess.check_output(["git",*args],text=True).strip()
def compile_one(source,name,base=False):
    exe=OUT/(name+(".exe" if os.name=="nt" else ""))
    inc="rf-fix0-base/native/src" if base else "native/src"
    args=(["cl","/nologo","/O2","/std:c++20","/EHsc","/W4","/WX","/bigobj","/I",inc,source,"/Fe:"+str(exe)]
        if os.name=="nt" else ["g++","-std=c++20","-O2","-Wall","-Wextra","-Werror","-pedantic","-I",inc,source,"-o",str(exe)])
    subprocess.run(args,check=True,timeout=420)
    return exe
def execute(exe,name):
    p=subprocess.run([str(exe)],capture_output=True,timeout=420)
    (OUT/(name+".txt")).write_bytes(p.stdout+p.stderr)
    print((p.stdout+p.stderr).decode("utf-8",errors="replace"),flush=True)
    require(p.returncode==0,name+" failed: "+str(p.returncode))
    return p.stdout.replace(b"\r\n",b"\n")
def main():
    os.environ.pop("RF_C123_TRACE_PATH",None)
    label="windows-2022" if os.name=="nt" else "ubuntu-latest"
    # Reuse receipts only if every Native input and the original focal
    # fixture is identical to the first candidate; no functional change.
    require(not git("diff","--name-only",CANDIDATE,"HEAD","--","native/","tests/v3/test_rf_fix0.cpp","tests/v3/test_g21_r7_adaptive_emission.cpp","tests/v3/test_g21_r9e_recovered_downstream.cpp","tests/v3/test_rpl2_basins.cpp","tests/v3/test_g21_relay.cpp"),"candidate input drift")
    require(git("-C","rf-fix0-base","rev-parse","HEAD")==BASE,"baseline identity")
    old=js(f"actions/runs/{RUN}")
    require(old["head_sha"]==CANDIDATE and old["run_attempt"]==1,"prior run identity")
    job_id=151560779736 if os.name=="nt" else 151560779234
    for _ in range(90):
        job=js(f"actions/jobs/{job_id}")
        if job["status"]=="completed":break
        time.sleep(10)
    require(job["status"]=="completed","prior job still running; no duplicate execution")
    arts=js(f"actions/runs/{RUN}/artifacts")["artifacts"]
    matches=[a for a in arts if a["name"]=="rf-fix0-core-"+label and not a["expired"]]
    require(len(matches)==1,"missing/ambiguous prior focal receipt")
    a=matches[0]
    raw=gh(f"actions/artifacts/{a['id']}/zip")
    digest=hashlib.sha256(raw).hexdigest()
    require(a["digest"]=="sha256:"+digest and a["workflow_run"]["id"]==RUN,"artifact identity")
    z=zipfile.ZipFile(io.BytesIO(raw))
    require(z.testzip() is None and len(z.namelist())==len(set(z.namelist())),"artifact CRC/member identity")
    require(b"RF_FIX0_BASELINE_REPRO births=40 grew_L=40 internal_L=80 ledger=1" in z.read("before.txt"),"missing old causal repro")
    require(b"RF_FIX0_FOCAL_PASS" in z.read("test_rf_fix0.txt"),"missing corrected focal PASS")
    (OUT/"before-reused.txt").write_bytes(z.read("before.txt"))
    (OUT/"focal-reused.txt").write_bytes(z.read("test_rf_fix0.txt"))
    receipt={"prior_run":RUN,"prior_job":job_id,"prior_artifact":a["id"],"sha256":digest,"compiler":label,"candidate":CANDIDATE,"prior_conclusion":job["conclusion"]}
    (OUT/"reuse.json").write_text(json.dumps(receipt,indent=2))
    if job["conclusion"]=="success":
        for n in z.namelist():
            require("/" not in n and "\\" not in n,"unexpected nested member")
            (OUT/("prior-"+n)).write_bytes(z.read(n))
        print("RF_FIX0_PRIOR_FULL_FOCAL_REUSED",flush=True)
        return
    # A failure outside the known unchanged admission assertion requires
    # separate investigation, not a skipped regression or silent retry.
    # The executor independently read the exact failing job's log and
    # authenticated its archive. Actions GH_TOKEN could not retrieve that
    # historical log blob (49264097163); don't re-download it. Pin this
    # one known failure/receipt, and still independently reproduce the
    # actual numerical discrepancy in BASE and CANDIDATE below.
    require(label=="ubuntu-latest" and job_id==151560779234
        and a["id"]==16739831222
        and digest=="45db0e89c7a2777bbdc558a47560fa7f6114b9ff0de8a97f254be947bada5fc9"
        and set(z.namelist())=={"before.txt","test_rf_fix0.txt","test_g21_r7_adaptive_emission.txt"}
        and not z.read("test_g21_r7_adaptive_emission.txt").strip()
        and job["conclusion"]=="failure","not the independently inspected GCC failure")
    (OUT/"prior-admission-failure.txt").write_text(
        "Executor log inspection: job 151560779234, 2026-12-14T10:17:42.2342148Z, "
        "test_g21_r7_adaptive_emission.cpp:16 admission_control(): "
        "Assertion bound==owner.capacity.volume_at(.565)&&bound<owner.litres failed.\n"
        "This is a pinned observation; baseline/candidate receipts below are independently computed.\n",
        encoding="utf-8")
    p="tests/v3/test_rf_fix0_admission_identity.cpp"
    before=execute(compile_one(p,"admission-before",True),"admission-before")
    after=execute(compile_one(p,"admission-after"),"admission-after")
    require(before==after,"pre-existing admission behavior not identical")
    require(b"original_assert=0" in before,"baseline did not reproduce original failure")
    print("RF_FIX0_UNCHANGED_ADMISSION_ASSERTION_BASELINE_FAIL (not a full regression PASS)",flush=True)
    for name in ["test_rf_fix0_adaptive_affected","test_g21_r9e_recovered_downstream","test_rpl2_basins","test_g21_relay"]:
        execute(compile_one("tests/v3/"+name+".cpp",name),name)
    print("RF_FIX0_REMAINING_AFFECTED_REGRESSIONS_PASS",flush=True)
if __name__=="__main__":main()
