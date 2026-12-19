$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Push-Location $root
try {
    $stamp = Get-Date -Format 'yyyyMMdd_HHmmss_fff'
    $dest = Join-Path $root "worlds/ledger_certifications/$stamp"
    New-Item -ItemType Directory -Force $dest | Out-Null
    $cases = @(
        'test_ledger',
        'test_ledger_transfer',
        'test_ledger_admission',
        'test_ledger_dispatch',
        'test_ledger_delivery',
        'test_ledger_admission_stress',
        'test_ledger_redistribution',
        'test_ledger_topology_commitments',
        'test_ledger_topology_stress'
    )
    $compilers = @('cl.exe')
    if (Get-Command g++.exe -ErrorAction SilentlyContinue) { $compilers += 'g++.exe' }
    $rows = @()
    $head = git rev-parse HEAD
    if ($LASTEXITCODE -ne 0) { throw 'Cannot identify source HEAD' }
    $head | Set-Content (Join-Path $dest 'source.txt')
    git status --porcelain | Add-Content (Join-Path $dest 'source.txt')
    foreach ($compiler in $compilers) {
        foreach ($case in $cases) {
            $exe = Join-Path $dest "$compiler-$case.exe"
            $src = "tests/clean_hydraulics/$case.cpp"
            $log = Join-Path $dest "$compiler-$case.log"
            if ($compiler -eq 'cl.exe') {
                & cl.exe /nologo /std:c++20 /EHsc /O2 /W4 /WX /I native/src $src "/Fe:$exe" "/Fo:$dest/" > $log 2>&1
            } else {
                & g++.exe -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror -I native/src $src -o $exe > $log 2>&1
            }
            if ($LASTEXITCODE -ne 0) { throw "Compile failed: $log" }
            $timer = [Diagnostics.Stopwatch]::StartNew()
            $output = & $exe 2>&1
            $code = $LASTEXITCODE
            $timer.Stop()
            $output | Add-Content $log
            if ($code -ne 0 -or ($output -join ' ') -notmatch 'LEDGER\w* PASS') { throw "Test failed: $log" }
            $rows += [pscustomobject]@{compiler=$compiler;case=$case;status='PASS';elapsed_ms=$timer.Elapsed.TotalMilliseconds}
            Write-Host "$compiler $case PASS $($timer.Elapsed.TotalMilliseconds) ms"
            Remove-Item -LiteralPath $exe -Force
        }
    }
    $rows | Export-Csv (Join-Path $dest 'results.csv') -NoTypeInformation
    $verdict = "LEDGER5 PASS cases=$($rows.Count) compilers=$($compilers -join ',')"
    $verdict | Set-Content (Join-Path $dest 'verdict.txt')
    Write-Host $verdict
    Write-Host "Evidence: $dest"
} finally { Pop-Location }
