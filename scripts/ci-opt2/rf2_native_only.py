"""RF2.1 Native-only continuation of the authenticated 57+2 verdict."""
import hashlib,io,json,os,subprocess,sys,zipfile
from pathlib import Path
import rf2_recovery as recovery
from rf2_recovery import req,api,bound_run,bound_job,bound_artifact,sealed,prior,fresh,finish
from rf2_gate import save
from rest import gh

SOURCE=recovery.SOURCE
RECOVERED="b6b4239b406db72ef95107a562058bb77219bd26"
AUTH="c14b9c572a8a14fe6188334c311025963e75ed12"
RUN=49413180503
SCRIPT="scripts/ci-opt2/rf2_native_only.py"
PINS={
 "ci-opt2-verdict-1":(16819407661,"3f2d2b573bf54a2c9d4678793b18e0095af34a4cb5aeef726c58dbd2b8e29c05"),
 "ci-opt2-plan-1":(16818163450,"6d23a92253ffec5420191aab00c2b9bd44efa58ae0590edd6ae68fd8e4ba2f51"),
 "ci-opt2-previous-support-local-1":(16818582774,"67d5cf3fc8351cbf7a741d20cb366747b731a9f6391107f86a2fbca404534451"),
 "ci-opt2-toolchain-previous-support-local-1":(16817399481,"2f1a163b752549c4dbca1d98f2e9c36e58948aa53e6ec89959a5f397e693e997")}
R1_RUN=49117660606
R1_PUBLISHER="f878828d3d50705c62068fe890cce45df3b4729b"
R1_PIN=(16677288102,"e13d77d30ca241dd2ba45003c6430d83d52854873663fad790512d7eb046fdd1")
R1_AUDIT="b03aa8436afa8d242176ac33ff67f2f83037f0ed76cea20fbac3beb7d44e81cc"
R1_POLICY="8e668a8f124cf722208ad78a3dc03451627bde50e7a506ccdc407f630b6bbed5"
R1_ANCHOR="e71fb312e9f32011275dfb5cf0f553b16115aca91387e2e34f9bd4c8db728c03"
R1_STABLE="f6128ec0f0dfe331a9264b05b99ea5b6384e04e8ba5a84e5fd09da61a539aac7"

def verify_source():
    from plan import Snapshot
    from operational import ancestor,documentation
    head=os.environ['GITHUB_SHA']
    req(os.environ['GITHUB_REPOSITORY']==recovery.REPO and os.environ['GITHUB_REF']=='refs/heads/exp/v3-reservoir-parcels' and ancestor(RECOVERED,AUTH) and ancestor(AUTH,head),'Native authorization/ancestry')
    a,b,c=map(Snapshot,(RECOVERED,AUTH,head))
    def delta(x,y):return {p for p in x.files.keys()|y.files.keys() if x.files.get(p)!=y.files.get(p) and not documentation(p)}
    req(not delta(a,b) and delta(b,c)=={recovery.WORKFLOW,SCRIPT},'Native-only source drift')
    try:
        os.environ['GITHUB_SHA']=RECOVERED;recovery.verify_source()
    finally:os.environ['GITHUB_SHA']=head
    return head

def authenticate_core(get):
    p,v,target,original=prior(get)
    run=api(get,f'actions/runs/{RUN}');bound_run(run,RUN,RECOVERED,1)
    req(run['status']=='completed' and run['conclusion']=='success','recovered Core status')
    jobs=api(get,f'actions/runs/{RUN}/attempts/1/jobs?per_page=100')['jobs']
    arts=api(get,f'actions/runs/{RUN}/artifacts?per_page=100')['artifacts']
    bound_job(jobs,run,'plan','success',152093702873)
    bound_job(jobs,run,'disposition','success',152095947423)
    bound_job(jobs,run,'CI-OPT-2 previous-support-local','success',152094494476)
    req(all(j['conclusion']=='skipped' for j in jobs if j['id'] not in {152093702873,152095947423,152094494476}),'unexpected executed job')
    archives={name:bound_artifact(get,arts,run,name,pin) for name,pin in PINS.items()}
    plan=sealed(archives['ci-opt2-plan-1'][1],'plan.json')
    req(plan=={'head':RECOVERED,'qualified_source':SOURCE,'original_run':recovery.RUN,'original_attempt':1,'original_verdict':16817805962,'entry':target,'original_functional_only':original,'preserved_functional':56,'preserved_focals':2},'recovery plan identity')
    q=fresh(get,run,jobs,arts,target)
    expected=finish(p,v,target,q,run,original)
    verdict=sealed(archives['ci-opt2-verdict-1'][1],'receipt.json')
    req(expected==verdict,'reconstructed final verdict mismatch')
    req(verdict['covered_functional']==57 and verdict['focal_covered']==2 and verdict['missing']==[] and verdict['native']==verdict['benchmarks']==verdict['rf2_2']=='NOT_AUTHORIZED','final coverage/scope')
    return verdict

def authenticate_r1(get):
    run=api(get,f'actions/runs/{R1_RUN}')
    req(run['id']==R1_RUN and run['head_sha']==R1_PUBLISHER and run['run_attempt']==1 and run['repository']['full_name']==recovery.REPO and run['path']=='.github/workflows/g21-ci-opt1-r1.yml' and run['status']=='completed' and run['conclusion']=='success','R1 run identity')
    jobs=api(get,f'actions/runs/{R1_RUN}/attempts/1/jobs?per_page=100')['jobs']
    j=bound_job(jobs,run,'production','success',151091595142)
    req(j['runner_name']=='DESKTOP-SAFGO15','R1 runner identity')
    arts=api(get,f'actions/runs/{R1_RUN}/artifacts?per_page=100')['artifacts']
    a,raw=bound_artifact(get,arts,run,'ci-opt1-r1-focal-49117660606-1',R1_PIN)
    with zipfile.ZipFile(io.BytesIO(raw)) as z:
        names=[x for x in z.namelist() if x.endswith('/audit-authenticated.zip') or x=='audit-authenticated.zip']
        req(len(names)==2 and names.count('49117660606-1/audit-authenticated.zip')==1,'R1 audit layout')
        nested=z.read('49117660606-1/audit-authenticated.zip')
        req(hashlib.sha256(nested).hexdigest()==R1_AUDIT and all(z.read(x)==nested for x in names),'R1 audit identity')
        with zipfile.ZipFile(io.BytesIO(nested)) as nz:req(nz.testzip() is None and len(nz.namelist())==len(set(nz.namelist())),'R1 audit CRC/layout')
        results=[x for x in z.namelist() if x.endswith('/r1-result.json') or x=='r1-result.json']
        req(results==['49117660606-1/r1-result.json'],'R1 result layout')
        proof=recovery.unique_json(z.read(results[0]))
        fp=proof['fingerprint'];m=proof['incremental_build']
        req(proof['status']=='R1_FOCAL_PASS' and proof['mode']=='verify' and proof['original_production_restored'] is True and proof['synthetic_probe_published'] is False and fp['policy']['implementation_sha256']==R1_POLICY and fp['policy']['anchor_key']==R1_ANCHOR and fp['stable_key']==R1_STABLE and m['cpp_compiles']==m['bindings_generations']==0 and m['first_party_compiles']>0 and proof['physics']==proof['parser']==proof['full_qualification']=='NOT_RUN','R1 proof contract')
    return {'artifact':a['id'],'run':R1_RUN,'publisher':R1_PUBLISHER,'sha256':R1_PIN[1],'audit_sha256':R1_AUDIT,'anchor_key':R1_ANCHOR,'stable_key':R1_STABLE,'policy_sha256':R1_POLICY}

def verify_policy(head):
    # The CPU checkout may materialize CRLF. Authenticate the exact tracked
    # blob against the historical proof and permit only its EOL presentation.
    # The original GPU R1 build still verifies the exact executable file bytes.
    name='scripts/ci-opt1/native_r1.py'
    tracked=subprocess.check_output([os.environ['CI_OPT2_GIT'],'show',head+':'+name])
    worktree=Path(name).read_bytes()
    req(hashlib.sha256(tracked).hexdigest()==R1_POLICY,'R1 tracked implementation drift')
    req(worktree==tracked or worktree==tracked.replace(b'\n',b'\r\n'),'R1 CPU checkout changed beyond EOL')
    print('RF2_R1_POLICY_AUTHENTICATED',R1_POLICY,'worktree_sha256='+hashlib.sha256(worktree).hexdigest(),flush=True)

def main():
    head=verify_source()
    cache={}
    def get(path):
        if path not in cache:cache[path]=gh(path)
        return cache[path]
    v=authenticate_core(get);proof=authenticate_r1(get)
    # The original release implementation still enforces the actual GPU cache and fingerprint.
    verify_policy(head)
    receipt={'result':'RF2_NATIVE_ONLY_AUTHORIZED','head':head,'qualified_source':SOURCE,'core_run':RUN,'core_verdict':PINS['ci-opt2-verdict-1'][0],'core_verdict_sha256':PINS['ci-opt2-verdict-1'][1],'covered_functional':57,'focal_covered':2,'executed_now':0,'receipt_provenance':v['receipt_provenance'],'blocked':v['blocked'],'proof':proof,'native':'AUTHORIZED_NOT_EXECUTED','benchmarks':'NOT_AUTHORIZED','rf2_2':'NOT_AUTHORIZED'}
    save('ci-opt2-plan','plan.json',receipt)
    with open(os.environ['GITHUB_OUTPUT'],'a',encoding='utf-8') as f:f.write('native_authorized=true\n')
    print('RF2_NATIVE_ONLY_AUTHENTICATED 57/57 +2 focals; zero regressions',flush=True)
if __name__=='__main__':main()
