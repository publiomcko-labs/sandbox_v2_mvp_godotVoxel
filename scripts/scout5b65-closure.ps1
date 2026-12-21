param([Parameter(Mandatory=$true)][string]$GodotExe, [switch]$ReuseNative)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$out = Join-Path $PWD ("worlds/scout_certifications/5b65_closure_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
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
if ($build -ne 0) { Write-Host "I_CLOSURE_MATRIX FAIL native=$build"; exit 1 }
 } else { Write-Host "Reusing existing Native DLL; verify source and prior build receipt." }
Get-FileHash godot/bin/sandbox_native.windows.template_debug.x86_64.dll -Algorithm SHA256 | Out-File "$out/dll.txt"
$log = Join-Path $out 'runtime.log'
$err = Join-Path $out 'runtime.stderr.log'
$p = Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--path','godot','--script','res://tests/test_scout5b65_closure.gd') -WorkingDirectory $PWD.Path -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
if (-not $p.WaitForExit(720000)) { $p.Kill(); $p.WaitForExit(); $run = -1 } else { $run = $p.ExitCode }
Get-Content $log | Where-Object { $_ -match 'I_CLOSURE|CLOSE|SAVE' }
$ok = $run -eq 0 -and (Select-String -Path $log -SimpleMatch 'I_CLOSURE_MATRIX PASS' -Quiet) -and (Select-String -Path $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -Path $err -Pattern 'SCRIPT ERROR|V3_RUNTIME_FAIL' -Quiet))
foreach ($case in @('P1','P1_STOCK','P2','R1','R2','R3','R_WAIT','R_BYTES','R4','R_RESUME','I_EDIT','I_STALE','I_STOCK','P5')) {
    $ok = $ok -and (Select-String -Path $log -SimpleMatch "I_CLOSURE $case PASS" -Quiet)
}
$verdict = if ($ok) { 'I_CLOSURE_MATRIX PASS candidate' } else { "I_CLOSURE_MATRIX FAIL exit=$run" }
$verdict | Set-Content "$out/verdict.txt"
Write-Host $verdict
if (-not $ok) { Get-Content $err; exit 1 }
