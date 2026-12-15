# Restore only services journaled as originally Running. No remote dependency.
param([switch]$SelfTest)
function Restore-RF2Services {
    param([object[]]$Journal,[scriptblock]$CountWorkers,[scriptblock]$GetState,[scriptblock]$StartOne,[scriptblock]$Pause)
    $errors=[System.Collections.Generic.List[string]]::new()
    foreach($s in @($Journal)){
        if($null -eq $s){continue}
        if($s.state -ne 'Running' -or $s.runner -notin @('DESKTOP-SAFGO15-cpu-01','DESKTOP-SAFGO15-cpu-02','DESKTOP-SAFGO15-cpu-03')){
            $errors.Add("invalid restore journal entry");continue
        }
        $last=$null
        for($i=0;$i -lt 3;$i++){
            try{
                if((& $CountWorkers) -ne 0){throw 'worker active: restoration deferred'}
                if((& $GetState $s.name) -ne 'Running'){& $StartOne $s.name}
                if((& $GetState $s.name) -ne 'Running'){throw 'service not running'}
                $last=$null;break
            }catch{$last=$_.Exception.Message;if($i -lt 2){& $Pause}}
        }
        if($last){$errors.Add("$($s.name): $last")}
    }
    return [pscustomobject]@{errors=@($errors.ToArray());success=($errors.Count -eq 0)}
}
if($SelfTest){
    $j=@([pscustomobject]@{name='A';state='Running';runner='DESKTOP-SAFGO15-cpu-02'},[pscustomobject]@{name='B';state='Running';runner='DESKTOP-SAFGO15-cpu-03'})
    $model=@{A='Stopped';B='Stopped';workers=0;attempts=0;fail='';calls=[System.Collections.Generic.List[string]]::new()}
    $workers={$model.workers};$get={param($n) $model[$n]}
    $start={param($n) $model.calls.Add($n);$model.attempts++;if($n -eq $model.fail){throw 'synthetic service failure'};$model[$n]='Running'}
    $pause={}
    $res=Restore-RF2Services $j $workers $get $start $pause
    if(-not $res.success -or $model.A -ne 'Running' -or $model.B -ne 'Running'){throw 'restore happy path'}
    $model.A='Stopped';$model.B='Running';$model.calls.Clear()
    $res=Restore-RF2Services $j $workers $get $start $pause
    if(-not $res.success -or ($model.calls -join ',') -ne 'A'){throw 'partial stop restore'}
    $model.A='Stopped';$model.B='Stopped';$model.fail='A';$model.calls.Clear()
    $res=Restore-RF2Services $j $workers $get $start $pause
    if($res.success -or $model.B -ne 'Running' -or ($model.calls -join ',') -ne 'A,A,A,B'){throw 'independent restore after failure'}
    $model.fail='';$model.workers=1;$model.A='Stopped';$model.calls.Clear()
    $res=Restore-RF2Services $j $workers $get $start $pause
    if($res.success -or $model.calls.Count -ne 0){throw 'active worker exclusion'}
    $model.workers=0;$model.calls.Clear()
    $res=Restore-RF2Services @([pscustomobject]@{name='G';state='Running';runner='DESKTOP-SAFGO15'}) $workers $get $start $pause
    if($res.success -or $model.calls.Count -ne 0){throw 'GPU mutation rejected'}
    Write-Host 'RF2_RESTORE_CONTRACTS_PASS cases=5 no_real_service_mutation'
}
