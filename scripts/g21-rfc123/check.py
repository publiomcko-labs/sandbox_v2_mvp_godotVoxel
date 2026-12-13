"""RF-C123 observational evidence reconciler; no simulation or physical qualification."""
import argparse
import collections as C
import hashlib
import json
import math
import os
import pathlib as P
import statistics
import subprocess
import sys
from urllib.parse import unquote
MASK=(1<<64)-1
LIMIT=256*1024*1024
OPS=["none","motion_parcel","pressure","motion_other","emission","intake_parcel","merge","split","relay","survey","step","export","visual","interface","support","force","sweep","post_motion","retention","relay_try"]
KINDS={"OWNER_ADD","OWNER_MERGE","OWNER_REPARTITION","OWNER_COMPONENTS","OWNER_PAIR","DIRECT_TRANSFER","EMIT_NEW","EMIT_GROW","ABSORB_FULL","ABSORB_PARTIAL","RELAY_WHOLE","RELAY_PARTITION","RELAY_STATIC","RELAY_REMAP","TOPOLOGY_RELEASE","SPLIT","MERGE"}
REASONS={1:"height",2:"height_high",3:"height_low",4:"footprint",5:"solid",6:"unknown",7:"contact_accepted",8:"other_contact",9:"dirty_material",10:"internal_excluded",11:"legacy_rejected",12:"admission",13:"no_retention_candidate",14:"deferred_region",15:"recent_edit",16:"survey_budget",17:"relayed_this_tick",18:"suspended",19:"terminal_geometry",32:"relay_result",48:"merge_verdict"}
def require(x,msg):
    if not x:raise ValueError(msg)
def write(p,obj):
    p.parent.mkdir(parents=True,exist_ok=True);p.write_text(json.dumps(obj,indent=2,sort_keys=True,ensure_ascii=False,allow_nan=False)+"\n",encoding="utf-8")
def read(p):
    return json.loads(p.read_text(encoding="utf-8-sig"))
def sha(p):
    with p.open("rb") as f:return hashlib.file_digest(f,"sha256").hexdigest()
def pv(s):
    a=s.split(",");require(len(a)==29 and a[0]=="P","parcel schema")
    k=int(a[2]);v=int(a[4]);require(k>0 and v>0,"invalid parcel")
    return k,{"mat":unquote(a[3]),"L":v,"mouth":unquote(a[5]),"relay_origin":unquote(a[6]),"relay_owner":unquote(a[7]),"hops":int(a[8]),"rev":int(a[9]),"pose":int(a[10]),"pose_rev":int(a[11]),"adaptive":int(a[12]),"xyz":list(map(float,a[14:17])),"speed":math.hypot(*map(float,a[17:20]))}
def rv(s):
    a=s.split(",");require(len(a)==9 and a[0]=="R","owner schema")
    v=int(a[4]);require(v>=0,"negative owner")
    return unquote(a[2]),{"mat":unquote(a[3]),"L":v,"kind":int(a[6])}
def same(a,b):return a["mat"]==b["mat"] and a["L"]==b["L"]
def counts(d):
    c=C.Counter()
    for v in d.values():c[v["mat"]]+=v["L"]
    return c
def dist(v):
    if not v:return {}
    s=sorted(v)
    return {"n":len(s),"median":statistics.median(s),"p95":s[max(0,math.ceil(.95*len(s))-1)],"max":s[-1]}
def top(counter,n=30):
    return [{"key":str(k),"value":v} for k,v in counter.most_common(n)]
def cohort(n):
    return ["small","medium","large"][n%3]+("_relay" if (n//3)%2 else "_no_relay")+("_quiet" if n>=6 else "_moving")
def parse(path,fixture=False):
    ps={};rs={};birth={};small_entry={};nextid=1;seq=0;tick=-1;bytepos=0
    tx=C.Counter();txvol=C.Counter();birth_kind=C.Counter();small_birth=C.Counter();birth_reason=C.Counter();birth_mouth=C.Counter();birth_source=C.Counter()
    dead=C.Counter();dead_ages=C.defaultdict(list);small_transition=C.Counter();retention=C.Counter();returns=C.Counter();crossings=C.Counter();dest_events=[];relays=[];emit_events=[]
    lineage=[];gates=C.Counter();gate_ns=C.Counter();gate_vol=C.Counter();gate_keys=C.Counter();pressure=[];motion=C.defaultdict(lambda:[0]*8);hist=C.defaultdict(C.Counter);id_motion=C.Counter();id_exposure=C.Counter();region=C.Counter();origin_exposure=C.Counter();origin_cost=C.Counter()
    census={};ticks=[];frames=[];dicts={};states=C.Counter();last_states={};krows=0;arows=0;trows=0;detail_count=0;footer=None;last_detail=None;detail=None;last_openings={};owner_rows={}
    def check_detail():
        nonlocal detail,last_detail,detail_count
        if detail is None:return
        dt,expected,seen=detail
        require(set(seen)==set(expected),"incomplete detailed census")
        require(all(same(seen[k],expected[k]) for k in seen),"detailed census identity mismatch")
        vals=list(seen.values());sm=[p for p in vals if p["L"]<=5]
        census[dt]={"tick":dt,"n":len(vals),"mobile_L":sum(p["L"] for p in vals),"small":len(sm),"small_L":sum(p["L"] for p in sm),"small_relay":sum(p["hops"]>0 for p in sm),"small_quiet":sum(p["speed"]<=.001 for p in sm),"quiet":sum(p["speed"]<=.001 for p in vals)}
        last_detail=seen;detail_count+=1;detail=None
    result={"status":"TRACE_INCOMPLETE","errors":[]}
    try:
        require(path.is_file(),"trace missing");require(path.stat().st_size<=LIMIT,"trace size exceeds budget")
        with path.open("rb") as f:
            for line in f:
                require(line.endswith(b"\n"),"partial line")
                a=line.decode("utf-8").rstrip("\n").split("|");require(len(a)>=4,"record schema")
                n,t,kind=int(a[0]),int(a[1]),a[2];v=a[3:]
                require(n==seq+1 and t>=tick,"sequence or tick discontinuity")
                require(footer is None,"data after footer")
                seq=n;tick=t
                if kind!="C":check_detail()
                if kind=="H":require(seq==1 and v==["rfc123-v1"],"header")
                elif kind=="E":
                    name=v[0];require(name in KINDS,"unknown transaction "+name)
                    bp={};ap={};br={};ar={};args=[]
                    for item in v[1:]:
                        if item.startswith("P,"):
                            k,p=pv(item);side=item[2];require(side in "BA","parcel side")
                            d=bp if side=="B" else ap
                        elif item.startswith("R,"):
                            k,p=rv(item);side=item[2];require(side in "BA","owner side")
                            d=br if side=="B" else ar
                        else:args.append(item);continue
                        require(k not in d,"duplicate transaction member");d[k]=p
                    require(all(k in ps and same(p,ps[k]) for k,p in bp.items()),"parcel before mismatch "+name)
                    require(all(k in rs and same(p,rs[k]) and p["kind"]==rs[k]["kind"] for k,p in br.items()),"owner before mismatch "+name)
                    require(not ((ap.keys()-bp.keys())&ps.keys()) and not ((ar.keys()-br.keys())&rs.keys()),"unaccounted existing id "+name)
                    old=counts(bp);new=counts(ap);old.update(counts({k:p for k,p in br.items() if p["kind"]==0}));new.update(counts({k:p for k,p in ar.items() if p["kind"]==0}))
                    if name=="OWNER_ADD":require(not bp and not ap and not br and len(ar)==1,"owner add shape")
                    elif name.startswith("EMIT") and any(p["kind"]==1 for p in br.values()):require(sum(new.values())-sum(old.values())==int(args[4]),"fixed head injection")
                    else:require(old==new,"transaction mass mismatch "+name)
                    dn=len(ap)-len(bp)
                    expect={"EMIT_NEW":1,"EMIT_GROW":0,"ABSORB_FULL":-1,"ABSORB_PARTIAL":0,"RELAY_WHOLE":0,"RELAY_PARTITION":1,"RELAY_STATIC":1,"RELAY_REMAP":1,"SPLIT":1,"MERGE":-1}
                    if name in expect:require(dn==expect[name],"transaction cardinality "+name)
                    if name.startswith("OWNER") or name=="DIRECT_TRANSFER":require(not bp and not ap,"static transaction parcel")
                    if name=="RELAY_WHOLE":require(bp.keys()==ap.keys(),"whole relay replaced ID")
                    if name in ("ABSORB_PARTIAL","EMIT_GROW"):require(bp.keys()==ap.keys(),"existing ID replaced")
                    if name in ("SPLIT","RELAY_PARTITION"):require(bp.keys()<=ap.keys(),"split loses parent ID")
                    if name=="MERGE":require(ap.keys()<=bp.keys(),"merge creates ID")
                    tx[name]+=1;txvol[name]+=sum(p["L"] for p in ap.values())-sum(p["L"] for p in bp.values())
                    for k in sorted(ap.keys()-bp.keys()):
                        require(k==nextid and k not in birth,"new ID not monotonic")
                        nextid+=1;p=ap[k];birth[k]=(tick,name,p["L"],p["mouth"],p["relay_origin"])
                        birth_kind[name]+=1;birth_mouth[p["mouth"]]+=1
                        if p["L"]<=5:
                            small_birth[name]+=1;small_entry[k]=name
                            if name=="EMIT_NEW":
                                credit,avail,target,want,amount=map(int,args)
                                require(amount==p["L"] and amount<=want,"emission size receipt")
                                reasons=[lab for lab,val in (("credit",credit),("available",avail),("target",target)) if val==want]
                                birth_reason[("+".join(reasons) or "other")+("+reduced" if amount<want else "")]+=1
                                birth_source[(next(iter(br),""),p["mouth"])]+=1
                    for k in bp.keys()-ap.keys():
                        require(k in birth,"removed unknown birth")
                        dead[name]+=1;dead_ages[(name,birth[k][1])].append((tick-birth[k][0])*.05)
                    for k in bp.keys()&ap.keys():
                        if bp[k]["L"]>5>=ap[k]["L"]:
                            small_entry[k]=name;small_transition[name]+=1
                        elif bp[k]["L"]<=5<ap[k]["L"]:small_entry.pop(k,None)
                    if name.startswith("EMIT"):emit_events.append((tick,next(iter(br),""),int(args[4]),name))
                    if name in ("SPLIT","MERGE","RELAY_PARTITION","RELAY_WHOLE","RELAY_STATIC","RELAY_REMAP","TOPOLOGY_RELEASE"):lineage.append((tick,name,len(bp),len(ap)))
                    for k in bp:ps.pop(k)
                    for k in br:rs.pop(k)
                    ps.update(ap);rs.update(ar)
                elif kind=="T":
                    require(int(v[0])==len(ps) and int(v[1])==nextid,"census N/highwater")
                    obs={};led={};hashes=None
                    for item in v[3:]:
                        if item.startswith("R,"):
                            k,p=rv(item);require(k not in obs,"duplicate census owner");obs[k]=p
                        elif item.startswith("L,"):
                            q=item.split(",");led[unquote(q[1])]=list(map(int,q[2:]))
                        elif item.startswith("X,"):hashes=list(map(int,item.split(",")[1:]))
                        else:raise ValueError("unknown census member")
                    require(obs.keys()==rs.keys() and all(same(p,rs[k]) and p["kind"]==rs[k]["kind"] for k,p in obs.items()),"owner census mismatch")
                    finite=counts({k:p for k,p in rs.items() if p["kind"]==0});mobile=counts(ps)
                    require(set(finite)|set(mobile)<=set(led),"missing material")
                    for mat,(initial,injected,drained,fin,mob) in led.items():
                        require(fin==finite[mat] and mob==mobile[mat] and initial+injected-drained==fin+mob,"ledger reconciliation")
                    x=y=0
                    for k,p in ps.items():
                        z=((k*11400714819323198485)&MASK)^((p["L"]*14029467366897019727)&MASK);x^=z;y=(y+z)&MASK
                    require(hashes==[x,y],"parcel checksum mismatch")
                    trows+=1
                    if int(v[2]):detail=(tick,ps.copy(),{})
                elif kind=="C":
                    require(detail is not None,"orphan census parcel");k,p=pv(v[-1]);require(k not in detail[2],"duplicate census parcel");detail[2][k]=p
                elif kind=="S":
                    k=int(v[0]);require(k in ps,"state unknown ID")
                    label=(int(v[1]),int(v[2]),int(v[6]),int(v[7]),v[11],v[12])
                    p=last_detail.get(k,ps[k]) if last_detail else ps[k]
                    if p["L"]<=5:states[str(label)]+=1
                    last_states[k]={"phase":int(v[1]),"supported":int(v[2]),"blocked_ticks":int(v[3]),"floor_known":int(v[6]),"current_floor":int(v[7]),"retention_s":float(v[8]),"reason":v[11],"confirmed":int(v[-1])}
                elif kind=="D":
                    key=int(v[0]);require(key not in dicts,"duplicate dictionary code");dicts[key]=unquote(v[1])
                elif kind=="G":
                    pid,oid,why,count,cost,available,requested,accepted=map(int,v[:8]);require(oid in dicts,"unknown gate owner")
                    c=cohort(int(v[16]));reason=REASONS.get(why,"code_"+str(why))
                    k=(reason,c);gates[k]+=count;gate_ns[k]+=cost;gate_vol[k]+=accepted
                    gate_keys[(reason,dicts[oid],c)]+=count
                    if why==12 and requested>accepted:pressure.append((tick,requested-accepted))
                elif kind=="Q":
                    pid,op,co,x,y,z,calls,inc,exc,queries,hits,substeps,collisions,lt=map(int,v[:14])
                    require(0<op<len(OPS) and 0<=co<12 and 0<=exc<=inc,"profile schema")
                    k=(OPS[op],cohort(co) if pid else "global")
                    h=C.Counter({int(a.split(",")[0]):int(a.split(",")[1]) for a in v[14:]})
                    require(sum(h.values())==calls,"profile histogram")
                    for j,q in enumerate((calls,inc,exc,queries,hits,substeps,collisions,lt)):motion[k][j]+=q
                    hist[k].update(h)
                    if op==1:
                        id_motion[pid]+=inc;id_exposure[pid]+=calls;region[(x,y,z,cohort(co))]+=inc
                        if pid in birth:
                            origin_exposure[(birth[pid][1],cohort(co))]+=calls;origin_cost[(birth[pid][1],cohort(co))]+=inc
                elif kind=="W":
                    k,p=pv(v[-1]);name=v[0];args=v[1:-1];src=p["mouth"];pose=p["pose"]
                    if name=="DIRECT_RETENTION":
                        dst=unquote(args[0]);retention[(src,pose,dst,tuple(map(int,args[1:5])))]+=p["L"];dest_events.append((tick,dst,p["L"]))
                    elif name=="INTAKE_CONTEXT":
                        dst=unquote(args[0]);amt=int(args[1]);dest_events.append((tick,dst,amt))
                        if int(args[3]):returns[(src,pose,dst,int(args[5]),int(args[6]))]+=amt
                    elif name=="FORMATION_INTAKE":dest_events.append((tick,unquote(args[0]),int(args[1])))
                    elif name=="CONFIRMED_DEPARTURE":crossings[(src,pose,unquote(args[0]))]+=1
                    elif name=="RELAY_CONTEXT":relays.append((tick,unquote(args[0]),unquote(args[1]),int(args[3]),int(args[4]),int(args[5]),int(args[6])))
                    else:raise ValueError("unknown witness "+name)
                elif kind=="K":
                    require(int(v[-1])==1,"Native ledger not exact");ticks.append((tick,*map(float,v[:-1])));krows+=1
                elif kind=="V":frames.append(tuple(map(int,v)))
                elif kind=="A":require(len(v)==12 and all(int(q)==0 for q in v),"G2 flag not OFF");arows+=1
                elif kind=="O":last_openings[unquote(v[0])]=v[1:]
                elif kind=="B":owner_rows[unquote(v[0])]=v[1:]
                elif kind=="F":
                    require(len(v)==4 and int(v[1])==bytepos,"footer byte count");footer=v
                    require(v[0]=="COMPLETE","producer declared incomplete")
                else:raise ValueError("unknown record "+kind)
                bytepos+=len(line)
        check_detail()
        require(footer is not None and seq>1 and trows>0 and last_detail is not None,"missing final census/footer")
        require(last_detail.keys()==ps.keys() and all(same(p,ps[k]) for k,p in last_detail.items()),"final full census mismatch")
        if not fixture:require(krows>0 and arows>0 and max(census)<=17662,"missing native ticks/flags or sim ceiling")
        result["status"]="TRACE_RECONCILED"
    except (ValueError,KeyError,IndexError,OverflowError,TypeError,OSError) as ex:
        result["errors"].append(f"sequence={seq} tick={tick}: {ex}")
    valid=last_detail or {}
    small={k:p for k,p in valid.items() if p["L"]<=5}
    fsmall=C.Counter((birth.get(k,(0,"unknown"))[1],small_entry.get(k,"unknown")) for k in small)
    ages=[(tick-birth[k][0])*.05 for k in small if k in birth]
    operation={}
    for key,vals in motion.items():
        bins=hist[key];p95=None;cnt=0
        for bin,count in sorted(bins.items()):
            cnt+=count
            if cnt>=.95*vals[0]:p95=[2**bin,2**(bin+1)];break
        operation["/".join(key)]={"calls":vals[0],"inclusive_ns":vals[1],"exclusive_ns":vals[2],"sdf_queries":vals[3],"cache_hits":vals[4],"substeps":vals[5],"collisions":vals[6],"litre_ticks":vals[7],"p95_ns_bin":p95}
    result.update({"rows":seq,"last_tick":tick,"bytes_reconciled":bytepos,"censuses":trows,"detailed_censuses":detail_count,"native_steps":krows,"flags_samples":arows,
      "transactions":dict(tx),"mobile_volume_delta_by_transaction":dict(txvol),"births_by_kind":dict(birth_kind),"small_births_by_kind":dict(small_birth),"small_emission_credit_constraints":dict(birth_reason),"small_births_by_owner_mouth":top(birth_source),"births_by_mouth":top(birth_mouth),"deaths":dict(dead),"death_age_s":{str(k):dist(v) for k,v in dead_ages.items()},"transitions_into_small":dict(small_transition),"last_complete_census":census[max(census)] if census else {},"final_small_birth_vs_last_entry":top(fsmall),"final_small_observed_age_s":dist(ages),"final_small_states":{str(k):last_states.get(k) for k in small},"small_state_samples":dict(states),"census_series":list(census.values()),"operations":operation,"motion_ns_by_region":top(region),"motion_exposure_by_birth_kind":top(origin_exposure),"motion_ns_by_birth_kind":top(origin_cost),"gates_by_cohort":top(gates,250),"gate_cost_ns":top(gate_ns,250),"gate_accepted_litres":top(gate_vol,250),"gates_by_owner_cohort":top(gate_keys,100),"direct_retention_litres":top(retention,200),"internal_return_litres":top(returns,200),"confirmed_departure_events":top(crossings,200),"last_openings":last_openings,"last_owners":owner_rows,"step_ms":dist([v[3] for v in ticks]),"motion_ms":dist([v[4] for v in ticks]),"snapshot_us":dist([v[0] for v in frames]),"visual_us":dist([v[1] for v in frames]),"frame_us":dist([v[2] for v in frames]),"footer":footer})
    if footer and int(footer[3])>0:result["direct_overhead_upper_ratio"]=int(footer[2])/int(footer[3])
    return result,{"dest":dest_events,"relay":relays,"emit":emit_events,"pressure":pressure}
def representative(result,events,recovery):
    if not recovery:return None
    row=recovery.get("row",{});b=row.get("B");start=round(float(row.get("sim_s",0))*20)
    if not b:return None
    rows={x["tick"]:x for x in result["census_series"] if x["tick"]%20==0}
    for end in sorted(rows):
        begin=end-1200
        if begin<start:continue
        window=[rows.get(i) for i in range(begin,end+1,20)]
        if any(x is None for x in window):continue
        dense=sum(x["n"]>=500 for x in window)
        if dense<math.ceil(.8*len(window)):continue
        selected=[]
        for x in window:
            if x["small"]>=150 and (not selected or x["tick"]-selected[-1]>=200):selected.append(x["tick"])
        if len(selected)<3 or not any(x["small_relay"]>0 for x in window) or not any(x["small"]>x["small_relay"] for x in window):continue
        dest={d for t,d,l in events["dest"] if begin<=t<=end and l>0}
        if len(dest)<2 or not any(begin<=t<=end+200 and l>0 for t,l in events["pressure"]):continue
        em=sum(l for t,o,l,k in events["emit"] if start<=t<=end and o==b)
        rl=sum(l for t,o,m,l,*_ in events["relay"] if start<=t<=end and o==b)
        if em<=0 or rl<=0:continue
        return {"begin_tick":begin,"end_tick":end,"dense":dense,"samples":len(window),"small_censuses":selected,"destinations":sorted(dest),"B":b,"B_emitted_since_recovery_L":em,"B_relay_since_recovery_L":rl}
    return None
def contracts(exe,out):
    out.mkdir(parents=True,exist_ok=True);result={};kinds=set()
    exe=str(exe.resolve())
    for mode in ["whole","partial","partition","static","split_merge","grow","topology","owners","integrated"]:
        env=os.environ.copy();env.pop("RF_C123_TRACE_PATH",None)
        off=subprocess.run([exe,mode],env=env,capture_output=True,check=True,timeout=120)
        path=out/(mode+".tsv");env["RF_C123_TRACE_PATH"]=str(path.resolve())
        on=subprocess.run([exe,mode],env=env,capture_output=True,check=True,timeout=120)
        require(off.stdout==on.stdout and off.stderr==on.stderr,"ON/OFF mismatch "+mode)
        a,_=parse(path,True);write(out/(mode+".json"),a)
        require(a["status"]=="TRACE_RECONCILED",mode+" "+str(a["errors"]))
        kinds.update(a["transactions"]);result[mode]={"status":"PASS","trace_sha256":sha(path),"state_sha256":hashlib.sha256(on.stdout).hexdigest()}
        print("RF_CONTRACT_PASS",mode,flush=True)
    require(KINDS<=kinds,"missing transaction coverage "+str(KINDS-kinds))
    path=out/"truncated.tsv";env["RF_C123_TRACE_PATH"]=str(path.resolve())
    subprocess.run([exe,"truncated"],env=env,check=True,timeout=120)
    require(parse(path,True)[0]["status"]=="TRACE_INCOMPLETE","truncation accepted")
    bad=out/"corrupted.tsv";raw=(out/"grow.tsv").read_bytes();bad.write_bytes(raw.replace(b"\n2|",b"\n999|",1))
    require(parse(bad,True)[0]["status"]=="TRACE_INCOMPLETE","sequence corruption accepted")
    write(out/"contracts.json",{"status":"PASS","cases":result,"covered":sorted(kinds),"truncation":"REJECTED","sequence_corruption":"REJECTED"})
def seal(root):
    files={str(p.relative_to(root).as_posix()):sha(p) for p in root.rglob("*") if p.is_file() and "worlds" not in p.relative_to(root).parts and p.name!="collection-receipt.json"}
    require(files,"no evidence to seal")
    write(root/"collection-receipt.json",{"schema":"rfc123-collection-v1","run":int(os.environ["GITHUB_RUN_ID"]),"publisher":os.environ["GITHUB_SHA"],"files":files})
def evaluate(out,artifact,digest):
    sys.path.insert(0,str(P.Path(__file__).resolve().parents[1]/"ci-opt1"))
    import evidence as e
    z=e.archive(artifact,os.environ["GITHUB_RUN_ID"],os.environ["GITHUB_SHA"],digest)
    rec=json.loads(e.read_one(z,"collection-receipt.json"));require(rec["schema"]=="rfc123-collection-v1" and rec["publisher"]==os.environ["GITHUB_SHA"] and rec["run"]==int(os.environ["GITHUB_RUN_ID"]),"seal identity")
    out.mkdir(parents=True,exist_ok=True)
    for name,h in rec["files"].items():
        rel=P.PurePosixPath(name);require(not rel.is_absolute() and ".." not in rel.parts and "\\" not in name and ":" not in name,"unsafe member")
        raw=e.read_one(z,name);require(hashlib.sha256(raw).hexdigest()==h,"member digest "+name)
        dest=out/name;dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(raw)
    res,events=parse(out/"trace.tsv")
    def optional(name):return read(out/name) if (out/name).is_file() else {}
    meta=optional("metadata.json");receipt=optional("process_exit.json");recovery=optional("r9f-first-recovery.json")
    rep=representative(res,events,recovery)
    res["representative_window"]=rep;res["original_gate"]=optional("original-gate.json")
    res["process_receipt"]=receipt;res["metadata_outcome"]=meta.get("diagnostic_outcome");res["recovery"]={k:recovery.get("row",{}).get(k) for k in ("sim_s","B","C")}
    res["causal_qualification"]="NOT_PERFORMED"
    res["collection_status"]="RF_REPRESENTATIVE_COLLECTION" if res["status"]=="TRACE_RECONCILED" and rep and receipt.get("exit_code")==0 and not receipt.get("kill_reason") else "RF_INSUFFICIENT_OR_INCOMPLETE"
    res["limitations"]=["operation timing instrumented, histogram bins not exact quantiles","gate rows aggregate and overlap; not exclusive residence causes","birth age of ID, not water age after mixed ownership","sampled state/geometry receipts not continuous trajectory","direct overhead conservative accounting, no scheduling equivalence","C3 original source and direct retention gates independent; cave identity requires spatial review"]
    write(out/"evaluation.json",res)
    print("RF_C123_EVALUATION",json.dumps({k:res[k] for k in ("status","collection_status","errors","last_tick","transactions","representative_window","original_gate")}),flush=True)
if __name__=="__main__":
    p=argparse.ArgumentParser();s=p.add_subparsers(dest="cmd",required=True)
    a=s.add_parser("contracts");a.add_argument("exe",type=P.Path);a.add_argument("out",type=P.Path)
    a=s.add_parser("seal");a.add_argument("root",type=P.Path)
    a=s.add_parser("evaluate");a.add_argument("out",type=P.Path);a.add_argument("--artifact",required=True);a.add_argument("--digest",required=True)
    a=p.parse_args()
    if a.cmd=="contracts":contracts(a.exe,a.out)
    elif a.cmd=="seal":seal(a.root)
    else:evaluate(a.out,a.artifact,a.digest)
