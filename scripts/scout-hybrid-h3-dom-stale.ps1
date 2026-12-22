param([Parameter(Mandatory=$true)][string]$GodotExe, [switch]$ReuseNative)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$out = Join-Path $PWD ("worlds/scout_certifications/hybrid_h3_dom_stale_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
git rev-parse HEAD | Set-Content "$out/source.txt"
git status --porcelain | Add-Content "$out/source.txt"
Write-Host "EVIDENCE=$out"
$godot = (Resolve-Path $GodotExe).Path
Get-FileHash $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
if (-not $ReuseNative) {
$ErrorActionPreference = 'Continue'
& scons -C native platform=windows target=template_debug "custom_api_file=$PWD\extension_api.json" -j8 *> "$out/native_build.log"
$build = $LASTEXITCODE
$ErrorActionPreference = 'Stop'
if ($build -ne 0) { Get-Content "$out/native_build.log" -Tail 80; Write-Host "P_TRAJECTORY_MATRIX FAIL native=$build"; exit 1 }
 } else { Write-Host "Reusing existing Native DLL; verify source and prior build receipt." }
Get-FileHash godot/bin/sandbox_native.windows.template_debug.x86_64.dll -Algorithm SHA256 | Out-File "$out/dll.txt"
$log = Join-Path $out 'runtime.log'
$err = Join-Path $out 'runtime.stderr.log'
$p = Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--path','godot','--script','res://tests/test_scout_hybrid_h3_dom_stale.gd') -WorkingDirectory $PWD.Path -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
if (-not $p.WaitForExit(300000)) { $p.Kill(); $p.WaitForExit(); $run = -1 } else { $run = $p.ExitCode }
Get-Content $log | Where-Object { $_ -match 'P_TRAJECTORY|H3_DOM_|CLOSE|SAVE' }
$ok = $run -eq 0 -and (Select-String -Path $log -SimpleMatch 'P_TRAJECTORY_MATRIX PASS' -Quiet) -and (Select-String -Path $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -Path $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
foreach ($case in @('A1','A2','B1','FIRST_READY','P2','DISCOVERY_ACTIVE','EDIT_ACCEPTED','STALE_REJECTED','MOTION_STOPPED','P4','DOMAIN_INVALIDATED','DESTINATION_REJECTED','AUTO_DRAIN','P5')) {
    $ok = $ok -and (Select-String -Path $log -SimpleMatch "P_TRAJECTORY $case PASS" -Quiet)
}
$verdict = if ($ok) { 'P_TRAJECTORY_MATRIX PASS candidate' } else { "P_TRAJECTORY_MATRIX FAIL exit=$run" }
$verdict | Set-Content "$out/verdict.txt"
Write-Host $verdict
if (-not $ok) { Get-Content $err; exit 1 }
