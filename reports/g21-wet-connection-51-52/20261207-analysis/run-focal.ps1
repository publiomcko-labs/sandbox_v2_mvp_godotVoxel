$ErrorActionPreference='Stop'
$root=(Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$vswhere='C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
$vsroot=(& $vswhere -latest -products '*' -property installationPath).Trim()
$devcmd=Join-Path $vsroot 'Common7\Tools\VsDevCmd.bat'
if(!(Test-Path -LiteralPath $devcmd)){throw "VsDevCmd missing: $devcmd"}
$lines=& cmd.exe /d /s /c ('"'+$devcmd+'" -no_logo -arch=x64 -host_arch=x64 && set')
if($LASTEXITCODE -ne 0){throw "VsDevCmd failed: $LASTEXITCODE"}
foreach($line in $lines){
    if($line -match '^([^=]+)=(.*)$'){
        [Environment]::SetEnvironmentVariable($matches[1],$matches[2],'Process')
    }
}
$source=Join-Path $PSScriptRoot 'owner_wet_ceiling_focal.cpp'
$exe=Join-Path $PSScriptRoot 'owner_wet_ceiling_focal.exe'
$log=Join-Path $PSScriptRoot 'focal-output.txt'
$command='cl /nologo /bigobj /O2 /std:c++20 /EHsc /W4 /WX /I native\src reports\g21-wet-connection-51-52\20261207-analysis\owner_wet_ceiling_focal.cpp /Fe:reports\g21-wet-connection-51-52\20261207-analysis\owner_wet_ceiling_focal.exe'
[IO.File]::WriteAllText((Join-Path $PSScriptRoot 'command.txt'),$command+[Environment]::NewLine,(New-Object Text.UTF8Encoding($false)))
Push-Location $root
try{
    & cl.exe /nologo /bigobj /O2 /std:c++20 /EHsc /W4 /WX /I native\src $source "/Fe:$exe"
    if($LASTEXITCODE -ne 0){throw "MSVC focal compilation failed: $LASTEXITCODE"}
    & $exe 2>&1 | Tee-Object -FilePath $log
    if($LASTEXITCODE -ne 0){throw "MSVC focal failed: $LASTEXITCODE"}
}finally{
    Pop-Location
}
