"""G2f independent collection/evaluation using approved R1 artifacts."""
import argparse, hashlib, json, os, re, shutil, subprocess, sys, time, types
from pathlib import Path
import native as n
import evidence as e

def read(path):return json.loads(Path(path).read_text(encoding="utf-8-sig"))
def cfg():
    os.environ.update(GIT_CONFIG_COUNT="2",GIT_CONFIG_KEY_0="core.autocrlf",
                      GIT_CONFIG_VALUE_0="true",GIT_CONFIG_KEY_1="core.eol",GIT_CONFIG_VALUE_1="crlf")
    n.require(os.environ["GITHUB_REF"]=="refs/heads/exp/v3-reservoir-parcels","wrong branch")
def api(path):return json.loads(e.gh("/repos/"+os.environ["GITHUB_REPOSITORY"]+"/actions/"+path))
def member(z,path):return json.loads(e.read_one(z,path))
def verify(build,parser,artifact,run,publisher,digest):
    m=member(build,"candidate.json")
    metrics=member(build,"metrics.json")
    p=member(parser,"ci-opt1-reuse.json")
    n.require(m["publisher_sha"]==m["consumer_sha"]==publisher and m["godot_sha256"]==n.ENGINE and
              m["native_inputs"]==n.file_map(n.source_files(Path.cwd(),publisher)) and
              m["native_inputs"]==n.file_map(n.source_files(Path.cwd(),m["producer_sha"])) and
              m["build_base"]["build_driver"]==n.sha(Path(n.__file__)) and
              m["fingerprint"]==n.digest({"source":m["native_inputs"],"base":m["build_base"],"api_sha256":m["api_sha256"]}),
              "build identity")
    n.require(metrics["cache_hit"] and metrics["build"]["cpp_compiles"]==metrics["build"]["bindings_generations"]==0 and
              metrics["fingerprint_policy"]=="ci-opt1-r1-ngen-diagnostic-logs-v1" and metrics["proof_artifact"]==16677288102,
              "approved incremental R1 gate")
    n.require(m["build_base"]["r1_policy"]["implementation_sha256"]=="8e668a8f124cf722208ad78a3dc03451627bde50e7a506ccdc407f630b6bbed5","policy drift")
    n.require(p["status"]=="PASS_LOCAL_GROUPED" and p["artifact_id"]==int(artifact) and p["run_id"]==int(run) and
              p["archive_sha256"]==digest and p["publisher_sha"]==p["consumer_sha"]==publisher and
              all(p[k]==m[k] for k in ("producer_sha","fingerprint","dll_sha256","api_sha256","godot_sha256")),"parser receipt mismatch")
    err=e.read_one(parser,"ci-opt1-parse-err.txt").decode("utf-8",errors="replace")
    e.read_one(parser,"ci-opt1-parse-out.txt")
    n.require(not re.search(r"SCRIPT ERROR:|Parser Error:|GDExtension.*(failed|error)|Failed loading resource",err,re.I),"parser log failed")
    jobs=api("runs/"+str(run)+"/jobs")["jobs"]
    matching=[j for j in jobs if any(x["name"]=="Isolated parser only" and x["conclusion"]=="success" for x in j.get("steps",[]))]
    n.require(len(matching)==1 and matching[0]["conclusion"]=="success","grouped build/parser job not successful")
    for name,key in ((n.DLL,"dll_sha256"),("extension_api.json","api_sha256")):
        n.require(hashlib.sha256(e.read_one(build,name)).hexdigest()==m[key],"runtime member mismatch")
    j=matching[0]
    timing={"job_id":j["id"],"started_at":j.get("started_at"),"completed_at":j.get("completed_at"),
            "steps":[{k:x.get(k) for k in ("name","started_at","completed_at","conclusion")} for x in j["steps"]]}
    return m,metrics,timing
def prepare(args):
    cfg()
    n.require(os.environ["RUNNER_NAME"]=="DESKTOP-SAFGO15","wrong runner")
    out=args.root;out.mkdir(parents=True,exist_ok=True)
    publisher=os.environ["GITHUB_SHA"]
    artifacts=api("runs/"+str(args.run)+"/artifacts?per_page=100")["artifacts"]
    name="ci-opt1-r1-parser-"+str(args.run)+"-"+os.environ["GITHUB_RUN_ATTEMPT"]
    parsers=[a for a in artifacts if a["name"]==name and not a["expired"]]
    n.require(len(parsers)==1,"missing unique grouped parser artifact")
    pa=parsers[0];pd=pa["digest"].removeprefix("sha256:")
    build=e.archive(args.artifact,args.run,publisher,args.digest)
    (out/"build-authenticated.zip").write_bytes(build.fp.getvalue())
    parser=e.archive(pa["id"],args.run,publisher,pd)
    (out/"parser-authenticated.zip").write_bytes(parser.fp.getvalue())
    m,metrics,timing=verify(build,parser,args.artifact,args.run,publisher,args.digest)
    e.candidate_from_archive(types.SimpleNamespace(artifact=str(args.artifact),run=str(args.run),publisher=publisher,digest=args.digest),build)
    n.write_json(out/"manifest.json",m)
    n.write_json(out/"build-parser-receipt.json",{"build_artifact":int(args.artifact),"build_digest":args.digest,
        "parser_artifact":pa["id"],"parser_digest":pd,"run":int(args.run),"publisher":publisher,"metrics":metrics,"timing":timing})
    print("G2F_R1_REUSED",json.dumps({"build":metrics,"timing":timing,"parser_artifact":pa["id"]}),flush=True)
def seal(root):
    screen=read(root/"baseline_screen.json")
    n.require(screen["status"] in ("BASELINE_OPPORTUNITY_PASS","INSUFFICIENT_BASELINE_OPPORTUNITY"),"screen disposition")
    files=["build-authenticated.zip","parser-authenticated.zip","manifest.json","build-parser-receipt.json","baseline_screen.json",
           "OFF/metadata.json","OFF/stdout.txt","OFF/stderr.txt"]
    if screen["status"]=="BASELINE_OPPORTUNITY_PASS":files+=["ON/metadata.json","ON/stdout.txt","ON/stderr.txt"]
    n.require(all((root/x).is_file() for x in files),"collection incomplete")
    n.require((root/"ON/metadata.json").exists()==(screen["status"]=="BASELINE_OPPORTUNITY_PASS"),"conditional ON")
    n.write_json(root/"collection-receipt.json",{"schema":"g2f-phase1-collection-v1","publisher":os.environ["GITHUB_SHA"],
                 "run":int(os.environ["GITHUB_RUN_ID"]),"files":{x:n.sha(root/x) for x in files}})
def evaluate(args):
    cfg();out=args.root;out.mkdir(parents=True,exist_ok=True)
    z=e.archive(args.artifact,args.run,args.publisher,args.digest)
    rec=member(z,"collection-receipt.json")
    n.require(rec["schema"]=="g2f-phase1-collection-v1" and rec["publisher"]==args.publisher and rec["run"]==int(args.run),"collection identity")
    jobs=api("runs/"+str(args.run)+"/jobs")["jobs"]
    n.require(any(j["name"]=="collect" and j["conclusion"]=="success" for j in jobs),"collection not successful")
    for name,h in rec["files"].items():
        p=out/name;p.parent.mkdir(parents=True,exist_ok=True)
        raw=e.read_one(z,name)
        n.require(hashlib.sha256(raw).hexdigest()==h,"collection digest")
        p.write_bytes(raw)
    r=read(out/"build-parser-receipt.json")
    build=e.archive(r["build_artifact"],r["run"],r["publisher"],r["build_digest"],authenticated_container_bytes=(out/"build-authenticated.zip").read_bytes())
    parser=e.archive(r["parser_artifact"],r["run"],r["publisher"],r["parser_digest"],authenticated_container_bytes=(out/"parser-authenticated.zip").read_bytes())
    m,metrics,timing=verify(build,parser,r["build_artifact"],r["run"],r["publisher"],r["build_digest"])
    n.require(m==read(out/"manifest.json") and metrics==r["metrics"] and timing==r["timing"],"receipt changed")
    # REST step timestamps have second resolution; measured SCons and
    # fingerprint timers retain their original finer granularity.
    from datetime import datetime
    def seconds(a,b):
        return (datetime.fromisoformat(b.replace("Z","+00:00"))-datetime.fromisoformat(a.replace("Z","+00:00"))).total_seconds()
    job=next(j for j in jobs if j["name"]=="collect" and j["conclusion"]=="success")
    steps={x["name"]:x for x in timing["steps"]}
    infra={"build":metrics["build"],"fingerprint_seconds":metrics["fingerprint"]["fingerprint_seconds"],
           "cache_validation_seconds":metrics.get("cache_validation_seconds"),
           "production_dry_graph":metrics.get("production_dry_graph"),
           "release_wall_seconds":metrics["wall_seconds"],
           "grouped_job_seconds":seconds(timing["started_at"],timing["completed_at"]),
           "build_step_seconds":seconds(steps["Incremental production only"]["started_at"],steps["Incremental production only"]["completed_at"]),
           "parser_step_seconds":seconds(steps["Isolated parser only"]["started_at"],steps["Isolated parser only"]["completed_at"]),
           "between_build_and_parser_seconds":seconds(steps["Incremental production only"]["completed_at"],steps["Isolated parser only"]["started_at"]),
           "between_native_and_collect_seconds":seconds(timing["completed_at"],job["started_at"]),
           "collect_job_seconds":seconds(job["started_at"],job["completed_at"]),
           "native_job":timing,"collect_job":{k:job.get(k) for k in ("id","started_at","completed_at","steps")},
           "scope":"REST elapsed intervals, not all idle time; build/parser grouped; no separate Windows queue between them"}
    prior=[j for j in jobs if j["name"]=="reuse-core-and-regressions" and j["conclusion"]=="success"]
    if len(prior)==1:infra["reuse_gate_to_native_seconds"]=seconds(prior[0]["completed_at"],timing["started_at"])
    n.write_json(out/"infrastructure-timing.json",infra)
    print("G2F_R1_TIMING",json.dumps({k:v for k,v in infra.items() if k not in ("native_job","collect_job")}),flush=True)
    baseline=read(out/"baseline_screen.json")
    cmd=[sys.executable,"scripts/g21-r9g-g2f/check.py",str(out),str(out/"manifest.json")]
    p=subprocess.run(cmd+["--screen"])
    n.require(p.returncode==(0 if baseline["status"]=="BASELINE_OPPORTUNITY_PASS" else 2) and read(out/"baseline_screen.json")==baseline,"screen changed")
    p=subprocess.run(cmd)
    result=read(out/"evaluation.json")
    print("G2F_FINAL",json.dumps({"status":result["status"],"checker_exit":p.returncode,"runtime":m["producer_sha"],"dll_sha256":m["dll_sha256"]}),flush=True)
    return p.returncode
if __name__=="__main__":
    p=argparse.ArgumentParser();sub=p.add_subparsers(dest="mode",required=True)
    for mode in ("prepare","seal","evaluate"):
        a=sub.add_parser(mode);a.add_argument("root",type=Path)
        if mode!="seal":
            for name in ("artifact","run","digest"):a.add_argument("--"+name,required=True)
        if mode=="evaluate":a.add_argument("--publisher",required=True)
    a=p.parse_args()
    if a.mode=="prepare":prepare(a)
    elif a.mode=="seal":seal(a.root)
    else:sys.exit(evaluate(a))
