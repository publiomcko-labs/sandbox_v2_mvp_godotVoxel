param(
 [Parameter(Mandatory=$true)][string]$BaseDir,
 [Parameter(Mandatory=$true)][string]$ToolsDir,
 [int]$Pairs=1
)
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
$base=(Resolve-Path $BaseDir).Path
$tools=(Resolve-Path $ToolsDir).Path
$engine=Join-Path $base '.tools/godot.exe'
$dll=Join-Path $base 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
if(!(Test-Path -LiteralPath $engine) -or !(Test-Path -LiteralPath $dll)){throw 'Native engine/DLL missing'}
if((Get-Process -Id $PID).SessionId -eq 0){throw 'Interactive desktop GPU required'}
if(@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count -gt 0){throw 'Concurrent Godot process'}
$destScript=Join-Path $base 'godot/tests/g21_r9g_native_trace.gd'
$sourceScript=Join-Path $tools 'scripts/g21-r9g-g2d/native_short.gd'
Copy-Item -LiteralPath $sourceScript -Destination $destScript -Force
if((Get-FileHash -LiteralPath $destScript -Algorithm SHA256).Hash -ne (Get-FileHash -LiteralPath $sourceScript -Algorithm SHA256).Hash){throw 'Diagnostic script copy mismatch'}
$cache=Join-Path $base 'godot/.godot'
New-Item -ItemType Directory -Path $cache -Force | Out-Null
[IO.File]::WriteAllText((Join-Path $cache 'extension_list.cfg'),"res://sandbox_native.gdextension"+[Environment]::NewLine,[Text.UTF8Encoding]::new($false))
$e=Join-Path $base 'r9g-g2d-native-evidence'
New-Item -ItemType Directory -Path $e -Force | Out-Null
$env:V3_MOD_ROOT=Join-Path $base 'examples/v3/mods'
$env:V3_WORLD_SEED='20261119'
$env:V3_GEOLOGY_PROFILE='earth:temperate'
$env:V3_CAVE_PROFILE='karst:natural'
$env:V3_CAVE_SPAWN='90,22,20'
$env:RPL3_STRESS_SCALE='10'
$env:G20_HALO_DISABLED='0'
$env:G21_COMPARE_MODE='baseline'
$env:G20_RUNTIME_SHA=$env:GITHUB_SHA
$env:RPL2_RUNTIME_SHA=$env:G20_RUNTIME_SHA
$env:RPL2_NATIVE_SHA256=(Get-FileHash $dll -Algorithm SHA256).Hash
$env:RPL2_GODOT_SHA256=(Get-FileHash $engine -Algorithm SHA256).Hash
$manifest=Get-Content -LiteralPath (Join-Path $base 'native-build-manifest.json') -Raw | ConvertFrom-Json
if($manifest.schema -ne 'rpl2_native_artifact_pin_v1' -or $manifest.source_sha -ne $env:GITHUB_SHA){throw 'Candidate runtime SHA mismatch'}
$expectedDll=$manifest.dll_sha256
$expectedEngine='4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3'
if($manifest.godot_sha256 -ne $expectedEngine){throw 'Godot pin mismatch'}
if($env:RPL2_NATIVE_SHA256 -ne $expectedDll -or $env:RPL2_GODOT_SHA256 -ne $expectedEngine){throw 'Pinned Native identity mismatch'}
Write-Host "R9G_R6_PIN_PASS runtime=$env:RPL2_RUNTIME_SHA dll=$env:RPL2_NATIVE_SHA256 engine=$env:RPL2_GODOT_SHA256"
$proof=[ordered]@{schema='r9g-g2d2-native-triplet-v1';source_sha=$env:RPL2_RUNTIME_SHA;dll_sha256=$env:RPL2_NATIVE_SHA256;engine_sha256=$env:RPL2_GODOT_SHA256;overlay_sha256=(Get-FileHash $destScript -Algorithm SHA256).Hash;runner=$env:RUNNER_NAME;triplets=$Pairs}
$proof | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $e 'identity.json') -Encoding utf8
for($pair=0;$pair -lt $Pairs;$pair++){
  $order=if(($pair % 2) -eq 0){@('OFF','G2A','G2D')}else{@('G2D','G2A','OFF')}
  foreach($mode in $order){
    $name="p$pair-$mode"
    $dir=Join-Path $e $name
    New-Item -ItemType Directory -Path (Join-Path $dir 'worlds') -Force | Out-Null
    $env:R9G_R6_TRACE='OFF'
    $env:R9G_G2A_FAST_SWEEP=if($mode -ne 'OFF'){'1'}else{'0'}
    $env:R9G_G2D_CORRIDOR_CACHE=if($mode -eq 'G2D'){'1'}else{'0'}
    $env:V3_WORLD_ROOT=Join-Path $dir 'worlds'
    $env:V3_WORLD_ID='g21_r9g_r6'
    $env:RPL2_DIAGNOSTIC_ROOT=$dir
    $env:RPL2_GPU_JSON=Join-Path $dir 'metadata.json'
    $stdout=Join-Path $dir 'stdout.txt'
    $stderr=Join-Path $dir 'stderr.txt'
    $args=@('--path',('"'+(Join-Path $base 'godot')+'"'),'--rendering-method','gl_compatibility','--script','res://tests/g21_r9g_native_trace.gd')
    Write-Host "R9G_R6_PAIR_START pair=$pair mode=$mode"
    $watch=[Diagnostics.Stopwatch]::StartNew()
    $p=Start-Process -FilePath $engine -ArgumentList $args -PassThru -RedirectStandardOutput $stdout -RedirectStandardError $stderr
    $null=$p.Handle
    $finished=$false
    try{
      for($wait=0;$wait -lt 150;$wait++){
        if($p.WaitForExit(2000)){$finished=$true;break}
        if((Test-Path $stderr) -and (Select-String -LiteralPath $stderr -Pattern 'SCRIPT ERROR:|Parser Error:' -Quiet)){throw "Godot parser error $name"}
      }
      if(!$finished){throw "Godot process timeout $name"}
    }finally{
      if(!$p.HasExited){$p.Kill();$p.WaitForExit()}
      $watch.Stop()
      if($p.HasExited){$p.WaitForExit()}
      [ordered]@{pair=$pair;mode=$mode;exit_code=$p.ExitCode;elapsed_ms=[math]::Round($watch.Elapsed.TotalMilliseconds,2);runtime=$env:RPL2_RUNTIME_SHA;dll=$env:RPL2_NATIVE_SHA256;engine=$env:RPL2_GODOT_SHA256} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $dir 'process.json') -Encoding utf8
    }
    $summary=(Get-Content -LiteralPath $stdout -Tail 12 -ErrorAction SilentlyContinue) -join ' | '
    Write-Host "R9G_R6_PAIR_END pair=$pair mode=$mode exit=$($p.ExitCode) ms=$([math]::Round($watch.Elapsed.TotalMilliseconds,0)) stdout=$summary"
    if($p.ExitCode -ne 0 -or !(Test-Path (Join-Path $dir 'metadata.json'))){throw "Native physical test failed $name exit=$($p.ExitCode)"}
    $result=Get-Content (Join-Path $dir 'metadata.json') -Raw | ConvertFrom-Json
    if($result.status -ne 'PASS' -or $result.reason -ne 'R9G_R6_REAL_NATIVE_TRACE_PASS' -or !$result.final.ledger_exact){throw "Native gate failure $name reason=$($result.reason)"}
  }
}
& python (Join-Path $tools 'scripts/g21-r9g-g2d/check_gpu.py') $e $Pairs
if($LASTEXITCODE -ne 0){throw 'R9G G2d-2 three-mode physical verifier failed'}
Write-Host 'R9G_G2D_NATIVE_TRIPLET_FOCAL_PASS'
