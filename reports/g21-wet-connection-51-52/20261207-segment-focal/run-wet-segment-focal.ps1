param()
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$run = $PSScriptRoot
$engine = Join-Path $root '.tools\godot.exe'
$fixture = Join-Path $root 'docs\fixtures\rpl3_human_20261204_rev37_edits.json'
$projectScript = Join-Path $root 'godot\tests\rpl3_g21_wet_segment_focal.gd'
$projectScriptUid = "$projectScript.uid"
$scriptSource = Join-Path $run 'g21_wet_segment_focal.gd'
$dll = Join-Path $root 'godot\bin\sandbox_native.windows.template_debug.x86_64.dll'
if (!(Test-Path -LiteralPath $engine) -or !(Test-Path -LiteralPath $fixture) -or !(Test-Path -LiteralPath $dll)) {
    throw 'Missing locked Godot, fixture or Native DLL'
}
if (Test-Path -LiteralPath $projectScript) { throw "Refusing to replace existing script: $projectScript" }
if (Test-Path -LiteralPath $projectScriptUid) { throw "Refusing to replace existing script UID: $projectScriptUid" }
if (@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count) { throw 'Concurrent local Godot process' }
$activeCount = [int]((& gh run list --repo publiomcko-labs/sandbox_v2_mvp_godotVoxel --branch exp/v3-reservoir-parcels --status in_progress --json databaseId,status,workflowName,headSha --jq 'length' | Out-String).Trim())
if ($activeCount -gt 0) { throw "Runner Actions job active: count=$activeCount" }
Copy-Item -LiteralPath $scriptSource -Destination $projectScript
$env:V3_WORLD_ROOT = Join-Path $run 'worlds-exact-decimal'
New-Item -ItemType Directory -Force -Path $env:V3_WORLD_ROOT | Out-Null
$env:V3_MOD_ROOT = Join-Path $root 'examples\v3\mods'
$env:V3_WORLD_ID = 'g21_wet_segment_focal_decimal_20261207'
$env:G20_HALO_DISABLED = '0'
$env:G21_COMPARE_MODE = 'candidate'
$env:RPL3_STRESS_SCALE = '10'
$env:V3_WORLD_SEED = '20261119'
$env:V3_GEOLOGY_PROFILE = 'earth:temperate'
$env:V3_CAVE_PROFILE = 'karst:natural'
$env:V3_CAVE_SPAWN = '90,22,20'
$env:G21_WET_SEGMENT_FIXTURE = $fixture
$env:G21_WET_SEGMENT_OUTPUT = Join-Path $run 'segment-trace.json'
$env:RPL2_DIAGNOSTIC_ROOT = $run
$env:G20_RUNTIME_SHA = '2c41c8c2d559d97b8d59ccdd126d97dd389c1d49'
$env:RPL2_RUNTIME_SHA = $env:G20_RUNTIME_SHA
$env:RPL2_NATIVE_SHA256 = (Get-FileHash -Algorithm SHA256 -LiteralPath $dll).Hash
$env:RPL2_GODOT_SHA256 = (Get-FileHash -Algorithm SHA256 -LiteralPath $engine).Hash
$out = Join-Path $run 'stdout.txt'
$err = Join-Path $run 'stderr.txt'
$godotArgs = @('--headless', '--path', ('"' + (Join-Path $root 'godot') + '"'), '--rendering-method', 'gl_compatibility', '--script', 'res://tests/rpl3_g21_wet_segment_focal.gd')
[IO.File]::WriteAllText((Join-Path $run 'command.txt'), (($engine + ' ' + ($godotArgs -join ' ')) + [Environment]::NewLine), (New-Object Text.UTF8Encoding($false)))
try {
    Write-Host 'Starting CPU-only headless terrain reconstruction and one native G21 wet-segment proof.'
    $process = Start-Process -FilePath $engine -ArgumentList $godotArgs -WindowStyle Hidden `
        -RedirectStandardOutput $out -RedirectStandardError $err -PassThru
    $null = $process.Handle
    $deadline = (Get-Date).AddMinutes(15)
    $finished = $false
    while ((Get-Date) -lt $deadline) {
        if ($process.WaitForExit(30000)) { $finished = $true; break }
        Write-Host "Headless focal active; world=$env:V3_WORLD_ID; process=$($process.Id)"
        if ((Test-Path -LiteralPath $err) -and (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR:|Parser Error:' -Quiet)) {
            $process.Kill(); $process.WaitForExit(); throw "Godot script error; inspect $run"
        }
    }
    if (!$finished) { $process.Kill(); $process.WaitForExit(); throw "Headless focal timeout; inspect $run" }
    $process.WaitForExit()
    $exitCode = $process.ExitCode
} finally {
    if (Test-Path -LiteralPath $projectScript) { Remove-Item -LiteralPath $projectScript }
    if (Test-Path -LiteralPath $projectScriptUid) { Remove-Item -LiteralPath $projectScriptUid }
}
if (!(Test-Path -LiteralPath $env:G21_WET_SEGMENT_OUTPUT)) { throw "Trace missing; Godot exit=$exitCode" }
$trace = Get-Content -LiteralPath $env:G21_WET_SEGMENT_OUTPUT -Raw | ConvertFrom-Json
$worldPath = $null
if ($trace.PSObject.Properties.Name -contains 'terrain_settings') { $worldPath = $trace.terrain_settings.world_path }
$summary = [ordered]@{
    runtime_reference = $env:G20_RUNTIME_SHA
    diagnostic_native_sha256 = $env:RPL2_NATIVE_SHA256
    godot_sha256 = $env:RPL2_GODOT_SHA256
    fixture_sha256 = (Get-FileHash -Algorithm SHA256 -LiteralPath $fixture).Hash
    seed = 20261119; edits = 37; revision_expected = 37; replay_horizon_s = 282.75
    mode = 'headless geometry reconstruction; hydraulic scheduler paused before focal'
    command = (Get-Content -LiteralPath (Join-Path $run 'command.txt') -Raw).Trim()
    exit_code = $exitCode
    trace_status = $trace.status
    trace_reason = $trace.reason
    trace_path = $env:G21_WET_SEGMENT_OUTPUT
    world_path = $worldPath
}
[IO.File]::WriteAllText((Join-Path $run 'execution-summary.json'), ($summary | ConvertTo-Json -Depth 8), (New-Object Text.UTF8Encoding($false)))
Get-Content -LiteralPath $out | Select-Object -Last 20
Get-Content -LiteralPath $err | Select-Object -Last 20
$summary | ConvertTo-Json -Depth 8
if ($exitCode -ne 0) { throw "Headless focal exited $exitCode; inspect $run" }
