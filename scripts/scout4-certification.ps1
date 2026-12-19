$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$stamp = Get-Date -Format 'yyyyMMdd_HHmmss_fff'
$out = Join-Path $PWD "worlds/scout_certifications/$stamp"
New-Item -ItemType Directory -Path $out -Force | Out-Null
git rev-parse HEAD | Set-Content "$out/source.txt"
git status --porcelain | Add-Content "$out/source.txt"
$tests = @(Get-ChildItem tests/clean_hydraulics/test_scout*.cpp | Sort-Object Name)
$required = @('receiver','receiver_segment','receiver_arc','receiver_slide','sink','section','dependencies','scheduler','resume','budget','dispatch')
if ($tests.Count -lt 40) { throw "Incomplete SCOUT test inventory" }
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
$verdict = "SCOUT4E $status cases=$passed/$($tests.Count) compiler=cl.exe"
$verdict | Set-Content "$out/verdict.txt"
Write-Host $verdict
Write-Host "EVIDENCE=$out"
if ($status -ne 'PASS') { exit 1 }
