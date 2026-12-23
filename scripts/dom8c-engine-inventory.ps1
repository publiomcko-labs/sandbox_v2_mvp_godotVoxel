param(
    [Parameter(Mandatory=$true)][string]$VoxelModule,
    [Parameter(Mandatory=$true)][string]$GodotExe
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$module = (Resolve-Path $VoxelModule).Path
$engine = (Resolve-Path $GodotExe).Path
if (-not (Test-Path (Join-Path $module 'terrain/variable_lod/voxel_lod_terrain.cpp'))) {
    throw 'VoxelModule must point to the actual custom Voxel Tools source, not the game project.'
}
$out = Join-Path $PWD.Path ("worlds/scout_certifications/dom8c_engine_inventory_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
git rev-parse HEAD | Set-Content "$out/project_head.txt"
Get-FileHash $engine -Algorithm SHA256 | Out-File "$out/engine.txt"
$module | Set-Content "$out/module_path.txt"
$ErrorActionPreference = 'Continue'
git -C $module rev-parse --show-toplevel HEAD 2>&1 | Out-File "$out/module_head.txt"
$gitCode = $LASTEXITCODE
git -C $module status --short -- . 2>&1 | Out-File "$out/module_status.txt"
git -C $module diff --binary HEAD -- . 2>&1 | Out-File "$out/module_diff.txt"
$ErrorActionPreference = 'Stop'
# Read-only inventory of the actual module, not a reconstruction from a
# presumed upstream version. Include installation, task and storage paths.
$dirs = @('terrain','meshers','engine','storage','util')
foreach ($dir in $dirs) {
    $path = Join-Path $module $dir
    if (-not (Test-Path $path)) { continue }
    $files = @(Get-ChildItem $path -Recurse -File | Where-Object { $_.Extension -in '.cpp','.h','.hpp','.inl','.c' })
    foreach ($file in $files) {
        $relative = $file.FullName.Substring($module.Length+1)
        $hash = (Get-FileHash $file.FullName -Algorithm SHA256).Hash
        "$hash $relative" | Add-Content "$out/source_hashes.txt"
        $matches = @(Select-String -LiteralPath $file.FullName -Pattern 'collision_mesh|collision_shape|collider|mesh_output|apply_mesh|meshing_task|geo7_data_state')
        if ($matches.Count -gt 0) {
            $dest = Join-Path "$out/source" $relative
            New-Item -ItemType Directory -Path (Split-Path $dest) -Force | Out-Null
            Copy-Item -LiteralPath $file.FullName -Destination $dest
            foreach ($match in $matches) { "${relative}:$($match.LineNumber): $($match.Line.Trim())" | Add-Content "$out/collider_index.txt" }
        }
    }
}
if (-not (Test-Path "$out/collider_index.txt")) { throw 'No collider/mesh source matches: verify module path.' }
if ($gitCode -ne 0) { Write-Warning 'Module revision not resolved; source inventory is not an authenticated checkout.' }
Write-Host 'DOM8C ENGINE INVENTORY COLLECTED (not a collider certificate)'
