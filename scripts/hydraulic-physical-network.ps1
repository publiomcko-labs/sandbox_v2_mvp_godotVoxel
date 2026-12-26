param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseEvidence = ".\worlds\scout_certifications\hydraulic_surcharge_20261226_101536_230"
)
$ErrorActionPreference='Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root=$PWD.Path
$godot=(Resolve-Path -LiteralPath $GodotExe).Path
$prior=(Resolve-Path -LiteralPath $ReuseEvidence).Path
$base='5bd5c919e3dabe9e8ea125d1ee0de37c2903b056'
if (@(git status --porcelain --untracked-files=no).Count -ne 0 -or $LASTEXITCODE -ne 0) { throw 'Tracked project source is not clean' }
$head=(git rev-parse HEAD).Trim()
if ((Get-Content -LiteralPath "$prior/source.txt" -First 1).Trim() -ne $base) { throw 'Wrong surcharge owner receipt source' }
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Surcharge receipt not ancestral' }
$allowed=@(
    'docs/CLEAN_HYDRAULICS_HANDOFF.md',
    'native/src/clean_hydraulics/preview_cascade.hpp',
    'native/src/hydraulic_preview_binding.hpp',
    'godot/scripts/hydraulics/hydraulic_surcharge.gd',
    'godot/scripts/hydraulics/hydraulic_scout_lab.gd',
    'godot/tests/test_hydraulic_physical_network.gd',
    'tests/clean_hydraulics/test_hydraulic_physical_network.cpp',
    'scripts/hydraulic-physical-network.ps1'
)
$diff=@(git diff --name-only $base HEAD)
if ($LASTEXITCODE -ne 0 -or @($diff | Where-Object { $_ -notin $allowed }).Count -ne 0) { throw 'Unexpected changes since surcharge receipt' }
foreach ($entry in @(
    @{File='surcharge.focal.log';Pattern='^HYD SURCHARGE RETIRED NATIVE PASS .*conserved=true'},
    @{File='surcharge.focal.log';Pattern='^HYD SURCHARGE FOCAL PASS '},
    @{File='verdict.txt';Pattern='^HYD SURCHARGE SYNTHETIC VISUAL PASS'},
    @{File='runtime.log';Pattern='^HYD_LAB SURCHARGE_SYNTHETIC PASS .*conserved=true camera=true no_authority=true'},
    @{File='runtime.log';Pattern='^V3_RUNTIME_CLEAN_CLOSE_PASS'}
)) {
    if (-not (Select-String -LiteralPath (Join-Path $prior $entry.File) -Pattern $entry.Pattern -Quiet)) { throw "Missing surcharge marker $($entry.File)" }
}
if (Select-String -LiteralPath "$prior/runtime.stderr.log" -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet) { throw 'Prior runtime errors' }
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
$engineHash=[regex]::Matches((Get-Content -Raw -LiteralPath "$prior/engine.txt"),'(?i)\b[0-9a-f]{64}\b')
$oldDllHash=[regex]::Matches((Get-Content -Raw -LiteralPath "$prior/dll.txt"),'(?i)\b[0-9a-f]{64}\b')
if ($engineHash.Count -ne 1 -or $oldDllHash.Count -ne 1 -or (Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash -ne $engineHash[0].Value.ToUpperInvariant()) { throw 'Prior engine/DLL receipt mismatch' }
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    $vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
    if (Test-Path -LiteralPath $vswhere) {
        $vs=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if ($vs) { & (Join-Path $vs 'Common7/Tools/Launch-VsDevShell.ps1') -Arch amd64 -HostArch amd64 -SkipAutomaticLocation }
    }
}
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue) -or -not (Get-Command scons -ErrorAction SilentlyContinue)) { throw 'Initialize existing MSVC Developer PowerShell and SCons first.' }
Set-Location $root
$out=Join-Path $root ("worlds/scout_certifications/hydraulic_physical_network_"+(Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
$prior | Set-Content "$out/reuse_fixture.txt"
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
'HYD PHYSICAL NETWORK PRIOR SURCHARGE AND ENGINE REUSED PASS (no engine build)' | Tee-Object -FilePath "$out/reuse_verdict.txt"
Push-Location $out
try {
    $ErrorActionPreference='Continue'
    & cl.exe /nologo /std:c++20 /EHsc /O2 /W4 /WX /Dsmall=char "/I$root\native\src" "$root\tests\clean_hydraulics\test_hydraulic_physical_network.cpp" /Fe:physical_network.exe *> core.build.log
    if ($LASTEXITCODE -ne 0) { Get-Content core.build.log -Tail 60; throw 'HYD PHYSICAL DIRECT CORE BUILD FAIL' }
    & .\physical_network.exe *> core.log
    $coreRun=$LASTEXITCODE
    Get-Content core.log
    if ($coreRun -ne 0 -or -not (Select-String -LiteralPath core.log -Pattern '^HYD PHYSICAL DIRECT CORE PASS ' -Quiet)) { throw 'HYD PHYSICAL DIRECT CORE FAIL' }
} finally {
    Pop-Location
    $ErrorActionPreference='Stop'
}
'HYD PHYSICAL DIRECT CORE FULL PASS (1/1)' | Tee-Object -FilePath "$out/core_verdict.txt"
$ErrorActionPreference='Continue'
& scons -C native platform=windows target=template_debug "custom_api_file=$PWD\extension_api.json" -j8 *> "$out/native_build.log"
$build=$LASTEXITCODE
$ErrorActionPreference='Stop'
if ($build -ne 0) { Get-Content "$out/native_build.log" -Tail 80; throw "HYD IMPLICIT NATIVE FAIL exit=$build" }
Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
'HYD IMPLICIT NATIVE INCREMENTAL BUILD PASS' | Tee-Object -FilePath "$out/native_verdict.txt"
$focalLog="$out/physical.focal.log"
$focalErr="$out/physical.focal.stderr.log"
$f=Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script','res://tests/test_hydraulic_physical_network.gd','--','--native') -WorkingDirectory $root -RedirectStandardOutput $focalLog -RedirectStandardError $focalErr -PassThru
if (-not $f.WaitForExit(180000)) { $f.Kill(); $f.WaitForExit(); throw 'Physical network focal timeout' }
Get-Content -LiteralPath $focalLog
if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD PHYSICAL NETWORK CONTROL PASS ' -Quiet) -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD PHYSICAL NETWORK NATIVE PASS ' -Quiet) -or (Select-String -LiteralPath $focalErr -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) {
    Get-Content -LiteralPath $focalErr -Tail 40
    throw 'Physical network focal failed'
}
$flags=@{
    HYD_LAB_BASIN_PRODUCER='implicit'
    HYD_LAB_NETWORK='1'
    HYD_LAB_PHYSICAL_RATING='1'
    HYD_LAB_PHYSICAL_SURCHARGE='1'
    HYD_LAB_PHYSICAL_NETWORK='1'
    HYD_LAB_NETWORK_FIXTURE='1'
    HYD_LAB_NETWORK_MERGE_FIXTURE='1'
    HYD_LAB_NETWORK_MULTILINK_FIXTURE='0'
    HYD_LAB_NETWORK_AUTORUN='1'
    HYD_LAB_FOCAL='0'
    HYD_IMPLICIT_VIEW_ONLY='0'
    HYD_PROCEDURAL_WORLD_SEED='20261119'
}
$old=@{}
foreach ($name in $flags.Keys) {
    $old[$name]=[Environment]::GetEnvironmentVariable($name,'Process')
    [Environment]::SetEnvironmentVariable($name,$flags[$name],'Process')
}
$log="$out/runtime.log"
$err="$out/runtime.stderr.log"
$run=-1
try {
    $p=Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--resolution','1280x800','--path','godot','--script','res://scripts/hydraulics/hydraulic_scout_lab.gd') -WorkingDirectory $root -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
    $deadline=(Get-Date).AddSeconds(90)
    while (-not $p.HasExited -and (Get-Date) -lt $deadline -and -not (Select-String -LiteralPath $log -Pattern '^HYD_LAB READY\s*$' -Quiet)) { Start-Sleep -Milliseconds 500 }
    if (-not $p.HasExited -and -not (Select-String -LiteralPath $log -Pattern '^HYD_LAB READY\s*$' -Quiet)) { $p.Kill(); $p.WaitForExit(); throw 'Physical network lab startup timeout' }
    if (-not $p.HasExited) {
        Write-Host 'HYD PHYSICAL NETWORK AUTO: aguarde os dois Scouts, receptores, subida/descida da origem e drenagem do transito. F8 velocidade. Feche apos teste concluido.'
        $p.WaitForExit()
    }
    $run=$p.ExitCode
} finally {
    foreach ($name in $flags.Keys) { [Environment]::SetEnvironmentVariable($name,$old[$name],'Process') }
}
$summary="$out/runtime_summary.log"
Get-Content -LiteralPath $log | Where-Object { $_ -match '^(HYD_LAB (WORLD_|LAUNCH PASS|REST_CANDIDATE|RIM_NOMINATED|NETWORK_MOUTHS|NETWORK_LINK|IMPLICIT_OVERFLOW_LAUNCH|IMPLICIT_OVERFLOW_DEPARTURE|PHYSICAL_NETWORK|SURCHARGE|MOUTH_RATING|IMPLICIT_FINAL|SYNTHETIC_BASIN|INCONCLUSIVE)|V3_RUNTIME_CLEAN_CLOSE_PASS)' } | Select-Object -Last 80 | Tee-Object -FilePath $summary
Write-Host "SUMMARY=$summary"
Write-Host "FULL_LOG=$log"
Write-Host "STDERR=$err"
$ok=$run -eq 0 -and (Select-String -LiteralPath $log -Pattern '^V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
$pass=$ok -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB WORLD_SYNTHETIC PASS fixture=MERGE_DIAMOND ' -Quiet) -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB PHYSICAL_NETWORK_READY PASS .*basins=3 links=2 ' -Quiet) -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB PHYSICAL_NETWORK_TRANSIT PASS ' -Quiet) -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB PHYSICAL_NETWORK_SOURCE_OFF PASS ' -Quiet) -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB PHYSICAL_NETWORK_WINDOW_END PASS ' -Quiet) -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB PHYSICAL_NETWORK_RECEIVERS PASS ' -Quiet) -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB PHYSICAL_NETWORK_SYNTHETIC PASS .*basins=3 links=2 .*transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true' -Quiet)
$verdict=if (-not $ok) { "HYD PHYSICAL NETWORK RUNTIME FAIL exit=$run" } elseif ($pass) { 'HYD PHYSICAL NETWORK SYNTHETIC VISUAL PASS (bounded direct free overflow; conserved receiver delivery)' } else { 'HYD PHYSICAL NETWORK SYNTHETIC INCONCLUSIVE' }
$verdict | Tee-Object -FilePath "$out/verdict.txt"
'HYD GENERAL PHYSICAL NETWORK NOT QUALIFIED (expanded shoreline, backwater, receiver overflow and dynamic topology pending)' | Tee-Object -FilePath "$out/flow_verdict.txt"
if (-not $ok) { Get-Content -LiteralPath $err -Tail 30; exit 1 }
if (-not $pass) { exit 2 }
