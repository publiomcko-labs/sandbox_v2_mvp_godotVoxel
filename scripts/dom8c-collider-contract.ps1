param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [Parameter(Mandatory=$true)][string]$VoxelModule
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) { throw 'Initialize MSVC Developer PowerShell first.' }
$tracked = @(git status --porcelain --untracked-files=no)
if ($LASTEXITCODE -ne 0 -or $tracked.Count -ne 0) { throw 'DOM8C COLLIDER CONTRACT FAIL tracked source is not clean' }
$root = $PWD.Path
$out = Join-Path $root ("worlds/scout_certifications/dom8c_collider_contract_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
git rev-parse HEAD | Set-Content "$out/source.txt"
git status --porcelain | Add-Content "$out/source.txt"
Write-Host "EVIDENCE=$out"
Push-Location $out
try {
    $ErrorActionPreference = 'Continue'
    & cl.exe /nologo /std:c++20 /EHsc /W4 /WX "$root\engine\geo7\test_collider_provenance.cpp" /Fe:collider_contract.exe *> build.log
    $build = $LASTEXITCODE
    if ($build -ne 0) { Get-Content build.log -Tail 80; throw "DOM8C COLLIDER CONTRACT FAIL compile=$build" }
    & .\collider_contract.exe *> run.log
    $run = $LASTEXITCODE
    Get-Content run.log
    if ($run -ne 0 -or -not (Select-String -Path run.log -Pattern '^DOM8C COLLIDER PROVENANCE CORE PASS\s*$' -Quiet)) {
        throw "DOM8C COLLIDER CONTRACT FAIL exit=$run"
    }
    Get-FileHash .\collider_contract.exe -Algorithm SHA256 | Out-File exe.sha256.txt
    'DOM8C COLLIDER CONTRACT CORE FULL PASS (1/1)' | Set-Content verdict.txt
    Write-Host 'DOM8C COLLIDER CONTRACT CORE FULL PASS (1/1)'
} catch {
    $_.Exception.Message | Set-Content verdict.txt
    throw
} finally {
    Pop-Location
    $ErrorActionPreference = 'Stop'
}
# Source collection only: no Godot/Native rebuild, no previous campaign.
& (Join-Path $PSScriptRoot 'dom8c-engine-inventory.ps1') -VoxelModule $VoxelModule -GodotExe $GodotExe
