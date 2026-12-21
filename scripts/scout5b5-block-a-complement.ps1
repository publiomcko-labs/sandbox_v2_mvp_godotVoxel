param([Parameter(Mandatory=$true)][string]$GodotExe, [switch]$ReuseNative)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$out = Join-Path $PWD ("worlds/scout_certifications/block_a_complement_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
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
if ($build -ne 0) { Write-Host "R5_BLOCK_A_COMPLEMENT FAIL native=$build"; exit 1 }
 } else { Write-Host "Reusing existing Native DLL; verify source and prior build receipt." }
Get-FileHash godot/bin/sandbox_native.windows.template_debug.x86_64.dll -Algorithm SHA256 | Out-File "$out/dll.txt"
$log = Join-Path $out 'runtime.log'
$err = Join-Path $out 'runtime.stderr.log'
$p = Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--path','godot','--script','res://tests/test_r5_producers_complement.gd') -WorkingDirectory $PWD.Path -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
if (-not $p.WaitForExit(240000)) { $p.Kill(); $p.WaitForExit(); $run = -1 } else { $run = $p.ExitCode }
Get-Content $log | Where-Object { $_ -match 'R5_A|CLOSE|SAVE' }
$ok = $run -eq 0 -and (Select-String -Path $log -SimpleMatch 'R5_A_COMPLEMENT PASS' -Quiet) -and (Select-String -Path $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -Path $err -Pattern 'SCRIPT ERROR|V3_RUNTIME_FAIL' -Quiet))
foreach ($case in @('A1','A2','A2_HIDDEN','A2_CAPACITY','A6_REAL_EDIT','A7_DRAIN')) {
    $ok = $ok -and (Select-String -Path $log -SimpleMatch "R5_A $case PASS" -Quiet)
}
$verdict = if ($ok) { 'R5_BLOCK_A_COMPLEMENT PASS candidate' } else { "R5_BLOCK_A_COMPLEMENT FAIL exit=$run" }
$verdict | Set-Content "$out/verdict.txt"
Write-Host $verdict
if (-not $ok) { exit 1 }
