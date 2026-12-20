$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$stamp = Get-Date -Format 'yyyyMMdd_HHmmss_fff'
$out = Join-Path $PWD "worlds/geo7_certifications/$stamp"
New-Item -ItemType Directory -Path $out -Force | Out-Null
git rev-parse HEAD | Set-Content "$out/source.txt"
git status --porcelain | Add-Content "$out/source.txt"
$test = (Resolve-Path engine/geo7/test_availability_journal.cpp).Path
$exe = Join-Path $out 'journal.exe'
$obj = Join-Path $out 'journal.obj'
$log = Join-Path $out 'journal.log'
$ErrorActionPreference = 'Continue'
& cl.exe /nologo /std:c++20 /EHsc /O2 /W4 /WX $test "/Fe:$exe" "/Fo:$obj" *> $log
$build = $LASTEXITCODE
$run = -1
if ($build -eq 0) { & $exe *>> $log; $run = $LASTEXITCODE }
$ErrorActionPreference = 'Stop'
$status = if ($build -eq 0 -and $run -eq 0) { 'PASS' } else { 'FAIL' }
[pscustomobject]@{test='availability_journal';build=$build;run=$run;status=$status} | Export-Csv "$out/results.csv" -NoTypeInformation
$verdict = "GEO7_B1 $status compiler=cl.exe"
$verdict | Set-Content "$out/verdict.txt"
Write-Host $verdict
Write-Host "EVIDENCE=$out"
if ($status -ne 'PASS') { exit 1 }
