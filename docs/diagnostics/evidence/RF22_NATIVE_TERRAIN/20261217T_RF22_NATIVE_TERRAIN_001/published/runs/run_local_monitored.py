from __future__ import annotations
import argparse, ctypes, hashlib, json, os, subprocess, sys, time
from ctypes import wintypes as w
from datetime import datetime, timezone
from pathlib import Path

ROOT=Path(__file__).resolve().parents[6]
RUN=Path(__file__).resolve().parent.parent
sys.path.insert(0,str(ROOT/'scripts/ci-opt2'))
import rf2_bench as snapper
import rf2_bench_monitor as policy
ENGINE=Path(os.environ['LOCALAPPDATA'])/'SandboxV3CI/native-v1/production-e71fb312e9f32011275dfb5c/.tools/godot.exe'

def sha(path):
 h=hashlib.sha256()
 with open(path,'rb') as f:
  for b in iter(lambda:f.read(1048576),b''):h.update(b)
 return h.hexdigest()

def module_paths(pid):
 k=ctypes.WinDLL('kernel32',use_last_error=True);ps=ctypes.WinDLL('psapi',use_last_error=True)
 k.OpenProcess.argtypes=[w.DWORD,w.BOOL,w.DWORD];k.OpenProcess.restype=w.HANDLE;k.CloseHandle.argtypes=[w.HANDLE]
 ps.EnumProcessModules.argtypes=[w.HANDLE,ctypes.POINTER(w.HMODULE),w.DWORD,ctypes.POINTER(w.DWORD)]
 ps.GetModuleFileNameExW.argtypes=[w.HANDLE,w.HMODULE,w.LPWSTR,w.DWORD]
 h=k.OpenProcess(0x0410,False,pid)
 if not h:return []
 try:
  arr=(w.HMODULE*2048)();needed=w.DWORD()
  if not ps.EnumProcessModules(h,arr,ctypes.sizeof(arr),ctypes.byref(needed)):return []
  out=[]
  for i in range(min(needed.value//ctypes.sizeof(w.HMODULE),len(arr))):
   buf=ctypes.create_unicode_buffer(32768)
   if ps.GetModuleFileNameExW(h,arr[i],buf,len(buf)):out.append(buf.value)
  return out
 finally:k.CloseHandle(h)

def capture(label,phase):
 s=snapper.process_snapshot();s.update(monotonic_s=time.monotonic(),label=label,phase=phase)
 with (RUN/'runs'/'host-samples.jsonl').open('a',encoding='utf-8') as f:f.write(json.dumps(s,separators=(',',':'))+'\n')
 return s

def run(label,version,order,round_no):
 project=RUN/'projects'/version;root=RUN/'worlds'/f'{label}-{version}-{round_no}';out=RUN/'runs'/label
 mods=root/'mods';world=root/'world';root.mkdir(parents=True,exist_ok=True);out.mkdir(parents=True,exist_ok=True)
 report=out/f'{label}-{version}-report.json';stdout=out/f'{label}-{version}-stdout.log';stderr=out/f'{label}-{version}-stderr.log'
 env=os.environ.copy();env.update(V3_MOD_ROOT=str(mods.resolve()),V3_WORLD_ROOT=str(world.resolve()),V3_WORLD_ID='rf22de_95_edit_paired',V3_WORLD_SEED='20261119',V3_GEOLOGY_PROFILE='earth:temperate',V3_CAVE_PROFILE='karst:natural',V3_CAVE_SPAWN='90,22,20',RF22B_MODE='baseline' if version=='R' else 'candidate',RF22B_NATIVE_REPORT=str(report.resolve()))
 for key in ('RF22B_NATIVE_TRACE_PATH','R9_G2A','R9_G2B','R9_G2C','R9_G2D','R9_G2E','R9_G2F'):env.pop(key,None)
 pre=capture(label,'pre-flank');time.sleep(policy.POLICY['flank_s']);samples=[capture(label,'start')]
 args=[str(ENGINE),'--path',str(project),'--rendering-method','gl_compatibility','--script','res://tests/rf22de_integrated_95.gd']
 with open(stdout,'w',encoding='utf-8') as so,open(stderr,'w',encoding='utf-8') as se:
  p=subprocess.Popen(args,cwd=project,env=env,stdout=so,stderr=se,creationflags=0x08000000)
  created=None;module_path=None;module_sha=None
  deadline=time.monotonic()+30
  while time.monotonic()<deadline:
   proc=next((x for x in snapper.process_snapshot()['processes'] if x['pid']==p.pid),None)
   if proc and proc.get('created_100ns') is not None:created=proc['created_100ns']
   for path in module_paths(p.pid):
    if path.lower().endswith('sandbox_native.windows.template_debug.x86_64.dll'):
     module_path=path;module_sha=sha(path);break
   if module_path or p.poll() is not None:break
   time.sleep(.05)
  while p.poll() is None:
   samples.append(capture(label,'sample'));time.sleep(policy.POLICY['sample_interval_s'])
  p.wait();samples.append(capture(label,'end'));cpu=policy.child_cpu(p);time.sleep(policy.POLICY['flank_s']);post=capture(label,'post-flank')
  decision=policy.classify(pre,samples,post,cpu,p.pid,None)
  live={'label':label,'version':version,'order':order,'round':round_no,'pid':p.pid,'created_100ns':created,'created_at_utc':datetime.now(timezone.utc).isoformat(),'exit_code':p.returncode,'report_exists':report.exists(),'module_path':module_path,'module_sha256':module_sha,'module_loaded':module_path is not None,'monitor':decision,'sample_count':len(samples)+2,'timed_from':pre['utc'],'timed_through':post['utc'],'engine_sha256':sha(ENGINE),'project_dll_sha256':sha(project/'bin/sandbox_native.windows.template_debug.x86_64.dll')}
 if report.exists():
  d=json.loads(report.read_text(encoding='utf-8'));live['functional']={'status':d.get('status'),'reason':d.get('reason'),'physical_gates':d.get('physical_gates'),'revision':d.get('final',{}).get('revision'),'ledger_exact':d.get('final',{}).get('ledger_exact'),'ticks':len(d.get('timeline',[])),'edits':len(d.get('edits',[])),'simulated_seconds':d.get('final',{}).get('simulated_seconds'),'geometry_preflight':d.get('geometry_preflight')}
 live['module_sha_matches_project']=module_sha==live['project_dll_sha256']
 (out/f'{label}-{version}-receipt.json').write_text(json.dumps(live,indent=2,sort_keys=True)+'\n',encoding='utf-8')
 print(json.dumps(live,sort_keys=True),flush=True)
 return live

if __name__=='__main__':
 a=argparse.ArgumentParser();a.add_argument('--label',required=True);a.add_argument('--round',type=int,default=0);a.add_argument('--order',default='RV');x=a.parse_args()
 arms=[run(x.label,v,x.order,x.round) for v in x.order]
 (RUN/'runs'/f'{x.label}-pair.json').write_text(json.dumps({'order':x.order,'round':x.round,'arms':arms},indent=2,sort_keys=True)+'\n',encoding='utf-8')
