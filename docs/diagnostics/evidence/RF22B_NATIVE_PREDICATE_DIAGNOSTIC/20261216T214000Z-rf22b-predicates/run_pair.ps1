param()
$ErrorActionPreference='Stop'
$run='C:\Users\PUBLI\SandboxV3-ci-local\reports\generated\RF22B_NATIVE_PREDICATE_DIAGNOSTIC\20261216T214000Z-rf22b-predicates'
$evidence='C:\Users\PUBLI\SandboxV3-ci-local\docs\diagnostics\evidence\RF22B_NATIVE_PREDICATE_DIAGNOSTIC\20261216T214000Z-rf22b-predicates'
$engine=Join-Path $run 'diagnostic-slot\.tools\godot.exe'
$mods='C:\Users\PUBLI\SandboxV3-ci-local\examples\v3\mods'
$script='res://tests/rf22b_native_producer_focal.gd'
$flags=@('RF_C123_TRACE_PATH','RPL3_STRESS_SCALE','R9G_G2A_FAST_SWEEP','R9G_G2D_CORRIDOR_CACHE','R9G_G2C_LAZY_MERGE_BRIDGE','R9G_G2C_MERGE_PROFILE','R9G_G2B_SMALL_PARCELS','R9G_G2B_PROFILE','R9G_G2E_PREFETCH','R9G_G2E_EARLY_PUBLICATION','R9G_G2E_PROFILE','R9G_G2E_FAIR_LOAN','R9G_G2F_INTAKE','R9G_G2F_PROFILE')
foreach($mode in @('baseline','diagnostic')) {
  $project=Join-Path $run ($mode+'-project-v3\godot')
  $world=Join-Path $run ($mode+'-worlds-v3')
  New-Item -ItemType Directory -Force -Path $world | Out-Null
  $report=Join-Path $evidence ($mode+'.json')
  $stdout=Join-Path $evidence ($mode+'-stdout.txt')
  $stderr=Join-Path $evidence ($mode+'-stderr.txt')
  foreach($name in $flags) { Remove-Item -LiteralPath ("Env:"+$name) -ErrorAction SilentlyContinue }
  $env:V3_MOD_ROOT=$mods
  $env:V3_WORLD_ROOT=$world
  $env:V3_WORLD_ID='rf22b_producer_reachability'
  $env:V3_WORLD_SEED='20261119'
  $env:V3_GEOLOGY_PROFILE='earth:temperate'
  $env:V3_CAVE_PROFILE='karst:natural'
  $env:V3_CAVE_SPAWN='90,22,20'
  $env:RF22B_MODE=$mode
  $env:RF22B_NATIVE_REPORT=$report
  if($mode -eq 'diagnostic') { $env:RF22B_NATIVE_TRACE_PATH=(Join-Path $evidence 'diagnostic-trace.jsonl') }
  else { Remove-Item Env:RF22B_NATIVE_TRACE_PATH -ErrorAction SilentlyContinue }
  $argList=@('--path',('"'+$project+'"'),'--rendering-method','gl_compatibility','--script',$script)
  $proc=Start-Process -FilePath $engine -ArgumentList $argList -WorkingDirectory $project -WindowStyle Hidden -PassThru -RedirectStandardOutput $stdout -RedirectStandardError $stderr
  $done=$proc.WaitForExit(1200000)
  if(-not $done) { Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue; throw "$mode Godot focal timed out after 20 minutes" }
  $proc.Refresh()
  $row=[ordered]@{mode=$mode;pid=$proc.Id;exit_code=$proc.ExitCode;report=$report;stdout=$stdout;stderr=$stderr;renderer='gl_compatibility';seed=20261119;world_id='rf22b_producer_reachability';dll_sha256=(Get-FileHash (Join-Path $project 'bin\sandbox_native.windows.template_debug.x86_64.dll') -Algorithm SHA256).Hash.ToLowerInvariant()}
  $row | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $evidence ($mode+'-execution.json')) -Encoding utf8
  if(Test-Path $report) { Get-Content -LiteralPath $report -Raw | ConvertFrom-Json | Select-Object mode,status,reason,@{n='edits';e={$_.edits.Count}},@{n='timeline';e={$_.timeline.Count}},physical_gates | ConvertTo-Json -Depth 5 | Write-Output }
  else { Write-Output ((ConvertTo-Json $row -Compress)) }
}


