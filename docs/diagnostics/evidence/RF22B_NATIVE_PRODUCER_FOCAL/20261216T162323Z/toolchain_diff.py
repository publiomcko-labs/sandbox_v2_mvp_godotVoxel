import os,sys,json,subprocess
from pathlib import Path
ROOT=Path.cwd().resolve();OUT=ROOT/'reports/generated/RF22B_NATIVE_PRODUCER_FOCAL/20261216T162323Z';sys.path.insert(0,str(ROOT/'scripts/ci-opt1'));import native as n;import native_r1 as r
old=json.loads((ROOT/'docs/diagnostics/evidence/RF22B_NATIVE_R1_LOCAL/20261216T143426Z-eol-recovery/candidate.json').read_bytes())['build_base']
vs=Path(r'C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat');bat=OUT/'load-vsdevcmd-diff.cmd';bat.write_text('@echo off\r\ncall "'+str(vs)+'" -arch=x64 -host_arch=x64 >nul\r\nif errorlevel 1 exit /b 1\r\nset\r\n',encoding='ascii');raw=subprocess.check_output(['cmd.exe','/d','/c',str(bat)])
for line in raw.decode('mbcs',errors='replace').splitlines():
 k,sep,v=line.partition('=')
 if sep:os.environ[k]=v
venv=Path(os.environ['LOCALAPPDATA'])/'SandboxV3CI/venv-py312-scons410/Scripts';os.environ['PATH']=str(venv)+os.pathsep+os.environ['PATH']
oldcfg={k:v for k,v in os.environ.items() if k.startswith('GIT_CONFIG_')}
for k in oldcfg:os.environ.pop(k,None)
os.environ.update(GIT_CONFIG_COUNT='2',GIT_CONFIG_KEY_0='core.autocrlf',GIT_CONFIG_VALUE_0='true',GIT_CONFIG_KEY_1='core.eol',GIT_CONFIG_VALUE_1='crlf')
try:source=n.file_map(n.source_files(ROOT,'3c11354e5e80875c4ad338e020355566790d1c34'))
finally:
 for k in list(os.environ):
  if k.startswith('GIT_CONFIG_'):os.environ.pop(k,None)
 os.environ.update(oldcfg)
actual={};oi=n.inventory
def cap(p,*a,**kw):
 v=oi(p,*a,**kw)
 if str(Path(p)).lower()==r.FRAMEWORK.lower():actual.update(v)
 return v
n.inventory=cap
try:tc=n.toolchain()
finally:n.inventory=oi
base={'toolchain':tc,'build_driver':n.sha(Path(n.__file__)),'build_scripts':{k:v for k,v in source.items() if not k.startswith('native/src/')}}
cur=r.stable_base(base,actual)
def diff(a,b,p=''):
 out={}
 if isinstance(a,dict) and isinstance(b,dict):
  for k in sorted(set(a)|set(b)):
   if a.get(k)!=b.get(k):out.update(diff(a.get(k),b.get(k),p+'/'+k))
 elif a!=b:out[p]={'expected':a,'current':b}
 return out
D=diff(old,cur);(OUT/'toolchain-fingerprint-diff.json').write_text(json.dumps({'expected_stable':'f6128ec0f0dfe331a9264b05b99ea5b6384e04e8ba5a84e5fd09da61a539aac7','current_stable':n.digest(cur),'difference_count':len(D),'differences':D},sort_keys=True,indent=2)+'\n')
print(json.dumps({'current_stable':n.digest(cur),'difference_count':len(D),'differences':D},sort_keys=True))
