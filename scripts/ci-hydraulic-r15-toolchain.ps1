# Read-only discovery of tools accessible to the current Windows CPU runner.
$ErrorActionPreference='Stop'
$PSNativeCommandUseErrorActionPreference=$false
Set-Location (Join-Path $PSScriptRoot '..')
$out=Join-Path $PWD.Path 'ci-hydraulic-r15-evidence'
New-Item -ItemType Directory -Force $out | Out-Null
$log=Join-Path $out 'toolchain_discovery.log'
"runner=$env:RUNNER_NAME" | Tee-Object -FilePath $log
$scons=$null
foreach ($c in @(Get-Command scons.exe -All -CommandType Application -ErrorAction SilentlyContinue)) {
    try {
        $version=& $c.Source --version 2>&1
        if ($LASTEXITCODE -eq 0) { $scons=$c.Source; $version | Out-File $log -Append; break }
    } catch { "SCons candidate unavailable: $($c.Source)" | Out-File $log -Append }
}
$paths=[System.Collections.Generic.List[string]]::new()
foreach ($name in @('python.exe','python3.exe','py.exe')) {
    foreach ($c in @(Get-Command $name -All -CommandType Application -ErrorAction SilentlyContinue)) {
        if ($c.Source -notmatch '\\WindowsApps\\') { $paths.Add($c.Source) }
    }
}
foreach ($k in @('HKLM:\SOFTWARE\Python\PythonCore','HKCU:\SOFTWARE\Python\PythonCore')) {
    if (Test-Path $k) {
        foreach ($v in @(Get-ChildItem $k -ErrorAction SilentlyContinue)) {
            $p=Join-Path $v.PSPath 'InstallPath'
            if (Test-Path $p) {
                $key=Get-Item $p
                $exe=$key.GetValue('ExecutablePath')
                $dir=$key.GetValue('')
                if ($exe) { $paths.Add([string]$exe) }
                elseif ($dir) { $paths.Add((Join-Path $dir 'python.exe')) }
            }
        }
    }
}
foreach ($dir in @("$env:LOCALAPPDATA\Programs\Python","$env:ProgramFiles","$env:SystemDrive\","$env:RUNNER_TOOL_CACHE\Python")) {
    if (Test-Path -LiteralPath $dir) {
        foreach ($p in @(Get-ChildItem -LiteralPath $dir -Directory -ErrorAction SilentlyContinue | Where-Object { $_.Name -like 'Python*' -or ($dir -eq "$env:RUNNER_TOOL_CACHE\Python" -and $_.Name -match '^\d+\.\d+') })) {
            $paths.Add((Join-Path $p.FullName 'python.exe'))
            $paths.Add((Join-Path $p.FullName 'x64/python.exe'))
        }
    }
}
$paths.Add("$env:SystemDrive\msys64\ucrt64\bin\python.exe")
$python=$null
foreach ($p in @($paths | Select-Object -Unique)) {
    if (-not (Test-Path -LiteralPath $p)) { continue }
    try {
        $pre=@()
        if ((Split-Path $p -Leaf) -eq 'py.exe') { $pre=@('-3') }
        $answer=@(& $p @pre -c 'import sys,struct; assert sys.platform=="win32" and struct.calcsize("P")==8 and sys.version_info>=(3,9); print(sys.executable)' 2>&1)
        if ($LASTEXITCODE -eq 0 -and $answer.Count -eq 1 -and (Test-Path -LiteralPath ([string]$answer[0]))) {
            $python=[string]$answer[0]
            break
        }
    } catch { "Python candidate unavailable: $p" | Out-File $log -Append }
}
if ($scons) {
    "HYD_R15_SCONS_EXE=$scons" | Out-File -FilePath $env:GITHUB_ENV -Encoding utf8 -Append
    "existing_scons=$scons" | Tee-Object -FilePath $log -Append
}
if ($python) {
    "HYD_R15_PYTHON_EXE=$python" | Out-File -FilePath $env:GITHUB_ENV -Encoding utf8 -Append
    "existing_python=$python" | Tee-Object -FilePath $log -Append
}
$needs=(-not $scons -and -not $python)
"needs_python=$($needs.ToString().ToLowerInvariant())" | Tee-Object -FilePath $log -Append | Out-File -FilePath $env:GITHUB_OUTPUT -Encoding utf8 -Append

# A negative executable probe is expected; the discovery result is in GITHUB_OUTPUT.
# Prevent the Actions PowerShell wrapper from inheriting a probe's exit code.
exit 0
