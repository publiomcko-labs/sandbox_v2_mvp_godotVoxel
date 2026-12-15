# Single operator entry point. Do not execute as a runner job.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateSet('Action','Local')][string]$Mode,
    [Parameter(Mandatory)][string[]]$Repositories,
    [Parameter(Mandatory)][switch]$DispatchSuspended,
    [Parameter(Mandatory)][switch]$HostInventoryConfirmed
)
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'rf2_bench_restore.ps1')
$repo='publiomcko-labs/sandbox_v2_mvp_godotVoxel'
$branch='exp/v3-reservoir-parcels'
$lease='C:\ProgramData\SandboxV3CI\rf2-bench-window.json'
$adminLock='C:\ProgramData\SandboxV3CI\rf2-bench-admin.lock'
$root=(Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$marker='docs/diagnostics/evidence/RF2_BENCH_REQUEST.json'
$accept='docs/diagnostics/evidence/RF2_BENCH_CONTRACT_ACCEPTED.json'
$cpuNames=@('DESKTOP-SAFGO15-cpu-01','DESKTOP-SAFGO15-cpu-02','DESKTOP-SAFGO15-cpu-03')
function Require($condition,[string]$message){if(-not $condition){throw $message}}
function Git {
    $argv=@($args)
    $o=& git.exe -C $root @argv
    Require ($LASTEXITCODE -eq 0) ('git failed: '+$argv[0])
    return $o
}
function Api([string]$path){
    $o=& gh api $path
    Require ($LASTEXITCODE -eq 0) ('GitHub API failed: '+$path)
    return ($o | ConvertFrom-Json)
}
function Json($value,[string]$path){$value|ConvertTo-Json -Depth 14|Set-Content -LiteralPath $path -Encoding utf8}
function Runners {return @((Api "repos/$repo/actions/runners?per_page=100").runners)}
function Services {
    $all=@(Get-CimInstance Win32_Service)
    $found=@()
    foreach($name in $cpuNames){
        $suffix=$name.Substring($name.Length-6)
        $matches=@($all|Where-Object {$_.PathName -like "*\sandbox-v3\$suffix\*" -and $_.PathName -match 'RunnerService\.exe'})
        Require ($matches.Count -eq 1) "ambiguous CPU service $name"
        $s=$matches[0]
        $found+=[pscustomobject]@{runner=$name;name=$s.Name;state=$s.State;start_mode=$s.StartMode}
    }
    return $found
}
function Listeners {
    $result=@()
    foreach($p in @(Get-CimInstance Win32_Process -Filter "Name='Runner.Listener.exe'")){
        Require ([bool]$p.ExecutablePath) 'unidentified runner listener'
        $d=Split-Path (Split-Path $p.ExecutablePath -Parent) -Parent
        $config=Join-Path $d '.runner'
        Require (Test-Path -LiteralPath $config -PathType Leaf) 'unidentified runner configuration'
        $c=Get-Content -LiteralPath $config -Raw|ConvertFrom-Json
        Require ([bool]$c.agentName -and [bool]$c.gitHubUrl) 'runner config incomplete'
        $result+=[pscustomobject]@{pid=[int]$p.ProcessId;name=$c.agentName;repo=$c.gitHubUrl.TrimEnd('/')}
    }
    return $result
}
function Workers {return @(Get-Process Runner.Worker -ErrorAction SilentlyContinue)}
function NoPending([long]$except=0) {
    foreach($r in $Repositories){
        foreach($status in @('queued','in_progress','waiting','requested','pending')){
            $p=Api "repos/$r/actions/runs?status=$status&per_page=100"
            Require ($p.total_count -le 100) "incomplete run inventory $r"
            Require (@($p.workflow_runs|Where-Object {$r -ne $repo -or $_.id -ne $except}).Count -eq 0) "pending work $r/$status"
        }
    }
}
function HostState {
    $gpu=@()
    try{$gpu=@(Get-CimInstance Win32_PerfFormattedData_GPUPerformanceCounters_GPUEngine -ErrorAction Stop|Select-Object Name,UtilizationPercentage)}
    catch{$gpu=@([pscustomobject]@{unavailable=$true})}
    return [ordered]@{utc=[DateTime]::UtcNow.ToString('o');host=$env:COMPUTERNAME;services=@(Services);runners=@(Runners|Select-Object name,status,busy);listeners=@(Listeners);workers=@(Workers|Select-Object Id,ProcessName);processes=@(Get-Process|Select-Object Id,ProcessName,CPU,WorkingSet64);gpu_engines=$gpu}
}
function Wait-Services([string[]]$names,[string]$state,[string]$status) {
    $until=[DateTime]::UtcNow.AddSeconds(90)
    do{
        $s=@(Services|Where-Object {$names -contains $_.runner})
        $r=@(Runners|Where-Object {$names -contains $_.name})
        if($s.Count -eq $names.Count -and $r.Count -eq $names.Count -and @($s|Where-Object state -ne $state).Count -eq 0 -and @($r|Where-Object {$_.status -ne $status -or $_.busy}).Count -eq 0){return}
        Start-Sleep -Seconds 3
    }while([DateTime]::UtcNow -lt $until)
    throw "service/runner convergence failed $state/$status"
}
function Cancel-OwnedRun([long]$id){
    if($id -le 0){return}
    $r=Api "repos/$repo/actions/runs/$id"
    if($r.status -ne 'completed'){
        & gh api --method POST "repos/$repo/actions/runs/$id/cancel" | Out-Null
        Require ($LASTEXITCODE -eq 0) 'benchmark cancellation failed'
    }
}
Require ($env:COMPUTERNAME -eq 'DESKTOP-SAFGO15' -and -not $env:GITHUB_ACTIONS -and -not $env:RUNNER_NAME) 'operator host only'
$principal=[Security.Principal.WindowsPrincipal]::new([Security.Principal.WindowsIdentity]::GetCurrent())
Require ($principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) 'administrative session required'
Require ($DispatchSuspended.IsPresent -and $HostInventoryConfirmed.IsPresent -and $Repositories -contains $repo) 'operator must freeze all host repositories and confirm physical workload inventory'
Require (@($Repositories|Where-Object {$_ -notmatch '^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$'}).Count -eq 0) 'invalid repository inventory'
Require (@($Repositories|Select-Object -Unique).Count -eq $Repositories.Count) 'duplicate repository inventory'
Require ((Git symbolic-ref --short HEAD) -eq $branch) 'use a dedicated clean checkout of the exclusive branch'
Require (-not (Git status --porcelain)) 'dirty checkout'
$head=Git rev-parse HEAD
Git fetch origin $branch|Out-Null
Require ((Git rev-parse "origin/$branch") -eq $head) 'remote HEAD changed'
Require (Test-Path (Join-Path $root $accept) -PathType Leaf) 'online contract acceptance receipt missing'
$qualified=Get-Content (Join-Path $root $accept) -Raw|ConvertFrom-Json
Require ($qualified.status -eq 'CONTRACT_PASS_NO_TIMING' -and $qualified.run_id -gt 0 -and $qualified.zip_sha256 -match '^[a-f0-9]{64}
$cr=Api "repos/$repo/actions/runs/$($qualified.run_id)"
Require ($cr.status -eq 'completed' -and $cr.conclusion -eq 'success' -and $cr.head_sha -eq $qualified.head) 'contract run identity'
Require (-not (Git diff --name-only $qualified.head HEAD -- scripts/ci-opt2/rf2_bench.py scripts/ci-opt2/rf2_bench_pair.cpp scripts/ci-opt2/rf2_bench_ucrt64.py scripts/ci-opt2/rf2_bench_window.ps1 scripts/ci-opt2/rf2_bench_restore.ps1 scripts/ci-opt2/rf2_bench_transport.py .github/workflows/g21-rf2-bench.yml native tests)) 'contracted inputs changed'
Require (-not (Test-Path -LiteralPath $lease)) 'existing window receipt: do not overwrite'
Require (-not (Test-Path -LiteralPath $adminLock)) 'administrative lock exists: reconcile previous journal before any new window'
Require (Test-Path -LiteralPath (Split-Path $lease -Parent) -PathType Container) 'machine CI directory missing'
$python=(Get-Command python.exe -ErrorAction Stop).Source
& $python -c "import sys; assert sys.version_info >= (3,10)"
Require ($LASTEXITCODE -eq 0) 'operator Python 3.10+ required'
$nonce=[Guid]::NewGuid().ToString('N')
$stamp=[DateTime]::UtcNow.ToString('yyyyMMddTHHmmssZ')+'-'+$nonce.Substring(0,8)
$out=Join-Path $env:TEMP "RF2-BENCH-$stamp"
New-Item -ItemType Directory -Path $out|Out-Null
$pre=$null;$stopped=@();$runId=0;$trigger=$null;$createdLease=$false;$completed=$false;$failure=$null;$restoreError=$null
$deadline=[DateTime]::UtcNow.AddHours(4)
$locked=$false
try{
    $lockStream=[IO.File]::Open($adminLock,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
    $locked=$true
    try{$lockBytes=[Text.Encoding]::UTF8.GetBytes(($nonce+' '+$out));$lockStream.Write($lockBytes,0,$lockBytes.Length);$lockStream.Flush($true)}finally{$lockStream.Dispose()}
    NoPending
    $pre=HostState
    Json $pre (Join-Path $out 'host-pre.json')
    Require ($pre.workers.Count -eq 0) 'host has active worker'
    Require (@($pre.listeners|Where-Object {$_.repo -ne "https://github.com/$repo" -or ($_.name -notin ($cpuNames+@('DESKTOP-SAFGO15')))}).Count -eq 0) 'unaccounted runner listener'
    Require (@($pre.services|Where-Object state -ne 'Running').Count -eq 0) 'three CPU services must originally be running'
    $r=@($pre.runners|Where-Object {$cpuNames -contains $_.name})
    Require ($r.Count -eq 3 -and @($r|Where-Object {$_.status -ne 'online' -or $_.busy}).Count -eq 0) 'CPU pool not idle/online'
    Require (@($pre.runners|Where-Object busy).Count -eq 0) 'GPU/CPU runner busy'
    Require (@($pre.listeners|Where-Object {$cpuNames -contains $_.name}).Count -eq 3) 'CPU listeners incomplete'
    $names=if($Mode -eq 'Action'){@($cpuNames|Where-Object {$_ -ne 'DESKTOP-SAFGO15-cpu-01'})}else{$cpuNames}
    foreach($name in $names){
        NoPending
        Require (@(Workers).Count -eq 0) 'new worker detected'
        $s=@($pre.services|Where-Object runner -eq $name)[0]
        $stopped+=@($s) # durable journal before the administrative operation
        Json @($stopped) (Join-Path $out 'restore-journal.json')
        Stop-Service -Name $s.name -ErrorAction Stop
    }
    Wait-Services $names 'Stopped' 'offline'
    NoPending
    $opened=HostState
    Json $opened (Join-Path $out 'host-open.json')
    Require ($opened.workers.Count -eq 0) 'worker detected after opening'
    $expected=@($pre.listeners|Where-Object {$_.name -notin $names}|ForEach-Object pid|Sort-Object)
    $actual=@($opened.listeners|ForEach-Object pid|Sort-Object)
    Require (($expected -join ',') -eq ($actual -join ',')) 'listener state changed unexpectedly'
    $execPid=0
    if($Mode -eq 'Action'){
        $executor=@($opened.listeners|Where-Object name -eq 'DESKTOP-SAFGO15-cpu-01')
        Require ($executor.Count -eq 1) 'retained CPU01 listener missing'
        $execPid=$executor[0].pid
    }
    $receipt=[ordered]@{host=$env:COMPUTERNAME;mode=$Mode.ToLowerInvariant();head=$head;nonce=$nonce;controller_pid=$PID;controller_created_100ns=(Get-Process -Id $PID).StartTime.ToFileTimeUtc();expires_utc=$deadline.ToString('o');dispatch_suspended=$true;operator_inventory_confirmed=$true;services_stopped=$true;allowed_listener_pids=$actual;executor_listener_pid=$execPid;repositories=$Repositories;stopped_services=@($stopped|Select-Object runner,name,state,start_mode)}
    # CreateNew rejects a concurrent or stale lease; no permission changes.
    $bytes=[Text.Encoding]::UTF8.GetBytes(($receipt|ConvertTo-Json -Depth 10))
    $stream=[IO.File]::Open($lease,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
    $createdLease=$true
    try{$stream.Write($bytes,0,$bytes.Length)}finally{$stream.Dispose()}
    Copy-Item -LiteralPath $lease -Destination (Join-Path $out 'window-issued.json')
    if($Mode -eq 'Action'){
        Json ([ordered]@{mode='measure';nonce=$nonce;prepared_head=$head}) (Join-Path $root $marker)
        Git add -- $marker|Out-Null
        Git commit -m 'docs: request RF2.1 exclusive benchmark window'|Out-Null
        $trigger=Git rev-parse HEAD
        Git push origin "HEAD:refs/heads/$branch"|Out-Null
        $queueDeadline=[DateTime]::UtcNow.AddMinutes(5)
        do{
            $runs=@((Api "repos/$repo/actions/runs?head_sha=$trigger&event=push&per_page=100").workflow_runs)
            Require (@($runs|Where-Object {$_.path -ne '.github/workflows/g21-rf2-bench.yml'}).Count -eq 0) 'unexpected workflow on benchmark marker'
            Require ($runs.Count -le 1) 'ambiguous benchmark dispatch'
            if($runs.Count -eq 1){$runId=[long]$runs[0].id;break}
            Start-Sleep -Seconds 5
        }while([DateTime]::UtcNow -lt $queueDeadline)
        Require ($runId -gt 0) 'benchmark push did not create workflow run'
        $history=Join-Path $out 'action-poll.jsonl'
        do{
            $run=Api "repos/$repo/actions/runs/$runId"
            Require ($run.head_sha -eq $trigger -and $run.run_attempt -eq 1) 'run provenance changed'
            [ordered]@{utc=[DateTime]::UtcNow.ToString('o');id=$runId;status=$run.status;conclusion=$run.conclusion;workers=@(Workers|Select-Object Id)}|ConvertTo-Json -Compress -Depth 4|Add-Content -LiteralPath $history -Encoding utf8
            Require (@(Workers).Count -le 1) 'concurrent worker observed'
            NoPending $runId
            Require (@(Services|Where-Object {$names -contains $_.runner -and $_.state -ne 'Stopped'}).Count -eq 0) 'stopped service restarted during window'
            if($run.status -eq 'completed'){break}
            Require ([DateTime]::UtcNow -lt $deadline) 'window deadline'
            if($run.status -eq 'queued'){Require ([DateTime]::UtcNow -lt $queueDeadline) 'exclusive CPU01 not assigned'}
            Start-Sleep -Seconds 10
        }while($true)
        Json @((Api "repos/$repo/actions/runs/$runId/artifacts?per_page=100").artifacts|Select-Object id,name,digest,expired,expires_at) (Join-Path $out 'action-artifacts.json')
        Require ($run.conclusion -eq 'success') ('benchmark workflow '+$run.conclusion)
    }else{
        & $python (Join-Path $PSScriptRoot 'rf2_bench.py') measure --out (Join-Path $out 'measurement') --window $lease
        Require ($LASTEXITCODE -eq 0) 'local benchmark failed'
    }
    $completed=$true
}catch{$failure=$_.Exception.Message}
finally{
    if($createdLease){try{Remove-Item -LiteralPath $lease -Force -ErrorAction Stop}catch{$restoreError='lease revocation failed: '+$_.Exception.Message}}
    try{
        if($runId -eq 0 -and $trigger){
            $owned=@((Api "repos/$repo/actions/runs?head_sha=$trigger&event=push&per_page=100").workflow_runs|Where-Object path -eq '.github/workflows/g21-rf2-bench.yml')
            if($owned.Count -eq 1){$runId=[long]$owned[0].id}
        }
        if(-not $completed -and $runId -gt 0){try{Cancel-OwnedRun $runId}catch{$restoreError=(@($restoreError)+$_.Exception.Message)-join '; '}}
        $drain=[DateTime]::UtcNow.AddMinutes(3)
        while(@(Workers).Count -gt 0 -and [DateTime]::UtcNow -lt $drain){Start-Sleep -Seconds 3}
        Require (@(Workers).Count -eq 0) 'worker not drained; refusing to start competing services'
        if($pre){Json (HostState) (Join-Path $out 'host-close.json')}
    }catch{$restoreError=(@($restoreError)+$_.Exception.Message)-join '; '}
    if($locked -and @(Workers).Count -eq 0){
        $restored=Restore-RF2Services $stopped { @(Workers).Count } {param($n) (Get-Service -Name $n -ErrorAction Stop).Status.ToString()} {param($n) Start-Service -Name $n -ErrorAction Stop} {Start-Sleep -Seconds 3}
        $errors=@($restored.errors)
        try{
            if($stopped.Count){Wait-Services @($stopped|ForEach-Object runner) 'Running' 'online'}
            if($pre){
                $post=HostState
                Json $post (Join-Path $out 'host-post.json')
                foreach($s in $pre.services){
                    $p=@($post.services|Where-Object name -eq $s.name)
                    Require ($p.Count -eq 1 -and $p[0].state -eq $s.state -and $p[0].start_mode -eq $s.start_mode) 'service state restoration mismatch'
                }
                $gpuPre=@($pre.runners|Where-Object name -eq 'DESKTOP-SAFGO15')
                $gpuPost=@($post.runners|Where-Object name -eq 'DESKTOP-SAFGO15')
                Require ($gpuPre.Count -eq $gpuPost.Count -and ($gpuPre|ConvertTo-Json -Compress) -eq ($gpuPost|ConvertTo-Json -Compress)) 'GPU state changed'
                NoPending
            }
        }catch{$errors+=$_.Exception.Message}
        if($errors.Count){$restoreError=(@($restoreError)+$errors)-join '; '}
    }elseif($locked){$restoreError=(@($restoreError)+'services not restored: worker still active')-join '; '}
    if($locked -and -not $restoreError){try{Remove-Item -LiteralPath $adminLock -Force -ErrorAction Stop}catch{$restoreError='administrative lock cleanup failed: '+$_.Exception.Message}}
}
$status=if($completed -and -not $failure -and -not $restoreError){'MEASURED_AWAITING_INDEPENDENT_REVIEW'}else{'BLOCKED_OR_FAILED'}
Json ([ordered]@{schema='rf2-bench-operator-v1';status=$status;mode=$Mode;source_head=$head;trigger=$trigger;run_id=$runId;nonce=$nonce;failure=$failure;restoration_error=$restoreError;finished_utc=[DateTime]::UtcNow.ToString('o')}) (Join-Path $out 'operator-result.json')
& $python (Join-Path $PSScriptRoot 'rf2_bench.py') seal --out $out
Require ($LASTEXITCODE -eq 0) 'operator seal failed'
$zip=$out+'.zip'
Compress-Archive -Path (Join-Path $out '*') -DestinationPath $zip -CompressionLevel Optimal
$hash=(Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()
# Publish only sanitized evidence in a docs JSON envelope; no binary/runtime or CI changes.
$dest="docs/diagnostics/evidence/RF2_BENCH_$stamp.json"
$envelope=[ordered]@{schema='rf2-bench-evidence-v1';status=$status;source_head=$head;trigger=$trigger;run_id=$runId;zip_sha256=$hash;zip_bytes=(Get-Item $zip).Length;zip_base64=[Convert]::ToBase64String([IO.File]::ReadAllBytes($zip))}
Json $envelope (Join-Path $root $dest)
Git fetch origin $branch|Out-Null
Require ((Git rev-parse "origin/$branch") -eq (Git rev-parse HEAD)) "concurrent HEAD: evidence retained at $zip; no force"
Git add -- $dest|Out-Null
Git commit -m "docs: publish RF2.1 benchmark window evidence $stamp"|Out-Null
Git push origin "HEAD:refs/heads/$branch"|Out-Null
Write-Host "RF2_BENCH_OPERATOR $status SHA256=$hash FILE=$dest RUN=$runId"
if($status -ne 'MEASURED_AWAITING_INDEPENDENT_REVIEW'){throw "benchmark disposition $status; $failure; $restoreError"}
 -and $qualified.transport -in @('artifact','job-log','both')) 'contract not accepted'
$cr=Api "repos/$repo/actions/runs/$($qualified.run_id)"
Require ($cr.status -eq 'completed' -and $cr.conclusion -eq 'success' -and $cr.head_sha -eq $qualified.head) 'contract run identity'
Require (-not (Git diff --name-only $qualified.head HEAD -- scripts/ci-opt2/rf2_bench.py scripts/ci-opt2/rf2_bench_pair.cpp scripts/ci-opt2/rf2_bench_ucrt64.py scripts/ci-opt2/rf2_bench_window.ps1 scripts/ci-opt2/rf2_bench_restore.ps1 scripts/ci-opt2/rf2_bench_transport.py .github/workflows/g21-rf2-bench.yml native tests)) 'contracted inputs changed'
Require (-not (Test-Path -LiteralPath $lease)) 'existing window receipt: do not overwrite'
Require (-not (Test-Path -LiteralPath $adminLock)) 'administrative lock exists: reconcile previous journal before any new window'
Require (Test-Path -LiteralPath (Split-Path $lease -Parent) -PathType Container) 'machine CI directory missing'
$python=(Get-Command python.exe -ErrorAction Stop).Source
& $python -c "import sys; assert sys.version_info >= (3,10)"
Require ($LASTEXITCODE -eq 0) 'operator Python 3.10+ required'
$nonce=[Guid]::NewGuid().ToString('N')
$stamp=[DateTime]::UtcNow.ToString('yyyyMMddTHHmmssZ')+'-'+$nonce.Substring(0,8)
$out=Join-Path $env:TEMP "RF2-BENCH-$stamp"
New-Item -ItemType Directory -Path $out|Out-Null
$pre=$null;$stopped=@();$runId=0;$trigger=$null;$createdLease=$false;$completed=$false;$failure=$null;$restoreError=$null
$deadline=[DateTime]::UtcNow.AddHours(4)
$locked=$false
try{
    $lockStream=[IO.File]::Open($adminLock,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
    $locked=$true
    try{$lockBytes=[Text.Encoding]::UTF8.GetBytes(($nonce+' '+$out));$lockStream.Write($lockBytes,0,$lockBytes.Length);$lockStream.Flush($true)}finally{$lockStream.Dispose()}
    NoPending
    $pre=HostState
    Json $pre (Join-Path $out 'host-pre.json')
    Require ($pre.workers.Count -eq 0) 'host has active worker'
    Require (@($pre.listeners|Where-Object {$_.repo -ne "https://github.com/$repo" -or ($_.name -notin ($cpuNames+@('DESKTOP-SAFGO15')))}).Count -eq 0) 'unaccounted runner listener'
    Require (@($pre.services|Where-Object state -ne 'Running').Count -eq 0) 'three CPU services must originally be running'
    $r=@($pre.runners|Where-Object {$cpuNames -contains $_.name})
    Require ($r.Count -eq 3 -and @($r|Where-Object {$_.status -ne 'online' -or $_.busy}).Count -eq 0) 'CPU pool not idle/online'
    Require (@($pre.runners|Where-Object busy).Count -eq 0) 'GPU/CPU runner busy'
    Require (@($pre.listeners|Where-Object {$cpuNames -contains $_.name}).Count -eq 3) 'CPU listeners incomplete'
    $names=if($Mode -eq 'Action'){@($cpuNames|Where-Object {$_ -ne 'DESKTOP-SAFGO15-cpu-01'})}else{$cpuNames}
    foreach($name in $names){
        NoPending
        Require (@(Workers).Count -eq 0) 'new worker detected'
        $s=@($pre.services|Where-Object runner -eq $name)[0]
        $stopped+=@($s) # durable journal before the administrative operation
        Json @($stopped) (Join-Path $out 'restore-journal.json')
        Stop-Service -Name $s.name -ErrorAction Stop
    }
    Wait-Services $names 'Stopped' 'offline'
    NoPending
    $opened=HostState
    Json $opened (Join-Path $out 'host-open.json')
    Require ($opened.workers.Count -eq 0) 'worker detected after opening'
    $expected=@($pre.listeners|Where-Object {$_.name -notin $names}|ForEach-Object pid|Sort-Object)
    $actual=@($opened.listeners|ForEach-Object pid|Sort-Object)
    Require (($expected -join ',') -eq ($actual -join ',')) 'listener state changed unexpectedly'
    $execPid=0
    if($Mode -eq 'Action'){
        $executor=@($opened.listeners|Where-Object name -eq 'DESKTOP-SAFGO15-cpu-01')
        Require ($executor.Count -eq 1) 'retained CPU01 listener missing'
        $execPid=$executor[0].pid
    }
    $receipt=[ordered]@{host=$env:COMPUTERNAME;mode=$Mode.ToLowerInvariant();head=$head;nonce=$nonce;controller_pid=$PID;controller_created_100ns=(Get-Process -Id $PID).StartTime.ToFileTimeUtc();expires_utc=$deadline.ToString('o');dispatch_suspended=$true;operator_inventory_confirmed=$true;services_stopped=$true;allowed_listener_pids=$actual;executor_listener_pid=$execPid;repositories=$Repositories;stopped_services=@($stopped|Select-Object runner,name,state,start_mode)}
    # CreateNew rejects a concurrent or stale lease; no permission changes.
    $bytes=[Text.Encoding]::UTF8.GetBytes(($receipt|ConvertTo-Json -Depth 10))
    $stream=[IO.File]::Open($lease,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
    $createdLease=$true
    try{$stream.Write($bytes,0,$bytes.Length)}finally{$stream.Dispose()}
    Copy-Item -LiteralPath $lease -Destination (Join-Path $out 'window-issued.json')
    if($Mode -eq 'Action'){
        Json ([ordered]@{mode='measure';nonce=$nonce;prepared_head=$head}) (Join-Path $root $marker)
        Git add -- $marker|Out-Null
        Git commit -m 'docs: request RF2.1 exclusive benchmark window'|Out-Null
        $trigger=Git rev-parse HEAD
        Git push origin "HEAD:refs/heads/$branch"|Out-Null
        $queueDeadline=[DateTime]::UtcNow.AddMinutes(5)
        do{
            $runs=@((Api "repos/$repo/actions/runs?head_sha=$trigger&event=push&per_page=100").workflow_runs)
            Require (@($runs|Where-Object {$_.path -ne '.github/workflows/g21-rf2-bench.yml'}).Count -eq 0) 'unexpected workflow on benchmark marker'
            Require ($runs.Count -le 1) 'ambiguous benchmark dispatch'
            if($runs.Count -eq 1){$runId=[long]$runs[0].id;break}
            Start-Sleep -Seconds 5
        }while([DateTime]::UtcNow -lt $queueDeadline)
        Require ($runId -gt 0) 'benchmark push did not create workflow run'
        $history=Join-Path $out 'action-poll.jsonl'
        do{
            $run=Api "repos/$repo/actions/runs/$runId"
            Require ($run.head_sha -eq $trigger -and $run.run_attempt -eq 1) 'run provenance changed'
            [ordered]@{utc=[DateTime]::UtcNow.ToString('o');id=$runId;status=$run.status;conclusion=$run.conclusion;workers=@(Workers|Select-Object Id)}|ConvertTo-Json -Compress -Depth 4|Add-Content -LiteralPath $history -Encoding utf8
            Require (@(Workers).Count -le 1) 'concurrent worker observed'
            NoPending $runId
            Require (@(Services|Where-Object {$names -contains $_.runner -and $_.state -ne 'Stopped'}).Count -eq 0) 'stopped service restarted during window'
            if($run.status -eq 'completed'){break}
            Require ([DateTime]::UtcNow -lt $deadline) 'window deadline'
            if($run.status -eq 'queued'){Require ([DateTime]::UtcNow -lt $queueDeadline) 'exclusive CPU01 not assigned'}
            Start-Sleep -Seconds 10
        }while($true)
        Json @((Api "repos/$repo/actions/runs/$runId/artifacts?per_page=100").artifacts|Select-Object id,name,digest,expired,expires_at) (Join-Path $out 'action-artifacts.json')
        Require ($run.conclusion -eq 'success') ('benchmark workflow '+$run.conclusion)
    }else{
        & $python (Join-Path $PSScriptRoot 'rf2_bench.py') measure --out (Join-Path $out 'measurement') --window $lease
        Require ($LASTEXITCODE -eq 0) 'local benchmark failed'
    }
    $completed=$true
}catch{$failure=$_.Exception.Message}
finally{
    if($createdLease){try{Remove-Item -LiteralPath $lease -Force -ErrorAction Stop}catch{$restoreError='lease revocation failed: '+$_.Exception.Message}}
    try{
        if($runId -eq 0 -and $trigger){
            $owned=@((Api "repos/$repo/actions/runs?head_sha=$trigger&event=push&per_page=100").workflow_runs|Where-Object path -eq '.github/workflows/g21-rf2-bench.yml')
            if($owned.Count -eq 1){$runId=[long]$owned[0].id}
        }
        if(-not $completed -and $runId -gt 0){try{Cancel-OwnedRun $runId}catch{$restoreError=(@($restoreError)+$_.Exception.Message)-join '; '}}
        $drain=[DateTime]::UtcNow.AddMinutes(3)
        while(@(Workers).Count -gt 0 -and [DateTime]::UtcNow -lt $drain){Start-Sleep -Seconds 3}
        Require (@(Workers).Count -eq 0) 'worker not drained; refusing to start competing services'
        if($pre){Json (HostState) (Join-Path $out 'host-close.json')}
    }catch{$restoreError=(@($restoreError)+$_.Exception.Message)-join '; '}
    if($locked -and @(Workers).Count -eq 0){
        $restored=Restore-RF2Services $stopped { @(Workers).Count } {param($n) (Get-Service -Name $n -ErrorAction Stop).Status.ToString()} {param($n) Start-Service -Name $n -ErrorAction Stop} {Start-Sleep -Seconds 3}
        $errors=@($restored.errors)
        try{
            if($stopped.Count){Wait-Services @($stopped|ForEach-Object runner) 'Running' 'online'}
            if($pre){
                $post=HostState
                Json $post (Join-Path $out 'host-post.json')
                foreach($s in $pre.services){
                    $p=@($post.services|Where-Object name -eq $s.name)
                    Require ($p.Count -eq 1 -and $p[0].state -eq $s.state -and $p[0].start_mode -eq $s.start_mode) 'service state restoration mismatch'
                }
                $gpuPre=@($pre.runners|Where-Object name -eq 'DESKTOP-SAFGO15')
                $gpuPost=@($post.runners|Where-Object name -eq 'DESKTOP-SAFGO15')
                Require ($gpuPre.Count -eq $gpuPost.Count -and ($gpuPre|ConvertTo-Json -Compress) -eq ($gpuPost|ConvertTo-Json -Compress)) 'GPU state changed'
                NoPending
            }
        }catch{$errors+=$_.Exception.Message}
        if($errors.Count){$restoreError=(@($restoreError)+$errors)-join '; '}
    }elseif($locked){$restoreError=(@($restoreError)+'services not restored: worker still active')-join '; '}
    if($locked -and -not $restoreError){try{Remove-Item -LiteralPath $adminLock -Force -ErrorAction Stop}catch{$restoreError='administrative lock cleanup failed: '+$_.Exception.Message}}
}
$status=if($completed -and -not $failure -and -not $restoreError){'MEASURED_AWAITING_INDEPENDENT_REVIEW'}else{'BLOCKED_OR_FAILED'}
Json ([ordered]@{schema='rf2-bench-operator-v1';status=$status;mode=$Mode;source_head=$head;trigger=$trigger;run_id=$runId;nonce=$nonce;failure=$failure;restoration_error=$restoreError;finished_utc=[DateTime]::UtcNow.ToString('o')}) (Join-Path $out 'operator-result.json')
& $python (Join-Path $PSScriptRoot 'rf2_bench.py') seal --out $out
Require ($LASTEXITCODE -eq 0) 'operator seal failed'
$zip=$out+'.zip'
Compress-Archive -Path (Join-Path $out '*') -DestinationPath $zip -CompressionLevel Optimal
$hash=(Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()
# Publish only sanitized evidence in a docs JSON envelope; no binary/runtime or CI changes.
$dest="docs/diagnostics/evidence/RF2_BENCH_$stamp.json"
$envelope=[ordered]@{schema='rf2-bench-evidence-v1';status=$status;source_head=$head;trigger=$trigger;run_id=$runId;zip_sha256=$hash;zip_bytes=(Get-Item $zip).Length;zip_base64=[Convert]::ToBase64String([IO.File]::ReadAllBytes($zip))}
Json $envelope (Join-Path $root $dest)
Git fetch origin $branch|Out-Null
Require ((Git rev-parse "origin/$branch") -eq (Git rev-parse HEAD)) "concurrent HEAD: evidence retained at $zip; no force"
Git add -- $dest|Out-Null
Git commit -m "docs: publish RF2.1 benchmark window evidence $stamp"|Out-Null
Git push origin "HEAD:refs/heads/$branch"|Out-Null
Write-Host "RF2_BENCH_OPERATOR $status SHA256=$hash FILE=$dest RUN=$runId"
if($status -ne 'MEASURED_AWAITING_INDEPENDENT_REVIEW'){throw "benchmark disposition $status; $failure; $restoreError"}
