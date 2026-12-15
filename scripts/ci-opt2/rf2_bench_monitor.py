"""RF2.1 monitored computational isolation, read-only Windows counters.
Policy thresholds are fixed before measurement; never select by timing outcome.
"""
import ctypes, json, math, os, re, statistics, time
from pathlib import Path
from datetime import datetime, timezone

POLICY={"id":"RF2_MONITORED_V1","sample_interval_s":0.2,"flank_s":0.25,
        "max_external_mean_cores":2.0,"max_host_busy_pct":75.0,
        "max_memory_load_pct":85,"min_available_bytes":2*1024**3,
        "max_sampling_gap_s":0.75,"min_paired_rounds":6,"min_each_order":2,
        "min_integrated_rounds":2,"max_pair_external_delta_cores":1.0}

def req(ok,msg):
    if not ok:raise RuntimeError(msg)
def counters(s):
    c=s["cpu_100ns"];return c["kernel"]+c["user"],c["idle"]
def delta(a,b):
    x,i=counters(a);y,j=counters(b);total=y-x;idle=j-i
    dt=b["monotonic_s"]-a["monotonic_s"]
    req(dt>0 and total>0 and 0<=idle<=total,"invalid CPU counter interval")
    busy=total-idle
    return {"seconds":dt,"busy_100ns":busy,"busy_pct":100*busy/total,"cores":busy/1e7/dt}
def memory_bad(samples):
    return any(s["memory"]["load_pct"]>=POLICY["max_memory_load_pct"] or s["memory"]["available"]<POLICY["min_available_bytes"] for s in samples)
def process_activity(a,b,own_pid,own_worker):
    # No access to process command lines, environments or credentials.
    def key(p):return (p["pid"],p["created_100ns"])
    prev={key(p):p for p in a["processes"] if p["created_100ns"] is not None}
    names=[];dt=b["monotonic_s"]-a["monotonic_s"]
    for p in b["processes"]:
        q=prev.get(key(p));v=p["cpu_100ns"]
        if q is None or v is None or q["cpu_100ns"] is None or p["pid"] in (own_pid,own_worker):continue
        d=v-q["cpu_100ns"]
        if d>0:names.append({"pid":p["pid"],"name":p["name"],"cpu_cores":d/1e7/dt})
    return sorted(names,key=lambda x:x["cpu_cores"],reverse=True)[:12]
def classify(pre,samples,post,child_cpu_100ns,own_pid,own_worker):
    reasons=[];errors=[]
    all_samples=[pre,*samples,post]
    try:
        req(len(samples)>=2,"missing execution samples")
        req(type(child_cpu_100ns) is int and child_cpu_100ns>=0,"child CPU accounting unavailable")
        lead=delta(pre,samples[0]);trail=delta(samples[-1],post)
        execution_span=samples[-1]["monotonic_s"]-samples[0]["monotonic_s"]
        req(execution_span>0,"nonpositive execution span")
        short=execution_span<0.2
        # Windows CPU time accounting is quantized. For sub-200ms runs use
        # the bracketed interval, subtracting exact child CPU; retain raw data.
        whole=delta(pre,post) if short else delta(samples[0],samples[-1])
        intervals=[]
        for a,b in zip(samples,samples[1:]):
            # Very short executions may finish in the same Windows CPU tick.
            if counters(a)[0]==counters(b)[0]:continue
            intervals.append(delta(a,b))
        req(short or intervals,"missing CPU interval")
        external=max(0.0,(whole["busy_100ns"]-child_cpu_100ns)/1e7/whole["seconds"])
        flank=max(lead["cores"],trail["cores"])
        peak=max([whole["busy_pct"],lead["busy_pct"],trail["busy_pct"]]+[x["busy_pct"] for x in intervals if x["seconds"]>=0.15])
        gap=max(b["monotonic_s"]-a["monotonic_s"] for a,b in zip(samples,samples[1:]))
        if external>POLICY["max_external_mean_cores"]:reasons.append("EXTERNAL_CPU_MEAN")
        if flank>POLICY["max_external_mean_cores"]:reasons.append("EXTERNAL_CPU_FLANK")
        if peak>POLICY["max_host_busy_pct"]:reasons.append("HOST_CPU_SATURATION")
        if memory_bad(all_samples):reasons.append("MEMORY_PRESSURE")
        if gap>POLICY["max_sampling_gap_s"]:reasons.append("SAMPLING_GAP")
        activities=process_activity(pre,post,own_pid,own_worker)
        workers=sorted({p["pid"] for s in all_samples for p in s["processes"] if p["name"].lower()=="runner.worker.exe" and p["pid"]!=own_worker})
        listeners=sorted({p["pid"] for s in all_samples for p in s["processes"] if p["name"].lower()=="runner.listener.exe"})
        return {"eligible":not reasons,"reasons":reasons,"external_mean_cores":external,"flank_max_cores":flank,"host_peak_busy_pct":peak,"max_sample_gap_s":gap,"execution_sample_span_s":execution_span,"child_cpu_100ns":child_cpu_100ns,"short_window":short,"cpu_estimation":"bracketed" if short else "execution","peak_memory_load_pct":max(s["memory"]["load_pct"] for s in all_samples),"min_available_bytes":min(s["memory"]["available"] for s in all_samples),"other_workers":workers,"listeners":listeners,"top_process_cpu":activities,"samples":len(all_samples)}
    except (RuntimeError,KeyError,TypeError,ValueError,ZeroDivisionError) as exc:
        return {"eligible":False,"reasons":["TELEMETRY_INCOMPLETE"],"error":str(exc),"samples":len(all_samples)}
def child_cpu(p):
    from ctypes import wintypes as w
    k=ctypes.WinDLL("kernel32",use_last_error=True)
    ft=ctypes.POINTER(w.FILETIME)
    k.GetProcessTimes.argtypes=[w.HANDLE,ft,ft,ft,ft]
    c,e,a,b=(w.FILETIME() for _ in range(4))
    req(k.GetProcessTimes(int(p._handle),ctypes.byref(c),ctypes.byref(e),ctypes.byref(a),ctypes.byref(b)),"child CPU accounting unavailable")
    return ((a.dwHighDateTime<<32)+a.dwLowDateTime)+((b.dwHighDateTime<<32)+b.dwLowDateTime)
class Monitor:
    def __init__(self,out,snapshot):
        self.out=out;self.snapshot=snapshot;self.worker=None
        req(os.name=="nt" and os.environ.get("GITHUB_ACTIONS")=="true" and os.environ.get("COMPUTERNAME")=="DESKTOP-SAFGO15" and re.fullmatch(r"DESKTOP-SAFGO15-cpu-0[123]",os.environ.get("RUNNER_NAME","")),"qualified Windows CPU runner required")
        req(os.environ.get("GITHUB_REPOSITORY")=="publiomcko-labs/sandbox_v2_mvp_godotVoxel" and os.environ.get("GITHUB_REF")=="refs/heads/exp/v3-reservoir-parcels","repository/branch identity")
        s=snapshot();by={p["pid"]:p for p in s["processes"]};pid=os.getpid();chain=set()
        while pid in by and pid not in chain:chain.add(pid);pid=by[pid]["ppid"]
        workers=[p["pid"] for p in s["processes"] if p["pid"] in chain and p["name"].lower()=="runner.worker.exe"]
        req(len(workers)==1,"own worker ancestry not established")
        self.worker=workers[0]
    def capture(self,label,phase):
        s=self.snapshot();s.update(monotonic_s=time.monotonic(),label=label,phase=phase)
        # Snapshot files retain the raw counters for independent reclassification.
        with (self.out/"host-samples.jsonl").open("a",encoding="utf-8") as f:f.write(json.dumps(s,separators=(",",":"))+"\n")
        return s
    def begin(self,label):
        pre=self.capture(label,"pre-flank")
        time.sleep(POLICY["flank_s"])
        return pre,[self.capture(label,"start")]
    def finish(self,label,pre,samples,p):
        samples.append(self.capture(label,"end"))
        try:cpu=child_cpu(p)
        except RuntimeError:cpu=None
        time.sleep(POLICY["flank_s"])
        post=self.capture(label,"post-flank")
        return classify(pre,samples,post,cpu,p.pid,self.worker)

def distribution(values):
    if not values:return None
    m=statistics.median(values)
    return {"n":len(values),"median":m,"min":min(values),"max":max(values),"mad":statistics.median(abs(x-m) for x in values),"values":values}

def pair_quality(arms):
    reasons={n:list(v["reasons"]) for n,v in arms.items() if not v["eligible"]}
    if not reasons:
        difference=abs(arms["rf1"]["external_mean_cores"]-arms["rf2"]["external_mean_cores"])
        if difference>POLICY["max_pair_external_delta_cores"]:reasons["pair"]=["ASYMMETRIC_EXTERNAL_CPU"]
    return not reasons,reasons

def pair_summary(pairs,amounts):
    valid=[p for p in pairs if p["eligible"]]
    ab=[p for p in valid if p["order"][0]=="rf1"];ba=[p for p in valid if p["order"][0]=="rf2"]
    out={"eligible_rounds":[p["round"] for p in valid],"rejected_rounds":[p["round"] for p in pairs if not p["eligible"]],"ab_count":len(ab),"ba_count":len(ba),"adequate":len(valid)>=POLICY["min_paired_rounds"] and min(len(ab),len(ba))>=POLICY["min_each_order"],"volumes":{}}
    for a in amounts:
        def ratios(rows):return [p["rf1"][a]["ns"]/p["rf2"][a]["ns"] for p in rows]
        out["volumes"][a]={"all_raw":distribution(ratios(pairs)),"eligible":distribution(ratios(valid)),"ab":distribution(ratios(ab)),"ba":distribution(ratios(ba)),"rf1_ns":distribution([p["rf1"][a]["ns"] for p in valid]),"rf2_ns":distribution([p["rf2"][a]["ns"] for p in valid])}
    return out

def original_summary(rows):
    by={r["label"]:r for r in rows}
    cap=[by["capacity-g19"],by["capacity-rf2"]]
    out={"capacity":{"eligible":all(r["eligible"] for r in cap),"labels":[r["label"] for r in cap],
                     "raw_ratios":{k:float(cap[0]["metrics"][k])/float(cap[1]["metrics"][k]) if float(cap[1]["metrics"][k])>0 else None for k in ("formation_ms","absorber_ms_during_formation","full_step_ms")}},"integrated":{},"retention5":[]}
    out["capacity"]["eligible_ratios"]=out["capacity"]["raw_ratios"] if out["capacity"]["eligible"] else None
    for mode in ("2","motion"):
        good=[];bad=[]
        for i in range(1,4):
            keys=[f"integrated-{i}-{n}-{mode}" for n in ("g20-2","g20-3","rf2")]
            (good if all(by[k]["eligible"] for k in keys) else bad).append(i)
        out["integrated"][mode]={"eligible_rounds":good,"rejected_rounds":bad,"adequate":len(good)>=POLICY["min_integrated_rounds"],"ratios":{n:distribution([float(by[f"integrated-{i}-{n}-{mode}"]["metrics"]["total_ms"])/float(by[f"integrated-{i}-rf2-{mode}"]["metrics"]["total_ms"]) for i in good]) for n in ("g20-2","g20-3")}}
    out["retention5"]=[{"round":i,"eligible":by[f"integrated-{i}-g20-2-5"]["eligible"]} for i in range(1,4)]
    return out

def selftest():
    def snap(t,busy,load=30,avail=8*1024**3,workers=(9,10)):
        total=int(t*16*1e7);idle=total-int(busy*1e7)
        return {"monotonic_s":t,"cpu_100ns":{"kernel":total,"user":0,"idle":idle},"memory":{"load_pct":load,"available":avail},"processes":[{"pid":p,"name":"Runner.Worker.exe","created_100ns":1,"cpu_100ns":0} for p in workers]}
    a=snap(1,0);b=snap(1.25,.1);c=snap(1.5,.4);d=snap(1.75,.5)
    q=classify(a,[b,c],d,2500000,20,9)
    req(q["eligible"] and q["other_workers"]==[10],"idle competing runner rejected")
    for x,reason in ((classify(a,[b,snap(1.5,.9)],snap(1.75,1),0,20,9),"EXTERNAL_CPU_MEAN"),(classify(a,[b,c],snap(1.75,1.4),2500000,20,9),"EXTERNAL_CPU_FLANK"),(classify(a,[b,snap(1.5,3.8)],snap(1.75,3.9),2500000,20,9),"HOST_CPU_SATURATION"),(classify(a,[b,snap(1.5,.4,load=90)],d,2500000,20,9),"MEMORY_PRESSURE"),(classify(a,[b,snap(2.25,1.2)],snap(2.5,1.3),10000000,20,9),"SAMPLING_GAP"),(classify(a,[b],d,0,20,9),"TELEMETRY_INCOMPLETE")):
        req(not x["eligible"] and reason in x["reasons"],"negative case "+reason)
    pairs=[{"round":i,"order":("rf1","rf2") if i%2 else ("rf2","rf1"),"eligible":i!=2,"rf1":{1:{"ns":20 if i!=2 else 1000}},"rf2":{1:{"ns":10}}} for i in range(1,11)]
    q=pair_summary(pairs,[1]);req(q["adequate"] and q["rejected_rounds"]==[2] and q["volumes"][1]["eligible"]["n"]==9 and q["volumes"][1]["eligible"]["median"]==2,"selective AB/BA exclusion")
    for p in pairs:p["eligible"]=p["round"]%2==1
    req(not pair_summary(pairs,[1])["adequate"],"unbalanced orders accepted")
    short_a=snap(1,0);short_b=snap(1.25,.1);short_c=snap(1.26,.1);short_d=snap(1.51,.2)
    short_q=classify(short_a,[short_b,short_c],short_d,0,20,9)
    req(short_q["eligible"] and short_q["short_window"] and short_q["cpu_estimation"]=="bracketed","short counter quantization")
    good={"eligible":True,"reasons":[],"external_mean_cores":0.1}
    busy={"eligible":False,"reasons":["EXTERNAL_CPU_MEAN"],"external_mean_cores":3.0}
    req(not pair_quality({"rf1":good,"rf2":busy})[0],"one rejected arm must reject pair")
    req(not pair_quality({"rf1":good,"rf2":dict(good,external_mean_cores=1.5)})[0],"asymmetric pair accepted")
    req(pair_quality({"rf1":good,"rf2":dict(good,external_mean_cores=0.5)})[0],"balanced pair rejected")
    rows=[{"label":"capacity-g19","eligible":True,"metrics":{"formation_ms":"2","absorber_ms_during_formation":"2","full_step_ms":"4"}},{"label":"capacity-rf2","eligible":False,"metrics":{"formation_ms":"1","absorber_ms_during_formation":"1","full_step_ms":"2"}}]
    for i in range(1,4):
        for n in ("g20-2","g20-3","rf2"):
            for mode in ("2","motion"):
                rows.append({"label":f"integrated-{i}-{n}-{mode}","eligible":not (i==2 and n=="rf2" and mode=="2"),"metrics":{"total_ms":"1"}})
        rows.append({"label":f"integrated-{i}-g20-2-5","eligible":True,"metrics":{"total_ms":"1"}})
    s=original_summary(rows)
    req(s["capacity"]["eligible_ratios"] is None and s["integrated"]["2"]["eligible_rounds"]==[1,3] and s["integrated"]["motion"]["eligible_rounds"]==[1,2,3],"selective original comparison exclusion")
    print("RF2_MONITOR_CONTRACT_PASS cases=14 policy="+json.dumps(POLICY,sort_keys=True),flush=True)
