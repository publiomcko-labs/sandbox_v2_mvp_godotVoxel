param(
    [ValidateSet('GEO7E2','GEO7E1','SCOUT5B1','quick','full','performance','GEO1','GEO2','GEO3','GEO3B','GEO4A','GEO4B','GEO5','GEO6A','GEO6B','GEO6B2','DOM6B3','DOM6B4','DOM6C1','DOM6C2','DOM6D','DOM6D2','DOM6D3C','DOM7B1R7','DOM7B1R36','DOM7B2','DOM7B3','DOM7CLEAN7','DOM7CLEAN36','DOM7B4A7','DOM7B4A36','DOM7B4B7','DOM7B4B36','DOM7B4C7','DOM7B4C36','DOM7C2')]
    [string]$Mode = 'quick',
    [string]$GodotExe = '',
    [switch]$EnableGeo7
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (-not $GodotExe) {
    $GodotExe = if (($Mode -in @('GEO7E1','GEO7E2')) -or $EnableGeo7) { Join-Path $root '..\godot_geo7\godot\bin\godot.windows.editor.x86_64.exe' } else { Join-Path $root '.tools\godot.exe' }
}
$GodotExe = (Resolve-Path -LiteralPath $GodotExe).Path
$stamp = Get-Date -Format 'yyyyMMdd_HHmmss_fff'
$dir = Join-Path $root "worlds\geo_certifications\$stamp"
New-Item -ItemType Directory -Path $dir -Force | Out-Null
$engineHash = (Get-FileHash -LiteralPath $GodotExe -Algorithm SHA256).Hash
@("source=$(git -C $root rev-parse HEAD)", "engine=$GodotExe", "engine_sha256=$engineHash", "mode=$Mode", "geo7=$($EnableGeo7 -or ($Mode -in @('GEO7E1','GEO7E2')))") | Set-Content (Join-Path $dir 'source.txt')
$previousGeo7 = $env:HYD_GEO7
$env:HYD_GEO7 = if (($Mode -in @('GEO7E1','GEO7E2')) -or $EnableGeo7) { '1' } else { '0' }
$env:V3_WORLD_ROOT = $dir
$env:V3_MOD_ROOT = "$root\examples\v3\mods"
$env:V3_GEOLOGY_PROFILE = 'earth:temperate'
$env:V3_CAVE_PROFILE = 'karst:natural'
$env:V3_WORLD_SEED = '20261119'
$env:V3_CAVE_SPAWN = '34,11,50'
if ($Mode -in @('DOM7B1R7','DOM7B1R36','DOM7B2','DOM7B3','DOM7CLEAN7','DOM7CLEAN36','DOM7B4A7','DOM7B4A36','DOM7B4B7','DOM7B4B36','DOM7B4C7','DOM7B4C36','DOM7C2')) {
    $env:V3_CAVE_SPAWN = '90,22,20'
    $fixture = if ($Mode -in @('DOM7B1R7','DOM7B2')) { 'clean_dom_rev7_geometry.json' } else { 'clean_dom_rev36_geometry.json' }
    if ($Mode -in @('DOM7CLEAN7','DOM7B4A7','DOM7B4B7','DOM7B4C7','DOM7C2')) { $fixture = 'clean_dom_rev7_derived.json' }
    if ($Mode -in @('DOM7CLEAN36','DOM7B4A36','DOM7B4B36','DOM7B4C36')) { $fixture = 'clean_dom_rev36_derived.json' }
    $env:HYD_DOM7_FIXTURE = Join-Path $root "docs\fixtures\$fixture"
}
$env:HYD_EDIT_DIAGNOSTICS = '0'
$perf = $Mode -in @('performance','GEO5')
$scenario = $Mode.ToUpperInvariant()
$runs = if ($perf) { @('off','on') } else { @($scenario) }
$results = @()
$metrics = @()
try {
    foreach ($run in $runs) {
        $env:V3_WORLD_ID = "test_$($run.ToLowerInvariant())"
        $env:HYD_CACHE = if ($run -eq 'off') { '0' } else { '1' }
        $env:HYD_BENCHMARK = if ($perf) { '1' } else { '0' }
        $env:HYD_CERTIFICATION = if ($perf) { '' } else { $scenario }
        $log = Join-Path $dir "$run.log"
        $timer = [Diagnostics.Stopwatch]::StartNew()
        $process = Start-Process -FilePath $GodotExe -WorkingDirectory $root -ArgumentList @('--path', "`"$root\godot`"", '--rendering-method', 'gl_compatibility', '--log-file', "`"$log`"", 'res://scenes/v3_caves_main.tscn') -PassThru
        $timeout = if ($perf) { 300 } else { 900 }
        while (-not $process.WaitForExit(1000)) {
            if ($timer.Elapsed.TotalSeconds -gt $timeout) {
                throw "Timeout: $run; Godot PID $($process.Id) left open for inspection"
            }
            if ($perf) {
                $process.Refresh()
                if (-not $process.HasExited) {
                    $metrics += [pscustomobject]@{Cache=$run;Elapsed_s=$timer.Elapsed.TotalSeconds;RAM_MB=$process.WorkingSet64/1MB;Private_MB=$process.PrivateMemorySize64/1MB;CPU_Time_s=$process.TotalProcessorTime.TotalSeconds}
                }
            }
        }
        $marker = if ($perf) { 'HYD_BENCH_COMPLETE' } else { "HYD_AUTO_SUMMARY scenario=$scenario status=PASS" }
        $passed = ($process.ExitCode -eq 0) -and (Select-String -Path $log -SimpleMatch $marker -Quiet) -and (Select-String -Path $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -Path $log -Pattern 'SCRIPT ERROR|HYD_AUTO_SUMMARY.*status=FAIL' -Quiet))
        if (-not $perf) {
            $expected = switch ($scenario) {
                'QUICK' { 'GEO4B','GEO6A','GEO4A','GEO6B' }
                'FULL' { 'GEO4B','GEO6A','GEO4A','GEO6B','GEO1','GEO2','GEO3B','GEO3','GEO6B2' }
                default { $scenario }
            }
            foreach ($case in $expected) {
                if (-not (Select-String -Path $log -SimpleMatch "HYD_AUTO_CASE scenario=$case status=PASS" -Quiet)) { $passed = $false }
            }
        }
        $results += [pscustomobject]@{Run=$run;Passed=$passed;Seconds=$timer.Elapsed.TotalSeconds;Log=$log}
        Select-String -Path $log -Pattern 'HYD_AUTO_CASE|HYD_AUTO_SUMMARY|HYD_BENCH_COMPLETE|V3_RUNTIME_CLEAN_CLOSE_PASS'
        if (-not $passed) { throw "Certification failed: $run; $log" }
        if ($perf -and $run -eq 'off') { Start-Sleep -Seconds 10 }
    }
    Write-Host "GEO_CERTIFICATION_PASS mode=$Mode evidence=$dir"
} finally {
    if ($null -eq $previousGeo7) { Remove-Item Env:HYD_GEO7 -ErrorAction SilentlyContinue } else { $env:HYD_GEO7 = $previousGeo7 }
    if ($results.Count) { $results | Export-Csv (Join-Path $dir 'verdict.csv') -NoTypeInformation }
    if ($metrics.Count) { $metrics | Export-Csv (Join-Path $dir 'memory_cpu.csv') -NoTypeInformation }
    foreach ($key in @('HYD_DOM7_FIXTURE','HYD_CERTIFICATION','HYD_BENCHMARK','HYD_CACHE','HYD_EDIT_DIAGNOSTICS','V3_WORLD_ROOT','V3_WORLD_ID','V3_MOD_ROOT','V3_GEOLOGY_PROFILE','V3_CAVE_PROFILE','V3_WORLD_SEED','V3_CAVE_SPAWN')) { Remove-Item "Env:$key" -ErrorAction SilentlyContinue }
}
