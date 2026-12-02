param(
  [ValidateSet(1,10)][int]$Scale=1,
  [ValidateSet('human36','regression')][string]$Scenario='human36'
)
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-StrictMode -Version Latest
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$engine=Join-Path $root '.tools/godot.exe'
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
$fixture=Join-Path $root 'docs/fixtures/rpl3_human_20261202_rev36_edits.json'
$pin=Get-Content (Join-Path $root 'docs/V3_4_DFL_RPL3_R14_EVALUATION_PIN.json') -Raw | ConvertFrom-Json
if($pin.status -ne 'NATIVE_PASS_GPU_PENDING' -or $pin.native_commit -notmatch '^[0-9a-f]{40}$'){
    throw 'R14 source and native hash must be pinned before real GPU'
}
if(!(Test-Path $engine) -or !(Test-Path $dll) -or !(Test-Path $fixture)){
    throw 'Pinned R14 runtime or original human fixture is missing'
}
if((Get-Process -Id $PID).SessionId -eq 0){throw 'R14 requires interactive real GPU'}
if(@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count){
    throw 'Concurrent Godot process cannot share the evidence world'
}
$got=(Get-FileHash $dll -Algorithm SHA256).Hash
if($got -ne [string]$pin.native_sha256){throw 'R14 DLL hash mismatch'}
$eng=(Get-FileHash $engine -Algorithm SHA256).Hash
if($eng -ne [string]$pin.godot_sha256){throw 'R14 editor hash mismatch'}
$run=Join-Path $root ('reports/generated/rpl3-r14/'+$Scenario+'-'+$Scale+'x-'+[DateTimeOffset]::UtcNow.ToString('yyyyMMdd-HHmmss-fff'))
New-Item -ItemType Directory -Force (Join-Path $run 'worlds')|Out-Null
New-Item -ItemType Directory -Force (Join-Path $root 'godot/.godot')|Out-Null
[IO.File]::WriteAllText((Join-Path $root 'godot/.godot/extension_list.cfg'),"res://sandbox_native.gdextension"+[Environment]::NewLine,(New-Object Text.UTF8Encoding($false)))
$env:V3_WORLD_ROOT=Join-Path $run 'worlds'
$env:V3_MOD_ROOT=Join-Path $root 'examples/v3/mods'
$env:V3_WORLD_ID="rpl3_r14_$($Scenario)_$($Scale)x"
$env:RPL3_STRESS_SCALE="$Scale"
$env:V3_WORLD_SEED='20261119'
$env:V3_GEOLOGY_PROFILE='earth:temperate'
$env:V3_CAVE_PROFILE='karst:natural'
$env:V3_CAVE_SPAWN='90,22,20'
$env:RPL3_R14_FIXTURE=$fixture
$env:RPL2_DIAGNOSTIC_ROOT=$run
$env:RPL2_GPU_JSON=Join-Path $run 'metadata.json'
$env:RPL2_RUNTIME_SHA=[string]$pin.native_commit
$env:RPL2_NATIVE_SHA256=$got
$env:RPL2_GODOT_SHA256=$eng
$gd=if($Scenario -eq 'human36'){'res://tests/rpl3_r14_human_replay.gd'}else{'res://tests/rpl3_gpu_stress.gd'}
$out=Join-Path $run 'stdout.txt'
$err=Join-Path $run 'stderr.txt'
$p=Start-Process -FilePath $engine -ArgumentList @('--path',('"' + (Join-Path $root 'godot') + '"'),'--rendering-method','gl_compatibility','--script',$gd) -PassThru -RedirectStandardOutput $out -RedirectStandardError $err
$null=$p.Handle
$end=(Get-Date).AddMinutes($(if($Scenario -eq 'human36'){12}else{7}))
$done=$false
while((Get-Date) -lt $end){
  if($p.WaitForExit(2000)){$done=$true;break}
  if((Test-Path $err) -and (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR:|Parser Error:' -Quiet)){
    $p.Kill();$p.WaitForExit();throw "R14_GDSCRIPT_ERROR dir=$run"
  }
}
if(!$done){$p.Kill();$p.WaitForExit();throw "R14_GPU_TIMEOUT dir=$run"}
$p.WaitForExit()
Get-Content $out | Select-Object -Last 18
Get-Content $err | Select-Object -Last 18
if(!(Test-Path $env:RPL2_GPU_JSON)){throw "R14_GPU_METADATA_MISSING dir=$run"}
$m=Get-Content $env:RPL2_GPU_JSON -Raw | ConvertFrom-Json
if($p.ExitCode -ne 0 -or $m.status -ne 'PASS' -or !$m.final.ledger_exact -or !$m.F9){
  throw "R14_GPU_FAIL scenario=$Scenario scale=$Scale reason=$($m.reason) dir=$run"
}
if($Scenario -eq 'human36'){
  if([int]$m.replayed_edit_count -ne 36 -or [double]$m.r14_observed_seconds -lt 233 -or [int]$m.r14_certified_owners -lt 1){
    throw "R14_HUMAN_REPLAY_EVIDENCE_INCOMPLETE dir=$run"
  }
}else{
  if(!$m.emission_seen -or !$m.basin_seen -or !$m.spill_seen -or !$m.chain_seen -or !$m.rpl3_stability){
    throw "R14_R13_REGRESSION_FAILED dir=$run"
  }
}
# The metadata snapshot contains only the FIRST 16 parcels, NOT all
# mobile owners. Read the complete F9 snapshot: the measured blocked mass
# must never be computed from this diagnostic sample.
$f9=Get-ChildItem -LiteralPath $run -Filter 'rpl2-*.json' -File |
  Sort-Object LastWriteTime -Descending | Select-Object -First 1
if($null -eq $f9){throw 'R14 full F9 owner snapshot missing'}
$f9report=Get-Content -LiteralPath $f9.FullName -Raw | ConvertFrom-Json
if($null -eq $f9report.owners -or
   $f9report.owners.PSObject.Properties.Name -notcontains 'parcels'){
  throw 'R14 full F9 parcel ledger missing'
}
[long]$mobileLitres=0
[long]$blocked100=0
[int]$blocked100Owners=0
foreach($parcel in @($f9report.owners.parcels)){
  $litres=[long]$parcel.litres
  $mobileLitres+=$litres
  $blockedTicks=[int]$parcel.blocked_contact_ticks
  if($blockedTicks -ge 100){
    $blocked100+=$litres
    $blocked100Owners++
  }
}
if($mobileLitres -ne [long]$m.final.parcel_litres){
  throw "R14 full F9/mobile ledger mismatch report=$mobileLitres metadata=$($m.final.parcel_litres)"
}
[long]$crossOwnerLitres=0
if($f9report.owners.PSObject.Properties.Name -contains 'secondary_distinct_owner_received_litres'){
  $crossOwnerLitres=[long]$f9report.owners.secondary_distinct_owner_received_litres
}
Write-Host "R14_HYDRAULIC_BACKLOG scenario=$Scenario scale=$Scale mobile_litres=$mobileLitres blocked100_litres=$blocked100 blocked100_owners=$blocked100Owners cross_owner_litres=$crossOwnerLitres"
if($Scenario -eq 'human36'){
  Write-Host "R14_HUMAN_FLOW_EVIDENCE scale=$Scale 36_edits=$($m.replayed_edit_count) observation_s=$($m.r14_observed_seconds) early_blocked20_litres=$($m.r14_stalled_mobile_litres_early) final_blocked20_litres=$($m.r14_stalled_mobile_litres_final) early_fps=$($m.r14_fps_early) late_min_fps=$($m.r14_fps_late_min) self_return_ratio=$($m.r14_final_self_return_ratio) physical_owners=$($m.r14_certified_owners)"
}
Write-Host "RPL3_R14_GPU_PASS scenario=$Scenario scale=$Scale revision=$($m.final.revision) native=$got dir=$run"
