# CI-only portable toolchain. No installer, setup script, or policy change.
$ErrorActionPreference='Stop'
$PSNativeCommandUseErrorActionPreference=$false
Set-Location (Join-Path $PSScriptRoot '..')
$out=Join-Path $PWD.Path 'ci-hydraulic-r15-evidence'
New-Item -ItemType Directory -Force $out | Out-Null
$log=Join-Path $out 'portable_toolchain.log'
$dir=Join-Path $env:RUNNER_TEMP "hydraulic-r15-portable-$env:GITHUB_RUN_ID-$env:GITHUB_RUN_ATTEMPT"
New-Item -ItemType Directory -Force $dir | Out-Null
$sw=[Diagnostics.Stopwatch]::StartNew()
$pythonUrl='https://www.python.org/ftp/python/3.12.10/python-3.12.10-embed-amd64.zip'
# Python.org release SBOM and PyPI wheel metadata, pinned independently.
$pythonHash='4acbed6dd1c744b0376e3b1cf57ce906f9dc9e95e68824584c8099a63025a3c3'
$wheelHash='a4c3b434330e2d7d975002fd6783284ba348bf394db94c8f83fdc5bf69cdb8d7'
$zip=Join-Path $dir 'python.zip'
$wheel=Join-Path $dir 'SCons-4.8.1-py3-none-any.whl'
try {
    Invoke-WebRequest -Uri $pythonUrl -OutFile $zip -TimeoutSec 120
    if ((Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant() -ne $pythonHash) { throw 'Portable CPython archive hash mismatch' }
    "python_zip_sha256=$pythonHash" | Tee-Object -FilePath $log -Append
    $meta=Invoke-RestMethod -Uri 'https://pypi.org/pypi/SCons/4.8.1/json' -TimeoutSec 60
    $item=@($meta.urls | Where-Object { $_.filename -ceq 'SCons-4.8.1-py3-none-any.whl' -and $_.digests.sha256 -ceq $wheelHash })
    if ($item.Count -ne 1 -or ([uri]$item[0].url).Scheme -ne 'https' -or ([uri]$item[0].url).Host -ne 'files.pythonhosted.org') { throw 'SCons wheel metadata hash/source mismatch' }
    Invoke-WebRequest -Uri $item[0].url -OutFile $wheel -TimeoutSec 120
    if ((Get-FileHash -LiteralPath $wheel -Algorithm SHA256).Hash.ToLowerInvariant() -ne $wheelHash) { throw 'SCons wheel hash mismatch' }
    "scons_wheel_sha256=$wheelHash" | Tee-Object -FilePath $log -Append
    $pyDir=Join-Path $dir 'python'
    $wheelDir=Join-Path $pyDir 'SConsLib'
    [IO.Compression.ZipFile]::ExtractToDirectory($zip,$pyDir)
    [IO.Compression.ZipFile]::ExtractToDirectory($wheel,$wheelDir)
    $pth=Join-Path $pyDir 'python312._pth'
    if (-not (Test-Path -LiteralPath $pth) -or -not (Test-Path -LiteralPath "$wheelDir/SCons/Script/__init__.py")) { throw 'Unexpected portable package layout' }
    $privatePaths=@(Get-Content -LiteralPath $pth) + @('SConsLib')
    Set-Content -LiteralPath $pth -Value $privatePaths -Encoding ascii
    $python=Join-Path $pyDir 'python.exe'
    & $python -c 'import sys,struct,SCons; print(sys.version); print(SCons.__version__); assert sys.version_info[:3]==(3,12,10) and sys.platform=="win32" and struct.calcsize("P")==8 and SCons.__version__=="4.8.1"' *> "$out/portable_probe.log"
    if ($LASTEXITCODE -ne 0) { Get-Content "$out/portable_probe.log"; throw 'Portable Python/SCons version probe failed' }
    & $python -c 'from SCons.Script import main; main()' --version *> "$out/portable_scons.log"
    if ($LASTEXITCODE -ne 0) { Get-Content "$out/portable_scons.log"; throw 'Portable SCons CLI probe failed' }
    Get-Content "$out/portable_scons.log"
    "HYD_R15_PYTHON_EXE=$python" | Out-File -FilePath $env:GITHUB_ENV -Encoding utf8 -Append
    'HYD R15 PORTABLE TOOLCHAIN PASS python=3.12.10 scons=4.8.1 sha256_verified=true no_install=true' | Tee-Object -FilePath $log -Append
} catch {
    $_ | Out-String | Out-File $log -Append
    throw
} finally {
    "HYD CI TIMING phase=portable_toolchain elapsed_ms=$($sw.ElapsedMilliseconds)" | Tee-Object -FilePath $log -Append
}
exit 0
