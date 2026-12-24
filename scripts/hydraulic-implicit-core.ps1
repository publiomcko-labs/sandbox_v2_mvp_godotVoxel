$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root = $PWD.Path
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) { throw 'Initialize existing MSVC Developer PowerShell first.' }
if (@(git status --porcelain --untracked-files=no).Count -ne 0 -or $LASTEXITCODE -ne 0) { throw 'Tracked project source is not clean' }
$head = (git rev-parse HEAD).Trim()
$out = Join-Path $root ("worlds/scout_certifications/hydraulic_implicit_core_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
Push-Location $out
try {
    & cl.exe /nologo /std:c++20 /EHsc /O2 /W4 /WX "/I$root\native\src" "$root\tests\clean_hydraulics\test_hydraulic_implicit_basin.cpp" "/Fe:implicit.exe" *> implicit.build.log
    if ($LASTEXITCODE -ne 0) { Get-Content implicit.build.log; throw 'Implicit core compile failed' }
    & .\implicit.exe 2>&1 | Tee-Object -FilePath core.log
    if ($LASTEXITCODE -ne 0 -or -not (Select-String -LiteralPath core.log -Pattern '^HYD IMPLICIT CORE PASS\s*$' -Quiet)) { throw 'Implicit core test failed' }
    Get-FileHash -LiteralPath .\implicit.exe -Algorithm SHA256 | Out-File executable_sha256.txt
    'HYD IMPLICIT CORE FULL PASS (1/1; provisional geometry only)' | Tee-Object -FilePath core_verdict.txt
} finally {
    Pop-Location
}
