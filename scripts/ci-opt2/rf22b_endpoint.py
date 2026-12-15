"""RF22B offline endpoint classification only; no simulation."""
import collections, hashlib, json, math, sys, zipfile
from pathlib import Path

def sha(data):return hashlib.sha256(data).hexdigest()
def archive(path,expected):
    with open(path,'rb') as f: assert hashlib.file_digest(f,'sha256').hexdigest()==expected
    z=zipfile.ZipFile(path);assert z.testzip() is None and len(z.namelist())==len(set(z.namelist()))
    return z

def vec(s):return tuple(map(float,s.strip('()').split(',')))
def run(collection,evaluation,prior):
    with archive(collection,'4c4c1f67cbbb2f989eb92a1c234ac84ecefc93a5bd5f48e293ce07ae358734f6') as z:
        receipt=json.loads(z.read('collection-receipt.json'))
        assert receipt['run']==49159431819 and receipt['publisher']=='3aa830a58247a9605bf3e06786794b2f52025b9c'
        assert set(receipt['files'])==set(z.namelist())-{'collection-receipt.json'}
        for name,h in receipt['files'].items():
            with z.open(name) as f:assert hashlib.file_digest(f,'sha256').hexdigest()==h
        raw=z.read('rf-final-snapshot.json');s=json.loads(raw)
        assert s['ledger_exact'] and s['revision']==37
        p=[x for x in s['parcels'] if 0<x['litres']<=5 and math.hypot(*vec(x['velocity']))<=.001]
        assert len(p)==77 and all(x['source_opening']=='rpl:basin:74:overflow:0' for x in p)
        groups={}
        for name,floor in [('no_floor',False),('floor',True)]:
            q=[x for x in p if x['g20_floor_contact']==floor]
            count=lambda key:dict(collections.Counter(str(x[key]) for x in q))
            groups[name]={'ids':len(q),'litres':sum(x['litres'] for x in q),'known':sum(x['g20_current_known'] for x in q),'candidate':sum(x['g20_candidate'] for x in q),'age_ge_2':sum(x['g20_retention_s']>=2-1e-9 for x in q),'age_min_s':min(x['g20_retention_s'] for x in q),'age_max_s':max(x['g20_retention_s'] for x in q),'blocked_positive':sum(x['blocked_contact_ticks']>0 for x in q),'blocked_min':min(x['blocked_contact_ticks'] for x in q),'blocked_max':max(x['blocked_contact_ticks'] for x in q),'phase':count('phase'),'last_reset':count('g20_last_reset_reason'),'revision':count('revision'),'history_revision':count('g20_revision')}
        result={'scope':'RF22B_ENDPOINT_ONLY_NOT_INDIVIDUAL_GEOMETRY','run':receipt['run'],'publisher':receipt['publisher'],'collection_manifest_members':len(receipt['files']),'snapshot_sha256':sha(raw),'revision':s['revision'],'ledger_exact':s['ledger_exact'],'seconds':s['g20_simulated_seconds'],'offcentre_supports_last_step_all_ids':s['last_step_offcentre_supports'],'groups':groups,'geometry_classification':'UNRESOLVED_PER_ID; no SDF witness for these trajectories'}
    with archive(evaluation,'c53826520ddb4dc2d0f71db195fd75d0f8f59494e71c80dbc6dd406708ccb216') as z:
        raw=z.read('evaluation.json');e=json.loads(raw);result['evaluation_sha256']=sha(raw);result['trace_footer']=e['footer'];result['trace_last_tick']=e['last_tick'];result['trace_rows']=e['rows']
    with archive(prior,'99d637862ca9ccad1226704a9502ef0972e12b5086e8c04db04b194a99c6dc8f') as z:
        manifest=z.read('SHA256SUMS');entries=[x.split('  ',1) for x in manifest.decode().splitlines() if x];assert set(n for h,n in entries)==set(z.namelist())-{'SHA256SUMS'}
        for h,n in entries:assert sha(z.read(n))==h
        log=z.read('focal.log').decode();assert 'RF22_FLANK_NO_FLOOR age=2.95 candidate=0' in log and 'RF22_CAUSAL_COMPONENTS_PASS' in log
        result['historical_focal_manifest_sha256']=sha(manifest);result['historical_focal_members']=len(entries);result['historical_flank_focal']='REUSED_NO_RERUN'
    return result
if __name__=='__main__':print(json.dumps(run(*map(Path,sys.argv[1:])),indent=2,sort_keys=True))
