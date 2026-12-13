"""Explicit post-approval CI-OPT-1-R1 production entrypoint.
One Windows reservation for build+parser, or either stage separately.
The focal verify workflow never invokes this module's build/parser.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import time
import types
from unittest.mock import patch
import native as n
import evidence as e
import native_r1 as r

def read(p): return json.loads(Path(p).read_bytes())
def proof_contract(result,policy_hash):
    n.require(result["status"]=="R1_FOCAL_PASS" and result["mode"]=="verify"
              and result["original_production_restored"] is True and result["synthetic_probe_published"] is False
              and result["fingerprint"]["policy"]["implementation_sha256"]==policy_hash
              and result["fingerprint"]["policy"]["anchor_key"]==r.ANCHOR_KEY
              and result["incremental_build"]["cpp_compiles"]==result["incremental_build"]["bindings_generations"]==0
              and result["incremental_build"]["first_party_compiles"]>0
              and result["physics"]==result["parser"]==result["full_qualification"]=="NOT_RUN",
              "R1 focal proof not compatible")

# Exception scoped exclusively to the previously approved, immutable proof ZIP.
APPROVED_PROOF=("16677288102","49117660606","f878828d3d50705c62068fe890cce45df3b4729b",
                "e13d77d30ca241dd2ba45003c6430d83d52854873663fad790512d7eb046fdd1")
APPROVED_AUDIT_PATH="49117660606-1/audit-authenticated.zip"

def proof_audit_member(z,identity,expected=r.AUDIT[3]):
    if tuple(map(str,identity))==APPROVED_PROOF:
        names=[x for x in z.namelist() if x=="audit-authenticated.zip" or x.endswith("/audit-authenticated.zip")]
        n.require(len(names)==2 and names.count(APPROVED_AUDIT_PATH)==1,
                  "unexpected approved audit member layout")
        data=z.read(APPROVED_AUDIT_PATH)
        n.require(hashlib.sha256(data).hexdigest()==expected,"approved audit member SHA-256 mismatch")
        # Historical duplicate is admitted only if the exact two members
        # are byte-identical. No generic ambiguity fallback.
        n.require(all(z.read(name)==data for name in names),"nonidentical approved audit duplicate")
        return data
    data=e.read_one(z,"audit-authenticated.zip")
    n.require(hashlib.sha256(data).hexdigest()==expected,"audit member SHA-256 mismatch")
    return data

def audit_member_contract():
    import io,zipfile,warnings
    data=b"authenticated audit fixture"
    h=hashlib.sha256(data).hexdigest()
    exact=APPROVED_AUDIT_PATH
    alias="previous/audit-authenticated.zip"
    other=("999","999","other","other")
    def fixture(entries):
        f=io.BytesIO()
        with warnings.catch_warnings():
            warnings.simplefilter("ignore",UserWarning)
            with zipfile.ZipFile(f,"w") as z:
                for name,content in entries:z.writestr(name,content)
        return zipfile.ZipFile(f)
    def rejected(entries,identity=APPROVED_PROOF,expected=h):
        with fixture(entries) as z:
            try:proof_audit_member(z,identity,expected)
            except RuntimeError:return
        raise RuntimeError("invalid audit member layout/content accepted")
    with fixture([(exact,data),(alias,data)]) as z:
        n.require(proof_audit_member(z,APPROVED_PROOF,h)==data,"exact approved member")
    with fixture([(alias,data)]) as z:
        n.require(proof_audit_member(z,other,h)==data,"ordinary unique member")
    rejected([(exact,data),(alias,data)],other)
    rejected([(exact,data),(alias,b"changed")])
    rejected([(exact,b"changed"),(alias,b"changed")])
    rejected([(alias,data),("extra/audit-authenticated.zip",data)])
    rejected([(exact,data),(exact,data)])
    rejected([(exact,data),(alias,data),("extra/audit-authenticated.zip",data)])
    rejected([(exact,data)])
    rejected([(alias,data)],other,"0"*64)
    print("R1_EXACT_AUDIT_MEMBER_CONTRACT_PASS",flush=True)

def selftest():
    import copy
    good={"status":"R1_FOCAL_PASS","mode":"verify","original_production_restored":True,
          "synthetic_probe_published":False,"fingerprint":{"policy":{"implementation_sha256":"a","anchor_key":r.ANCHOR_KEY}},
          "incremental_build":{"cpp_compiles":0,"bindings_generations":0,"first_party_compiles":1},
          "physics":"NOT_RUN","parser":"NOT_RUN","full_qualification":"NOT_RUN"}
    proof_contract(good,"a")
    for field,value in (("original_production_restored",False),("synthetic_probe_published",True),("status","FAIL")):
        bad=copy.deepcopy(good);bad[field]=value
        try: proof_contract(bad,"a")
        except RuntimeError: pass
        else: raise RuntimeError("invalid proof accepted")
    try: proof_contract(good,"different")
    except RuntimeError: pass
    else: raise RuntimeError("policy drift accepted")
    audit_member_contract()
    print("R1_RELEASE_PROOF_CONTRACT_PASS")

def checkout():
    root=Path.cwd().resolve()
    rev=os.environ["GITHUB_SHA"]
    n.require(os.environ["GITHUB_REF"]=="refs/heads/exp/v3-reservoir-parcels" and
              os.environ["RUNNER_NAME"]=="DESKTOP-SAFGO15" and os.environ.get("R1_APPROVED")=="true",
              "explicit R1 acceptance and correct runner required")
    n.require(n.git(root,"rev-parse","HEAD").decode().strip()==rev and
              not n.git(root,"status","--porcelain","--untracked-files=no").strip(),"checkout drift")
    os.environ.update(GIT_CONFIG_COUNT="2",GIT_CONFIG_KEY_0="core.autocrlf",
                      GIT_CONFIG_VALUE_0="true",GIT_CONFIG_KEY_1="core.eol",GIT_CONFIG_VALUE_1="crlf")
    return root,rev

def build(args):
    root,rev=checkout()
    t=time.perf_counter()
    out=args.root
    out.mkdir(parents=True,exist_ok=True)
    z=e.archive(args.artifact,args.run,args.publisher,args.digest,"success")
    proof=json.loads(e.read_one(z,"r1-result.json"))
    proof_contract(proof,n.sha(Path(r.__file__)))
    nested=proof_audit_member(z,(args.artifact,args.run,args.publisher,args.digest))
    print("R1_AUDIT_MEMBER_AUTHENTICATED",json.dumps({"path":APPROVED_AUDIT_PATH if tuple(map(str,(args.artifact,args.run,args.publisher,args.digest)))==APPROVED_PROOF else "unique member",
        "sha256":hashlib.sha256(nested).hexdigest()}),flush=True)
    original=e.archive
    def reuse_audit(*a,**kw):
        if a==r.AUDIT:
            kw["authenticated_container_bytes"]=nested
        return original(*a,**kw)
    with patch.object(e,"archive",side_effect=reuse_audit):
        anchor,inv=r.archive_anchor(out)
    files,source=r.source_map(root,rev)
    base,audit=r.toolchain_current(anchor,inv,source)
    n.require(audit["stable_key"]==proof["fingerprint"]["stable_key"],"effective R1 dependency key changed")
    store=Path(os.environ["LOCALAPPDATA"])/"SandboxV3CI"/"native-v1"
    work=store/("production-"+r.ANCHOR_KEY[:24]);receipt=work.with_suffix(".json")
    with r.locked(store):
        validation_started=time.perf_counter()
        n.require(n.validate_cache(work,receipt,r.ANCHOR_KEY),"production anchor invalid; no cold")
        validation_seconds=round(time.perf_counter()-validation_started,3)
        graph_metrics={}
        original_scons=n.scons
        def guarded_scons(slot,log):
            # Preflight exact graph after source sync, before any actual compiler work.
            graph_metrics.update(r.graph(slot,out,"production-dry-graph"))
            return original_scons(slot,log)
        with patch.object(n,"scons",side_effect=guarded_scons):
            result=r.production(work,receipt,out,base,source,files)
        target=root/".tools/godot.exe"
        target.parent.mkdir(parents=True,exist_ok=True)
        if not target.is_file() or n.sha(target)!=n.ENGINE:
            shutil.copyfile(work/".tools/godot.exe",target)
    result.update(schema=n.SCHEMA,fingerprint_policy=r.POLICY,stable_key=audit["stable_key"],
                  proof_artifact=int(args.artifact),proof_digest=args.digest,wall_seconds=round(time.perf_counter()-t,3),
                  fingerprint=audit,cache_validation_seconds=validation_seconds,production_dry_graph=graph_metrics)
    n.write_json(out/"metrics.json",result)
    print("R1_PRODUCTION_BUILD_PASS",json.dumps(result),flush=True)

def install(args):
    root,rev=checkout()
    if args.local:
        m=read(args.root/"candidate.json")
        n.require(m["publisher_sha"]==m["consumer_sha"]==rev and m["build_base"]["r1_policy"]["implementation_sha256"]==n.sha(Path(r.__file__)),"local R1 identity")
        n.require(m["native_inputs"]==n.file_map(n.source_files(root,rev))==n.file_map(n.source_files(root,m["producer_sha"])) and
                  m["build_base"]["build_driver"]==n.sha(Path(n.__file__)) and
                  m["fingerprint"]==n.digest({"source":m["native_inputs"],"base":m["build_base"],"api_sha256":m["api_sha256"]}) and
                  m["godot_sha256"]==n.ENGINE and m["target"]=="template_debug" and m["performance"]=="NOT_TESTED" and m["pin_promoted"] is False,
                  "local build fingerprint")
        for name,field in ((n.DLL,"dll_sha256"),("extension_api.json","api_sha256")):
            n.require(n.sha(args.root/name)==m[field],"local candidate bytes mismatch")
        for name in (n.DLL,"extension_api.json"):
            p=root/name;p.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(args.root/name,p)
        n.write_json(root/"ci-opt1-reuse.json",{"schema":n.SCHEMA,"status":"PASS_LOCAL_GROUPED",
            "artifact_id":int(args.artifact),"run_id":int(args.run),"archive_sha256":args.digest,
            "producer_sha":m["producer_sha"],"publisher_sha":rev,"consumer_sha":rev,
            "fingerprint":m["fingerprint"],"dll_sha256":m["dll_sha256"],"api_sha256":m["api_sha256"],
            "godot_sha256":n.ENGINE,"parser":"NOT_RUN","physics":"NOT_RUN"})
    else:
        z=e.archive(args.artifact,args.run,args.publisher,args.digest)
        jobs=json.loads(e.gh("/repos/"+os.environ["GITHUB_REPOSITORY"]+"/actions/runs/"+str(args.run)+"/jobs"))["jobs"]
        n.require(any(any(x["name"]=="Publish authenticated R1 build" and x["conclusion"]=="success" for x in j["steps"]) for j in jobs),
                  "no successful build publication")
        m=json.loads(e.read_one(z,"candidate.json"))
        n.require(m["build_base"]["r1_policy"]["implementation_sha256"]==n.sha(Path(r.__file__)),"R1 policy drift")
        e.candidate_from_archive(args,z)
    print("R1_PARSER_INPUT_AUTHENTICATED",flush=True)

if __name__=="__main__":
    p=argparse.ArgumentParser();sub=p.add_subparsers(dest="mode",required=True)
    sub.add_parser("selftest")
    for mode in ("build","install"):
        q=sub.add_parser(mode);q.add_argument("root",type=Path)
        for field in ("artifact","run","publisher","digest"):q.add_argument("--"+field,required=True)
        if mode=="install":q.add_argument("--local",action="store_true")
    a=p.parse_args()
    if a.mode=="selftest":selftest()
    elif a.mode=="build":build(a)
    else:install(a)
