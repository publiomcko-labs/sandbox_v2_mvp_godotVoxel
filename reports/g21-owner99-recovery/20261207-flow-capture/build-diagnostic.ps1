$ErrorActionPreference='Stop'
$root=(Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$vswhere='C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
$vsroot=(& $vswhere -latest -products '*' -property installationPath).Trim()
$devcmd=Join-Path $vsroot 'Common7\Tools\VsDevCmd.bat'
if(!(Test-Path $devcmd)){throw "VsDevCmd missing at $devcmd"}
$lines=& cmd.exe /d /s /c ('"'+$devcmd+'" -no_logo -arch=x64 -host_arch=x64 && set')
if($LASTEXITCODE -ne 0){throw "VsDevCmd failed: $LASTEXITCODE"}
foreach($line in $lines){
    if($line -match '^([^=]+)=(.*)$'){
        [Environment]::SetEnvironmentVariable($matches[1],$matches[2],'Process')
    }
}
$env:PATH='C:\Users\PUBLI\AppData\Roaming\Python\Python312\Scripts;'+$env:PATH
Get-Command cl,scons | Select-Object Name,Source
& (Join-Path $root 'scripts/bootstrap-windows.ps1') -SkipDownload
if($LASTEXITCODE -ne 0){throw "official bootstrap/build failed: $LASTEXITCODE"}
