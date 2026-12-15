"""Recover only RF22B MSVC; exact runtime and identifier-only fixture repair."""
import hashlib,json,os,re
from pathlib import Path
import rf22b_implementation as impl
import rf2_bench as base
ROOT=base.ROOT
PRODUCER="ccc8caa0cece350f23542722d54cfb31249f449a"
REQUEST="docs/diagnostics/evidence/RF22B_MSVC_RECOVERY_REQUEST.json"
ALLOWED={"scripts/ci-opt2/rf22b_msvc_recovery.py",".github/workflows/g21-rf22b-msvc-recovery.yml"}
def main():
    head=base.git("rev-parse","HEAD")
    out=ROOT/"rf22b-recovery-evidence"/("msvc-"+os.environ["GITHUB_RUN_ID"]+"-"+os.environ["GITHUB_RUN_ATTEMPT"])
    out.mkdir(parents=True,exist_ok=False)
    result={"status":"FAIL","head":head,"anchor":impl.ANCHOR,"candidate":impl.CANDIDATE,"contract":impl.CONTRACT,"prior_producer":PRODUCER,"run":os.environ["GITHUB_RUN_ID"],"attempt":os.environ["GITHUB_RUN_ATTEMPT"],"runner":os.environ["RUNNER_NAME"],"mode":"msvc","regressions":0,"native":0,"benchmarks":0,"services_changed":0,"reused_plan":16914480666,"reused_gcc":16914590844,"failed_msvc":16913987482}
    try:
        base.req(head==os.environ["GITHUB_SHA"] and os.environ["GITHUB_REPOSITORY"]=="publiomcko-labs/sandbox_v2_mvp_godotVoxel" and os.environ["GITHUB_REF"]=="refs/heads/exp/v3-reservoir-parcels","remote identity")
        base.req(base.git("merge-base","--is-ancestor",PRODUCER,head)=="","ancestry")
        base.req({p for p in base.git("diff","--name-only",PRODUCER,head).splitlines() if not p.startswith("docs/")}==ALLOWED,"scope drift")
        base.req(json.loads((ROOT/REQUEST).read_bytes())=={"producer":PRODUCER,"candidate":impl.CANDIDATE,"mode":"msvc-only","plan":16914480666,"gcc":16914590844,"failed_msvc":16913987482},"request identity")
        raw=(ROOT/impl.FIXTURE).read_bytes()
        base.req(hashlib.sha256(raw).hexdigest()=="bcb64497682cf48221de55d5698c78cf838e48b47928d58e5936fa89e6723ad2","original fixture identity")
        # Rename only the fixture's global revision constant (C4459); preserve literal output.
        fixed=b"".join(line if b'CONTROLS clock/' in line else re.sub(rb"\brevision\b",b"kRf22bRevision",line) for line in raw.splitlines(keepends=True))
        restored=b"".join(line if b'CONTROLS clock/' in line else re.sub(rb"\bkRf22bRevision\b",b"revision",line) for line in fixed.splitlines(keepends=True))
        base.req(restored==raw and fixed!=raw,"identifier-only repair")
        result["original_fixture_sha256"]=hashlib.sha256(raw).hexdigest()
        src=out/"recovered-source.cpp";src.write_bytes(fixed)
        impl.FIXTURE=str(src.relative_to(ROOT))
        impl.focal(out,result,"msvc")
    except BaseException as exc:result["error"]=str(exc);raise
    finally:
        base.write(out/"result.json",result);base.seal(out)
        print("RF22B_MSVC_RECOVERY_MANIFEST",base.sha(out/"SHA256SUMS"),flush=True)
if __name__=="__main__":main()
