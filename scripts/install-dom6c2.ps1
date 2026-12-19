$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$p = Join-Path $root 'godot/scripts/hydraulics/geometry_certification.gd'
$s = Join-Path $root 'scripts/geo-certification.ps1'
$a = [IO.File]::ReadAllText($p)
$b = [IO.File]::ReadAllText($s)
$anchor = '    if job == "DOM6C1":'
if ($a.Contains('DOM6C2') -or $b.Contains('DOM6C2')) { throw 'Already installed or partial installation' }
if (-not $a.Contains($anchor) -or -not $a.Contains('"DOM6C1"]') -or -not $b.Contains("'DOM6C1')]")) { throw 'Unexpected baseline; no changes made' }
$a = $a.Replace('"DOM6C1"]', '"DOM6C1", "DOM6C2"]')
$a = $a.Replace('var initial_samples: Dictionary = {}', 'var initial_samples: Dictionary = {}' + "`n" + 'var _dom_stream = null')
$insert = @'
    if job == "DOM6C2":
        if phase == 0:
            if not _poll() or not _available(origin, 9):
                return
            _dom_stream = load("res://scripts/hydraulics/domain_stream_certification.gd").new()
            var result: String = _dom_stream.baseline(runtime, origin)
            if result != "PASS":
                _fail(result)
                return
            _advance()
        elif phase == 1:
            if _move(true):
                _advance()
        elif phase == 2 or phase == 4:
            if not _poll():
                return
            var result: String = _dom_stream.check(runtime, phase == 4)
            if result == "WAIT":
                return
            if result != "PASS":
                _fail(result)
                return
            if phase == 4:
                _dom_stream = null
                _pass_job()
            else:
                _advance()
        elif phase == 3:
            if _move(false):
                _advance()
        return
'@
$a = $a.Replace($anchor, $insert + "`n" + $anchor)
$b = $b.Replace("'DOM6C1')]", "'DOM6C1','DOM6C2')]")
[IO.File]::WriteAllText($p, $a)
[IO.File]::WriteAllText($s, $b)
Write-Host 'DOM6C2 installed'
