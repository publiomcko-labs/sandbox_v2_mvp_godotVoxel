"""RF2.1 one-case recovery; authenticate original attempt independently of current attempt."""
import hashlib,io,json,os,sys,zipfile
from pathlib import Path
from coverage import authenticate_current
from reuse import unique_json
from rf1_native_only import validate as validate_rf1
from rf1_recovery import authenticate_toolchain
from rf2_gate import focal_metrics,partition,save,req,cid
import rf1_recovery
from rest import gh

RUN=49400506684
SOURCE="5a617a2ce8a1b61919710be2fbbfc3e242c2bc03"
WORKFLOW=".github/workflows/g21-ci-opt2-gate.yml"
REPO="publiomcko-labs/sandbox_v2_mvp_godotVoxel"
SCRIPT="scripts/ci-opt2/rf2_recovery.py"
TARGET="previous-support-local"
PINS={
 "ci-opt2-plan-1":(16812884176,"090d563ad1332d5f9269731507533b2dceff9ced367c44f9b2d812c45868ec0e"),
 "ci-opt2-verdict-1":(16817805962,"3621c26a0bde087e0501bbcc13008e0d0f3da12f15708a8cb09f11a41b8c1396"),
 "ci-opt2-rf2-focal-verdict-1":(16812734032,"c07fed94297ef1ff399007b1f95851dcbd128f5bc842ecafb6a502d3f05175aa"),
 "ci-opt2-previous-support-local-1":(16817121119,"9363416780b135e3dd548d61b1968b1db89b9f2270076ff132537cb7d41f2660"),
 "ci-opt2-rf2-focal-gcc-local-1":(16812773710,"3981f835bcb23c90bc3a24d13860237d38d27ee945a51e1a952e35cbe33c84bd"),
 "ci-opt2-rf2-focal-msvc-local-1":(16812223994,"7fe7b31a02cd187871a7beb562d3dda3b1b4aad6bb914bfea8efcda0d441551c"),
 "ci-opt2-causal-gcc-local-1":(16813389396,"f7debda17c11037408f4ce8de3c975e4a0c802f800c5d47e3fc67e94eea4d6fc"),
 "ci-opt2-causal-msvc-local-1":(16813972512,"85648cb8ecf2e041e9ff450d0ea31f29aac1ac95f9c979a05b409afac9ef44f5"),
 "ci-opt2-real-limit-gcc-local-1":(16812734487,"e23e7cf565f5ae5276349da9ae2e1369e646280cbc3dc6eeed71b8f7ccc5c618"),
 "ci-opt2-real-limit-msvc-local-1":(16812849408,"1b52a498465d59bf28281188be1ed93290210c75bb183a9cf5695dd9477453e0"),
 "ci-opt2-gcc-local-1":(16817306762,"15b89a00f15e6b9fbfd3629ce2e09876b5a5c07e83a3a5b9837b37150c586365"),
 "ci-opt2-msvc-local-1":(16813984815,"61614fa8a016bf7a8f4f0e652377e5d10f9d974fd1e0818f8a7b8d6d1e594dd8"),
 "ci-opt2-toolchain-rf2-focal-gcc-local-1":(16812308948,"41915b17b58e051f3c8c68c9b954c539297d610470f73e42cc89668c04cb8e23"),
 "ci-opt2-toolchain-causal-gcc-local-1":(16813379457,"4e03604d3ff540a33c16dd9a9bab95970d160be14daaa0a4a3f4e508ae1021e9"),
 "ci-opt2-toolchain-real-limit-gcc-local-1":(16814076091,"7720f7018a78f174bd81356f84729ba3b8b99121c92673ef23f78853fdbca593"),
 "ci-opt2-toolchain-gcc-local-1":(16816803210,"deb1865fdeb85d25c2b1027eda89f68b9aaa049525a1f2d11980e55cbc0e341c")}
JOBS={"plan":152048717410,"disposition":152080510435,"rf2-focal-check":152050553315,
 "rf2-focal-gcc-local":152049699439,"rf2-focal-msvc-local":152049699429,
 "causal-gcc-local":152052070776,"causal-msvc-local":152052070992,
 "real-limit-gcc-local":152052070867,"real-limit-msvc-local":152052070898,
 "gcc-local":152066577707,"msvc-local":152066577909,TARGET:152066577535}

def sha(data):return hashlib.sha256(data).hexdigest()
def api(get,path):return unique_json(get(path))
def bound_run(run,rid,head,attempt):
    req(run['id']==rid and run['head_sha']==head and run['run_attempt']==attempt and run['path']==WORKFLOW and run['repository']['full_name']==REPO,"run provenance")
def bound_job(jobs,run,name,conclusion,jobid=None):
    found=[j for j in jobs if j['name']==name]
    req(len(found)==1,"missing/ambiguous job "+name);j=found[0]
    req((jobid is None or j['id']==jobid) and j['run_id']==run['id'] and j['head_sha']==run['head_sha'] and j['run_attempt']==run['run_attempt'] and j['status']=='completed' and j['conclusion']==conclusion,"job provenance "+name)
    return j
def bound_artifact(get,arts,run,name,pin=None):
    found=[a for a in arts if a['name']==name]
    req(len(found)==1,"missing/ambiguous artifact "+name);a=found[0]
    req(not a['expired'] and a['workflow_run']['id']==run['id'] and (pin is None or (a['id'],a['digest'])==(pin[0],'sha256:'+pin[1])),"artifact provenance "+name)
    raw=get(f"actions/artifacts/{a['id']}/zip")
    req(a['digest']=='sha256:'+sha(raw),"ZIP digest "+name)
    with zipfile.ZipFile(io.BytesIO(raw)) as z:req(len(z.namelist())==len(set(z.namelist())) and z.testzip() is None,"ZIP ambiguity/CRC")
    return a,raw
def sealed(raw,name):
    with zipfile.ZipFile(io.BytesIO(raw)) as z:
        req(set(z.namelist())=={name,'SHA256SUMS'},"sealed layout")
        data=z.read(name);req(z.read('SHA256SUMS').decode().splitlines()==[sha(data)+'  '+name],"internal SHA")
        return unique_json(data)
def verify_source():
    from plan import Snapshot,git
    from operational import documentation,ancestor
    from rf2_gate import verify_candidate
    head=os.environ['GITHUB_SHA'];req(os.environ['GITHUB_REPOSITORY']==REPO and os.environ['GITHUB_REF']=='refs/heads/exp/v3-reservoir-parcels' and ancestor(SOURCE,head),"recovery scope")
    a,b=Snapshot(SOURCE),Snapshot(head)
    changed={p for p in a.files.keys()|b.files.keys() if a.files.get(p)!=b.files.get(p) and not documentation(p)}
    req(changed=={WORKFLOW,SCRIPT},"recovery source drift")
    # Check original exact RF2 activation, not a generic RF1 source exception.
    try:
        os.environ['GITHUB_SHA']=SOURCE;verify_candidate()
    finally:os.environ['GITHUB_SHA']=head
    return head

def prior(get):
    run=api(get,f'actions/runs/{RUN}');bound_run(run,RUN,SOURCE,1)
    req(run['status']=='completed' and run['conclusion']=='failure',"original disposition")
    jobs=api(get,f'actions/runs/{RUN}/attempts/1/jobs?per_page=100')['jobs']
    arts=api(get,f'actions/runs/{RUN}/artifacts?per_page=100')['artifacts']
    def job(key,status='success'):
        name=key if key in ('plan','disposition','rf2-focal-check') else 'CI-OPT-2 '+key
        return bound_job(jobs,run,name,status,JOBS[key])
    def artifact(name):return bound_artifact(get,arts,run,name,PINS[name])
    job('plan');job('disposition','failure');job('rf2-focal-check')
    p=sealed(artifact('ci-opt2-plan-1')[1],'plan.json');v=sealed(artifact('ci-opt2-verdict-1')[1],'receipt.json');f=sealed(artifact('ci-opt2-rf2-focal-verdict-1')[1],'receipt.json')
    req(p['head']==v['head']==f['head']==SOURCE and v['run']==f['run']==RUN and v['attempt']==f['attempt']==1 and v['result']=='BLOCKED' and v['missing']==[TARGET] and v['covered_functional']==56 and v['functional_required']==57 and v['focal_covered']==2 and f['result']=='RF2_FOCAL_CAUSAL_PASS' and not f['missing'],"original material verdict")
    req(v['reused']==p['reused'] and v['blocked']==p['blocked'] and v['unaffected']==p['unaffected'] and v['prior_verdict']==p['prior_verdict']==16789237906,"original plan/verdict binding")
    old=validate_rf1(get)
    raw=get('actions/artifacts/16788147106/zip')
    with zipfile.ZipFile(io.BytesIO(raw)) as z:original=unique_json(z.read('plan.json'))['original']
    # Recheck exact dependency/protocol equivalence for every reused case.
    import copy
    check=copy.deepcopy(p)
    for row in check['cases']:
        if row['disposition']=='AUTHENTICATED_PRIOR_EQUIVALENCE':
            row['disposition']='NOT_AFFECTED' if row['reasons']!=['causal prerequisite without authenticated receipt'] else 'REQUIRED_EXECUTION'
    reused,unaffected=partition(check,original,old)
    req(reused==p['reused'] and unaffected==p['unaffected'],"RF1 equivalence partition")
    rows=[];receipts=[];target=None
    for stage in ('focal','causal','structural','long'):
        for e in p['routing'][stage]:
            key=e['id'];rows.extend(cid(x) for x in e['cases'])
            if key==TARGET:target=e;continue
            j=job(key);a,raw=artifact('ci-opt2-'+key+'-1')
            q=authenticate_current(raw,a,j,run,e,WORKFLOW)
            if e['compiler']=='ucrt64-gcc':
                t,_=artifact('ci-opt2-toolchain-'+key+'-1')
                q['toolchain']=authenticate_toolchain(t,j,run,e)
            q['stage']=stage
            if stage=='focal':
                with zipfile.ZipFile(io.BytesIO(raw)) as z:q['metrics']=focal_metrics(z.read('logs/'+sha(q['cases'][0]['case'].encode())+'.txt'))
            receipts.append(q)
    req(len(rows)==45 and len(set(rows))==45 and receipts==v['new_receipts'] and [q for q in receipts if q['stage']=='focal']==f['new_receipts'],"original receipt equality")
    req(target and len(target['cases'])==1 and target['compiler']=='ucrt64-gcc' and cid(target['cases'][0])=='previous-support:tests/v3/test_rpl1_motion.cpp' and target['cases'][0]['baselines']==['2ca0704d1d5b95e4eb1db03227b28348e75b482a'],"one pending historical case")
    j=job(TARGET,'failure');steps={s['number']:s for s in j['steps']}
    req(steps[6]['name']=='Selected persistent UCRT64' and steps[6]['conclusion']=='success' and steps[7]['name']==steps[8]['name']=='Run actions/upload-artifact@v4' and steps[7]['conclusion']=='failure' and steps[8]['conclusion']=='success',"original upload failure binding")
    req(not any(a['name']=='ci-opt2-toolchain-'+TARGET+'-1' for a in arts),"original toolchain appeared; review before rerun")
    a,raw=artifact('ci-opt2-'+TARGET+'-1')
    # Preserve the authentic successful executable receipt without treating the failed job as approved.
    with zipfile.ZipFile(io.BytesIO(raw)) as z:
        m=unique_json(z.read('receipt.json'));c=m['cases'][0];log='logs/'+sha(c['case'].encode())+'.txt'
        req(len(m['cases'])==1 and set(z.namelist())=={'receipt.json',log} and m['run_id']==RUN and m['job_id']==j['id'] and m['producer_sha']==SOURCE and m['run_attempt']==1 and m['runner']==j['runner_name'] and m['workflow']==WORKFLOW and m['repository']==REPO and c['case']==cid(target['cases'][0]) and c['input_fingerprint']==target['cases'][0]['fingerprint'] and c['result']=='PASS' and c['exit_code']==0 and sha(z.read(log))==c['log_sha256'],"original functional-only proof")
    return p,v,target,{'artifact':a['id'],'digest':a['digest'],'job':j['id'],'run':RUN,'attempt':1,'disposition':'FUNCTIONAL_PASS_TOOLCHAIN_MISSING_NOT_COUNTED'}

def fresh(get,run,jobs,arts,target):
    attempt=run['run_attempt'];j=bound_job(jobs,run,'CI-OPT-2 '+TARGET,'success')
    a,raw=bound_artifact(get,arts,run,f'ci-opt2-{TARGET}-{attempt}')
    q=authenticate_current(raw,a,j,run,target,WORKFLOW)
    t,_=bound_artifact(get,arts,run,f'ci-opt2-toolchain-{TARGET}-{attempt}')
    q['toolchain']=authenticate_toolchain(t,j,run,target);q['stage']='long'
    return q

def finish(p,v,target,q,run,original):
    accepted=v['new_receipts']+[q]
    actual=[c['case'] for x in accepted for c in x['cases']]
    expected={cid(c) for groups in p['routing'].values() for e in groups for c in e['cases']}
    reused={x['case']['case'] for x in p['reused']}
    focal={c['case'] for x in accepted if x['stage']=='focal' for c in x['cases']}
    req(len(actual)==45 and len(set(actual))==45 and set(actual)==expected and not reused.intersection(actual) and len(reused)==14 and len(focal)==2 and len(reused|(set(actual)-focal))==57,"final exact coverage")
    return dict(v,head=run['head_sha'],qualified_source=SOURCE,run=run['id'],attempt=run['run_attempt'],result='RF2_CORE_FUNCTIONAL_COMPLETE_NATIVE_TEMPORAL_PENDING',covered_functional=57,focal_covered=2,missing=[],new_receipts=accepted,original_run=RUN,original_attempt=1,original_verdict=PINS['ci-opt2-verdict-1'][0],original_functional_only=original,executed_now=1,receipt_provenance=[{'artifact':x['artifact'],'run':RUN if x is not q else run['id'],'attempt':1 if x is not q else run['run_attempt'],'head':SOURCE if x is not q else run['head_sha']} for x in accepted],native='NOT_AUTHORIZED',benchmarks='NOT_AUTHORIZED',rf2_2='NOT_AUTHORIZED')

def main():
    head=verify_source();mode=sys.argv[1];req(mode in ('plan','consume'),"mode")
    p,v,target,original=prior(gh)
    if mode=='plan':
        save('ci-opt2-plan','plan.json',{'head':head,'qualified_source':SOURCE,'original_run':RUN,'original_attempt':1,'original_verdict':PINS['ci-opt2-verdict-1'][0],'entry':target,'original_functional_only':original,'preserved_functional':56,'preserved_focals':2})
        with open(os.environ['GITHUB_OUTPUT'],'a',encoding='utf-8') as f:
            for k in ('focal','causal','structural'):f.write(k+'=[]\n'+k+'_count=0\n')
            f.write('long='+json.dumps([target],separators=(',',':'))+'\nlong_count=1\nrequired=1\nblocked=2\nshadow=false\nrecovery=false\n')
        print('RF2_RECOVERY_PLAN 56/57 +2 focals preserved; previous-support only',flush=True)
    else:
        rid=int(os.environ['GITHUB_RUN_ID']);attempt=int(os.environ['GITHUB_RUN_ATTEMPT']);req(rid!=RUN,'distinct recovery run required')
        run=api(gh,f'actions/runs/{rid}');bound_run(run,rid,head,attempt)
        jobs=api(gh,f'actions/runs/{rid}/attempts/{attempt}/jobs?per_page=100')['jobs'];arts=api(gh,f'actions/runs/{rid}/artifacts?per_page=100')['artifacts']
        q=fresh(gh,run,jobs,arts,target);result=finish(p,v,target,q,run,original)
        save('ci-opt2-verdict','receipt.json',result);print(result['result'],'57/57 +2 focals; executed_now=1',flush=True)
if __name__=='__main__':main()
