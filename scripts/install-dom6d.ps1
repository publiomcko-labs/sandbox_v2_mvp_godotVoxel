$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$p = Join-Path $root 'godot/scripts/hydraulics/geometry_certification.gd'
$s = Join-Path $root 'scripts/geo-certification.ps1'
$a = [IO.File]::ReadAllText($p)
$b = [IO.File]::ReadAllText($s)
$anchor = '    if job == "DOM6C2":'
if ($a.Contains('DOM6D') -or $b.Contains('DOM6D')) { throw 'Already installed or partial installation' }
if (-not $a.Contains($anchor) -or -not $a.Contains('"DOM6C2"]') -or -not $b.Contains("'DOM6C2')]")) { throw 'Unexpected baseline; no changes made' }
$a = $a.Replace('"DOM6C2"]', '"DOM6C2", "DOM6D"]')
$a = $a.Replace('var _dom_stream = null', 'var _dom_stream = null' + "`n" + 'var _dom_perf = null')
$insert = @'
    if job == "DOM6D":
        if _dom_perf == null:
            if not _poll() or not _available(origin, 9):
                return
            _dom_perf = load("res://scripts/hydraulics/domain_perf_certification.gd").new()
        var result: String = _dom_perf.step(runtime, origin)
        if result == "WAIT":
            return
        if result != "PASS":
            _fail(result)
            return
        _dom_perf = null
        _pass_job()
        return
'@
$a = $a.Replace($anchor, $insert + "`n" + $anchor)
$b = $b.Replace("'DOM6C2')]", "'DOM6C2','DOM6D')]")
[IO.File]::WriteAllText($p, $a)
[IO.File]::WriteAllText($s, $b)
Write-Host 'DOM6D installed'
