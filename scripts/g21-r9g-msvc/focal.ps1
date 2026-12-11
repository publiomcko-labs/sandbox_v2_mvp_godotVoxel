# R9-G0/G1 R4: MSVC/SDK measurement; never promote cached objects to qualification.
$ErrorActionPreference='Stop'
$e=Join-Path (Get-Location).Path 'r9g-msvc-evidence'
New-Item -ItemType Directory -Force -Path $e | Out-Null
function Need([bool]$condition,[string]$why){if(-not $condition){throw $why}}
function ExitOK([string]$stage){Need ($LASTEXITCODE -eq 0) "$stage exit $LASTEXITCODE"}
function Emit([string]$m){Write-Host $m;Add-Content -LiteralPath (Join-Path $e 'status.txt') -Value $m}
function Measure-R9G([string]$stage,[scriptblock]$block){
  $watch=[Diagnostics.Stopwatch]::StartNew(); & $block; $watch.Stop()
  Add-Content -LiteralPath (Join-Path $e 'timings.csv') -Value "$stage,$([math]::Round($watch.Elapsed.TotalMilliseconds,2))"
}
$root=(Get-Location).Path
$git=(Get-Command git.exe -ErrorAction Stop).Source
$sha=(& $git -c "safe.directory=$root" -C $root rev-parse HEAD).Trim()
ExitOK 'HEAD'
Need ($sha -eq $env:EXPECTED_SHA) 'SHA mismatch'
Need ($env:GITHUB_REF -eq 'refs/heads/exp/v3-reservoir-parcels') 'Wrong branch'
& $git -c "safe.directory=$root" -C $root diff --quiet --no-ext-diff HEAD --
ExitOK 'Tracked tree'
Emit "R9G_R4_SHA_CLEAN_PASS $sha"
$cl=(Get-Command cl.exe -ErrorAction Stop).Source
$link=(Get-Command link.exe -ErrorAction Stop).Source
Need (-not [string]::IsNullOrWhiteSpace($env:VCToolsVersion)) 'MSVC version absent'
Need (-not [string]::IsNullOrWhiteSpace($env:WindowsSDKVersion)) 'SDK version absent'
$clHash=(Get-FileHash $cl -Algorithm SHA256).Hash
$linkHash=(Get-FileHash $link -Algorithm SHA256).Hash
$flags=@('/nologo','/bigobj','/O2','/std:c++20','/EHsc','/W4','/WX','/I','native\src')
$tree=@(& $git -c "safe.directory=$root" -C $root ls-tree -r HEAD native/src tests/v3/test_rpl1_motion.cpp tests/v3/test_g20_capacity_runtime.cpp)
ExitOK 'Git source tree'
$identity=@(
 "flags=$($flags -join ' ')",
 "cl=$cl","cl_sha256=$clHash","link=$link","link_sha256=$linkHash",
 "VCToolsVersion=$env:VCToolsVersion","VCToolsInstallDir=$env:VCToolsInstallDir",
 "WindowsSDKVersion=$env:WindowsSDKVersion","WindowsSdkDir=$env:WindowsSdkDir",
 "VSCMD_ARG_TGT_ARCH=$env:VSCMD_ARG_TGT_ARCH",
 "INCLUDE=$env:INCLUDE","LIB=$env:LIB","LIBPATH=$env:LIBPATH"
)+$tree
$identityPath=Join-Path $e 'identity.txt'
[IO.File]::WriteAllLines($identityPath,[string[]]$identity,[Text.UTF8Encoding]::new($false))
$key=(Get-FileHash $identityPath -Algorithm SHA256).Hash
"fingerprint=$key" | Set-Content (Join-Path $e 'fingerprint.txt')
Emit "R9G_R4_MSVC_SDK_IDENTITY_PASS key=$key"
$cacheDir=Join-Path ([IO.Path]::GetFullPath((Join-Path $env:GITHUB_WORKSPACE '..\..'))) 'sandbox-r9g-msvc-focal-cache'
New-Item -ItemType Directory -Force -Path $cacheDir | Out-Null
$meta=Join-Path $cacheDir 'motion-manifest.txt'
$cached=Join-Path $cacheDir 'motion.obj'
$cacheStatus='NO_PRIOR_OBJECT'
if((Test-Path $meta) -and (Test-Path $cached)){
 $lines=Get-Content $meta
 $k=($lines | Where-Object {$_ -like 'key=*'} | Select-Object -First 1) -replace '^key=',''
 $oldHash=($lines | Where-Object {$_ -like 'sha256=*'} | Select-Object -First 1) -replace '^sha256=',''
 $age=((Get-Date).ToUniversalTime()-(Get-Item $cached).LastWriteTimeUtc).TotalDays
 $newHash=(Get-FileHash $cached -Algorithm SHA256).Hash
 if($k -eq $key -and $oldHash -eq $newHash -and $age -ge 0 -and $age -le 30){$cacheStatus="VERIFIED_POTENTIAL_HIT age_days=$([math]::Round($age,2))"}
 else{$cacheStatus="INVALID_OR_EXPIRED_OR_IDENTITY_CHANGED age_days=$([math]::Round($age,2))"}
}
$cacheStatus | Set-Content (Join-Path $e 'cache-observation.txt')
Emit "R9G_R4_CACHE_OBSERVATION $cacheStatus"
# All tests always compile fresh. SDK transitive dependency hashes are not yet certified.
'stage,elapsed_ms' | Set-Content (Join-Path $e 'timings.csv')
foreach($t in @('test_rpl1_motion','test_g20_capacity_runtime')){
 $src="tests\v3\$t.cpp";$obj="r9g-msvc-evidence\$t.obj";$exe="r9g-msvc-evidence\$t.exe"
 Measure-R9G "$t-compile" {
  & $cl @flags /c $src ("/Fo:$obj") > (Join-Path $e "$t-compile.txt") 2>&1
  ExitOK "$t compile"
 }
 $objHash=(Get-FileHash $obj -Algorithm SHA256).Hash
 "$t $objHash" | Add-Content (Join-Path $e 'objects.sha256')
 Measure-R9G "$t-link" {
  & $link /nologo ("/OUT:$exe") $obj > (Join-Path $e "$t-link.txt") 2>&1
  ExitOK "$t link"
 }
 Measure-R9G "$t-run" {
  & ".\$exe" > (Join-Path $e "$t-stdout.txt") 2> (Join-Path $e "$t-stderr.txt")
  ExitOK "$t run"
 }
 $stdout=Get-Content (Join-Path $e "$t-stdout.txt") -Raw
 if($t -eq 'test_rpl1_motion'){Need ($stdout.Contains('RPL1_MOTION_GCC_MSVC_FOCAL_PASS')) 'RPL1 marker absent'}
 if($t -eq 'test_g20_capacity_runtime'){Need ($stdout.Contains('G20_2_REAL_RUNTIME_DEMAND_OVERFLOW_PASS')) 'Capacity marker absent'}
 Emit "R9G_R4_ORIGINAL_GATE_PASS $t object_sha256=$objHash"
 if($t -eq 'test_rpl1_motion'){
  Copy-Item $obj (Join-Path $cacheDir 'motion-next.obj') -Force
  Move-Item (Join-Path $cacheDir 'motion-next.obj') $cached -Force
  @("key=$key","sha256=$objHash","source_sha=$sha") | Set-Content $meta
 }
}
Emit 'R9G_R4_MSVC_SDK_FOCAL_PASS'
