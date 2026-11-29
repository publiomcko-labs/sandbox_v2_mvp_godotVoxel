$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$env:V3_WORLD_ROOT=Join-Path $root "reports/generated/dfl1-headless-$([Guid]::NewGuid().ToString('N'))"
$env:V3_MOD_ROOT=Join-Path $root 'examples/v3/mods'
$env:V3_WORLD_ID='dfl1_headless'
$env:V3_WORLD_SEED='20261119'
New-Item -ItemType Directory -Force $env:V3_WORLD_ROOT | Out-Null
$stdout=Join-Path $env:V3_WORLD_ROOT 'stdout.log'
$stderr=Join-Path $env:V3_WORLD_ROOT 'stderr.log'
$exe=Join-Path $root '.tools/godot.exe'
$project=Join-Path $root 'godot'
$cache=Join-Path $project '.godot'
New-Item -ItemType Directory -Force $cache | Out-Null
[IO.File]::WriteAllText((Join-Path $cache 'extension_list.cfg'),"res://sandbox_native.gdextension"+[Environment]::NewLine,(New-Object Text.UTF8Encoding($false)))
$p=Start-Process -FilePath $exe -ArgumentList @('--headless','--path',('"'+$project+'"'),'--script','res://tests/dfl1_headless_smoke.gd') -PassThru -RedirectStandardOutput $stdout -RedirectStandardError $stderr -NoNewWindow
$null=$p.Handle
if (!$p.WaitForExit(90000)) { $p.Kill();$p.WaitForExit(); throw 'DFL1 headless timeout' }
$p.WaitForExit()
Get-Content $stdout
Get-Content $stderr
if ($null -eq $p.ExitCode -or $p.ExitCode -ne 0 -or
    !(Select-String -LiteralPath $stdout -SimpleMatch 'DFL1_HEADLESS_STATIC_RECIPE_PASS') -or
    !(Select-String -LiteralPath $stdout -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS') -or
    (Select-String -LiteralPath @($stdout,$stderr) -Pattern 'SCRIPT ERROR:|SHADER ERROR:')) {
    throw "DFL1 headless FAIL exit=$($p.ExitCode) logs=$env:V3_WORLD_ROOT"
}
