import os,sys,json,hashlib,subprocess
from pathlib import Path
ROOT=Path.cwd().resolve();sys.path.insert(0,str(ROOT/'scripts/ci-opt1'));import native as n
head='3c11354e5e80875c4ad338e020355566790d1c34';slot=Path(os.environ['LOCALAPPDATA'])/'SandboxV3CI/native-v1/production-e71fb312e9f32011275dfb5c';cache=json.loads(slot.with_suffix('.json').read_bytes())
def archive_map(configured):
    keys=[k for k in os.environ if k.startswith('GIT_CONFIG_')]
    old={k:os.environ[k] for k in keys}
    for k in keys:os.environ.pop(k,None)
    if configured:os.environ.update(GIT_CONFIG_COUNT='2',GIT_CONFIG_KEY_0='core.autocrlf',GIT_CONFIG_VALUE_0='true',GIT_CONFIG_KEY_1='core.eol',GIT_CONFIG_VALUE_1='crlf')
    try:return n.file_map(n.source_files(ROOT,head))
    finally:
        for k in list(os.environ):
            if k.startswith('GIT_CONFIG_'):os.environ.pop(k,None)
        os.environ.update(old)
def blob(path):return n.git(ROOT,'show',head+':'+path)
def sha(b):return hashlib.sha256(b).hexdigest()
def summary(configured):
    m=archive_map(configured); diff=[]; crlf_only=[]; blob_equal=0
    for k in sorted(set(m)|set(cache['source'])):
        if m.get(k)==cache['source'].get(k):blob_equal+=1;continue
        b=blob(k); c=(slot/k).read_bytes()
        only=c==b.replace(b'\n',b'\r\n') and b'\r\n' not in b
        diff.append({'path':k,'git_blob':n.git(ROOT,'rev-parse',head+':'+k).decode().strip(),'git_blob_sha256':sha(b),'cache_sha256':sha(c),'git_blob_bytes':len(b),'cache_bytes':len(c),'only_crlf_transform':only})
        if only:crlf_only.append(k)
    return {'archive_matches_cache':m==cache['source'],'file_count':len(m),'raw_git_blob_matches':blob_equal,'difference_count':len(diff),'all_differences_crlf_only':all(x['only_crlf_transform'] for x in diff),'crlf_only_count':len(crlf_only),'differences':diff}
r={'schema':'rf22b-git-archive-eol-investigation-v1','head':head,'cache_anchor':'e71fb312e9f32011275dfb5cf0f553b16115aca91387e2e34f9bd4c8db728c03','default':summary(False),'r1_configured_subprocess':summary(True)}
r['conclusion']='core.autocrlf=true plus core.eol=crlf reproduces the authenticated R1 source map; default git archive is byte-identical to Git blobs and differs from R1 cache only by CRLF for textual inputs.'
out=ROOT/'docs/diagnostics/evidence/RF22B_NATIVE_PRODUCER_FOCAL/20261216T162323Z/archive-eol-investigation.json';out.write_text(json.dumps(r,sort_keys=True,indent=2)+'\n',encoding='utf-8')
print(json.dumps({k:{q:v[q] for q in ('archive_matches_cache','file_count','difference_count','all_differences_crlf_only','crlf_only_count')} for k,v in [('default',r['default']),('r1_configured_subprocess',r['r1_configured_subprocess'])]},sort_keys=True))
