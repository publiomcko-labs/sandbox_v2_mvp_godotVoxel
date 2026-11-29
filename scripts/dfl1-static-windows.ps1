param(
    [ValidateSet('all','cold','survey','visual')][string]$Mode='all',
    [string]$OutputRoot='reports/generated/dfl1'
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$project=Join-Path $root 'godot'
$godot=Join-Path $root '.tools/godot.exe'
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
if (!(Test-Path -LiteralPath $godot) -or !(Test-Path -LiteralPath $dll)) { throw 'Pinned Godot/DLL missing' }
if ((Get-Process -Id $PID).SessionId -eq 0) { throw 'DFL1 requires interactive desktop, not Session 0' }
if (@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count -gt 0) { throw 'Concurrent Godot process' }
Add-Type -AssemblyName System.Windows.Forms
$screen=[System.Windows.Forms.Screen]::PrimaryScreen.Bounds
if ($screen.Width -lt 1920 -or $screen.Height -lt 1080) { throw 'DFL1 reference requires 1080p desktop' }
if (![IO.Path]::IsPathRooted($OutputRoot)) { $OutputRoot=Join-Path $root $OutputRoot }
$OutputRoot=[IO.Path]::GetFullPath($OutputRoot)
$stamp=[DateTimeOffset]::UtcNow.ToString('yyyyMMdd-HHmmss-fff')
$report=Join-Path $OutputRoot "candidate-$stamp"
New-Item -ItemType Directory -Force $report | Out-Null
$cache=Join-Path $project '.godot'
New-Item -ItemType Directory -Force $cache | Out-Null
[IO.File]::WriteAllText((Join-Path $cache 'extension_list.cfg'),"res://sandbox_native.gdextension"+[Environment]::NewLine,(New-Object Text.UTF8Encoding($false)))
$cases=@()
if ($Mode -in @('all','cold')) {
    foreach ($i in 1..3) {
        $cases+=@{name="cold_lake_$i";mode='cold';visible='1';spawn='lake'}
        $cases+=@{name="cold_ocean_$i";mode='cold';visible='1';spawn='ocean'}
    }
}
if ($Mode -in @('all','survey')) {
    $cases+=@{name='survey_off';mode='survey';visible='0';spawn='lake'}
    $cases+=@{name='survey_on';mode='survey';visible='1';spawn='lake'}
}
if ($Mode -in @('all','visual')) {
    $cases+=@{name='visual';mode='visual';visible='1';spawn='lake'}
}
foreach ($case in $cases) {
    $dir=Join-Path $report $case.name
    $worlds=Join-Path $dir 'worlds'
    New-Item -ItemType Directory -Force $worlds | Out-Null
    $env:V3_WORLD_ROOT=$worlds
    $env:V3_MOD_ROOT=Join-Path $root 'examples/v3/mods'
    $env:V3_WORLD_ID=$case.name
    $env:V3_WORLD_SEED='20261119'
    $env:V3_GEOLOGY_PROFILE='earth:temperate'
    $env:V3_CAVE_PROFILE='karst:natural'
    $env:DFL1_MODE=$case.mode
    $env:DFL1_VISIBLE=$case.visible
    $env:DFL1_SPAWN_CASE=$case.spawn
    $env:DFL1_JSON=Join-Path $dir 'metadata.json'
    $env:DFL1_CSV=Join-Path $dir 'frames.csv'
    $env:DFL1_SCREENSHOT_ROOT=$dir
    $stdout=Join-Path $dir 'stdout.txt'
    $stderr=Join-Path $dir 'stderr.txt'
    $args=@('--path',('"' + $project + '"'),'--rendering-method','gl_compatibility','--script','res://tests/dfl1_static_harness.gd')
    Write-Host "DFL1_START case=$($case.name) seed=$env:V3_WORLD_SEED"
    $p=Start-Process -FilePath $godot -ArgumentList $args -PassThru -RedirectStandardOutput $stdout -RedirectStandardError $stderr
    $null=$p.Handle
    if (!$p.WaitForExit(120000)) {
        $p.Kill();$p.WaitForExit()
        throw "DFL1 case $($case.name) timed out; report=$report"
    }
    $p.WaitForExit()
    Write-Host "DFL1_EXIT case=$($case.name) code=$($p.ExitCode)"
    Get-Content -LiteralPath $stdout | Select-Object -Last 18
    Get-Content -LiteralPath $stderr | Select-Object -Last 12
    if ($null -eq $p.ExitCode -or $p.ExitCode -ne 0 -or
        !(Select-String -LiteralPath $stdout -SimpleMatch 'DFL1_FIXTURE_PASS') -or
        !(Select-String -LiteralPath $stdout -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS') -or
        (Select-String -LiteralPath @($stdout,$stderr) -Pattern 'SCRIPT ERROR:|SHADER ERROR:|Parser Error:')) {
        throw "DFL1 failed case=$($case.name) exit=$($p.ExitCode); report=$report"
    }
    if ($case.mode -eq 'visual') {
        foreach ($png in @('dfl1_lake.png','dfl1_ocean.png')) {
            if (!(Test-Path -LiteralPath (Join-Path $dir $png))) { throw "Missing visual $png" }
        }
    }
}
$environment=[ordered]@{
    commit=(& git -C $root rev-parse HEAD).Trim()
    godot_sha256=(Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash
    native_sha256=(Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash
    machine=$env:COMPUTERNAME
    cpu=@(Get-CimInstance Win32_Processor | ForEach-Object Name)
    gpu=@(Get-CimInstance Win32_VideoController | ForEach-Object { "$($_.Name)/$($_.DriverVersion)" })
    resolution='1920x1080'
    render='Godot GL Compatibility'
    warmup_s=12
    measured_s=34
    seed=20261119
    water='hydro:water'
    notes='Frame start intervals only. No video during benchmark.'
}
$environment | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $report 'environment.json') -Encoding UTF8
if ($Mode -eq 'all') {
    & python.exe (Join-Path $root 'scripts/dfl1_static_reduce.py') --root $report
    if ($LASTEXITCODE -ne 0) { throw "DFL1 paired benchmark gate failed; report=$report" }
}
Write-Host "DFL1_STAGE_GATE_PASS report=$report"
