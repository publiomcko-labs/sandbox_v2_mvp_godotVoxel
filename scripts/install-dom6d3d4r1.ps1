$ErrorActionPreference = 'Stop'
$p = Join-Path (Split-Path -Parent $PSScriptRoot) 'godot/scripts/hydraulics/geometry_certification.gd'
$a = [IO.File]::ReadAllText($p).Replace("`r`n", "`n")
$old = '    if Time.get_ticks_msec() - phase_start > TIMEOUT * 1000:'
$start = '            _dom_incremental = load("res://scripts/hydraulics/domain_incremental_certification.gd").new()'
$decl = 'var _dom_incremental = null'
if ($a.Contains('var _dom_processing_start')) { Write-Host 'Already installed'; exit 0 }
foreach ($anchor in @($old,$start,$decl)) { if ([regex]::Matches($a,[regex]::Escape($anchor)).Count -ne 1) { throw "Unexpected baseline: $anchor" } }
$a = $a.Replace($decl, $decl + "`nvar _dom_processing_start := 0")
$a = $a.Replace($old, @'
    var processing := jobs[index] == "DOM6D3C" and _dom_incremental != null
    var timeout_start := _dom_processing_start if processing else phase_start
    var timeout_seconds := 300 if processing else TIMEOUT
    if Time.get_ticks_msec() - timeout_start > timeout_seconds * 1000:
'@)
$a = $a.Replace('        _fail("readiness timeout")','        _fail("processing timeout" if processing else "readiness timeout")')
$a = $a.Replace($start, $start + "`n            _dom_processing_start = Time.get_ticks_msec()")
[IO.File]::WriteAllText($p,$a)
Write-Host 'DOM6D3D4R1 installed'
