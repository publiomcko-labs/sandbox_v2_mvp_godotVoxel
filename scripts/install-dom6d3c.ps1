$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$p = Join-Path $root 'godot/scripts/hydraulics/geometry_certification.gd'
$s = Join-Path $root 'scripts/geo-certification.ps1'
$a = [IO.File]::ReadAllText($p)
$b = [IO.File]::ReadAllText($s)
$anchor = '    if job == "DOM6D2":'
if ($a.Contains('DOM6D3C') -or $b.Contains('DOM6D3C')) { throw 'Already installed or partial installation' }
if (-not $a.Contains($anchor) -or -not $a.Contains('"DOM6D2"]') -or -not $b.Contains("'DOM6D2')]")) { throw 'Unexpected baseline; no changes made' }
$a = $a.Replace('"DOM6D2"]', '"DOM6D2", "DOM6D3C"]')
$a = $a.Replace('var _dom_scale = null', 'var _dom_scale = null' + "`n" + 'var _dom_incremental = null')
$insert = @'
    if job == "DOM6D3C":
        if _dom_incremental == null:
            if not _poll() or not _available(origin, 35):
                return
            _dom_incremental = load("res://scripts/hydraulics/domain_incremental_certification.gd").new()
        var result: String = _dom_incremental.step(runtime, origin)
        if result == "WAIT":
            return
        if result != "PASS":
            _fail(result)
            return
        _dom_incremental = null
        _pass_job()
        return
'@
$a = $a.Replace($anchor, $insert + "`n" + $anchor)
$b = $b.Replace("'DOM6D2')]", "'DOM6D2','DOM6D3C')]")
[IO.File]::WriteAllText($p, $a)
[IO.File]::WriteAllText($s, $b)
Write-Host 'DOM6D3C installed'
