$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    throw 'Initialize MSVC Developer PowerShell first.'
}
$tracked = @(git status --porcelain --untracked-files=no)
if ($LASTEXITCODE -ne 0 -or $tracked.Count -ne 0) {
    throw 'DOM8C INDEPENDENT BASIN FAIL tracked source is not clean'
}
$root = $PWD.Path
$out = Join-Path $root ("worlds/scout_certifications/dom8c_independent_basin_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
git rev-parse HEAD | Set-Content "$out/source.txt"
git status --porcelain | Add-Content "$out/source.txt"
Write-Host "EVIDENCE=$out"
Push-Location $out
try {
    $ErrorActionPreference = 'Continue'
    & cl.exe /nologo /std:c++20 /EHsc /W4 /WX "/I$root\native\src" "$root\tests\clean_hydraulics\test_dom8_spill_independent_basin.cpp" /Fe:dom8c_independent_basin.exe *> core_build.log
    $build = $LASTEXITCODE
    if ($build -ne 0) {
        Get-Content core_build.log -Tail 80
        "DOM8C INDEPENDENT BASIN FAIL compile=$build" | Set-Content verdict.txt
        throw "DOM8C INDEPENDENT BASIN FAIL compile=$build"
    }
    Get-FileHash .\dom8c_independent_basin.exe -Algorithm SHA256 | Out-File core_exe.txt
    & .\dom8c_independent_basin.exe *> core.log
    $run = $LASTEXITCODE
    Get-Content core.log
    if ($run -ne 0 -or -not (Select-String -Path core.log -Pattern '^DOM8C INDEPENDENT BASIN FOCAL PASS\s*$' -Quiet)) {
        "DOM8C INDEPENDENT BASIN FAIL exit=$run" | Set-Content verdict.txt
        throw "DOM8C INDEPENDENT BASIN FAIL exit=$run"
    }
    'DOM8C INDEPENDENT BASIN CORE FULL PASS (1/1)' | Tee-Object -FilePath verdict.txt
} finally {
    Pop-Location
    $ErrorActionPreference = 'Stop'
}
