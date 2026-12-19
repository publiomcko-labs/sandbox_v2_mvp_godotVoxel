$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$p = Join-Path $root 'godot/scripts/hydraulics/geometry_certification.gd'
$s = Join-Path $root 'scripts/geo-certification.ps1'
$a = [IO.File]::ReadAllText($p)
$b = [IO.File]::ReadAllText($s)
$anchor = '    if job == "DOM6D":'
if ($a.Contains('DOM6D2') -or $b.Contains('DOM6D2')) { throw 'Already installed or partial installation' }
if (-not $a.Contains($anchor) -or -not $a.Contains('"DOM6D"]') -or -not $b.Contains("'DOM6D')]")) { throw 'Unexpected baseline; no changes made' }
$a = $a.Replace('"DOM6D"]', '"DOM6D", "DOM6D2"]')
$a = $a.Replace('var _dom_perf = null', 'var _dom_perf = null' + "`n" + 'var _dom_scale = null')
$insert = @'
    if job == "DOM6D2":
        if _dom_scale == null:
            if not _poll() or not _available(origin, 35):
                return
            _dom_scale = load("res://scripts/hydraulics/domain_scale_certification.gd").new()
        var result: String = _dom_scale.step(runtime, origin)
        if result == "WAIT":
            return
        if result != "PASS":
            _fail(result)
            return
        _dom_scale = null
        _pass_job()
        return
'@
$a = $a.Replace($anchor, $insert + "`n" + $anchor)
$b = $b.Replace("'DOM6D')]", "'DOM6D','DOM6D2')]")
[IO.File]::WriteAllText($p, $a)
[IO.File]::WriteAllText($s, $b)
Write-Host 'DOM6D2 installed'
