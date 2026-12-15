"""Use existing CI-OPT2 executor and persistent toolchain, with read-only parallel load telemetry."""
import json,os,sys,subprocess,threading,time
from pathlib import Path
from datetime import datetime,timezone
import rf2_bench as base
from rf22a_closure_focal import msvc_identity
OUT=Path("ci-opt2-monitor")
def main():
    entry=json.loads(os.environ["CI_OPT2_ENTRY"]);compiler=entry["compiler"]
    base.req(compiler in ("ucrt64-gcc","msvc"),"compiler")
    base.req(all(x["group"] not in ("capacity-differential","integrated-differential") for x in entry["cases"]),"temporal execution forbidden")
    base.req(os.environ.get("RUNNER_NAME","").startswith("DESKTOP-SAFGO15-cpu-"),"CPU runner only")
    OUT.mkdir(exist_ok=False)
    result={"head":os.environ["GITHUB_SHA"],"run":os.environ["GITHUB_RUN_ID"],"attempt":os.environ["GITHUB_RUN_ATTEMPT"],"runner":os.environ["RUNNER_NAME"],"job_name":os.environ["CI_OPT2_JOB_NAME"],"exit_code":1,"samples":0,"errors":[],"policy":"RF22A_FUNCTIONAL_PARALLEL_MONITORED_NO_TEMPORAL_CLAIM"}
    stop=threading.Event()
    def capture(label):
        s=base.process_snapshot();s["monotonic_s"]=time.monotonic();s["label"]=label
        with (OUT/"host-samples.jsonl").open("a",encoding="utf-8") as f:f.write(json.dumps(s,separators=(",",":"))+"\n")
        result["samples"]+=1
        result["peak_memory_load_pct"]=max(result.get("peak_memory_load_pct",0),s["memory"]["load_pct"])
        result["min_available_bytes"]=min(result.get("min_available_bytes",s["memory"]["available"]),s["memory"]["available"])
        workers=sum(p["name"].lower()=="runner.worker.exe" for p in s["processes"])
        result["max_concurrent_runner_workers"]=max(result.get("max_concurrent_runner_workers",0),workers)
        return s
    def loop():
        while not stop.wait(3):
            try:capture("during")
            except Exception as e:result["errors"].append(type(e).__name__);return
    t=None
    try:
        s=capture("before")
        base.req(s["memory"]["available"]>=2*1024**3 and s["memory"]["load_pct"]<85,"insufficient initial memory")
        if compiler=="msvc":
            path=Path("ci-opt2-msvc-toolchain");path.mkdir()
            base.write(path/"receipt.json",{**msvc_identity(),**{k:result[k] for k in ("head","run","attempt","runner","job_name")},"result":"PASS"})
        t=threading.Thread(target=loop,daemon=True);t.start()
        script="ucrt64.py" if compiler=="ucrt64-gcc" else "execute.py"
        result["exit_code"]=subprocess.call([sys.executable,"scripts/ci-opt2/"+script])
    finally:
        stop.set()
        if t:t.join()
        try:capture("after")
        except Exception as e:result["errors"].append(type(e).__name__)
        base.write(OUT/"result.json",result);base.seal(OUT)
    base.req(result["exit_code"]==0 and not result["errors"] and result["samples"]>=2,"selected execution/monitor failed")
if __name__=="__main__":main()
