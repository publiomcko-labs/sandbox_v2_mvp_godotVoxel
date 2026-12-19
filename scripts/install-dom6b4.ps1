$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$p = Join-Path $root 'godot/scripts/hydraulics/geometry_certification.gd'
$s = Join-Path $root 'scripts/geo-certification.ps1'
$a = [IO.File]::ReadAllText($p)
$b = [IO.File]::ReadAllText($s)
if ($a.Contains('DOM6B4') -or $b.Contains('DOM6B4')) { throw 'Already installed or partial installation' }
$anchor = '    if job == "DOM6B3":'
if (-not $a.Contains($anchor) -or -not $a.Contains('"GEO6B2", "DOM6B3"]') -or -not $b.Contains("'DOM6B3')]")) { throw 'Unexpected baseline; no changes made' }
$a = $a.Replace('"GEO6B2", "DOM6B3"]', '"GEO6B2", "DOM6B3", "DOM6B4"]')
$insert = @'
    if job == "DOM6B4":
        if not _poll() or not _available(origin, 9):
            return
        var probe = load("res://scripts/hydraulics/domain_coverage_certification.gd").new()
        var result: Dictionary = probe.run(runtime, origin)
        print("DOM6B4_REAL ", result)
        if result.get("status") == "PASS":
            _pass_job()
        else:
            _fail(str(result))
        return
'@
$a = $a.Replace($anchor, $insert + "`n" + $anchor)
$b = $b.Replace("'DOM6B3')]", "'DOM6B3','DOM6B4')]")
[IO.File]::WriteAllText($p, $a)
[IO.File]::WriteAllText($s, $b)
Write-Host 'DOM6B4 installed'
