$ErrorActionPreference='Stop'
$root=(Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$vswhere='C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
$vsroot=(& $vswhere -latest -products '*' -property installationPath).Trim()
$devcmd=Join-Path $vsroot 'Common7\Tools\VsDevCmd.bat'
$lines=& cmd.exe /d /s /c ('"'+$devcmd+'" -no_logo -arch=x64 -host_arch=x64 && set')
if($LASTEXITCODE -ne 0){throw "VsDevCmd failed: $LASTEXITCODE"}
foreach($line in $lines){if($line -match '^([^=]+)=(.*)$'){[Environment]::SetEnvironmentVariable($matches[1],$matches[2],'Process')}}
$exe=Join-Path $PSScriptRoot 'test_g21_owner99_schema_smoke.exe'
$jsonl=Join-Path $PSScriptRoot 'schema-smoke.jsonl'
Remove-Item -LiteralPath $jsonl -ErrorAction SilentlyContinue
cl /nologo /bigobj /O2 /std:c++20 /EHsc /W4 /WX /I (Join-Path $root 'native/src') `
    (Join-Path $PSScriptRoot 'test_g21_owner99_schema_smoke.cpp') /Fe:$exe
if($LASTEXITCODE -ne 0){throw "schema smoke compile failed: $LASTEXITCODE"}
$env:RPL2_OWNER99_FLOW_CAPTURE=$jsonl
$env:RPL2_OWNER99_FLOW_SCHEMA_SMOKE='1'
& $exe
if($LASTEXITCODE -ne 0){throw "schema smoke focal failed: $LASTEXITCODE"}
python -c "import json,pathlib,collections; p=pathlib.Path(r'$jsonl'); rows=[json.loads(x) for x in p.read_text(encoding='utf-8').splitlines() if x.strip()]; states={r.get('state') for r in rows if r.get('event')=='owner99_joint_cover_return'}; required={'RANGE','MISSING_BAND','PENDING','COVERED','MISSING_CELL','SOLID_CONNECTOR','UNKNOWN'}; assert required<=states,(required-states,states); assert all(r.get('event') for r in rows); print('OWNER99_JSONL_SCHEMA_PASS events='+str(len(rows))+' states='+','.join(sorted(states))+' types='+str(dict(collections.Counter(r['event'] for r in rows))))"
if($LASTEXITCODE -ne 0){throw "schema smoke JSONL validation failed: $LASTEXITCODE"}
