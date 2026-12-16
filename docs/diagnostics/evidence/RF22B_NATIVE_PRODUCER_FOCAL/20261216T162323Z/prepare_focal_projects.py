import io,os,sys,zipfile,shutil,hashlib,json
from pathlib import Path
ROOT=Path.cwd().resolve();OUT=ROOT/'reports/generated/RF22B_NATIVE_PRODUCER_FOCAL/20261216T162323Z';EVID=ROOT/'docs/diagnostics/evidence/RF22B_NATIVE_PRODUCER_FOCAL/20261216T162323Z';sys.path.insert(0,str(ROOT/'scripts/ci-opt1'));import native as n
head='3c11354e5e80875c4ad338e020355566790d1c34'; approved='804ae253da9efb7084b3df49502d7394e046069969385bb79a460a4b3001cfaa'; diagnostic='b8eb29e720b9e9ed22035d96e79231f15f04e3513ecab87eb17c353b6212b37c'; script=EVID/'test/rf22b_native_producer_focal.gd'; engine=OUT/'diagnostic-slot/.tools/godot.exe'; diag=OUT/'sandbox_native.diagnostic.dll';store=Path(os.environ['LOCALAPPDATA'])/'SandboxV3CI/native-v1'; work=store/'production-e71fb312e9f32011275dfb5c';base_dll=work/n.DLL
assert n.sha(engine)==n.ENGINE
assert n.sha(base_dll)==approved
assert n.sha(diag)==diagnostic
assert Path(ROOT/'examples/v3/mods').is_dir()
raw=n.git(ROOT,'archive','--format=zip',head,'godot')
for mode,dll in [('baseline',base_dll),('diagnostic',diag)]:
    project=OUT/(mode+'-project-v3'); project.mkdir()
    with zipfile.ZipFile(io.BytesIO(raw)) as z:z.extractall(project)
    godot=project/'godot';tests=godot/'tests';tests.mkdir(exist_ok=True)
    shutil.copy2(script,tests/'rf22b_native_producer_focal.gd')
    target=godot/Path(n.DLL).relative_to('godot');target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(dll,target)
    gdot=godot/'.godot';gdot.mkdir(exist_ok=True);(gdot/'extension_list.cfg').write_text('res://sandbox_native.gdextension\n',encoding='ascii')
    assert n.sha(target)==(approved if mode=='baseline' else diagnostic)
    (OUT/(mode+'-v3-install.json')).write_text(json.dumps({'mode':mode,'head':head,'engine_sha256':n.sha(engine),'dll_sha256':n.sha(target),'test_sha256':n.sha(script),'project_path':str(godot)},sort_keys=True,indent=2)+'\n',encoding='utf-8')
print(json.dumps({'project_source_head':head,'engine_sha256':n.sha(engine),'approved_dll_sha256':n.sha(base_dll),'diagnostic_dll_sha256':n.sha(diag),'test_sha256':n.sha(script),'projects_created':['baseline','diagnostic']},sort_keys=True))
