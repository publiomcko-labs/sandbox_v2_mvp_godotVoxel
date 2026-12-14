import hashlib
import io
import json
import os
from pathlib import Path
import subprocess
import tempfile
import zipfile
from plan import make_plan
from reuse import authenticate

def run(*args):
    return subprocess.check_output(["git",*args]).decode().strip()
def put(name,content):
    p=Path(name);p.parent.mkdir(parents=True,exist_ok=True);p.write_text(content)
def commit():
    run("add",".");run("commit","-qm","fixture");return run("rev-parse","HEAD")
def check(condition, msg):
    if not condition:
        raise AssertionError(msg)
def receipt_tests():
    sha="a"*40
    receipt=dict(run_id=1,job_id=2,producer_sha=sha,workflow=".github/workflows/ci.yml",repository="owner/repo",case="a",input_fingerprint="b"*64,environment="c"*64,result="PASS",exit_code=0)
    stream=io.BytesIO()
    with zipfile.ZipFile(stream,"w") as z: z.writestr("receipt.json",json.dumps(receipt))
    blob=stream.getvalue();digest=hashlib.sha256(blob).hexdigest()
    expected=dict(receipt,artifact_id=3,digest=digest)
    artifact=dict(id=3,expired=False,workflow_run={"id":1},digest="sha256:"+digest)
    job=dict(id=2,run_id=1,head_sha=sha,conclusion="success",status="completed",run_attempt=1)
    producer=dict(id=1,head_sha=sha,path=receipt["workflow"],repository={"full_name":"owner/repo"},conclusion="success",status="completed",run_attempt=1)
    check(authenticate(blob,artifact,producer,job,expected)["disposition"]=="AUTHENTICATED_REUSE","valid receipt")
    for label,b,a,r,j,e in [
        ("expired",blob,dict(artifact,expired=True),producer,job,expected),
        ("failed",blob,artifact,dict(producer,conclusion="failure"),job,expected),
        ("job failed",blob,artifact,producer,dict(job,conclusion="failure"),expected),
        ("missing",blob,artifact,producer,job,dict(expected,environment="")),
        ("mismatch",blob,artifact,producer,job,dict(expected,input_fingerprint="d"*64)),
        ("tamper",blob+b"x",artifact,producer,job,expected),
        ("attempt",blob,artifact,producer,dict(job,run_attempt=2),expected)]:
        try: authenticate(b,a,r,j,e)
        except ValueError: pass
        else: raise AssertionError(label)
    for label,entries in [("ambiguous",[("receipt.json",receipt),("other/receipt.json",receipt)]),
                          ("individual failure",[("receipt.json",dict(receipt,result="FAIL",exit_code=1))])]:
        stream=io.BytesIO()
        with zipfile.ZipFile(stream,"w") as z:
            for name,data in entries:z.writestr(name,json.dumps(data))
        b=stream.getvalue();d=hashlib.sha256(b).hexdigest()
        try: authenticate(b,dict(artifact,digest="sha256:"+d),producer,job,dict(expected,digest=d))
        except ValueError: pass
        else: raise AssertionError(label)

def selector_tests():
    from plan import INV, source
    cwd=os.getcwd()
    with tempfile.TemporaryDirectory() as tmp:
        try:
            os.chdir(tmp);run("init","-q");run("config","user.email","fixture@example.invalid");run("config","user.name","fixture")
            for group in INV["groups"]:
                put(".github/workflows/"+group["workflow"],"fixture")
                for t in group["tests"]: put(source(t),'#include <cassert>\n#include "fluids/a.hpp"\n')
            put("native/src/fluids/a.hpp",'#include "b.hpp"\n')
            put("native/src/fluids/b.hpp","// base\n")
            base=commit()
            put("docs/diagnostics/a.md","report")
            docs=commit();check(make_plan(base,docs)["required"]==0,"docs only")
            put("tests/v3/test_rfc123_trace.cpp","// independent")
            focal=commit();check(make_plan(docs,focal)["required"]==0,"own fixture")
            put(".github/workflows/g21-rf-fix0-recovery.yml","own workflow")
            recovery=commit();check(make_plan(focal,recovery)["required"]==0,"own recovery")
            put("native/src/fluids/b.hpp","// changed")
            header=commit();p=make_plan(recovery,header);check(p["required"]==len(p["cases"]),"transitive header")
            put("tests/v3/test_g21_wet_route.cpp",'#include "fluids/a.hpp"\n// changed')
            test=commit();check(make_plan(header,test)["required"]==2,"test itself both compilers")
            put("scripts/unknown.py","print(1)")
            unknown=commit();p=make_plan(test,unknown);check(p["required"]==len(p["cases"]),"unknown script")
            p=make_plan(base,docs,True);check(p["required"]==len(p["cases"]),"checkpoint")
            put(".github/workflows/g21-relay-core.yml","new flags/baseline/compiler")
            wf=commit();p=make_plan(unknown,wf);check(p["required"]==59,"workflow scope")
            put("native/src/fluids/a.hpp",'#include DYNAMIC_HEADER\n')
            dynamic=commit();p=make_plan(wf,dynamic);check(p["required"]==len(p["cases"]),"dynamic include")
            check(len({(x["group"],x["test"]) for x in p["cases"]})==len(p["cases"]),"unique case")
            put("native/src/fluids/a.hpp",'#include <fstream>\nstd::ifstream external("fixture.bin");\n')
            runtime=commit();put("tests/v3/test_rfc123_trace.cpp","// unrelated")
            after=commit();p=make_plan(runtime,after)
            check(p["required"]==len(p["cases"]),"uncertain runtime file dependency")
            put("native/src/fluids/a.hpp",'#include <fstream>\nstd::ofstream journal;\n')
            output=commit();put("tests/v3/test_rfc123_trace.cpp","// independent")
            after=commit();check(make_plan(output,after)["required"]==0,"output-only stream is not runtime input")
        finally:os.chdir(cwd)

if __name__=="__main__":
    receipt_tests();selector_tests()
    from routing import route
    from plan import INV,source
    rows=[{"group":g["id"],"test":source(t),"disposition":"REQUIRED_EXECUTION",
           "identity":{"compiler":g["compiler"]}} for g in INV["groups"] for t in g["tests"]]
    stages,blocked=route({"cases":rows})
    check(len(blocked)==58 and sum(len(e["cases"]) for v in stages.values() for e in v)==3,"hosted route limited to observed portable cases")
    stages,blocked=route({"cases":rows},"sandbox-v3-cpu")
    check(len(blocked)==2 and sum(len(e["cases"]) for v in stages.values() for e in v)==59,"benchmarks require qualified host-wide exclusion")
    try:route({"cases":rows},"interactive-gpu")
    except ValueError:pass
    else:raise AssertionError("GPU label admitted")
    check(all(not e["hosted"] for v in stages.values() for e in v),"local preferred")
    print("CI_OPT2_FOCAL_CONTRACTS_PASS")
