import io,os,sys,zipfile,shutil,hashlib,json
from pathlib import Path
ROOT=Path.cwd().resolve();OUT=ROOT/'reports/generated/RF22B_NATIVE_PREDICATE_DIAGNOSTIC/20261216T214000Z-rf22b-predicates';EVID=ROOT/'docs/diagnostics/evidence/RF22B_NATIVE_PREDICATE_DIAGNOSTIC/20261216T214000Z-rf22b-predicates';sys.path.insert(0,str(ROOT/'scripts/ci-opt1'));import native as n
head='3bd268fe4f99acf99e946985d98dc522f55b2516'; approved='804ae253da9efb7084b3df49502d7394e046069969385bb79a460a4b3001cfaa'; diagnostic='831fa5a14ec65c1820b8a9483da30cd09b23d1c7a663af354d26d7ec8e1ef7fa'; script=EVID/'test/rf22b_native_predicate_diagnostic.gd'; engine=OUT/'diagnostic-slot/.tools/godot.exe'; diag=OUT/'sandbox_native.diagnostic.dll';store=Path(os.environ['LOCALAPPDATA'])/'SandboxV3CI/native-v1'; work=store/'production-e71fb312e9f32011275dfb5c';base_dll=work/n.DLL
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


