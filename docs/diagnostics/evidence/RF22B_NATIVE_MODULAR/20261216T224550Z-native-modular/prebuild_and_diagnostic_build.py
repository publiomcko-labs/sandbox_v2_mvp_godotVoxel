from __future__ import annotations
import hashlib, json, os, shutil, subprocess, sys, time, uuid, difflib
from pathlib import Path
ROOT=Path.cwd().resolve(); OUT=ROOT/'reports/generated/RF22B_NATIVE_MODULAR/20261216T224550Z-native-modular'; OUT.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(ROOT/'scripts/ci-opt1'))
import native as n
import native_r1 as r
HEAD='cbdc493c9d1dba2d4bef1db2f6c0a7e8ad244d3b'
EXPECTED_STABLE='f6128ec0f0dfe331a9264b05b99ea5b6384e04e8ba5a84e5fd09da61a539aac7'
DIAG=ROOT/'docs/diagnostics/evidence/RF22B_NATIVE_MODULAR/20261216T224550Z-native-modular'
OVER=OUT/'overlay'
DLL_SHA='804ae253da9efb7084b3df49502d7394e046069969385bb79a460a4b3001cfaa'
def require(v,m):
    if not v: raise RuntimeError(m)
def sha(p): return n.sha(p)
# Load the pinned VS 2022 x64 developer environment, then use only the pinned venv.
vs=Path(r'C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat')
require(vs.is_file(),'VS 2022 VsDevCmd missing')
devcmd=OUT/'load-vsdevcmd.cmd'
devcmd.write_text('@echo off\r\ncall "'+str(vs)+'" -arch=x64 -host_arch=x64 >nul\r\nif errorlevel 1 exit /b 1\r\nset\r\n',encoding='ascii')
raw=subprocess.check_output(['cmd.exe','/d','/c',str(devcmd)],stderr=subprocess.STDOUT)
for line in raw.decode('mbcs',errors='replace').splitlines():
    k,sep,v=line.partition('=')
    if sep and k: os.environ[k]=v
# Match the authorized R1 host marker recorded in its build_base; VsDevCmd leaves this unset here.
os.environ['Platform']='x64'
venv=Path(os.environ['LOCALAPPDATA'])/'SandboxV3CI/venv-py312-scons410/Scripts'
os.environ['PATH']=str(venv)+os.pathsep+os.environ['PATH']
require(os.environ.get('VSCMD_ARG_TGT_ARCH','').lower()=='x64','VS environment is not x64')
# Verify exact authorized revision and unmodified production checkout/runtime.
head=n.git(ROOT,'rev-parse','HEAD').decode().strip(); remote=n.git(ROOT,'rev-parse','origin/exp/v3-reservoir-parcels').decode().strip()
require(head==HEAD and remote==HEAD, f'HEAD mismatch {head} / {remote}')
require(not n.git(ROOT,'status','--porcelain','--','native','godot','third_party.lock').strip(),'authorized runtime/source working tree is dirty')
saved_git_config={k:v for k,v in os.environ.items() if k.startswith('GIT_CONFIG_')}
for k in saved_git_config: os.environ.pop(k,None)
os.environ.update(GIT_CONFIG_COUNT='2',GIT_CONFIG_KEY_0='core.autocrlf',GIT_CONFIG_VALUE_0='true',GIT_CONFIG_KEY_1='core.eol',GIT_CONFIG_VALUE_1='crlf')
try: files=n.source_files(ROOT,HEAD)
finally:
    for k in list(os.environ):
        if k.startswith('GIT_CONFIG_'): os.environ.pop(k,None)
    os.environ.update(saved_git_config)
source=n.file_map(files)
store=Path(os.environ['LOCALAPPDATA'])/'SandboxV3CI/native-v1'; work=store/('production-'+r.ANCHOR_KEY[:24]); receipt=work.with_suffix('.json')
require(n.validate_cache(work,receipt,r.ANCHOR_KEY),'R1 production cache invalid')
require(sha(work/'.tools/godot.exe')==n.ENGINE,'pinned Godot engine mismatch')
cache=json.loads(receipt.read_bytes()); receipt_before=sha(receipt)
require(cache['source']==source,'approved cache source differs from authorized HEAD inputs')
require(cache['dll_sha256']==DLL_SHA and sha(work/n.DLL)==DLL_SHA,'approved R1 DLL mismatch')
# Recompute the stable R1 toolchain fingerprint from the live x64 environment.
actual={}; orig_inventory=n.inventory
def capture(path,*a,**kw):
    got=orig_inventory(path,*a,**kw)
    if str(Path(path)).lower()==r.FRAMEWORK.lower(): actual.update(got)
    return got
n.inventory=capture
try: tc=n.toolchain()
finally: n.inventory=orig_inventory
base={'toolchain':tc,'build_driver':sha(Path(n.__file__)),'build_scripts':{k:v for k,v in source.items() if not k.startswith('native/src/')}}
stable=r.stable_base(base,actual); stable_key=n.digest(stable)
require(stable_key==EXPECTED_STABLE,'stable R1 toolchain fingerprint mismatch: '+stable_key)
# Source-level passive-observation contract: preserve all existing authority reads and calls.
orig_cpp=(ROOT/'native/src/v3_world_session.cpp').read_text(encoding='utf-8-sig')
diag_cpp=(OVER/'src/v3_world_session.cpp').read_text(encoding='utf-8-sig')
orig_motion=(ROOT/'native/src/fluids/rpl1_motion.hpp').read_text(encoding='utf-8-sig')
diag_motion=(OVER/'src/fluids/rpl1_motion.hpp').read_text(encoding='utf-8-sig')
def segment(s,a,b):
    i=s.index(a); j=s.index(b,i); return s[i:j]
lf0=segment(orig_cpp,'LocalFloorResult prove_local_floor','void begin_g2d_tick')
lf1=segment(diag_cpp,'LocalFloorResult prove_local_floor','void begin_g2d_tick')
bs0=segment(orig_cpp,'GeometryState prove_free_sweep','LocalFloorResult prove_local_floor')
bs1=segment(diag_cpp,'GeometryState prove_free_sweep','LocalFloorResult prove_local_floor')
counts=['tool_->copy(','tool_->is_area_editable(','world_->get_successful_edits(','world_->is_voxel_ready(','interpolated(','rf22b_local_floor(','prove_free_sweep(']
call_counts={}
for token in counts:
    a=lf0.count(token); b=lf1.count(token); require(a==b,f'producer call-count drift {token}: {a}->{b}');call_counts[token]=a
for token in ['tool_->copy(','tool_->is_area_editable(','world_->get_successful_edits(','world_->is_voxel_ready(','interpolated(']:
    a=bs0.count(token);b=bs1.count(token);require(a==b,f'body-proof call-count drift {token}: {a}->{b}');call_counts['body:'+token]=a
motion=segment(orig_motion,'void rf22b_service(','void rf22b_')
diag_m=segment(diag_motion,'void rf22b_service(','void rf22b_')
for token in ['rf22b_take_floor_attempt(','local(p,rev)','rf22b_grants_.erase(p.id)','enqueue(p.id)','hist.observe(','hist.pause(']:
    require(motion.count(token)==diag_m.count(token),f'Motion decision-count drift {token}')
require('#define RF22B_DIAGNOSTIC_OVERLAY 1' in diag_cpp,'overlay define absent')
require((OVER/'src/fluids/rf22b_diag_overlay.hpp').is_file(),'observability header absent')
harness=(DIAG/'test/rf22b_native_modular.gd').read_text(encoding='utf-8-sig')
for forbidden in ['set_parcel','force_floor','inject_water','seed_parcel','rpl2_debug']:
    require(forbidden.lower() not in harness.lower(),'harness contains forced state/control: '+forbidden)
# Save auditable instrumentation patch in the evidence package.
patch_lines=[]
for rel,old,new in [
 ('native/src/v3_world_session.cpp',orig_cpp,diag_cpp),
 ('native/src/fluids/rpl1_motion.hpp',orig_motion,diag_motion),
 ('native/src/fluids/rf22b_diag_overlay.hpp','', (OVER/'src/fluids/rf22b_diag_overlay.hpp').read_text(encoding='utf-8-sig'))]:
    patch_lines.extend(difflib.unified_diff(old.splitlines(True),new.splitlines(True),fromfile='a/'+rel,tofile='b/'+rel))
patch_path=DIAG/'instrumentation.patch';patch_path.write_text(''.join(patch_lines),encoding='utf-8')
# One protected R1 clone is used at the same absolute SCons path. The original is restored in finally.
with r.locked(store):
    require(n.validate_cache(work,receipt,r.ANCHOR_KEY),'R1 cache changed before lock')
    require(sha(receipt)==receipt_before and sha(work/n.DLL)==DLL_SHA,'R1 receipt or DLL changed before clone')
    size=sum(p.stat().st_size for p in work.rglob('*') if p.is_file())
    require(shutil.disk_usage(store).free>size+512*1024**2,'insufficient free space for isolated diagnostic clone')
    backup=work.with_name(work.name+'-rf22b-original-'+uuid.uuid4().hex[:8])
    quarantine=OUT/'diagnostic-slot'
    require(not quarantine.exists(),'diagnostic-slot output already exists')
    work.rename(backup)
    restored=False
    try:
        shutil.copytree(backup,work,copy_function=shutil.copy2)
        require(n.inventory(work,skip_git=True)==cache['files'],'isolated R1 clone differs before overlay')
        for rel in ['src/v3_world_session.cpp','src/fluids/rpl1_motion.hpp']:
            shutil.copy2(OVER/rel,work/'native'/rel)
        shutil.copy2(OVER/'src/fluids/rf22b_diag_overlay.hpp',work/'native/src/fluids/rf22b_diag_overlay.hpp')
        # Model the authorized link condition in the disposable clone only.
        (work/n.DLL).unlink()
        # Pre-compilation gates: one first-party TU + one link, zero bindings/dependencies.
        graph=r.graph(work,OUT,'diagnostic-dry-graph')
        require(graph['translation_units']==['src/v3_world_session.cpp'],f'unexpected dry-run TUs: {graph["translation_units"]}')
        require(graph['cpp_compile_commands']==0 and graph['first_party_compile_commands']==1,'dry-run schedules dependency or wrong TU compile')
        require(graph['actual_command_count']==2,'dry-run did not resolve exactly compile + link commands')
        require(graph['managed_or_ngen_log_dependency'] is False,'forbidden build input in dry graph')
        # The authorization allows the diagnostic build only after all gates above pass.
        metrics=n.scons(work,OUT/'diagnostic-build.txt')
        require(metrics['cpp_compiles']==0 and metrics['bindings_generations']==0,'diagnostic build tried to rebuild godot-cpp/bindings')
        require(metrics['first_party_compiles']==1 and metrics['links']==1,'diagnostic build was not exactly one TU + one link')
        built=work/n.DLL; diag_sha=sha(built)
        require(diag_sha!=DLL_SHA,'diagnostic DLL unexpectedly equals approved R1 DLL')
        diag_copy=OUT/'sandbox_native.diagnostic.dll';shutil.copy2(built,diag_copy)
        require(sha(diag_copy)==diag_sha,'diagnostic DLL copy mismatch')
        work.rename(quarantine)
        backup.rename(work)
        restored=True
    finally:
        if not restored:
            if work.exists() and backup.exists():
                failed=OUT/('failed-diagnostic-slot-'+uuid.uuid4().hex[:8])
                work.rename(failed)
            if backup.exists(): backup.rename(work)
        require(sha(receipt)==receipt_before,'production receipt changed during diagnostic build')
        require(n.validate_cache(work,receipt,r.ANCHOR_KEY),'production cache restoration validation failed')
        require(sha(work/n.DLL)==DLL_SHA,'approved DLL not restored')
        restored=True
# Build receipt with full observed gates and hashes.
report={'schema':'rf22b-native-modular-build-v1','task':'RF22B_NATIVE_MODULAR','run_id':'20261216T224550Z','authorization':HEAD,'head':head,'branch':'exp/v3-reservoir-parcels','runtime':'0052631a5733fff591c834237df249f750acc4e9','approved_dll_sha256':DLL_SHA,'diagnostic_dll_sha256':diag_sha,'engine_sha256':n.ENGINE,'cache_anchor':r.ANCHOR_KEY,'cache_receipt_before_sha256':receipt_before,'cache_receipt_after_sha256':sha(receipt),'cache_valid_after':True,'stable_toolchain_fingerprint':stable_key,'source_map_sha256':n.digest(source),'source_file_count':len(source),'passivity_contract':{'status':'PASS','preserved_native_reads_and_proof_calls':call_counts,'forced_hydraulic_controls_in_harness':False,'runtime_source_modified':False},'dry_run':graph,'build':metrics,'dll_identity':'DIAGNOSTIC_INSTRUMENTED','diagnostic_clone_local_path':str(quarantine),'instrumentation_patch_sha256':sha(patch_path),'harness_sha256':sha(DIAG/'test/rf22b_native_modular.gd'),'status':'DIAGNOSTIC_BUILD_PASS'}
n.write_json(DIAG/'build-receipt.json',report)
print('PREBUILD_AND_DIAGNOSTIC_BUILD_PASS',json.dumps({k:report[k] for k in ['status','stable_toolchain_fingerprint','dry_run','build','approved_dll_sha256','diagnostic_dll_sha256','cache_valid_after','cache_receipt_before_sha256','cache_receipt_after_sha256','diagnostic_clone_local_path']},sort_keys=True),flush=True)


