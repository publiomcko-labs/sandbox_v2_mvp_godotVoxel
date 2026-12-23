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
# Authenticated pinned upstream blobs for the exact pipeline entrypoints.
# A mismatch is inventory, not a license to overwrite the installed source.
'pinned_voxel_tools=2ac9f5f8a8219bf499314cc0fad54ffc47df908f' | Set-Content "$out/pinned_comparison.txt"
$critical = @{
    'meshers/mesh_block_task.h' = 'f478a4de2b590f5cede22c5497bebef74d264ee3'
    'meshers/mesh_block_task.cpp' = '1a9a7bc993b6948aaca3edec9cf9df01eebc195d'
    'engine/voxel_engine.h' = 'e21ef5e100fdea8ee052014ca791e00dd2c9969d'
    'engine/voxel_engine.cpp' = 'fa8e8893f84c5cf11d3a0785d70b71faa63b2d6a'
    'engine/meshing_dependency.h' = 'dbe64200a4a0c20f29a2bff6f76fe60b3147d2ae'
    'terrain/variable_lod/voxel_lod_terrain.h' = 'afda2bd165b336479b69d2dde64111d0491bb6fc'
    'terrain/variable_lod/voxel_lod_terrain.cpp' = '5f658224977816be24dc0d1f237c0f46ded0b332'
    'terrain/variable_lod/voxel_lod_terrain_update_task.cpp' = '371c692825aae42785c091c31f89c394c576553f'
    'terrain/variable_lod/voxel_lod_terrain_update_task.h' = 'd24747e43e391e1b8e6fac2f9402e3e1d5895106'
    'terrain/variable_lod/voxel_lod_terrain_update_data.h' = 'b8e58cfc86ec510650e642d401f663c050c4fbba'
    'terrain/variable_lod/voxel_mesh_block_vlt.h' = '980406cc7c3e17f93006fdc7538b91ede2bccb86'
    'terrain/variable_lod/voxel_mesh_block_vlt.cpp' = '864609c973f0524751cc684ca4c54edbed825490'
    'terrain/voxel_mesh_block.h' = '6f64b824ca6bfc058fcb4c38e7da10cf1962f33a'
    'terrain/voxel_mesh_block.cpp' = 'd4e8adcfc2e5a9ef5217b4e19e42e0da811af3e3'
    'util/godot/direct_static_body.h' = '546a6512e6dbed0baaedf3e4f41608fe09788e07'
    'util/godot/direct_static_body.cpp' = 'b34735cfd9b45192b80e511a15cffa110b65f3f6'
    'storage/voxel_data.h' = 'a926bf63498a74a0a3ce48f32ed08f777097f02c'
    'storage/voxel_data.cpp' = '61e20f25348dbbaccf0fd5361e05c339a14a477b'
    'storage/voxel_data_map.h' = '853a87f341e504ea4f40fa20ac2bf595e2d49962'
    'storage/voxel_data_map.cpp' = '7ae01d170bf3600f39cf11be7859d63dd1cabc87'
    'edition/voxel_tool.h' = '8e5ef4ffc49be2de1929e35eadf57671b92a6f7d'
    'edition/voxel_tool.cpp' = '92c80af9219b6bbc7f35d75a3c84f2c6870472d5'
    'edition/voxel_tool_lod_terrain.h' = '8954dbeda520ce706697307bddcde2f855724d2b'
    'edition/voxel_tool_lod_terrain.cpp' = 'e6aec818798bc58e659d578e81daf7d95219c438'
}
$dirs = @('terrain','meshers','engine','storage','util','edition')
foreach ($dir in $dirs) {
    $path = Join-Path $module $dir
    if (-not (Test-Path $path)) { continue }
    $files = @(Get-ChildItem $path -Recurse -File | Where-Object { $_.Extension -in '.cpp','.h','.hpp','.inl','.c' })
    foreach ($file in $files) {
        $relative = $file.FullName.Substring($module.Length+1)
        $key = $relative.Replace('\','/')
        $hash = (Get-FileHash $file.FullName -Algorithm SHA256).Hash
        "$hash $relative" | Add-Content "$out/source_hashes.txt"
        $matches = @(Select-String -LiteralPath $file.FullName -Pattern 'collision_mesh|collision_shape|collider|collision_active|collision_loaded|mesh_output|apply_mesh|meshing_task|mesh_blocks_pending_update|post_edit_area|drop_collision|geo7_data_state')
        if ($critical.ContainsKey($key)) {
            $actual = (& git hash-object --no-filters $file.FullName).Trim()
            if ($LASTEXITCODE -ne 0) { throw "Cannot hash $key" }
            "$key pinned=$($critical[$key]) actual=$actual" | Add-Content "$out/pinned_comparison.txt"
        }
        if ($matches.Count -gt 0 -or $critical.ContainsKey($key)) {
            $dest = Join-Path "$out/source" $relative
            New-Item -ItemType Directory -Path (Split-Path $dest) -Force | Out-Null
            Copy-Item -LiteralPath $file.FullName -Destination $dest
            foreach ($match in $matches) { "${relative}:$($match.LineNumber): $($match.Line.Trim())" | Add-Content "$out/collider_index.txt" }
        }
    }
}
foreach ($key in ($critical.Keys | Sort-Object)) {
    if (-not (Test-Path (Join-Path $module $key) -PathType Leaf)) {
        "$key pinned=$($critical[$key]) actual=MISSING" | Add-Content "$out/pinned_comparison.txt"
    }
}
if (-not (Test-Path "$out/collider_index.txt")) { throw 'No collider/mesh source matches: verify module path.' }
if ($gitCode -ne 0) { Write-Warning 'Module revision not resolved; source inventory is not an authenticated checkout.' }
Write-Host 'DOM8C ENGINE INVENTORY COLLECTED (not a collider certificate)'
# Package only the collected module source/receipts, not the engine or
# entire game checkout. No upload is performed.
$zip = "$out.zip"
Compress-Archive -Path (Join-Path $out '*') -DestinationPath $zip -CompressionLevel Optimal
Get-FileHash -LiteralPath $zip -Algorithm SHA256 | Out-File "$zip.sha256.txt"
Write-Host "INVENTORY_ZIP=$zip"
