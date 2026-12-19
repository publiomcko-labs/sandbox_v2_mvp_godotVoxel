param([ValidateRange(1,12)][int]$Rounds=3,[string[]]$Variants=@('E2B','F1','F2A','F2B','F3A','F3B'))
$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
$root=(Get-Location).Path
if ((git branch --show-current) -ne 'exp/v3-clean-hydraulics') { throw 'Wrong branch' }
if (Get-Process -Name 'godot*' -ErrorAction SilentlyContinue) { throw 'Close Godot first' }
$store=Join-Path $PSScriptRoot 'dom6-f4-variants'
$manifest=Get-Content (Join-Path $store 'manifest.json') -Raw | ConvertFrom-Json
$paths=@($manifest.E2B.PSObject.Properties.Name)
foreach($v in $Variants){ if ($v -notin $manifest.PSObject.Properties.Name) {throw "Unknown variant $v"} }
if (@($Variants | Select-Object -Unique).Count -ne $Variants.Count) {throw 'Duplicate variant'}
foreach($v in $Variants){foreach($p in $paths){$src=Join-Path (Join-Path $store $v) $p; if ((Get-FileHash $src -Algorithm SHA256).Hash -ne $manifest.$v.$p){throw "Hash mismatch $v $p"}}}
$out=Join-Path $root ('worlds/dom6_f4/'+(Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
$backup=Join-Path $out 'backup'; New-Item -ItemType Directory -Path $backup -Force | Out-Null
foreach($p in $paths){$dst=Join-Path $backup $p; New-Item -ItemType Directory -Path (Split-Path $dst) -Force | Out-Null; Copy-Item -LiteralPath $p -Destination $dst}
function Build-Native {
    & scons -C native platform=windows target=template_debug "custom_api_file=$root\extension_api.json" -j8
    if($LASTEXITCODE -ne 0){throw 'Native build failed'}
}
function Restore-Source {foreach($p in $paths){Copy-Item -LiteralPath (Join-Path $backup $p) -Destination (Join-Path $root $p) -Force}}
try {
 for($round=0;$round -lt $Rounds;$round++){
  for($i=0;$i -lt $Variants.Count;$i++){
   $v=$Variants[($i+$round)%$Variants.Count]
   Write-Host "F4 round $($round+1) variant $v"
   foreach($p in $paths){Copy-Item -LiteralPath (Join-Path (Join-Path $store $v) $p) -Destination (Join-Path $root $p) -Force}
   Build-Native
   $before=@(Get-ChildItem .\worlds\geo_certifications -Recurse -Filter DOM6D3C.log -ErrorAction SilentlyContinue | ForEach-Object FullName)
   & powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\geo-certification.ps1 -Mode DOM6D3C
   if($LASTEXITCODE -ne 0){throw "Certification failed $v"}
   $logs=@(Get-ChildItem .\worlds\geo_certifications -Recurse -Filter DOM6D3C.log | Where-Object {$_.FullName -notin $before})
   if($logs.Count -ne 1){throw 'Expected exactly one new log'}
   $log=$logs[0]; Copy-Item $log.FullName (Join-Path $out "R$($round+1)-$v.log")
   $raw=Get-Content $log.FullName -Raw
   $sample=[regex]::Matches($raw,'DOM6F4_SAMPLE work_us=(\d+) wall_us=(\d+)')
   $metrics=[regex]::Matches($raw,"DOM6D3${v}_METRICS completed=1 calls=(\d+) max_us=(\d+) over_target=0")
   $complete=[regex]::Matches($raw,"DOM6D3${v}_COMPLETE width=16 budget=2048 calls=(\d+) operations=(\d+)")
   if($sample.Count -ne 1 -or $metrics.Count -ne 1 -or $complete.Count -ne 1 -or $raw -notmatch 'HYD_AUTO_SUMMARY scenario=DOM6D3C status=PASS' -or $raw -notmatch 'V3_RUNTIME_CLEAN_CLOSE_PASS'){throw "Invalid evidence $v"}
   [pscustomobject]@{round=$round+1;variant=$v;work_us=[long]$sample[0].Groups[1].Value;wall_us=[long]$sample[0].Groups[2].Value;calls=[int]$metrics[0].Groups[1].Value;max_us=[int]$metrics[0].Groups[2].Value;operations=[int]$complete[0].Groups[2].Value} | Export-Csv (Join-Path $out 'results.csv') -Append -NoTypeInformation
  }
 }
} finally {
 Restore-Source
 Write-Host "Source restored. Backup: $backup"
 Build-Native
}
Write-Host "Results: $out"
Import-Csv (Join-Path $out 'results.csv') | Format-Table -AutoSize
