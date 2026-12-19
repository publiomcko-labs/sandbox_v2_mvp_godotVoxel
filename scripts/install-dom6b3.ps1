$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$p = Join-Path $root 'godot/scripts/hydraulics/geometry_certification.gd'
$s = Join-Path $root 'scripts/geo-certification.ps1'
$a = [IO.File]::ReadAllText($p)
$b = [IO.File]::ReadAllText($s)
if ($a.Contains('DOM6B3') -or $b.Contains('DOM6B3')) { throw 'Already installed or partial installation; inspect files.' }
$anchor = '    if job == "GEO3" or job == "GEO6B2":'
if (-not $a.Contains($anchor) -or -not $a.Contains('"GEO6B2"]') -or -not $b.Contains("'GEO6B2')]")) { throw 'Unexpected baseline; no changes made.' }
# Only extend VALID, not FULL.
$a = $a.Replace('const VALID := ["QUICK", "FULL", "GEO1", "GEO2", "GEO3", "GEO3B", "GEO4A", "GEO4B", "GEO6A", "GEO6B", "GEO6B2"]', 'const VALID := ["QUICK", "FULL", "GEO1", "GEO2", "GEO3", "GEO3B", "GEO4A", "GEO4B", "GEO6A", "GEO6B", "GEO6B2", "DOM6B3"]')
$insert = @'
    if job == "DOM6B3":
        if not _poll() or not _available(origin, 9):
            return
        var probe = load("res://scripts/hydraulics/domain_real_certification.gd").new()
        var result: Dictionary = probe.run(runtime, origin)
        print("DOM6B3_REAL ", result)
        if result.get("status") == "PASS":
            _pass_job()
        else:
            _fail(str(result))
        return
'@
$a = $a.Replace($anchor, $insert + "`n" + $anchor)
$b = $b.Replace("'GEO6B2')]", "'GEO6B2','DOM6B3')]")
if (-not $a.Contains('"GEO6B2", "DOM6B3"]')) { throw 'VALID anchor mismatch' }
[IO.File]::WriteAllText($p, $a)
[IO.File]::WriteAllText($s, $b)
Write-Host 'DOM6B3 installed'
