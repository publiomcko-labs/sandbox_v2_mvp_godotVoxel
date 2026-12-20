$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$stamp = Get-Date -Format 'yyyyMMdd_HHmmss_fff'
$out = Join-Path $PWD "worlds/scout_certifications/$stamp"
New-Item -ItemType Directory -Path $out -Force | Out-Null
git rev-parse HEAD | Set-Content "$out/source.txt"
git status --porcelain | Add-Content "$out/source.txt"
$inventory = @(
    'test_capacity.cpp',
    'test_capacity_contract.cpp',
    'test_dom7_publication_adapter.cpp',
    'test_dom7_real_publication.cpp',
    'test_ledger.cpp',
    'test_ledger_admission.cpp',
    'test_ledger_admission_stress.cpp',
    'test_ledger_delivery.cpp',
    'test_ledger_dispatch.cpp',
    'test_ledger_redistribution.cpp',
    'test_ledger_topology_commitments.cpp',
    'test_ledger_topology_stress.cpp',
    'test_ledger_transfer.cpp',
    'test_publication.cpp',
    'test_scout_arbitration.cpp',
    'test_scout_arc.cpp',
    'test_scout_availability.cpp',
    'test_scout_budget.cpp',
    'test_scout_contact.cpp',
    'test_scout_contact_candidate.cpp',
    'test_scout_continuity.cpp',
    'test_scout_contract.cpp',
    'test_scout_controller.cpp',
    'test_scout_controller_contact.cpp',
    'test_scout_controller_impact.cpp',
    'test_scout_controller_response.cpp',
    'test_scout_controller_slide.cpp',
    'test_scout_controller_supported.cpp',
    'test_scout_controller_transition.cpp',
    'test_scout_crossing.cpp',
    'test_scout_dependencies.cpp',
    'test_scout_destination.cpp',
    'test_scout_dispatch.cpp',
    'test_scout_dispatch_resources.cpp',
    'test_scout_dispatch_retry.cpp',
    'test_scout_dom.cpp',
    'test_scout_dom_version.cpp',
    'test_scout_epoch.cpp',
    'test_scout_first_impact.cpp',
    'test_scout_fluid_properties.cpp',
    'test_scout_geo.cpp',
    'test_scout_geo7_owned.cpp',
    'test_scout_job.cpp',
    'test_scout_job_destination.cpp',
    'test_scout_ledger_destination.cpp',
    'test_scout_ledger_level.cpp',
    'test_scout_ledger_version.cpp',
    'test_scout_material_identity.cpp',
    'test_scout_motion.cpp',
    'test_scout_mouth.cpp',
    'test_scout_mouth_identity.cpp',
    'test_scout_mouth_queue.cpp',
    'test_scout_mouth_source.cpp',
    'test_scout_normal.cpp',
    'test_scout_path.cpp',
    'test_scout_planar_support.cpp',
    'test_scout_receiver.cpp',
    'test_scout_receiver_arc.cpp',
    'test_scout_receiver_segment.cpp',
    'test_scout_receiver_slide.cpp',
    'test_scout_recovery_slide.cpp',
    'test_scout_rest.cpp',
    'test_scout_resume.cpp',
    'test_scout_retry.cpp',
    'test_scout_scheduler.cpp',
    'test_scout_section.cpp',
    'test_scout_sink.cpp',
    'test_scout_sink_arc.cpp',
    'test_scout_slide.cpp',
    'test_scout_slide_admission.cpp',
    'test_scout_slide_step.cpp',
    'test_scout_snapshot.cpp',
    'test_scout_step.cpp',
    'test_scout_subdivision.cpp',
    'test_scout_support.cpp',
    'test_scout_support_world.cpp',
    'test_scout_transition.cpp',
    'test_scout_trilinear_impact.cpp'
)
$tests = @($inventory | ForEach-Object { Get-Item (Join-Path 'tests/clean_hydraulics' $_) })
$results = @()
foreach ($test in $tests) {
    $exe = Join-Path $out ($test.BaseName + '.exe')
    $obj = Join-Path $out ($test.BaseName + '.obj')
    $log = Join-Path $out ($test.BaseName + '.log')
    $ErrorActionPreference = 'Continue'
    & cl.exe /nologo /std:c++20 /EHsc /O2 /W4 /WX /I native/src $test.FullName "/Fe:$exe" "/Fo:$obj" *> $log
    $build = $LASTEXITCODE
    $run = -1
    if ($build -eq 0) {
        & $exe *>> $log
        $run = $LASTEXITCODE
    }
    $ErrorActionPreference = 'Stop'
    $status = if ($build -eq 0 -and $run -eq 0) { 'PASS' } else { 'FAIL' }
    $results += [pscustomobject]@{test=$test.BaseName;build=$build;run=$run;status=$status}
    Write-Host "$($test.BaseName) $status"
}
$results | Export-Csv "$out/results.csv" -NoTypeInformation
$passed = @($results | Where-Object status -eq 'PASS').Count
$status = if ($passed -eq $tests.Count) { 'PASS' } else { 'FAIL' }
$verdict = "SCOUT5B4_R5 $status cases=$passed/$($tests.Count) compiler=cl.exe"
$verdict | Set-Content "$out/verdict.txt"
Write-Host "CORE $status cases=$passed/$($tests.Count)"
Write-Host "EVIDENCE=$out"
$godot = (Resolve-Path .tools/godot.exe).Path
$godotPassed = 0
foreach ($case in @('test_scout_observer','test_scout_observer_states','test_scout_fluid_binding')) {
    $log = Join-Path $out "$case.log"
    $err = Join-Path $out "$case.stderr.log"
    $process = Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script',"res://tests/$case.gd") -WorkingDirectory $PWD.Path -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
    if (-not $process.WaitForExit(120000)) {
        $process.Kill()
        $process.WaitForExit()
        $run = -1
    } else { $run = $process.ExitCode }
    Write-Host "$case exit=$run"
    $marker = if ($case -eq 'test_scout_observer') { 'GEO7_E9_SCOUT PASS' } elseif ($case -eq 'test_scout_observer_states') { 'SCOUT5B36_R2 PASS' } else { 'SCOUT_FLUID_BINDING PASS liquids=2' }
    if ($run -eq 0 -and (Select-String -Path $log -SimpleMatch $marker -Quiet)) { $godotPassed++ }
}
Get-FileHash godot/bin/sandbox_native.windows.template_debug.x86_64.dll -Algorithm SHA256 | Format-List | Out-File "$out/dll.txt"
$final = if ($status -eq 'PASS' -and $godotPassed -eq 3) { 'PASS' } else { 'FAIL' }
$verdict = "SCOUT5B4_R5 $final core=$passed/$($tests.Count) godot=$godotPassed/3"
$verdict | Set-Content "$out/verdict.txt"
Write-Host $verdict
if ($final -ne 'PASS') { exit 1 }
