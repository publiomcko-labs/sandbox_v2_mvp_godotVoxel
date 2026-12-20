param([Parameter(Mandatory=$true)][string]$Evidence)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$original = (Resolve-Path $Evidence).Path
$rows = @(Import-Csv (Join-Path $original 'results.csv'))
$expected = @(Get-ChildItem tests/clean_hydraulics/test_scout*.cpp | ForEach-Object BaseName)
if ($rows.Count -ne 63 -or $expected.Count -ne 63 -or @($rows | Where-Object { $_.status -ne 'PASS' -or $_.build -ne '0' -or $_.run -ne '0' }).Count -ne 0 -or @(Compare-Object ($rows.test | Sort-Object) ($expected | Sort-Object)).Count -ne 0) { throw 'Core evidence incomplete' }
$source = (Get-Content (Join-Path $original 'source.txt'))[0].Trim()
git diff --quiet $source HEAD -- native godot tests
if ($LASTEXITCODE -ne 0) { throw 'Source changed since Core run' }
git diff --quiet HEAD -- native godot tests
if ($LASTEXITCODE -ne 0) { throw 'Local tracked source changed' }
$out = Join-Path $original ('godot_recovery_' + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out | Out-Null
git rev-parse HEAD | Set-Content "$out/source.txt"
$source | Set-Content "$out/core_source.txt"
Get-FileHash (Join-Path $original 'results.csv') | Format-List | Out-File "$out/core_hash.txt"
$godot = (Resolve-Path .tools/godot.exe).Path
$godotPassed = 0
foreach ($case in @('test_scout_observer','test_scout_observer_states')) {
    $log = Join-Path $out "$case.log"
    $err = Join-Path $out "$case.stderr.log"
    $process = Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script',"res://tests/$case.gd") -WorkingDirectory $PWD.Path -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
    if (-not $process.WaitForExit(120000)) {
        $process.Kill()
        $process.WaitForExit()
        $run = -1
    } else { $run = $process.ExitCode }
    Write-Host "$case exit=$run"
    $marker = if ($case -eq 'test_scout_observer') { 'GEO7_E9_SCOUT PASS' } else { 'SCOUT5B36_R2 PASS' }
    if ($run -eq 0 -and (Select-String -Path $log -SimpleMatch $marker -Quiet)) { $godotPassed++ }
}
Get-FileHash godot/bin/sandbox_native.windows.template_debug.x86_64.dll -Algorithm SHA256 | Format-List | Out-File "$out/dll.txt"
$final = if ($godotPassed -eq 2) { 'PASS' } else { 'FAIL' }
$verdict = "SCOUT5B36_R6 $final core=63/63 godot=$godotPassed/2"
$verdict | Set-Content "$out/verdict.txt"
Write-Host $verdict
Write-Host "EVIDENCE=$out"
if ($final -ne 'PASS') { exit 1 }
