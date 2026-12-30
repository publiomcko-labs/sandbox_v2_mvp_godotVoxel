param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseEvidence=".\worlds\scout_certifications\hydraulic_variable_discharge_20261227_160829_158",
    [int]$Seed=20261119,
    [switch]$Synthetic,
    [switch]$ReplayLast,
    [switch]$NormalScout,
    [switch]$ResponsiveScout,
    [switch]$GeometricScout
)
$ErrorActionPreference='Stop'
if ($GeometricScout -and $Synthetic) { throw 'GeometricScout requires natural terrain' }
if ($NormalScout -and $ResponsiveScout) { throw 'Choose one Scout pacing mode' }
if ($ReplayLast -and ($Synthetic -or $Seed -ne 20261119)) { throw 'ReplayLast requires natural seed 20261119' }
Set-Location (Join-Path $PSScriptRoot '..')
$root=$PWD.Path
$godot=(Resolve-Path -LiteralPath $GodotExe).Path
$prior=(Resolve-Path -LiteralPath $ReuseEvidence).Path
$base='3e84256e12448590af5fdcbe081cf7393e1137ef'
if (@(git status --porcelain --untracked-files=no).Count -ne 0 -or $LASTEXITCODE -ne 0) { throw 'Tracked source is not clean' }
$head=(git rev-parse HEAD).Trim()
if ((Get-Content -LiteralPath "$prior/source.txt" -First 1).Trim() -ne $base) { throw 'Wrong prior variable-discharge receipt source' }
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Prior receipt not ancestral' }
$changed=@(git diff --name-only $base HEAD -- native third_party godot/bin godot/project.godot)
$allowedNative=@('native/src/clean_hydraulics/implicit_basin.hpp','native/src/clean_hydraulics/implicit_basin_view.hpp','native/src/domain_snapshot_probe.cpp','native/src/domain_snapshot_probe.hpp')
if ($LASTEXITCODE -ne 0 -or @($changed | Where-Object { $_ -notin $allowedNative }).Count -ne 0) { throw 'Unexpected Native/engine project inputs changed' }
foreach ($entry in @(
    @{File='core_verdict.txt';Pattern='^HYD VARIABLE CORE PASS'},
    @{File='native_verdict.txt';Pattern='^HYD VARIABLE NATIVE INCREMENTAL BUILD PASS'},
    @{File='native_focal_verdict.txt';Pattern='^HYD VARIABLE NATIVE FOCAL PASS'},
    @{File='variable.focal.log';Pattern='^HYD VARIABLE NATIVE CUT RATING PASS'}
)) {
    if (-not (Select-String -LiteralPath (Join-Path $prior $entry.File) -Pattern $entry.Pattern -Quiet)) { throw "Missing prior marker $($entry.File)" }
}
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
foreach ($item in @(@{Name='engine';Path=$godot})) {
    $hash=[regex]::Matches((Get-Content -Raw -LiteralPath "$prior/$($item.Name).txt"),'(?i)\b[0-9a-f]{64}\b')
    if ($hash.Count -ne 1 -or (Get-FileHash -LiteralPath $item.Path -Algorithm SHA256).Hash -ne $hash[0].Value.ToUpperInvariant()) { throw "Prior $($item.Name) hash mismatch" }
}
$out=Join-Path $root ("worlds/scout_certifications/hydraulic_network_auto_"+(Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
$prior | Set-Content "$out/reuse_fixture.txt"
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
# Only the bounded Native sources above changed. Rebuild Native
# incrementally; never build the engine. SCons retains the existing cache.
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    $vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
    if (Test-Path -LiteralPath $vswhere) {
        $vs=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if ($vs) { & (Join-Path $vs 'Common7/Tools/Launch-VsDevShell.ps1') -Arch amd64 -HostArch amd64 -SkipAutomaticLocation }
    }
}
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue) -or -not (Get-Command scons -ErrorAction SilentlyContinue)) { throw 'Initialize existing MSVC Developer PowerShell and SCons first.' }
Set-Location $root
'HYD AUTO PRIOR VARIABLE CORE AND ENGINE REUSED PASS (Native incremental only)' | Tee-Object -FilePath "$out/reuse_verdict.txt"
Push-Location $out
try {
    $ErrorActionPreference='Continue'
    & cl.exe /nologo /Dsmall=char /std:c++20 /EHsc /O2 /W4 /WX "/I$root\native\src" "$root\tests\clean_hydraulics\test_hydraulic_variable_discharge.cpp" /Fe:variable_discharge.exe *> core.build.log
    if ($LASTEXITCODE -ne 0) { Get-Content core.build.log -Tail 60; throw 'HYD AUTO NATIVE BOUNDARY CORE BUILD FAIL' }
    & .\variable_discharge.exe *> core.log
    $coreRun=$LASTEXITCODE
    Get-Content core.log
    if ($coreRun -ne 0 -or -not (Select-String -LiteralPath core.log -Pattern '^HYD VARIABLE LOWER POCKET CORE PASS' -Quiet) -or -not (Select-String -LiteralPath core.log -Pattern '^HYD VARIABLE FRACTIONAL TERMINAL CORE PASS' -Quiet) -or -not (Select-String -LiteralPath core.log -Pattern '^HYD VARIABLE NATIVE BOUNDARY FOCAL PASS' -Quiet) -or -not (Select-String -LiteralPath core.log -Pattern '^HYD VARIABLE FINITE RESUME CORE PASS' -Quiet) -or -not (Select-String -LiteralPath core.log -Pattern '^HYD VARIABLE FINITE CUT CORE PASS' -Quiet) -or -not (Select-String -LiteralPath core.log -Pattern '^HYD VARIABLE FINITE OWNERSHIP CORE PASS' -Quiet) -or -not (Select-String -LiteralPath core.log -Pattern '^HYD VARIABLE FINITE COPLANAR CORE PASS' -Quiet) -or -not (Select-String -LiteralPath core.log -Pattern '^HYD VARIABLE FINITE OBLIQUE CORE PASS' -Quiet) -or -not (Select-String -LiteralPath core.log -Pattern '^HYD VARIABLE DISCHARGE CORE PASS' -Quiet)) { throw 'HYD AUTO NATIVE BOUNDARY CORE FAIL' }
} finally {
    Pop-Location
    $ErrorActionPreference='Stop'
}
'HYD AUTO NATIVE BOUNDARY CORE PASS' | Tee-Object -FilePath "$out/core_verdict.txt"
$ErrorActionPreference='Continue'
& scons -C native platform=windows target=template_debug "custom_api_file=$PWD\extension_api.json" -j8 *> "$out/native_build.log"
$build=$LASTEXITCODE
$ErrorActionPreference='Stop'
if ($build -ne 0) { Get-Content "$out/native_build.log" -Tail 80; throw "HYD AUTO NATIVE FAIL exit=$build" }
Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
'HYD AUTO NATIVE INCREMENTAL BUILD PASS' | Tee-Object -FilePath "$out/native_verdict.txt"
foreach ($case in @(
    @{Name='network';Script='test_hydraulic_auto_network.gd';Markers=@('HYD AUTO FRACTIONAL LEDGER FOCAL PASS','HYD AUTO STREAMING CACHE FOCAL PASS','HYD AUTO CREST BACKLOG FOCAL PASS','HYD AUTO UNCAPPED LINK FOCAL PASS','HYD AUTO DIAMOND FOCAL PASS','HYD AUTO CASCADE CHAIN FOCAL PASS','HYD AUTO EXTENDED CASCADE FOCAL PASS','HYD AUTO REVERSIBLE MERGE FOCAL PASS','HYD AUTO REMERGE FOCAL PASS','HYD AUTO INTERFACE FOCAL PASS','HYD AUTO RECIPROCAL PAIR FOCAL PASS')},
    @{Name='adapter';Script='test_hydraulic_auto_session.gd';Markers=@('HYD AUTO ADAPTER FOCAL PASS','HYD AUTO EAGER VISUAL FOCAL PASS','HYD AUTO PACING FOCAL PASS','HYD AUTO EARLY RECEIVER FOCAL PASS','HYD AUTO DOWNSTREAM SEED FOCAL PASS','HYD AUTO LOCAL CUT VISUAL FOCAL PASS','HYD AUTO MICROSCOPIC DELIVERY FOCAL PASS','HYD AUTO SURFACE GUARD FOCAL PASS','HYD AUTO REPLAY CORRIDOR FOCAL PASS','HYD AUTO REPLAY SOURCE FOCAL PASS','HYD AUTO CAPACITY PREFETCH FOCAL PASS','HYD AUTO LINK FLOW FOCAL PASS','HYD AUTO GEOMETRIC RECEIVER FOCAL PASS','HYD AUTO NATIVE GEOMETRIC REUSE FOCAL PASS','HYD AUTO REBOUND CUT FOCAL PASS','HYD AUTO CREST CACHE POLICY FOCAL PASS','HYD AUTO DOM CONTROL SEED FOCAL PASS','HYD AUTO RETAINED DOM FOCAL PASS')},
    @{Name='bank_recovery';Script='test_hydraulic_bank_recovery.gd';Markers=@('HYD AUTO CAPTURE RECOVERY FOCAL PASS','HYD AUTO BANK SECTION FOCAL PASS','HYD AUTO BANK CAP FOCAL PASS','HYD AUTO NATIVE BOUNDARY RECOVERY FOCAL PASS','HYD AUTO NATIVE BOUNDARY BINDING PASS','HYD AUTO FINITE CUT BINDING PASS','HYD AUTO FINITE RESUME BINDING PASS','HYD AUTO FRACTIONAL TERMINAL BINDING PASS','HYD AUTO LOWER CAPTURE FOCAL PASS')},
    @{Name='cut_recovery';Script='test_hydraulic_cut_recovery.gd';Markers=@('HYD AUTO CUT RECOVERY FOCAL PASS','HYD AUTO COMMITTED EXTENSION FOCAL PASS','HYD AUTO CREST WITNESS FOCAL PASS','HYD AUTO ADJACENT CREST FOCAL PASS','HYD AUTO SUBBAND RECONCILIATION FOCAL PASS','HYD AUTO DEFERRED NOMINATION FOCAL PASS')},
    @{Name='geometric_scout';Script='test_hydraulic_geometric_scout.gd';Markers=@('HYD GEOMETRIC SCOUT VALLEY PASS','HYD GEOMETRIC SCOUT GUARDS PASS')},
    @{Name='scout_batch';Script='test_hydraulic_scout_batch.gd';Markers=@('HYD SCOUT BATCH POLICY FOCAL PASS','HYD SCOUT BATCH MOTION FOCAL PASS','HYD SCOUT COLLIDER WAIT FOCAL PASS')}
)) {
    $focalLog=Join-Path $out ($case.Name+'.focal.log')
    $focalErr=Join-Path $out ($case.Name+'.focal.stderr.log')
    $argsList=@('--headless','--path','godot','--script',('res://tests/'+$case.Script))
    if ($case.Name -eq 'bank_recovery') { $argsList+=@('--','--native') }
    $f=Start-Process -FilePath $godot -ArgumentList $argsList -WorkingDirectory $root -RedirectStandardOutput $focalLog -RedirectStandardError $focalErr -PassThru
    if (-not $f.WaitForExit(60000)) { $f.Kill(); $f.WaitForExit(); throw "Auto focal timeout: $($case.Name)" }
    if ($f.ExitCode -ne 0 -or (Select-String -LiteralPath $focalErr -Pattern 'SCRIPT ERROR|Parse Error|HYD AUTO .*FAIL|HYD SCOUT BATCH FAIL' -Quiet)) { Get-Content -LiteralPath $focalLog -Tail 25; Get-Content -LiteralPath $focalErr -Tail 25; throw "Auto focal failed: $($case.Name)" }
    foreach ($marker in $case.Markers) {
        if (-not (Select-String -LiteralPath $focalLog -Pattern "^$marker" -Quiet)) { throw "Missing auto focal marker: $marker" }
    }
    Write-Host "HYD AUTO FOCAL PASS $($case.Name) markers=$($case.Markers.Count)"
}
'HYD AUTO NETWORK FOCALS PASS' | Tee-Object -FilePath "$out/focal_verdict.txt"
$flags=@{
    HYD_LAB_AUTO_NETWORK='1'
    HYD_LAB_GEOMETRIC_SCOUT=$(if ($GeometricScout) { '1' } else { '0' })
    HYD_LAB_AUTO_HISTORY=(Join-Path $out 'network_history.bin')
    HYD_LAB_BASIN_PRODUCER='implicit'
    HYD_LAB_NETWORK='1'
    HYD_LAB_ADAPTIVE_MOUTH='0'
    HYD_LAB_LOCAL_MOUTH='0'
    HYD_LAB_STORAGE_REVISION='1'
    HYD_LAB_VARIABLE_DISCHARGE='1'
    HYD_LAB_VARIABLE_REPLAY_LAST=$(if ($ReplayLast) { '1' } else { '0' })
    HYD_SCOUT_PACING=$(if ($NormalScout) { 'normal' } elseif ($ResponsiveScout) { 'turbo' } else { 'batch' })
    HYD_LAB_PHYSICAL_RATING='0'
    HYD_LAB_PHYSICAL_SURCHARGE='0'
    HYD_LAB_PHYSICAL_NETWORK='0'
    HYD_LAB_PHYSICAL_HEAD_SWEEP='0'
    HYD_LAB_EXPANDED_SHORELINE='0'
    HYD_LAB_BACKWATER='0'
    HYD_LAB_DYNAMIC_NETWORK='0'
    HYD_LAB_NETWORK_FIXTURE=$(if ($Synthetic) { '1' } else { '0' })
    HYD_LAB_NETWORK_MERGE_FIXTURE='0'
    HYD_LAB_NETWORK_MULTILINK_FIXTURE='0'
    HYD_LAB_NETWORK_AUTORUN=$(if ($Synthetic) { '1' } else { '0' })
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
    if (-not $p.HasExited -and -not (Select-String -LiteralPath $log -Pattern '^HYD_LAB READY\s*$' -Quiet)) { $p.Kill(); $p.WaitForExit(); throw 'Auto network lab startup timeout' }
    if (-not $p.HasExited) {
        if ($GeometricScout) { Write-Host 'HYD AUTO GEOMETRIC: primeiro Scout gravitacional; seguintes geometricos (roxo) com DOM e fallback gravitacional na mesma boca. Compare tempos, destinos, vazoes e conservacao.' }
        if ($Synthetic) { Write-Host 'HYD AUTO SINTETICO: fonte/Scout inicial automaticos; aguarde 4 bacias, 4 links e agua no receptor comum. Feche para salvar.' }
        elseif ($ReplayLast) { Write-Host 'HYD AUTO REPLAY REAL: lancamento inicial automatico, terreno natural seed 20261119, viewer fixo no corredor A-B-C. Nao aperte F9 nem P: a fonte liga automaticamente a 1000 L/s e 10x apos dois links A-B-C admitidos. P pausa/retoma depois; F8 e +/- ajustam. Observe as vazoes no HUD. Aguarde CASCATA A-B-C-D (1 L por link) ou geometria pendente persistente; feche para salvar.' }
        else { Write-Host 'HYD AUTO REAL: F9 uma vez; Scout antecipado apos o cume observado, perfil rosa e cume amarelo antes do corte final; receptor azul claro candidato. P liga fonte; transferencias so apos aceite; F8 10x, +/- 100 L/s. Scouts em lotes de passos 1/120s, orcamento adaptativo; -ResponsiveScout para priorizar camera; R repete rota pendente; C busca; X raio-X. Edicao de rede ainda bloqueada. Aguarde CASCATA A-B-C no HUD (1 L entregue por cada link); feche para salvar.' }
        $p.WaitForExit()
    }
    $run=$p.ExitCode
} finally {
    foreach ($name in $flags.Keys) { [Environment]::SetEnvironmentVariable($name,$old[$name],'Process') }
}
$flowLog="$out/link_flow.log"
New-Item -ItemType File -Path $flowLog -Force | Out-Null
Get-Content -LiteralPath $log | Where-Object { $_ -match '^HYD_LAB AUTO_LINK_FLOW ' } | Set-Content -LiteralPath $flowLog
Write-Host "FLOW=$flowLog"
$geometryLog="$out/scout_geometry.log"
New-Item -ItemType File -Path $geometryLog -Force | Out-Null
Get-Content -LiteralPath $log | Where-Object { $_ -match '^HYD_LAB (GEOMETRIC_|AUTO_EARLY_|AUTO_DOM_|AUTO_RECIPROCAL_|AUTO_CREST_CACHE_|AUTO_RECEIVER_REJECT|AUTO_CANDIDATE_(RIM|MOUTH)|AUTO_DOM_CONTROL_SEED|VARIABLE_CUT_PREFIX_DETAIL|VARIABLE_CUT_REJECT|VARIABLE_COMMITTED_CUTS|VARIABLE_OUTLET_SCAN.*|VARIABLE_CREST_CACHE_(?:OBSERVED|DEFER)|VARIABLE_SUBBAND_.*|AUTO_CONTROL_PENDING|VARIABLE_BANK_.*|VARIABLE_CAPTURE_.*|VARIABLE_LOWER_CAPTURE|VARIABLE_NATIVE_.*|AUTO_EXTENDED_CASCADE.*|AUTO_LINK PASS)' } | Set-Content -LiteralPath $geometryLog
Write-Host "GEOMETRY=$geometryLog"
$summary="$out/runtime_summary.log"
Get-Content -LiteralPath $log | Where-Object { $_ -match '^(HYD_LAB (WORLD_|LAUNCH PASS|GEOMETRIC_|SCOUT_RESULT|SCOUT_SPEED|SCOUT_COST|SCOUT_BATCH_PROGRESS|SCOUT_WATCHDOG_TIMEOUT|SCOUT_COLLIDER_WAIT_TIMEOUT|SCOUT_FAILURE|IMPLICIT_OVERFLOW_LAUNCH|IMPLICIT_OVERFLOW_REJECT|IMPLICIT_OVERFLOW_DEPARTURE|REST_CANDIDATE|IMPLICIT_FINAL|AUTO_(?!LINK_FLOW )|VARIABLE_ROUTE|VARIABLE_COMMITTED_CUTS|VARIABLE_OUTLET_SCAN.*|VARIABLE_CREST_CACHE_(?:OBSERVED|DEFER)|VARIABLE_SUBBAND_.*|VARIABLE_BANK_.*|VARIABLE_CAPTURE_.*|VARIABLE_LOWER_CAPTURE|VARIABLE_NATIVE_.*|VARIABLE_CUT_(REJECT|RECONCILED|WITNESS_DETAIL|PREFIX_DETAIL|RECOVERY.*)|INCONCLUSIVE)|V3_RUNTIME_CLEAN_CLOSE_PASS)' } | Set-Content -LiteralPath $summary
Write-Host "SUMMARY=$summary"
Write-Host "FULL_LOG=$log"
Write-Host "STDERR=$err"
Write-Host "HISTORY=$out/network_history.bin"
$ok=$run -eq 0 -and (Select-String -LiteralPath $log -Pattern '^V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
$session=Get-Content -LiteralPath $log | Where-Object { $_ -match '^HYD_LAB AUTO_SESSION ' } | Select-Object -Last 1
$history=Select-String -LiteralPath $log -Pattern '^HYD_LAB AUTO_HISTORY PASS .*conserved=true' -Quiet
$world=if ($Synthetic) { Select-String -LiteralPath $log -Pattern '^HYD_LAB WORLD_SYNTHETIC PASS fixture=DIAMOND' -Quiet } else { Select-String -LiteralPath $log -Pattern '^HYD_LAB WORLD_NORMAL PASS .*fixture=0' -Quiet }
$chain=Select-String -LiteralPath $log -Pattern '^HYD_LAB AUTO_CASCADE_CHAIN_CLOSE PASS .*conserved=true' -Quiet
$verdict=if (-not $ok) {'HYD AUTO RUNTIME FAIL'} elseif (($Synthetic -or $chain) -and $world -and $history -and $session -match '^HYD_LAB AUTO_SESSION PASS .*conserved=true .*no_authority=true') { if ($Synthetic) {'HYD AUTO SYNTHETIC CASCADE VISUAL PASS'} else {'HYD AUTO REAL CASCADE VISUAL PASS'} } else {'HYD AUTO CASCADE INCONCLUSIVE (inspect route/geometry markers)'}
$verdict | Tee-Object -FilePath "$out/runtime_verdict.txt"
if (-not $Synthetic) {
    $extended=Select-String -LiteralPath $log -Pattern '^HYD_LAB AUTO_EXTENDED_CASCADE_CLOSE PASS .*conserved=true' -Quiet
    $extendedVerdict=if ($ok -and $chain -and $extended -and $history -and $world -and $session -match '^HYD_LAB AUTO_SESSION PASS .*conserved=true .*no_authority=true') { 'HYD AUTO EXTENDED REAL CASCADE VISUAL PASS' } else { 'HYD AUTO EXTENDED REAL CASCADE INCONCLUSIVE (four distinct delivered basins required)' }
    $extendedVerdict | Tee-Object -FilePath "$out/extended_verdict.txt"
}
if ($GeometricScout) {
    $geometricLinks=@(Select-String -LiteralPath $log -Pattern '^HYD_LAB AUTO_LINK PASS .*scout_method=GEOMETRIC').Count
    $fallbacks=@(Select-String -LiteralPath $log -Pattern '^HYD_LAB GEOMETRIC_SCOUT_FALLBACK').Count
    $geoAB=Select-String -LiteralPath $log -Pattern '^HYD_LAB AUTO_LINK PASS .*from=1 to=2 .*scout_method=GEOMETRIC' -Quiet
    $geoBC=Select-String -LiteralPath $log -Pattern '^HYD_LAB AUTO_LINK PASS .*from=2 to=3 .*scout_method=GEOMETRIC' -Quiet
    $geoVerdict=if ($ok -and $chain -and $geoAB -and $geoBC) { 'HYD AUTO GEOMETRIC CASCADE OBSERVED' } else { 'HYD AUTO GEOMETRIC CASCADE INCONCLUSIVE' }
    "$geoVerdict links=$geometricLinks fallbacks=$fallbacks (compare exact A-B-C topology, capacities and timing to R9)" | Tee-Object -FilePath "$out/geometric_verdict.txt"
}
if (Select-String -LiteralPath $log -Pattern '^HYD_LAB AUTO_MERGE PASS' -Quiet) { Write-Host 'HYD AUTO RUNTIME MERGE OBSERVED' }
if (Select-String -LiteralPath $log -Pattern '^HYD_LAB AUTO_SPLIT PASS' -Quiet) { Write-Host 'HYD AUTO RUNTIME SPLIT OBSERVED' }
'HYD GENERAL NETWORK NOT QUALIFIED (arbitrary edited controls, unmatched reciprocal cuts, long-route remanso and DOM8C authority pending)'
if (-not $ok) { Get-Content -LiteralPath $err -Tail 60 }


# Terminal scrollback is not evidence. Preserve the complete run and a
# small causal diagnostic report independently of the console buffer.
$report=Join-Path $out 'diagnostic_report.log'
$lastFlow=@{}
$firstFlow=@{}
$peakSent=@{}
$peakRequest=@{}
$limits=@{}
foreach ($line in (Get-Content -LiteralPath $flowLog)) {
    if ($line -notmatch '\bedge=(\d+)\b') { continue }
    $edge=[int]$Matches[1]
    $lastFlow[$edge]=$line
    if (-not $firstFlow.ContainsKey($edge)) { $firstFlow[$edge]=$line }
    if ($line -match '\bsent_lps=([0-9.eE+\-]+)') {
        $sent=[double]::Parse($Matches[1],[Globalization.CultureInfo]::InvariantCulture)
        if (-not $peakSent.ContainsKey($edge) -or $sent -gt $peakSent[$edge]) { $peakSent[$edge]=$sent }
    }
    if ($line -match '\brequested_lps=([0-9.eE+\-]+)') {
        $requested=[double]::Parse($Matches[1],[Globalization.CultureInfo]::InvariantCulture)
        if (-not $peakRequest.ContainsKey($edge) -or $requested -gt $peakRequest[$edge]) { $peakRequest[$edge]=$requested }
    }
    if ($line -match '\bflow_limit=(\S+)') {
        $key="$edge/$($Matches[1])"
        if (-not $limits.ContainsKey($key)) { $limits[$key]=0 }
        $limits[$key]++
    }
}
$lastControls=@{}
$lastPending=@{}
$lastProgress=''
$events=[System.Collections.Generic.List[string]]::new()
foreach ($line in (Get-Content -LiteralPath $summary)) {
    if ($line -match '^HYD_LAB AUTO_CONTROL PASS basin=(\d+)') {
        $id=[int]$Matches[1]
        $lastControls[$id]=$line
        [void]$lastPending.Remove($id)
    } elseif ($line -match '^HYD_LAB AUTO_CONTROL_PENDING basin=(\d+)') {
        $lastPending[[int]$Matches[1]]=$line
    } elseif ($line -match '^HYD_LAB AUTO_PROGRESS ') {
        $lastProgress=$line
    }
    if ($line -match '^HYD_LAB (WORLD_|LAUNCH PASS|GEOMETRIC_SCOUT_(START|RESULT|FALLBACK)|GEOMETRIC_DOM|AUTO_EARLY_|AUTO_DOM_|AUTO_RECIPROCAL_|AUTO_CREST_CACHE_|AUTO_RECEIVER_REJECT|AUTO_BASIN PASS|AUTO_LINK PASS|AUTO_FIRST_DELIVERY PASS|AUTO_.*CASCADE.*PASS|AUTO_MERGE PASS|AUTO_SPLIT PASS|AUTO_HISTORY PASS|AUTO_SESSION |VARIABLE_OUTLET_SCAN_RESULT|VARIABLE_BANK_CREST(?:_REJECT)?|VARIABLE_CREST_CACHE_(?:OBSERVED|DEFER)|VARIABLE_SUBBAND_.*|AUTO_ROUTE_PENDING)') { $events.Add($line) }
}
$diagnostics=@(
    "SOURCE=$head"
    "EVIDENCE=$out"
    "VERDICT=$verdict"
    $(if (-not $Synthetic) { "EXTENDED=$extendedVerdict" })
    $(if ($GeometricScout) { "GEOMETRIC=$geoVerdict" })
    '--- CASCADE / DISCOVERY EVENTS ---'
    $events.ToArray()
    '--- LAST CONTROL AND PENDING REASON PER BASIN ---'
    $(foreach ($id in ((@($lastControls.Keys)+@($lastPending.Keys)) | Sort-Object -Unique)) {
        if ($lastControls.ContainsKey($id)) { $lastControls[$id] }
        if ($lastPending.ContainsKey($id)) { $lastPending[$id] }
    })
    '--- LINK FLOW: PEAK AND LAST OBSERVED SAMPLE PER EDGE ---'
    $(foreach ($edge in $lastFlow.Keys | Sort-Object) {
        "edge=$edge peak_sent_lps=$($peakSent[$edge]) peak_requested_lps=$($peakRequest[$edge])"
        $firstFlow[$edge]
        $lastFlow[$edge]
    })
    $(foreach ($key in $limits.Keys | Sort-Object) { "flow_limit_samples $key=$($limits[$key])" })
    '--- LAST PROGRESS ---'
    $lastProgress
    '--- LAST GEOMETRIC REJECTIONS (complete series in GEOMETRY) ---'
    $(Get-Content -LiteralPath $geometryLog | Where-Object { $_ -match 'VARIABLE_CUT_REJECT|VARIABLE_CAPTURE_LIMIT|VARIABLE_OUTLET_SCAN_RESULT|VARIABLE_BANK_CREST(?:_REJECT)?|VARIABLE_CREST_CACHE_(?:OBSERVED|DEFER)|VARIABLE_SUBBAND_.*|AUTO_CONTROL_PENDING|VARIABLE_CUT_PREFIX_DETAIL' } | Select-Object -Last 12)
    "SUMMARY=$summary"
    "FLOW=$flowLog"
    "GEOMETRY=$geometryLog"
    "FULL_LOG=$log"
    "STDERR=$err"
    "HISTORY=$out/network_history.bin"
)
$diagnostics | Set-Content -LiteralPath $report -Encoding utf8
Write-Host 'HYD AUTO FINAL STATUS (complete report on disk)'
foreach ($edge in $lastFlow.Keys | Sort-Object) { Write-Host $lastFlow[$edge] }
foreach ($id in $lastPending.Keys | Sort-Object) { Write-Host $lastPending[$id] }
Write-Host $session
Write-Host "DIAGNOSTIC_REPORT=$report"
Write-Host 'Envie diagnostic_report.log como arquivo; runtime.log e scout_geometry.log preservam o historico completo.'
