param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseEvidence = ".\worlds\scout_certifications\hydraulic_storage_revision_20261227_143818_145",
    [int]$Seed = 20261119
)
$ErrorActionPreference='Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root=$PWD.Path
$godot=(Resolve-Path -LiteralPath $GodotExe).Path
$prior=(Resolve-Path -LiteralPath $ReuseEvidence).Path
$base='e6173c87e5113afdf1d7a98687400b16eff0a9bd'
if (@(git status --porcelain --untracked-files=no).Count -ne 0 -or $LASTEXITCODE -ne 0) { throw 'Tracked source is not clean' }
$head=(git rev-parse HEAD).Trim()
if ((Get-Content -LiteralPath "$prior/source.txt" -First 1).Trim() -ne $base) { throw 'Wrong prior storage receipt source' }
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Prior storage receipt not ancestral' }
$allowed=@(
    'docs/CLEAN_HYDRAULICS_HANDOFF.md',
    'native/src/clean_hydraulics/implicit_storage_revision.hpp',
    'native/src/clean_hydraulics/implicit_wet_partition.hpp',
    'native/src/domain_snapshot_probe.cpp',
    'native/src/domain_snapshot_probe.hpp',
    'tests/clean_hydraulics/test_hydraulic_storage_revision.cpp',
    'godot/scripts/hydraulics/hydraulic_storage_control.gd',
    'godot/scripts/hydraulics/hydraulic_scout_lab.gd',
    'godot/tests/test_hydraulic_storage_revision.gd',
    'scripts/hydraulic-storage-revision.ps1'
)
$diff=@(git diff --name-only $base HEAD)
if ($LASTEXITCODE -ne 0 -or @($diff | Where-Object { $_ -notin $allowed }).Count -ne 0) { throw 'Unexpected changes since prior storage receipt' }
foreach ($entry in @(
    @{File='core_verdict.txt';Pattern='^HYD STORAGE CORE PASS'},
    @{File='native_verdict.txt';Pattern='^HYD STORAGE NATIVE INCREMENTAL BUILD PASS'},
    @{File='storage.focal.log';Pattern='^HYD STORAGE RECONCILE NATIVE PASS revisions=4 .*exact_oracle=true conserved=true split_guard=true'},
    @{File='storage.focal.log';Pattern='^HYD STORAGE NATIVE PASS .*exact_oracle=true conserved=true'},
    @{File='storage.focal.log';Pattern='^HYD STORAGE BALANCE FOCAL PASS .*conserved=true'},
    @{File='storage.focal.log';Pattern='^HYD STORAGE CLIPPED BOUNDARY NATIVE PASS .*exact_oracle=true'},
    @{File='storage.focal.log';Pattern='^HYD STORAGE VISUAL ATOMIC FOCAL PASS retained=true same_color=true swap=true empty_stock_guard=true dry_guard=true'},
    @{File='runtime.log';Pattern='^HYD_LAB STORAGE_PATCH PASS .*revision=14 .*conserved=true scout_relaunches=0'},
    @{File='runtime.log';Pattern='^HYD_LAB STORAGE_SURFACE_RESTORED PASS .*revision=14 .*atomic_dark_blue=true'},
    @{File='runtime.log';Pattern='^HYD_LAB STORAGE_SESSION INCONCLUSIVE .*conserved=true .*reason=UPDATED_CURVE_INVALID'},
    @{File='storage.focal.log';Pattern='^HYD STORAGE LOWEST ANCHOR NATIVE PASS revisions=3 .*wet_split_guard=true conserved=true'},
    @{File='storage.focal.log';Pattern='^HYD STORAGE WET PARTITION NATIVE PASS .*continued=true conserved=true'},
    @{File='runtime.log';Pattern='^V3_RUNTIME_CLEAN_CLOSE_PASS'}
)) {
    if (-not (Select-String -LiteralPath (Join-Path $prior $entry.File) -Pattern $entry.Pattern -Quiet)) { throw "Missing prior marker $($entry.File)" }
}
if (Select-String -LiteralPath "$prior/runtime.stderr.log" -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet) { throw 'Prior runtime errors' }
$engineHash=[regex]::Matches((Get-Content -Raw -LiteralPath "$prior/engine.txt"),'(?i)\b[0-9a-f]{64}\b')
if ($engineHash.Count -ne 1 -or (Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash -ne $engineHash[0].Value.ToUpperInvariant()) { throw 'Prior engine receipt mismatch' }
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    $vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
    if (Test-Path -LiteralPath $vswhere) {
        $vs=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if ($vs) { & (Join-Path $vs 'Common7/Tools/Launch-VsDevShell.ps1') -Arch amd64 -HostArch amd64 -SkipAutomaticLocation }
    }
}
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue) -or -not (Get-Command scons -ErrorAction SilentlyContinue)) { throw 'Initialize existing MSVC Developer PowerShell and SCons first.' }
Set-Location $root
$out=Join-Path $root ("worlds/scout_certifications/hydraulic_storage_revision_"+(Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
$prior | Set-Content "$out/reuse_fixture.txt"
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
'HYD STORAGE PRIOR FOURTEEN REAL PATCHES NATIVE AND ENGINE REUSED PASS (no engine build)' | Tee-Object -FilePath "$out/reuse_verdict.txt"
Push-Location $out
try {
    $ErrorActionPreference='Continue'
    & cl.exe /nologo /std:c++20 /EHsc /O2 /W4 /WX "/I$root\native\src" "$root\tests\clean_hydraulics\test_hydraulic_storage_revision.cpp" /Fe:storage_revision.exe *> core.build.log
    if ($LASTEXITCODE -ne 0) { Get-Content core.build.log -Tail 60; throw 'HYD STORAGE CORE BUILD FAIL' }
    & .\storage_revision.exe *> core.log
    $coreRun=$LASTEXITCODE
    Get-Content core.log
    if ($coreRun -ne 0 -or -not (Select-String -LiteralPath core.log -Pattern '^HYD STORAGE DEEP PROFILE CORE PASS revisions=36 samples=1177 depth_m=73.5 quantum_m=0.0625 exact_oracle=true stock_ml=1000000 continued=true' -Quiet) -or -not (Select-String -LiteralPath core.log -Pattern '^HYD STORAGE WET PARTITION CORE PASS pools=[2-9] ' -Quiet) -or -not (Select-String -LiteralPath core.log -Pattern '^HYD STORAGE LOWEST ANCHOR CORE PASS revisions=3 floor_below_original=true exact_oracle=true wet_split_guard=true buried_anchor=true live_lower=true no_relaunch=true' -Quiet) -or -not (Select-String -LiteralPath core.log -Pattern '^HYD STORAGE LOWER ENVELOPE CORE PASS .*exact_oracle=true subsequent_edit=true disconnected_portal=true seam_guard=true' -Quiet) -or -not (Select-String -LiteralPath core.log -Pattern '^HYD STORAGE RECONCILE CORE PASS .*exact_oracle=true exterior_reused=true splits_guarded=true frontier_guarded=true outlet_guarded=true seed_guarded=true' -Quiet) -or -not (Select-String -LiteralPath core.log -Pattern '^HYD STORAGE CLIPPED BOUNDARY CORE PASS .*exact_oracle=true surface=true open_rejected=true' -Quiet) -or -not (Select-String -LiteralPath core.log -Pattern '^HYD STORAGE REVISION CORE PASS .*exact_oracle=true surface=true topology_rejected=true stale=true disjoint=true' -Quiet)) { throw 'HYD STORAGE CORE FAIL' }
} finally {
    Pop-Location
    $ErrorActionPreference='Stop'
}
'HYD STORAGE CORE PASS' | Tee-Object -FilePath "$out/core_verdict.txt"
$ErrorActionPreference='Continue'
& scons -C native platform=windows target=template_debug "custom_api_file=$PWD\extension_api.json" -j8 *> "$out/native_build.log"
$build=$LASTEXITCODE
$ErrorActionPreference='Stop'
if ($build -ne 0) { Get-Content "$out/native_build.log" -Tail 80; throw "HYD STORAGE NATIVE FAIL exit=$build" }
Get-FileHash -LiteralPath (Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll') -Algorithm SHA256 | Out-File "$out/dll.txt"
'HYD STORAGE NATIVE INCREMENTAL BUILD PASS' | Tee-Object -FilePath "$out/native_verdict.txt"
$focalLog="$out/storage.focal.log"
$focalErr="$out/storage.focal.stderr.log"
$f=Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script','res://tests/test_hydraulic_storage_revision.gd','--','--native') -WorkingDirectory $root -RedirectStandardOutput $focalLog -RedirectStandardError $focalErr -PassThru
if (-not $f.WaitForExit(180000)) { $f.Kill(); $f.WaitForExit(); throw 'Storage focal timeout' }
Get-Content -LiteralPath $focalLog
if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD STORAGE DEEP PROFILE NATIVE PASS revisions=36 samples=1177 .*quantum_m=0.0625 stock_ml=1000000 continued=true conserved=true' -Quiet) -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD STORAGE DEEP PROFILE CONTROL FOCAL PASS .*envelope_guard=true quantum_m=0.0625 conserved=true' -Quiet) -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD STORAGE PARTITION CONTROL FOCAL PASS bad_sum_rejected=true frozen_balance=true subsequent=true' -Quiet) -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD STORAGE WET PARTITION NATIVE PASS .*continued=true conserved=true' -Quiet) -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD STORAGE LOWEST ANCHOR NATIVE PASS revisions=3 floor_below_original=true exact_oracle=true wet_split_guard=true conserved=true' -Quiet) -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD STORAGE LOWER ENVELOPE NATIVE PASS .*exact_oracle=true conserved=true' -Quiet) -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD STORAGE LOWER DRIVER FOCAL PASS .*unchanged_dirty_bounds=true slab_only=true frame_bounded=true fixed_stock=true' -Quiet) -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD STORAGE RECONCILE NATIVE PASS revisions=4 .*exact_oracle=true conserved=true split_guard=true' -Quiet) -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD STORAGE EXPANSION DRIVER FOCAL PASS .*unchanged_dirty_bounds=true frame_bounded=true' -Quiet) -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD STORAGE VISUAL ATOMIC FOCAL PASS retained=true same_color=true swap=true empty_stock_guard=true dry_guard=true' -Quiet) -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD STORAGE CLIPPED BOUNDARY NATIVE PASS .*exact_oracle=true' -Quiet) -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD STORAGE BALANCE FOCAL PASS .*conserved=true' -Quiet) -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD STORAGE NATIVE PASS .*exact_oracle=true conserved=true' -Quiet) -or (Select-String -LiteralPath $focalErr -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) {
    Get-Content -LiteralPath $focalErr -Tail 40
    throw 'Storage focal failed'
}
'HYD STORAGE NATIVE FOCAL PASS' | Tee-Object -FilePath "$out/focal_verdict.txt"
$flags=@{
    HYD_LAB_BASIN_PRODUCER='implicit'
    HYD_LAB_NETWORK='1'
    HYD_LAB_ADAPTIVE_MOUTH='0'
    HYD_LAB_LOCAL_MOUTH='0'
    HYD_LAB_STORAGE_REVISION='1'
    HYD_LAB_PHYSICAL_RATING='0'
    HYD_LAB_PHYSICAL_SURCHARGE='0'
    HYD_LAB_PHYSICAL_NETWORK='0'
    HYD_LAB_PHYSICAL_HEAD_SWEEP='0'
    HYD_LAB_EXPANDED_SHORELINE='0'
    HYD_LAB_BACKWATER='0'
    HYD_LAB_DYNAMIC_NETWORK='0'
    HYD_LAB_NETWORK_FIXTURE='0'
    HYD_LAB_NETWORK_MERGE_FIXTURE='0'
    HYD_LAB_NETWORK_MULTILINK_FIXTURE='0'
    HYD_LAB_NETWORK_AUTORUN='0'
    HYD_LAB_FOCAL='0'
    HYD_IMPLICIT_VIEW_ONLY='0'
    HYD_PROCEDURAL_WORLD_SEED="$Seed"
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
    if (-not $p.HasExited -and -not (Select-String -LiteralPath $log -Pattern '^HYD_LAB READY\s*$' -Quiet)) { $p.Kill(); $p.WaitForExit(); throw 'Adaptive mouth lab startup timeout' }
    if (-not $p.HasExited) {
        Write-Host 'HYD STORAGE REAL: F9 em bacia natural; estoque inicial 85%. Aguarde boca medida. P injeta/desliga se quiser; manter fonte desligada durante escavacoes. +/- 100 L/s. Mire no INTERIOR da bacia e LMB escava ou RMB eleva; longe da boca. Aprofunde o mesmo fundo alem dos antigos 32 m de perfil (fundo ate soleira); aguarde cada atualizacao. A agua deve permanecer azul escuro, sem piscar. Faca pelo menos mais duas escavacoes apos cruzar o antigo limite. Se houver divisao, confira os niveis independentes (fonte/descarga pausadas). Feche apos confirmar.'
        $p.WaitForExit()
    }
    $run=$p.ExitCode
} finally {
    foreach ($name in $flags.Keys) { [Environment]::SetEnvironmentVariable($name,$old[$name],'Process') }
}
$summary="$out/runtime_summary.log"
Get-Content -LiteralPath $log | Where-Object { $_ -match '^(HYD_LAB (WORLD_|LAUNCH PASS|REST_CANDIDATE|IMPLICIT_FINAL|LOCAL_|STORAGE_|INCONCLUSIVE)|V3_RUNTIME_CLEAN_CLOSE_PASS)' } | Select-Object -Last 180 | Tee-Object -FilePath $summary
Write-Host "SUMMARY=$summary"
Write-Host "FULL_LOG=$log"
Write-Host "STDERR=$err"
$ok=$run -eq 0 -and (Select-String -LiteralPath $log -Pattern '^V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
$normal=(Select-String -LiteralPath $log -Pattern '^HYD_LAB WORLD_NORMAL PASS .*fixture=0' -Quiet) -and (-not (Select-String -LiteralPath $log -Pattern '^HYD_LAB WORLD_SYNTHETIC' -Quiet))
$scenario=$null
$ready=$false
$patches=@{}
$rooted=@{}
$lower=@{}
$anchorMoves=@{}
$belowOriginal=@{}
$initialFloor=$null
$pending=@{}
$restored=@{}
$pass=$false
$rootedPass=$false
$lowerPass=$false
$anchorPass=$false
$qualifiedCount=0
$splitRevs=@{}
$splitPass=$false
$deepRevs=@{}
$deepPass=$false
if ($ok -and $normal) {
    foreach ($line in (Get-Content -LiteralPath $log)) {
        if ($line -match '^HYD_LAB LAUNCH PASS scenario=(\d+) ') { $scenario=$Matches[1]; $ready=$false; $patches=@{}; $rooted=@{}; $lower=@{}; $anchorMoves=@{}; $belowOriginal=@{}; $initialFloor=$null; $pending=@{}; $restored=@{}; $pass=$false; $rootedPass=$false; $lowerPass=$false; $anchorPass=$false; $qualifiedCount=0; $splitRevs=@{}; $splitPass=$false; $deepRevs=@{}; $deepPass=$false }
        elseif ($line -match '^HYD_LAB STORAGE_READY PASS scenario=(\d+) .* floor_ticks=(-?\d+) ') { if ($Matches[1] -eq $scenario) { $ready=$true; $initialFloor=[long]$Matches[2] } }
        elseif ($line -match '^HYD_LAB STORAGE_SURFACE_PENDING scenario=(\d+) revision=(\d+) reference_visible=true dark_blue_retained=true ') {
            if ($ready -and $Matches[1] -eq $scenario) { $pending[$Matches[2]]=$true }
        }
        elseif ($line -match '^HYD_LAB STORAGE_SURFACE_RESTORED PASS scenario=(\d+) revision=(\d+) vertices=(\d+) .*atomic_dark_blue=true$') {
            if ($pending.ContainsKey($Matches[2]) -and $Matches[1] -eq $scenario -and [long]$Matches[3] -gt 0) { $restored[$Matches[2]]=$true }
        }
        elseif ($line -match '^HYD_LAB STORAGE_PATCH PASS scenario=(\d+) revision=(\d+) reason=(LOCAL_EQUIVALENT_BOUNDARY|LOCAL_ROOTED_RECONCILE|LOCAL_LOWER_ENVELOPE_EXTENDED) roots=(\d+) reused=(\d+) old_capacity_ml=(\d+) capacity_ml=(\d+) stock_before_ml=(\d+) stock_after_ml=(\d+) .*conserved=true scout_relaunches=0') {
            if ($ready -and $Matches[1] -eq $scenario -and $pending.ContainsKey($Matches[2]) -and [long]$Matches[4] -gt 0 -and [long]$Matches[5] -gt 0 -and $Matches[6] -ne $Matches[7] -and $Matches[8] -eq $Matches[9]) { $patches[$Matches[2]]=$true; if ($Matches[3] -eq "LOCAL_ROOTED_RECONCILE") { $rooted[$Matches[2]]=$true }; if ($Matches[3] -eq "LOCAL_LOWER_ENVELOPE_EXTENDED" -and [regex]::IsMatch($line,"lower_added_m=[1-9]\d* added_samples=[1-9]\d*")) { $lower[$Matches[2]]=$true }
                $rev=$Matches[2]
                $floorProof=[regex]::Match($line,'anchor_changed=(true|false) old_floor_ticks=(-?\d+) new_floor_ticks=(-?\d+)')
                $headProof=[regex]::Match($line,'old_level_m=([-+0-9.eE]+) level_m=([-+0-9.eE]+)')
                if ($floorProof.Success -and $headProof.Success -and $null -ne $initialFloor) {
                    $before=[double]::Parse($headProof.Groups[1].Value,[Globalization.CultureInfo]::InvariantCulture)
                    $after=[double]::Parse($headProof.Groups[2].Value,[Globalization.CultureInfo]::InvariantCulture)
                    if ($floorProof.Groups[1].Value -eq 'true' -and [long]$floorProof.Groups[3].Value -lt [long]$floorProof.Groups[2].Value) { $anchorMoves[$rev]=$true }
                    if ([long]$floorProof.Groups[3].Value -lt $initialFloor -and $after -lt $before -and $after -lt ($initialFloor/16.0)) { $belowOriginal[$rev]=$true }
                }
            }
        }
        elseif ($line -match '^HYD_LAB STORAGE_DEEP_PROFILE PASS scenario=(\d+) revision=(\d+) samples=(\d+) floor_ticks=(-?\d+) ceiling_ticks=(-?\d+) stock_ml=(\d+) conserved=true scout_relaunches=0$') {
            $rev=$Matches[2]; $n=[long]$Matches[3]; $floor=[long]$Matches[4]; $cap=[long]$Matches[5]; $water=[long]$Matches[6]
            if ($Matches[1] -eq $scenario -and $patches.ContainsKey($rev) -and $restored.ContainsKey($rev) -and $n -gt 512 -and $n -eq ($cap-$floor+1)) {
                $deepRevs[$rev]=@{Samples=$n;Stock=$water;Floor=$floor;Cap=$cap}
            }
        }
        elseif ($line -match '^HYD_LAB STORAGE_WET_PARTITION PASS scenario=(\d+) revision=(\d+) pools=(\d+) stock_ml=(\d+) levels=\[([^\]]+)\] stocks_ml=\[([^\]]+)\] visits=(\d+) conserved=true scout_relaunches=0$') {
            $rev=$Matches[2]; $count=[int]$Matches[3]; $water=[long]$Matches[4]
            if ($Matches[1] -eq $scenario -and $patches.ContainsKey($rev) -and $restored.ContainsKey($rev) -and [long]$Matches[7] -gt 0) {
                $heads=@($Matches[5] -split ',\s*' | ForEach-Object { [double]::Parse($_,[Globalization.CultureInfo]::InvariantCulture) })
                $stocks=@($Matches[6] -split ',\s*' | ForEach-Object { [long]::Parse($_,[Globalization.CultureInfo]::InvariantCulture) })
                if ($heads.Count -eq $count -and $stocks.Count -eq $count -and ($stocks | Measure-Object -Sum).Sum -eq $water -and @($stocks | Where-Object { $_ -le 0 }).Count -eq 0) {
                    $splitRevs[$rev]=@{Count=$count; Stock=$water; Spread=(($heads | Measure-Object -Maximum).Maximum-($heads | Measure-Object -Minimum).Minimum)}
                }
            }
        }
        elseif ($line -match '^HYD_LAB STORAGE_SESSION PASS scenario=(\d+) changed=true initial_ml=(\d+) stock_ml=(\d+) input_ml=(\d+) export_ml=(\d+) excess_ml=0 conserved=true no_authority=true') {
            $qualifiedCount=@($patches.Keys | Where-Object { $restored.ContainsKey($_) }).Count
            if ($qualifiedCount -ge 2 -and $Matches[1] -eq $scenario -and [long]$Matches[4] -ge [long]$Matches[2] -and ([long]$Matches[3]+[long]$Matches[5]) -eq [long]$Matches[4]) {
                $pass=$true
                $rootedPass=@($rooted.Keys | Where-Object { $restored.ContainsKey($_) }).Count -gt 0
                $lowerPass=@($lower.Keys | Where-Object { $restored.ContainsKey($_) }).Count -gt 0
                $anchorPass=(@($anchorMoves.Keys | Where-Object { $restored.ContainsKey($_) }).Count -gt 0) -and (@($belowOriginal.Keys | Where-Object { $restored.ContainsKey($_) }).Count -gt 0)
                foreach ($start in $deepRevs.Keys) {
                    foreach ($later in $deepRevs.Keys) {
                        if ([long]$later -gt [long]$start -and $deepRevs[$later].Stock -eq $deepRevs[$start].Stock -and $deepRevs[$later].Floor -lt $deepRevs[$start].Floor -and $deepRevs[$later].Cap -eq $deepRevs[$start].Cap -and $deepRevs[$later].Samples -gt $deepRevs[$start].Samples) {
                            $deepPass=$true
                        }
                    }
                }
                foreach ($v in $splitRevs.Keys) {
                    if ($splitRevs[$v].Count -ge 2 -and $splitRevs[$v].Spread -gt 0.001) {
                        foreach ($later in $splitRevs.Keys) {
                            if ([long]$later -gt [long]$v -and $splitRevs[$later].Stock -eq $splitRevs[$v].Stock) { $splitPass=$true }
                        }
                    }
                }
            }
        }
    }
}
$verdict=if (-not $ok) { "HYD STORAGE RUNTIME FAIL exit=$run" } elseif ($pass) { "HYD STORAGE REAL MULTIEDIT VISUAL PASS revisions=$qualifiedCount (bounded local revision, retained/restored surface, finite conserved stock)" } else { 'HYD STORAGE REAL INCONCLUSIVE (inspect patch and storage markers)' }
$verdict | Tee-Object -FilePath "$out/verdict.txt"
$rootedVerdict=if ($pass -and $rootedPass) { 'HYD STORAGE REAL ROOTED RECONCILE PASS' } else { 'HYD STORAGE REAL ROOTED RECONCILE NOT QUALIFIED (inspect real markers; synthetic proof separate)' }
$rootedVerdict | Tee-Object -FilePath "$out/reconcile_verdict.txt"
$lowerVerdict=if ($pass -and $lowerPass) { 'HYD STORAGE REAL LOWER ENVELOPE PASS' } else { 'HYD STORAGE REAL LOWER ENVELOPE NOT QUALIFIED (deeper closed geometry not exercised or session inconclusive)' }
$lowerVerdict | Tee-Object -FilePath "$out/lower_verdict.txt"
$anchorVerdict=if ($pass -and $anchorPass) { 'HYD STORAGE REAL LOWEST ANCHOR PASS (head below original floor; same stock; atomic visible swap)' } else { 'HYD STORAGE REAL LOWEST ANCHOR NOT QUALIFIED (deepen original basin or inspect pending topology)' }
$anchorVerdict | Tee-Object -FilePath "$out/anchor_verdict.txt"
$splitVerdict=if ($pass -and $splitPass) { 'HYD STORAGE REAL WET PARTITION PASS (independent heads, conserved stock, continued edit)' } else { 'HYD STORAGE REAL WET PARTITION NOT QUALIFIED (split and subsequent edit not both observed)' }
$splitVerdict | Tee-Object -FilePath "$out/partition_verdict.txt"
$deepVerdict=if ($pass -and $deepPass) { 'HYD STORAGE REAL DEEP PROFILE PASS (above 512 samples, further deepening, conserved stock and atomic surface)' } else { 'HYD STORAGE REAL DEEP PROFILE NOT QUALIFIED (need two successful deep revisions at same stock)' }
$deepVerdict | Tee-Object -FilePath "$out/deep_profile_verdict.txt"
'HYD GENERAL PHYSICAL NETWORK NOT QUALIFIED (bounded retained wet partition; per-pool flow, cap-disconnected topology and downstream coupling pending)'  | Tee-Object -FilePath "$out/flow_verdict.txt"
if (-not $ok) { Get-Content -LiteralPath $err -Tail 40; exit 1 }
if (-not $pass -or -not $deepPass) { exit 2 }
