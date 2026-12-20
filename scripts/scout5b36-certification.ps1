$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$stamp = Get-Date -Format 'yyyyMMdd_HHmmss_fff'
$out = Join-Path $PWD "worlds/scout_certifications/$stamp"
New-Item -ItemType Directory -Path $out -Force | Out-Null
git rev-parse HEAD | Set-Content "$out/source.txt"
git status --porcelain | Add-Content "$out/source.txt"
$tests = @(Get-ChildItem tests/clean_hydraulics/test_scout*.cpp | Sort-Object Name)
$required = @('job','mouth_identity','mouth_source','snapshot','availability','retry','geo7_owned','material_identity','dispatch_resources','dispatch_retry')
if ($tests.Count -ne 63) { throw "Incomplete SCOUT test inventory" }
foreach ($name in $required) {
    if ("test_scout_$name" -notin $tests.BaseName) { throw "Missing SCOUT-3/4 test: $name" }
}
$results = @()
foreach ($test in $tests) {
    $exe = Join-Path $out ($test.BaseName + '.exe')
    $obj = Join-Path $out ($test.BaseName + '.obj')
    $log = Join-Path $out ($test.BaseName + '.log')
    $ErrorActionPreference = 'Continue'
    & cl.exe /nologo /std:c++20 /EHsc /O2 /W4 /WX /I native/src $test.FullName "/Fe:$exe" "/Fo:$obj" *> $log
    $build = $LASTEXITCODE
    $run = -1
    if ($build -eq 0) {
        & $exe *>> $log
        $run = $LASTEXITCODE
    }
    $ErrorActionPreference = 'Stop'
    $status = if ($build -eq 0 -and $run -eq 0) { 'PASS' } else { 'FAIL' }
    $results += [pscustomobject]@{test=$test.BaseName;build=$build;run=$run;status=$status}
    Write-Host "$($test.BaseName) $status"
}
$results | Export-Csv "$out/results.csv" -NoTypeInformation
$passed = @($results | Where-Object status -eq 'PASS').Count
$status = if ($passed -eq $tests.Count) { 'PASS' } else { 'FAIL' }
$verdict = "SCOUT5B36_R6 $status cases=$passed/$($tests.Count) compiler=cl.exe"
$verdict | Set-Content "$out/verdict.txt"
Write-Host "CORE $status cases=$passed/$($tests.Count)"
Write-Host "EVIDENCE=$out"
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
$final = if ($status -eq 'PASS' -and $godotPassed -eq 2) { 'PASS' } else { 'FAIL' }
$verdict = "SCOUT5B36_R6 $final core=$passed/$($tests.Count) godot=$godotPassed/2"
$verdict | Set-Content "$out/verdict.txt"
Write-Host $verdict
if ($final -ne 'PASS') { exit 1 }
