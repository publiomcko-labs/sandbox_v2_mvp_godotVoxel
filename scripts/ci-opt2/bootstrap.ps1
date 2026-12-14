$ErrorActionPreference = 'Stop'
# Use machine-readable tools only; no traversal of personal profiles, no system policy change.
$python = Get-Command python.exe -ErrorAction SilentlyContinue
if (-not $python) {
    $candidates = @()
    foreach ($key in @(Get-ChildItem 'HKLM:\SOFTWARE\Python\PythonCore' -ErrorAction SilentlyContinue)) {
        $p = Get-ItemProperty (Join-Path $key.PSPath 'InstallPath') -ErrorAction SilentlyContinue
        if ($p.ExecutablePath) { $candidates += $p.ExecutablePath }
    }
    $candidates += @(Get-ChildItem 'C:\Program Files\Python*\python.exe','C:\Python*\python.exe' -File -ErrorAction SilentlyContinue | ForEach-Object FullName)
    foreach ($p in $candidates) {
        if (Test-Path -LiteralPath $p -PathType Leaf) { $python = Get-Item -LiteralPath $p; break }
    }
}
if ($python) {
    $exe = if ($python.Source) {$python.Source} else {$python.FullName}
    $dir = Split-Path -Parent $exe
} else {
    # Job-local official embeddable interpreter, pinned SHA256 from python.org SPDX.
    # No setup.ps1, no installer, no change to execution policy or machine PATH.
    $dir = Join-Path $env:RUNNER_TEMP 'ci-opt2-python-3.12.10'
    if (Test-Path -LiteralPath $dir) { throw 'Unexpected existing bootstrap directory' }
    $zip = Join-Path $env:RUNNER_TEMP 'ci-opt2-python-3.12.10.zip'
    Invoke-WebRequest -Uri 'https://www.python.org/ftp/python/3.12.10/python-3.12.10-embed-amd64.zip' -OutFile $zip
    if ((Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant() -ne '4acbed6dd1c744b0376e3b1cf57ce906f9dc9e95e68824584c8099a63025a3c3') { throw 'Python ZIP SHA256 mismatch' }
    Expand-Archive -LiteralPath $zip -DestinationPath $dir
    $exe = Join-Path $dir 'python.exe'
    # The embedded runtime requires an explicit import path for project scripts.
    Add-Content -LiteralPath (Join-Path $dir 'python312._pth') -Value (Join-Path $env:GITHUB_WORKSPACE 'scripts\ci-opt2') -Encoding ascii
    Write-Host 'CI_OPT2_PYTHON_BOOTSTRAP_PINNED'
}
& $exe -c "import sys,ssl,zipfile,subprocess; assert sys.version_info >= (3,10); print(sys.version)"
if ($LASTEXITCODE -ne 0) { throw 'Python preflight failed' }
Add-Content -LiteralPath $env:GITHUB_PATH -Value $dir -Encoding utf8
$gh = Get-Command gh.exe -ErrorAction SilentlyContinue
if (-not $gh) {
    $p = 'C:\Program Files\GitHub CLI\gh.exe'
    if (Test-Path -LiteralPath $p) { $gh = Get-Item -LiteralPath $p }
}
if ($gh) {
    $p = if ($gh.Source) {$gh.Source} else {$gh.FullName}
    & $p --version
    Add-Content -LiteralPath $env:GITHUB_PATH -Value (Split-Path -Parent $p) -Encoding utf8
} else { Write-Host 'GH_CLI_UNAVAILABLE: using authenticated Python REST transport' }

$git = (Get-Command git.exe -ErrorAction Stop).Source
Add-Content -LiteralPath $env:GITHUB_ENV -Value ('CI_OPT2_GIT='+$git) -Encoding utf8
