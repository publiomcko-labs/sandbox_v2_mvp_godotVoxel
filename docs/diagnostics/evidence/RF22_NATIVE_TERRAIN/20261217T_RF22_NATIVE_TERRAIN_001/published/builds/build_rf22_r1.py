from __future__ import annotations
import hashlib, json, os, shutil, subprocess, sys, time, uuid
from pathlib import Path
ROOT=Path(__file__).resolve().parents[6]
OUT=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'scripts/ci-opt1'))
import native as n
import native_r1 as r
BRANCH='exp/v3-reservoir-parcels'
REVS={'V':'bbef72c34d8aba2c4170052641287508ff8355ee'}
STABLE='f6128ec0f0dfe331a9264b05b99ea5b6384e04e8ba5a84e5fd09da61a539aac7'
def req(x,m): n.require(x,m)
def load_vsdevcmd():
    vs=Path(r'C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat')
    req(vs.is_file(),'VS 2022 VsDevCmd missing')
    batch=OUT/'load-vsdevcmd-rf22-native.cmd'
    batch.write_text('@echo off\r\ncall "'+str(vs)+'" -arch=x64 -host_arch=x64 >nul\r\nif errorlevel 1 exit /b 1\r\nset\r\n',encoding='ascii')
    raw=subprocess.check_output(['cmd.exe','/d','/c',str(batch)],stderr=subprocess.STDOUT)
    for line in raw.decode('mbcs',errors='replace').splitlines():
        key,sep,value=line.partition('=')
        if sep and key: os.environ[key]=value
    os.environ['Platform']='x64'
    venv=Path(os.environ['LOCALAPPDATA'])/'SandboxV3CI/venv-py312-scons410/Scripts'
    os.environ['PATH']=str(venv)+os.pathsep+os.environ['PATH']
    req(os.environ.get('VSCMD_ARG_TGT_ARCH','').lower()=='x64','MSVC x64 environment absent')
def source(rev):
    keys=['GIT_CONFIG_COUNT','GIT_CONFIG_KEY_0','GIT_CONFIG_VALUE_0','GIT_CONFIG_KEY_1','GIT_CONFIG_VALUE_1']
    saved={k:os.environ.get(k) for k in keys}
    req(not saved['GIT_CONFIG_COUNT'],'preexisting git EOL override')
    os.environ.update(GIT_CONFIG_COUNT='2',GIT_CONFIG_KEY_0='core.autocrlf',GIT_CONFIG_VALUE_0='true',GIT_CONFIG_KEY_1='core.eol',GIT_CONFIG_VALUE_1='crlf')
    try: files=n.source_files(ROOT,rev)
    finally:
        for k,v in saved.items():
            if v is None: os.environ.pop(k,None)
            else: os.environ[k]=v
    return files

def build(label,rev,archive,manifest):
    started=time.perf_counter(); files=source(rev); source_map=n.file_map(files)
    lock=json.loads(files['third_party.lock'])
    req(lock['godot_cpp']['commit']==n.CPP_COMMIT,'godot-cpp pin mismatch '+label)
    r.native_contract(files)
    stable,audit=r.toolchain_current(archive,manifest,source_map)
    req(audit['stable_key']==STABLE,'R1 fingerprint drift '+label)
    store=Path(os.environ['LOCALAPPDATA'])/'SandboxV3CI/native-v1'
    work=store/('production-'+r.ANCHOR_KEY[:24]); receipt=work.with_suffix('.json')
    receipt_sha=n.sha(receipt); original=json.loads(receipt.read_bytes())
    req(n.validate_cache(work,receipt,r.ANCHOR_KEY),'R1 production cache invalid '+label)
    req(original['source']==source_map or all(original['source'].get(k)==v for k,v in source_map.items() if not k.startswith('native/src/')),'non-runtime source map mismatch '+label)
    before=n.inventory(work,skip_git=True); cpp_before={k:v for k,v in before.items() if k.startswith('third_party/godot-cpp/')}
    total=sum(p.stat().st_size for p in work.rglob('*') if p.is_file())
    req(shutil.disk_usage(store).free>total+512*1024**2,'insufficient clone space')
    with r.locked(store):
        req(n.validate_cache(work,receipt,r.ANCHOR_KEY) and n.sha(receipt)==receipt_sha,'cache changed before '+label)
        backup=work.with_name(work.name+'-rf22native-original-'+uuid.uuid4().hex[:8]); quarantine=store/('rf22-r1-probe-'+uuid.uuid4().hex[:8])
        work.rename(backup); restored=False
        try:
            t=time.perf_counter();shutil.copytree(backup,work,copy_function=shutil.copy2);clone=round(time.perf_counter()-t,3)
            req(n.inventory(work,skip_git=True)==before,'clone bytes differ '+label)
            n.sync_sources(work,files,original['source'])
            (work/n.DLL).unlink()
            work_out=OUT/f'builds/{label}';work_out.mkdir(parents=True,exist_ok=True)
            graph=r.graph(work,work_out,f'{label}-dry-graph')
            req(graph['cpp_compile_commands']==0 and graph['managed_or_ngen_log_dependency'] is False,'dependency build scheduled '+label)
            metrics=n.scons(work,work_out/f'{label}-incremental-build.log')
            req(metrics['cpp_compiles']==metrics['bindings_generations']==0 and metrics['first_party_compiles']>=1 and metrics['links']==1,'incremental work gate '+label)
            n.verify_dependency(work)
            after=n.inventory(work,skip_git=True);cpp_after={k:v for k,v in after.items() if k.startswith('third_party/godot-cpp/')}
            req(cpp_after==cpp_before,'godot-cpp changed '+label)
            dll=work/n.DLL; dll_sha=n.sha(dll); dest=OUT/f'builds/{label}/sandbox_native.{label.lower()}.dll';dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(dll,dest)
            work.rename(quarantine);backup.rename(work);restored=True
        finally:
            if not restored:
                if work.exists() and backup.exists(): work.rename(store/('rf22native-failed-'+label+'-'+uuid.uuid4().hex[:8]))
                if backup.exists(): backup.rename(work)
            req(n.sha(receipt)==receipt_sha and n.validate_cache(work,receipt,r.ANCHOR_KEY),'cache restoration failed '+label)
            req(n.sha(work/n.DLL)==original['dll_sha256'],'approved production DLL not restored '+label)
            if quarantine.exists(): r.remove_probe(quarantine)
    return {'label':label,'revision':rev,'source_map_sha256':n.digest(source_map),'dll_sha256':dll_sha,'dll_path':str(dest),'clone_seconds':clone,'dry_graph':graph,'build':metrics,'cache_receipt_before_after':receipt_sha,'production_dll_sha256':original['dll_sha256'],'stable_fingerprint':audit['stable_key'],'toolchain_audit':audit,'godot_cpp_unchanged':True,'cache_restored':True,'elapsed_seconds':round(time.perf_counter()-started,3)}

def main():
    req(n.git(ROOT,'rev-parse','--abbrev-ref','HEAD').decode().strip()==BRANCH,'wrong branch')
    req(n.git(ROOT,'rev-parse','HEAD').decode().strip()=='d6033683fa3e81d59ff3454d2fdfcf22f33a517f','wrong synchronized HEAD')
    load_vsdevcmd(); req(not any(os.environ.get(k) for k in ('CL','_CL_','LINK','_LINK_','CFLAGS','CXXFLAGS','CPPFLAGS','LDFLAGS','SCONSFLAGS')),'external flags')
    archive,manifest=r.archive_anchor(OUT);results=[]
    for label,rev in REVS.items(): results.append(build(label,rev,archive,manifest))
    n.write_json(OUT/'builds/build-manifest.json',{'status':'RF22_R1_BUILD_PASS','branch':BRANCH,'head':'d6033683fa3e81d59ff3454d2fdfcf22f33a517f','results':results})
    print('RF22_R1_BUILD_PASS',json.dumps(results,sort_keys=True),flush=True)
if __name__=='__main__': main()
