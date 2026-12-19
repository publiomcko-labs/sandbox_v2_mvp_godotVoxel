param([switch]$SkipNative)
$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
$root=(Get-Location).Path
if ((git branch --show-current) -ne 'exp/v3-clean-hydraulics') {throw 'Wrong branch'}
if (Get-Process -Name 'godot*' -ErrorAction SilentlyContinue) {throw 'Close Godot first'}
$out=Join-Path $root ('worlds/dom6_f4c/'+(Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
$tests=@(Get-Item 'tests/clean_hydraulics/test_adaptive_faces.cpp'; Get-Item 'tests/clean_hydraulics/test_adaptive.cpp'; Get-Item 'tests/clean_hydraulics/test_boundary_contract.cpp'; Get-Item 'tests/clean_hydraulics/test_boundary.cpp'; Get-Item 'tests/clean_hydraulics/test_capacity_contract.cpp'; Get-Item 'tests/clean_hydraulics/test_capacity.cpp'; Get-Item 'tests/clean_hydraulics/test_contract.cpp'; Get-Item 'tests/clean_hydraulics/test_demand_compaction.cpp'; Get-Item 'tests/clean_hydraulics/test_demand.cpp'; Get-Item 'tests/clean_hydraulics/test_dependencies.cpp'; Get-Item 'tests/clean_hydraulics/test_discovery_contract.cpp'; Get-Item 'tests/clean_hydraulics/test_discovery.cpp'; Get-Item 'tests/clean_hydraulics/test_extension.cpp'; Get-Item 'tests/clean_hydraulics/test_field_adapter.cpp'; Get-Item 'tests/clean_hydraulics/test_frontier.cpp'; Get-Item 'tests/clean_hydraulics/test_geometry.cpp'; Get-Item 'tests/clean_hydraulics/test_incremental_cleanup.cpp'; Get-Item 'tests/clean_hydraulics/test_incremental_probe.cpp'; Get-Item 'tests/clean_hydraulics/test_inverse.cpp'; Get-Item 'tests/clean_hydraulics/test_lifecycle_contract.cpp'; Get-Item 'tests/clean_hydraulics/test_lifecycle.cpp'; Get-Item 'tests/clean_hydraulics/test_mouth.cpp'; Get-Item 'tests/clean_hydraulics/test_ownership.cpp'; Get-Item 'tests/clean_hydraulics/test_path.cpp'; Get-Item 'tests/clean_hydraulics/test_probe_telemetry.cpp'; Get-Item 'tests/clean_hydraulics/test_publication.cpp'; Get-Item 'tests/clean_hydraulics/test_queue_batch.cpp'; Get-Item 'tests/clean_hydraulics/test_queue_cache.cpp'; Get-Item 'tests/clean_hydraulics/test_snapshot_cache.cpp'; Get-Item 'tests/clean_hydraulics/test_snapshot_probe.cpp')
if($tests.Count -ne 30){throw "Expected 30 tests, got $($tests.Count)"}
foreach($test in $tests){
 $exe=Join-Path $out ($test.BaseName+'.exe')
 & cl /nologo /std:c++20 /EHsc /W4 /WX /I native/src $test.FullName "/Fo$out\$($test.BaseName).obj" "/Fe$exe"
 if($LASTEXITCODE -ne 0){throw "Compile failed $test"}
 & $exe | Tee-Object -FilePath (Join-Path $out ($test.BaseName+'.log'))
 if($LASTEXITCODE -ne 0){throw "Test failed $test"}
}
if(-not $SkipNative){& scons -C native platform=windows target=template_debug "custom_api_file=$root\extension_api.json" -j8; if($LASTEXITCODE -ne 0){throw 'Native build failed'}}
foreach($test in @('test_domain_observer','test_domain_incremental_observer','test_domain_incremental_cleanup')){
 & .\.tools\godot.exe --headless --path godot --script "res://tests/$test.gd" 2>&1 | Tee-Object -FilePath (Join-Path $out "$test.log")
 if($LASTEXITCODE -ne 0){throw "Godot test failed $test"}
 $raw=Get-Content (Join-Path $out "$test.log") -Raw
 if($raw -match 'SCRIPT ERROR|Parse Error|\bFAIL\b' -or $raw -notmatch '\bPASS\b'){throw "Invalid Godot evidence $test"}
}
foreach($mode in @('DOM6C1','DOM6C2','DOM6D3C')){
 $before=@(Get-ChildItem worlds/geo_certifications -Recurse -Filter "$mode.log" | ForEach-Object FullName)
 & powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\geo-certification.ps1 -Mode $mode
 if($LASTEXITCODE -ne 0){throw "Certification failed $mode"}
 $logs=@(Get-ChildItem worlds/geo_certifications -Recurse -Filter "$mode.log" | Where-Object FullName -notin $before)
 if($logs.Count -ne 1){throw "Expected one log $mode"}
 Copy-Item $logs[0].FullName (Join-Path $out "$mode.log")
 $raw=Get-Content $logs[0].FullName -Raw
 if($raw -notmatch "HYD_AUTO_SUMMARY scenario=$mode status=PASS" -or $raw -notmatch 'V3_RUNTIME_CLEAN_CLOSE_PASS'){throw "Invalid evidence $mode"}
 if($mode -eq 'DOM6D3C'){
  if([regex]::Matches($raw,'DOM6D3F4C_COMPLETE width=').Count -ne 12 -or $raw -notmatch 'DOM6D3F4C_METRICS completed=12 .*over_target=0'){throw 'Incomplete matrix'}
 }
}
'MSVC=30/30 GODOT=3/3 REAL=3/3 MATRIX=12/12 PASS' | Set-Content (Join-Path $out 'verdict.txt')
Write-Host "F4C PASS: $out"


