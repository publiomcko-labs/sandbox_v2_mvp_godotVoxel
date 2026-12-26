param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseEvidence = ".\worlds\scout_certifications\hydraulic_network_multilink_20261226_094230_338",
    [switch]$NormalWorld
)
$ErrorActionPreference='Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root=$PWD.Path
$godot=(Resolve-Path -LiteralPath $GodotExe).Path
$prior=(Resolve-Path -LiteralPath $ReuseEvidence).Path
$base='e0247d790bc30ba916c5774c73fab16fda6311df'
if (@(git status --porcelain --untracked-files=no).Count -ne 0 -or $LASTEXITCODE -ne 0) { throw 'Tracked project source is not clean' }
$head=(git rev-parse HEAD).Trim()
if ((Get-Content -LiteralPath "$prior/source.txt" -First 1).Trim() -ne $base) { throw 'Wrong multilink owner receipt source' }
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Multilink receipt not ancestral' }
$allowed=@(
    'docs/CLEAN_HYDRAULICS_HANDOFF.md',
    'godot/scripts/hydraulics/hydraulic_mouth_rating.gd',
    'godot/scripts/hydraulics/hydraulic_lab_mouth_inventory.gd',
    'godot/scripts/hydraulics/hydraulic_preview_pipeline.gd',
    'godot/scripts/hydraulics/hydraulic_scout_lab.gd',
    'godot/tests/test_hydraulic_mouth_rating.gd',
    'scripts/hydraulic-mouth-rating.ps1'
)
$diff=@(git diff --name-only $base HEAD)
if ($LASTEXITCODE -ne 0 -or @($diff | Where-Object { $_ -notin $allowed }).Count -ne 0) { throw 'Unexpected changes since multilink receipt' }
foreach ($entry in @(
    @{File='focal_verdict.txt';Pattern='^HYD NETWORK MULTILINK FOCALS PASS'},
    @{File='verdict.txt';Pattern='^HYD NETWORK MULTILINK SYNTHETIC VISUAL PASS'},
    @{File='runtime.log';Pattern='^HYD_LAB NETWORK_MULTILINK_SYNTHETIC PASS .*merges=3 retired=2 basins=2 links=1 .*conserved=true camera=true no_authority=true'},
    @{File='runtime.log';Pattern='^V3_RUNTIME_CLEAN_CLOSE_PASS'}
)) {
    if (-not (Select-String -LiteralPath (Join-Path $prior $entry.File) -Pattern $entry.Pattern -Quiet)) { throw "Missing multilink marker $($entry.File)" }
}
if (Select-String -LiteralPath "$prior/runtime.stderr.log" -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet) { throw 'Prior runtime errors' }
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
foreach ($item in @(@{File=$godot;Receipt='engine.txt'},@{File=$dll;Receipt='dll.txt'})) {
    $hash=[regex]::Matches((Get-Content -Raw -LiteralPath (Join-Path $prior $item.Receipt)),'(?i)\b[0-9a-f]{64}\b')
    if ($hash.Count -ne 1 -or (Get-FileHash -LiteralPath $item.File -Algorithm SHA256).Hash -ne $hash[0].Value.ToUpperInvariant()) { throw "Receipt mismatch $($item.Receipt)" }
}
$out=Join-Path $root ("worlds/scout_certifications/hydraulic_mouth_rating_"+(Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
$prior | Set-Content "$out/reuse_fixture.txt"
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
'HYD MOUTH RATING PRIOR MULTILINK NATIVE AND ENGINE REUSED PASS (no build)' | Tee-Object -FilePath "$out/reuse_verdict.txt"
$focalLog="$out/rating.focal.log"
$focalErr="$out/rating.focal.stderr.log"
$f=Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script','res://tests/test_hydraulic_mouth_rating.gd') -WorkingDirectory $root -RedirectStandardOutput $focalLog -RedirectStandardError $focalErr -PassThru
if (-not $f.WaitForExit(180000)) { $f.Kill(); $f.WaitForExit(); throw 'Rating focal timeout' }
Get-Content -LiteralPath $focalLog
if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD MOUTH RATING FOCAL PASS ' -Quiet) -or (Select-String -LiteralPath $focalErr -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) {
    Get-Content -LiteralPath $focalErr -Tail 40
    throw 'Rating focal failed'
}
$flags=@{
    HYD_LAB_BASIN_PRODUCER='implicit'
    HYD_LAB_NETWORK='1'
    HYD_LAB_PHYSICAL_RATING='1'
    HYD_LAB_NETWORK_FIXTURE=$(if ($NormalWorld) {'0'} else {'1'})
    HYD_LAB_NETWORK_MERGE_FIXTURE=$(if ($NormalWorld) {'0'} else {'1'})
    HYD_LAB_NETWORK_MULTILINK_FIXTURE='0'
    HYD_LAB_NETWORK_AUTORUN=$(if ($NormalWorld) {'0'} else {'1'})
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
    if (-not $p.HasExited -and -not (Select-String -LiteralPath $log -Pattern '^HYD_LAB READY\s*$' -Quiet)) { $p.Kill(); $p.WaitForExit(); throw 'Rating lab startup timeout' }
    if (-not $p.HasExited) {
        if ($NormalWorld) { Write-Host 'HYD RATING NORMAL: F9 Scout; P encher; N alternar boca. Secoes rosas e vazoes hipoteticas; sem transferencia. Feche para salvar.' }
        else { Write-Host 'HYD RATING AUTO: aguarde a bacia A cheia e as duas secoes rosas. N alterna boca. Feche apos teste concluido.' }
        $p.WaitForExit()
    }
    $run=$p.ExitCode
} finally {
    foreach ($name in $flags.Keys) { [Environment]::SetEnvironmentVariable($name,$old[$name],'Process') }
}
$summary="$out/runtime_summary.log"
Get-Content -LiteralPath $log | Where-Object { $_ -match '^(HYD_LAB (WORLD_|LAUNCH PASS|REST_CANDIDATE|RIM_NOMINATED|NETWORK_MOUTHS|MOUTH_RATING|IMPLICIT_FINAL|SYNTHETIC_BASIN|INCONCLUSIVE)|V3_RUNTIME_CLEAN_CLOSE_PASS)' } | Select-Object -Last 80 | Tee-Object -FilePath $summary
Write-Host "SUMMARY=$summary"
Write-Host "FULL_LOG=$log"
Write-Host "STDERR=$err"
$ok=$run -eq 0 -and (Select-String -LiteralPath $log -Pattern '^V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
$pass=$false
if ($ok -and -not $NormalWorld) {
    $pass=(Select-String -LiteralPath $log -Pattern '^HYD_LAB WORLD_SYNTHETIC PASS fixture=MERGE_DIAMOND ' -Quiet) -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB MOUTH_RATING_SYNTHETIC PASS .*mouths=2 .*actual_q_lps=0 .*links=0 conserved=true camera=true no_authority=true' -Quiet)
}
$verdict=if (-not $ok) { "HYD MOUTH RATING RUNTIME FAIL exit=$run" } elseif ($NormalWorld) { 'HYD MOUTH RATING NORMAL OBSERVATION ONLY (inspect summary)' } elseif ($pass) { 'HYD MOUTH RATING SYNTHETIC VISUAL PASS (local free-discharge estimates; no transfer)' } else { 'HYD MOUTH RATING SYNTHETIC INCONCLUSIVE' }
$verdict | Tee-Object -FilePath "$out/verdict.txt"
'HYD PHYSICAL TRANSFER NOT QUALIFIED (above-crest storage and dynamic coupling pending)' | Tee-Object -FilePath "$out/flow_verdict.txt"
if (-not $ok) { Get-Content -LiteralPath $err -Tail 30; exit 1 }
if (-not $NormalWorld -and -not $pass) { exit 2 }
