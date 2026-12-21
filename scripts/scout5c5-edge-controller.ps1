$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$out = Join-Path $PWD ("worlds/scout_certifications/5c5_edge_controller_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
git rev-parse HEAD | Set-Content "$out/source.txt"
$exe = Join-Path $out 'edge_controller.exe'
$obj = Join-Path $out 'edge_controller.obj'
& cl.exe /nologo /std:c++20 /EHsc /O2 /W4 /WX /I native/src tests/clean_hydraulics/test_scout5c5_edge_controller.cpp "/Fe:$exe" "/Fo:$obj"
if ($LASTEXITCODE -ne 0) { exit 1 }
& $exe | Tee-Object "$out/diagnostic.log"
$run = $LASTEXITCODE
Write-Host "EVIDENCE=$out"
exit $run
