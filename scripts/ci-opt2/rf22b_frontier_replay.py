"""Offline RF22BD selector replay. Input: authenticated diagnostic artifact ZIP.
No runtime, geometry, certificate or ownership is changed.
"""
import collections,sys,zipfile,hashlib,json
def kv(line):
    return dict(x.split("=",1) for x in line.split() if "=" in x)
def key(s):
    return tuple(map(int,s.split(","))) if s and s!="-" else None
def regions(s):
    return {key(k):(int(w),int(p)) for k,w,p in (x.split(":") for x in s.split(";") if x)}
def choose(t,r):
    pending=sorted(k for k,v in r.items() if v[1])
    rank=sorted(r,key=lambda k:(-r[k][0],k))
    return (pending[t%len(pending)] if pending and t%4 else rank[(t//4)%len(rank)]) if rank else None
def sha(x):return hashlib.sha256(x).hexdigest()
def main(path):
    with zipfile.ZipFile(path) as z:
        m=z.read("SHA256SUMS");rows=[x.split("  ",1) for x in m.decode().splitlines() if x]
        assert z.testzip() is None and len(z.namelist())==len(set(z.namelist()))
        assert len(rows)==len(set(n for _,n in rows)) and set(n for _,n in rows)==set(z.namelist())-{"SHA256SUMS"}
        assert all(sha(z.read(n))==d for d,n in rows)
        raw=z.read("diagnostic.log");assert sha(raw)==json.loads(z.read("result.json"))["log_sha256"]
    sections={};active=None
    for line in raw.decode().splitlines():
        if line.startswith("REGION_START "):
            active=kv(line)["alone"];sections[active]={"SELECT":{},"TARGET_GATES":{},"REGION_STEP":{}}
        if active is not None and line.split(" ",1)[0] in sections[active]:
            kind,t,*_=line.split();sections[active][kind][int(t)]=kv(line)
        if line.startswith("REGION_RESULT"):active=None
    for label,d in sections.items():
        counts=collections.Counter();eligible=[];hypothetical=[]
        for t,x in d["SELECT"].items():
            r,obs=regions(x["regions"]),regions(x["observed"])
            target=key(x["target_key"]);selected=key(x["selected"])
            assert x["capacity_busy"]=="0" and choose(t,r)==selected
            assert set(r)<=set(obs)
            if x["target_candidate"]=="1":
                eligible.append(t);gate=d["TARGET_GATES"][t]
                counts["eligible_pending_priority"]+=bool(t%4 and any(v[1] for v in r.values()))
                counts["selected_target"]+=selected==target
                counts["earlier_survey"]+=gate["surveyed_before"]=="1"
            if t>=40 and target in obs and choose(t,obs)==target:
                hypothetical.append((t,x["target_candidate"]=="1"))
        print(label,"eligible",eligible,"counts",dict(counts),"hypothetical observed snapshots",hypothetical)
        if label=="0":
            assert eligible==[41,83,125,167,209,251] and counts["eligible_pending_priority"]==counts["earlier_survey"]==6 and counts["selected_target"]==0
            assert hypothetical==[(t,False) for t in (64,100,136,172,208,244)]
        else:assert eligible==list(range(40,241))
    print("RF22BD_OFFLINE_SELECTOR_REPLAY_PASS")
if __name__=="__main__":main(sys.argv[1])
