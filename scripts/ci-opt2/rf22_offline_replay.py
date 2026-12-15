"""Reanalyse authenticated RF-C123 ZIPs, no simulation. Python 3.10+."""
import collections as C, hashlib, json, math, statistics, sys, zipfile
from pathlib import Path

def digest(path):
    h=hashlib.sha256()
    with open(path,'rb') as f:
        for block in iter(lambda:f.read(1<<20),b''):h.update(block)
    return h.hexdigest()
def require(ok,why):
    if not ok:raise ValueError(why)
def vec(s):return tuple(map(float,s.strip('()').split(',')))
def archive(path,expected):
    require(digest(path)==expected,'ZIP digest mismatch')
    z=zipfile.ZipFile(path);names=z.namelist()
    require(len(names)==len(set(names)) and z.testzip() is None,'ZIP members/CRC')
    return z

def run(collection,evaluation):
    with archive(evaluation,'c53826520ddb4dc2d0f71db195fd75d0f8f59494e71c80dbc6dd406708ccb216') as z:
        require('evaluation.json' in z.namelist(),'evaluation missing')
    with archive(collection,'4c4c1f67cbbb2f989eb92a1c234ac84ecefc93a5bd5f48e293ce07ae358734f6') as z:
        s=json.loads(z.read('rf-final-snapshot.json'))
        ps={p['id']:p for p in s['parcels'] if p['litres']<=5 and math.hypot(*vec(p['velocity']))<=.001}
        require(len(ps)==77 and all(p['source_opening']=='rpl:basin:74:overflow:0' for p in ps.values()),'endpoint cohort')
        g={i:('floor' if p['g20_floor_contact'] else 'no_floor') for i,p in ps.items()}
        gates=C.defaultdict(C.Counter); motion=C.defaultdict(C.Counter); per=C.defaultdict(C.Counter); ad=C.defaultdict(C.Counter); rec=C.defaultdict(C.Counter); windows=C.defaultdict(list); birth={}; owners={}; observed=set();seq=last=0;footer=None
        with z.open('trace.tsv') as f:
            for line in f:
                a=line.decode().rstrip('\n').split('|');n,t=int(a[0]),int(a[1]);k=a[2]
                require(n==seq+1 and t>=last,'sequence/tick mismatch');seq=n;last=t
                if k=='D':owners[int(a[3])]=a[4]
                elif k=='E':
                    for field in a[4:]:
                        if field.startswith('P,A,'):
                            i=int(field.split(',')[2])
                            if i in ps:birth.setdefault(i,t)
                elif k=='G' and t<=15000 and int(a[3]) in ps and int(a[19]) in (6,9):
                    i,o,w,n=map(int,a[3:7]);owner=owners[o];key=g[i];observed.add(i);per[i][w]+=n;gates[key][(w,owner)]+=n
                    if w==12:
                        avail,requested,accepted=map(int,a[8:11]);ad[key].update({'calls':n,'rows':1,'zero_available_rows':int(avail==0),'requested_litre_attempts':requested,'available_litre_attempts':avail,'accepted_litres':accepted});rec[i][owner]+=n;windows[i].append([t,n,avail,requested,accepted])
                elif k=='Q' and t<=15000 and int(a[3]) in ps and a[4]=='1' and int(a[5]) in (6,9):
                    motion[g[int(a[3])]].update(dict(zip(('calls','ns','exclusive_ns','queries','hits','substeps','collisions','litre_ticks'),map(int,a[9:17]))))
                elif k=='F':footer=a[3]
        require(seq==1586398 and last==15200 and footer=='INCOMPLETE' and set(birth)==set(ps),'prefix identity')
        groups={}
        for key in ('floor','no_floor'):
            ids=[i for i in ps if g[i]==key]
            groups[key]={'ids':len(ids),'litres':sum(ps[i]['litres'] for i in ids),'candidate':sum(ps[i]['g20_candidate'] for i in ids),'median_id_age_s':statistics.median((last-birth[i])*.05 for i in ids),'motion':dict(motion[key]),'admission':dict(ad[key]),'gate_counts':[{'reason':w,'owner':o,'count':n} for (w,o),n in sorted(gates[key].items())]}
        return {'trace_rows':seq,'last_tick':last,'footer':footer,'profile_max_tick':15000,'groups':groups,'ids_with_G':len(observed),'ids_with_gate':{str(w):sum(per[i][w]>0 for i in ps) for w in (7,12,13,14,16)},'admission_by_id':{str(i):{'owners':dict(rec[i]),'windows':windows[i]} for i in sorted(rec)}}
if __name__=='__main__':
    print(json.dumps(run(Path(sys.argv[1]),Path(sys.argv[2])),indent=2,sort_keys=True))
