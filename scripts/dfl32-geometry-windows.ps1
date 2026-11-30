param(
    [ValidateSet('all','short','curve','drop','north','south','barrier','widen','open_sky','open_sky_off','drain')]
    [string]$Case='all',
    [string]$OutputRoot='reports/generated/dfl32'
)
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-StrictMode -Version Latest
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$project=Join-Path $root 'godot'
$engine=Join-Path $root '.tools/godot.exe'
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
if(!(Test-Path -LiteralPath $engine) -or !(Test-Path -LiteralPath $dll)) {
    throw 'DFL3.2 requires freshly built native DLL and pinned Godot'
}
if((Get-Process -Id $PID).SessionId -eq 0) {throw 'Interactive GPU session required'}
if(@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count) {
    throw 'Concurrent Godot process'
}
Add-Type -AssemblyName System.Windows.Forms
$bounds=[System.Windows.Forms.Screen]::PrimaryScreen.Bounds
if($bounds.Width -lt 1920 -or $bounds.Height -lt 1080) {
    throw 'DFL3.2 requires 1920x1080 GPU desktop'
}
if(![IO.Path]::IsPathRooted($OutputRoot)) {$OutputRoot=Join-Path $root $OutputRoot}
$OutputRoot=[IO.Path]::GetFullPath($OutputRoot)
$report=Join-Path $OutputRoot ("candidate-"+[DateTimeOffset]::UtcNow.ToString('yyyyMMdd-HHmmss-fff'))
New-Item -ItemType Directory -Force $report | Out-Null
$cache=Join-Path $project '.godot'
New-Item -ItemType Directory -Force $cache | Out-Null
[IO.File]::WriteAllText((Join-Path $cache 'extension_list.cfg'),
    "res://sandbox_native.gdextension"+[Environment]::NewLine,
    (New-Object Text.UTF8Encoding($false)))
$cases=@('short','curve','drop','north','south','barrier','widen','open_sky','open_sky_off','drain')
if($Case -ne 'all') {$cases=@($Case)}
foreach($scenario in $cases) {
    $dir=Join-Path $report $scenario
    New-Item -ItemType Directory -Force (Join-Path $dir 'worlds') | Out-Null
    $env:V3_WORLD_ROOT=Join-Path $dir 'worlds'
    $env:V3_MOD_ROOT=Join-Path $root 'examples/v3/mods'
    $env:V3_WORLD_ID="dfl32_$scenario"
    $env:V3_WORLD_SEED='20261119'
    $env:V3_GEOLOGY_PROFILE='earth:temperate'
    $env:V3_CAVE_PROFILE='karst:natural'
    $env:V3_CAVE_SPAWN='90,22,20'
    $env:DFL32_CASE=$scenario
    $env:DFL32_JSON=Join-Path $dir 'metadata.json'
    $env:DFL32_SCREENSHOT_ROOT=$dir
    $stdout=Join-Path $dir 'stdout.txt'
    $stderr=Join-Path $dir 'stderr.txt'
    Write-Host "DFL32_CASE_START $scenario"
    $args=@('--path',('"'+$project+'"'),'--rendering-method','gl_compatibility',
            '--script','res://tests/dfl32_geometry_harness.gd')
    $p=Start-Process -FilePath $engine -ArgumentList $args -PassThru -RedirectStandardOutput $stdout -RedirectStandardError $stderr
    $null=$p.Handle
    if(!$p.WaitForExit(90000)) {
        $p.Kill();$p.WaitForExit()
        throw "DFL32_CASE_TIMEOUT $scenario dir=$dir"
    }
    $p.WaitForExit()
    Get-Content -LiteralPath $stdout | Select-Object -Last 10
    Get-Content -LiteralPath $stderr | Select-Object -Last 10
    if($null -eq $p.ExitCode -or $p.ExitCode -ne 0 -or
       !(Select-String -LiteralPath $stdout -SimpleMatch 'DFL32_SCENARIO_PASS') -or
       (Select-String -LiteralPath @($stdout,$stderr) -Pattern 'SCRIPT ERROR:|SHADER ERROR:|Parser Error:')) {
        throw "DFL32_CASE_FAIL $scenario code=$($p.ExitCode) dir=$dir"
    }
    $meta=Get-Content -LiteralPath $env:DFL32_JSON -Raw | ConvertFrom-Json
    if($meta.status -ne 'PASS' -or @($meta.screenshots).Count -lt 2) {
        throw "DFL32_CASE_EVIDENCE_FAIL $scenario dir=$dir"
    }
}
$environment=[ordered]@{
    commit=(& git -C $root rev-parse HEAD).Trim()
    native_sha256=(Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash
    engine_sha256=(Get-FileHash -LiteralPath $engine -Algorithm SHA256).Hash
    gpu=@(Get-CimInstance Win32_VideoController | ForEach-Object {"$($_.Name)/$($_.DriverVersion)"})
    resolution='1920x1080'
    renderer='GL Compatibility'
    brush_radius_m=1.5
    cases=$cases
    warmup_s=12
    measured_s=34
    method='Real player EditController._do_edit with scenario-authored terrain strokes independent of solver path'
    persistence='volatile until DFL5'
}
$environment|ConvertTo-Json -Depth 5|Set-Content -LiteralPath (Join-Path $report 'environment.json') -Encoding UTF8
if($Case -eq 'all') {
    & python.exe (Join-Path $root 'scripts/dfl32_reduce.py') --root $report
    if($LASTEXITCODE -ne 0) {
        throw "DFL32_GPU_PERFORMANCE_GATE_FAIL report=$report"
    }
}
Write-Host "DFL32_GEOMETRY_PASS report=$report"
