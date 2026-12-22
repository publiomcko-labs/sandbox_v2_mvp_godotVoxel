$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) { throw 'Initialize MSVC Developer PowerShell first.' }
$out = Join-Path ([System.IO.Path]::GetTempPath()) ('dom2-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $out | Out-Null
Push-Location $out
try {
  foreach ($case in @('dom8_expansion','dom8_progressive','dom8_irregular','demand','incremental_cleanup')) {
    $src = Join-Path $root "tests/clean_hydraulics/test_$case.cpp"
    $inc = Join-Path $root 'native/src'
    & cl.exe /nologo /std:c++20 /EHsc /W4 /WX "/I$inc" $src "/Fe:$case.exe"
    if ($LASTEXITCODE -ne 0) { throw "Compile failed: $case" }
    & ".\$case.exe"
    if ($LASTEXITCODE -ne 0) { throw "Test failed: $case" }
  }
  Write-Output 'DOM8B FULL PASS (5/5)'
} finally { Pop-Location; Remove-Item -LiteralPath $out -Recurse -Force }
