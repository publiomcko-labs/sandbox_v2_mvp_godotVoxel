param(
    [ValidateSet('all','gate','survey')][string]$Mode='all',
    [string]$OutputRoot='reports/generated/dfl3'
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$project=Join-Path $root 'godot'
$editor=Join-Path $root '.tools/godot.exe'
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
if (!(Test-Path -LiteralPath $editor) -or !(Test-Path -LiteralPath $dll)) { throw 'DFL3 pinned Godot/native DLL missing' }
if ((Get-Process -Id $PID).SessionId -eq 0) { throw 'DFL3 requires interactive GPU desktop' }
if (@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count) { throw 'Concurrent Godot process' }
Add-Type -AssemblyName System.Windows.Forms
$bounds=[System.Windows.Forms.Screen]::PrimaryScreen.Bounds
if ($bounds.Width -lt 1920 -or $bounds.Height -lt 1080) { throw 'DFL3 benchmark requires 1920x1080' }
if (![IO.Path]::IsPathRooted($OutputRoot)) { $OutputRoot=Join-Path $root $OutputRoot }
$OutputRoot=[IO.Path]::GetFullPath($OutputRoot)
$stamp=[DateTimeOffset]::UtcNow.ToString('yyyyMMdd-HHmmss-fff')
$report=Join-Path $OutputRoot "candidate-$stamp"
New-Item -ItemType Directory -Force $report | Out-Null
$cache=Join-Path $project '.godot'
New-Item -ItemType Directory -Force $cache | Out-Null
[IO.File]::WriteAllText((Join-Path $cache 'extension_list.cfg'),
    "res://sandbox_native.gdextension"+[Environment]::NewLine,(New-Object Text.UTF8Encoding($false)))
$cases=@()
if($Mode -in @('all','gate')){$cases+='gate'}
if($Mode -in @('all','survey')){$cases+=@('survey_off','survey_on')}
foreach($name in $cases) {
    $dir=Join-Path $report $name
    $world=Join-Path $dir 'worlds'
    New-Item -ItemType Directory -Force $world | Out-Null
    $env:V3_WORLD_ROOT=$world
    $env:V3_MOD_ROOT=Join-Path $root 'examples/v3/mods'
    $env:V3_WORLD_ID="dfl3_$name"
    $env:V3_WORLD_SEED='20261119'
    $env:V3_GEOLOGY_PROFILE='earth:temperate'
    $env:V3_CAVE_PROFILE='karst:natural'
    $env:V3_CAVE_SPAWN='90,22,20'
    $env:DFL3_MODE=$name
    $env:DFL3_JSON=Join-Path $dir 'metadata.json'
    $env:DFL3_CSV=Join-Path $dir 'frames.csv'
    $env:DFL3_SCREENSHOT_ROOT=$dir
    $stdout=Join-Path $dir 'stdout.txt'
    $stderr=Join-Path $dir 'stderr.txt'
    $args=@('--path',('"'+$project+'"'),'--rendering-method','gl_compatibility',
        '--script','res://tests/dfl3_game_harness.gd')
    Write-Host "DFL3_GAME_START case=$name"
    $p=Start-Process -FilePath $editor -ArgumentList $args -PassThru -RedirectStandardOutput $stdout -RedirectStandardError $stderr
    $null=$p.Handle
    if(!$p.WaitForExit(120000)) {
        $p.Kill();$p.WaitForExit()
        throw "DFL3 scenario timeout case=$name report=$dir"
    }
    $p.WaitForExit()
    Write-Host "DFL3_GAME_EXIT case=$name code=$($p.ExitCode)"
    Get-Content -LiteralPath $stdout | Select-Object -Last 25
    Get-Content -LiteralPath $stderr | Select-Object -Last 14
    if($null -eq $p.ExitCode -or $p.ExitCode -ne 0 -or
       !(Select-String -LiteralPath $stdout -SimpleMatch 'DFL3_GAME_FIXTURE_PASS') -or
       (Select-String -LiteralPath @($stdout,$stderr) -Pattern 'SCRIPT ERROR:|SHADER ERROR:|Parser Error:')) {
       throw "DFL3 E2E failed case=$name report=$dir exit=$($p.ExitCode)"
    }
    if($name -eq 'gate') {
        foreach($png in @('dfl3_active.png','dfl3_draining.png','dfl3_receiver.png')) {
            if(!(Test-Path -LiteralPath (Join-Path $dir $png))) { throw "DFL3 missing visual $png" }
        }
    }
    if($name -eq 'survey_on' -and !(Test-Path -LiteralPath (Join-Path $dir 'dfl3_receiver_filled.png'))) {
        throw 'DFL3 missing later full receiver screenshot'
    }
    $metadata=Get-Content -LiteralPath (Join-Path $dir 'metadata.json') -Raw | ConvertFrom-Json
    if($metadata.status -ne 'PASS') { throw "DFL3 $name metadata FAIL" }
}
$environment=[ordered]@{
    commit=(& git -C $root rev-parse HEAD).Trim()
    engine_sha256=(Get-FileHash -LiteralPath $editor -Algorithm SHA256).Hash
    native_sha256=(Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash
    cpu=@(Get-CimInstance Win32_Processor | ForEach-Object Name)
    gpu=@(Get-CimInstance Win32_VideoController | ForEach-Object { "$($_.Name)/$($_.DriverVersion)" })
    resolution='1920x1080'
    render='GL Compatibility'
    fps_cap='engine default / VSync'
    warmup_s=12
    measured_s=34
    seed=20261119
    workload='four matching finite SDF removal brushes ending at the locally sealed receiving pocket'
    notes='Frame-start intervals; dynamic flow volatile and disposable, no DFL5 journal.'
}
$environment | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $report 'environment.json') -Encoding UTF8
if($Mode -eq 'all') {
    & python.exe (Join-Path $root 'scripts/dfl3_reduce.py') --root $report
    if($LASTEXITCODE -ne 0) { throw "DFL3 paired benchmark gate failed report=$report" }
}
Write-Host "DFL3_STAGE_GATE_PASS report=$report"
