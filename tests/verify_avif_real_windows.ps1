param([Parameter(Mandatory=$true)][string]$BuildDirectory)
$ErrorActionPreference = 'Stop'
$root = Join-Path (Resolve-Path $BuildDirectory).Path 'avif-real-fixtures'
$probe = Join-Path (Resolve-Path $BuildDirectory).Path 'Release\avif_container_probe.exe'
$manifest = Get-Content -LiteralPath (Join-Path $root 'manifest.json') -Raw | ConvertFrom-Json
if ($manifest.revision -ne $env:GITHUB_SHA) { throw 'AVIF fixture revision mismatch' }
if (@($manifest.positive).Count -ne 31 -or @($manifest.negative).Count -ne 30) { throw 'AVIF fixture coverage mismatch' }
function Digest([string]$path) { (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant() }
function Source($row) {
    if ($row.file -notmatch '^[a-z0-9-]+\.avif$') { throw 'Invalid fixture name' }
    $path = Join-Path $root $row.file
    if ((Digest $path) -ne $row.sha256) { throw "Fixture hash mismatch: $path" }
    return $path
}
$v = $manifest.inverse_vectors
if ($null -eq $v -or $v.status -ne 'PASS' -or $v.combinations -ne 468 -or $v.sizes -ne 19 -or $v.blocks -le 0 -or $v.samples -le 0) { throw 'Independent inverse vectors missing' }
$vectorInput = Join-Path $root 'inverse-vectors.txt'
$vectorOutput = Join-Path (Resolve-Path $BuildDirectory).Path 'inverse-vectors-windows.txt'
if ((Digest $vectorInput) -ne $v.input_sha256) { throw 'Inverse vector input hash mismatch' }
$vectorProbe = Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_inverse_transform_tests.exe'
& $vectorProbe --external-vectors $vectorInput $vectorOutput
if ($LASTEXITCODE -ne 0 -or (Digest $vectorOutput) -ne $v.output_sha256) { throw 'Independent inverse vector Windows mismatch' }
Remove-Item -LiteralPath $vectorOutput -Force
Write-Output "Strict independent inverse vector qualification: $($v.combinations) combinations, $($v.blocks) blocks, $($v.samples) samples, same-run SHA256 PASS"
$p = $manifest.basic_prediction
if ($null -eq $p -or $p.status -ne 'PASS' -or $p.combinations -ne 570 -or $p.blocks -ne 13680 -or $p.sizes -ne 19 -or $p.modes -ne 10 -or $p.samples -le 0) { throw 'Independent basic prediction missing' }
$predInput=Join-Path $root 'basic-pred-vectors.txt'
$predOutput=Join-Path (Resolve-Path $BuildDirectory).Path 'basic-pred-windows.txt'
$predProbe=Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_intra_prediction_tests.exe'
if ((Digest $predInput) -ne $p.input_sha256) { throw 'Basic prediction input hash mismatch' }
& $predProbe --external-vectors $predInput $predOutput
if ($LASTEXITCODE -ne 0 -or (Digest $predOutput) -ne $p.output_sha256) { throw 'Independent basic prediction Windows mismatch' }
Remove-Item -LiteralPath $predOutput -Force
Write-Output "Strict independent basic prediction qualification: $($p.combinations) combinations, $($p.blocks) blocks, $($p.samples) samples, same-run SHA256 PASS"
$a = $manifest.directional_prediction
if ($null -eq $a -or $a.status -ne 'PASS' -or $a.combinations -ne 3192 -or $a.blocks -ne 19152 -or $a.sizes -ne 19 -or $a.angles -ne 56 -or $a.edge_filter -ne $false -or $a.samples -le 0) { throw 'Independent directional prediction missing' }
$angleInput=Join-Path $root 'angle-pred-vectors.txt'
$angleOutput=Join-Path (Resolve-Path $BuildDirectory).Path 'angle-pred-windows.txt'
$angleProbe=Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_directional_prediction_tests.exe'
if ((Digest $angleInput) -ne $a.input_sha256) { throw 'Directional prediction input hash mismatch' }
& $angleProbe --external-vectors $angleInput $angleOutput
if ($LASTEXITCODE -ne 0 -or (Digest $angleOutput) -ne $a.output_sha256) { throw 'Independent directional prediction Windows mismatch' }
Remove-Item -LiteralPath $angleOutput -Force
Write-Output "Strict independent directional prediction qualification: $($a.combinations) combinations, $($a.blocks) blocks, $($a.samples) samples, same-run SHA256 PASS"
$f = $manifest.filtered_prediction
if ($null -eq $f -or $f.status -ne 'PASS' -or $f.combinations -ne 12768 -or $f.blocks -ne 38304 -or $f.sizes -ne 19 -or $f.angles -ne 56 -or $f.edge_filter -ne $true -or $f.smooth_contexts -ne 2 -or $f.extent_cases -ne 2 -or $f.samples -le 0) { throw 'Independent filtered prediction missing' }
$filteredInput=Join-Path $root 'filtered-pred-vectors.txt'
$filteredOutput=Join-Path (Resolve-Path $BuildDirectory).Path 'filtered-pred-windows.txt'
$filteredProbe=Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_directional_prediction_tests.exe'
if ((Digest $filteredInput) -ne $f.input_sha256) { throw 'Filtered prediction input hash mismatch' }
& $filteredProbe --filtered-vectors $filteredInput $filteredOutput
if ($LASTEXITCODE -ne 0 -or (Digest $filteredOutput) -ne $f.output_sha256) { throw 'Independent filtered prediction Windows mismatch' }
Remove-Item -LiteralPath $filteredOutput -Force
Write-Output "Strict independent filtered prediction qualification: $($f.combinations) combinations, $($f.blocks) blocks, $($f.samples) samples, same-run SHA256 PASS"
$e = $manifest.edge_preparation
if ($null -eq $e -or $e.status -ne 'PASS' -or $e.cases -ne 361152 -or $e.mode_angle_cases -ne 66 -or $e.sizes -ne 19 -or $e.availability_cases -ne 4 -or $e.extension_cases -ne 4 -or $e.filter_cases -ne 2 -or $e.extent_cases -ne 3 -or $e.edge_samples -le 0) { throw 'Independent edge preparation missing' }
$edgeInput=Join-Path $root 'edge-prep-vectors.txt'
$edgeOutput=Join-Path (Resolve-Path $BuildDirectory).Path 'edge-prep-windows.txt'
$edgeProbe=Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_intra_edges_tests.exe'
if ((Digest $edgeInput) -ne $e.input_sha256) { throw 'Edge preparation input hash mismatch' }
& $edgeProbe --external-vectors $edgeInput $edgeOutput
if ($LASTEXITCODE -ne 0 -or (Digest $edgeOutput) -ne $e.output_sha256) { throw 'Independent edge preparation Windows mismatch' }
Remove-Item -LiteralPath $edgeOutput -Force
Write-Output "Strict independent edge preparation qualification: $($e.cases) cases, $($e.edge_samples) edge samples, same-run SHA256 PASS"
$rp = $manifest.raster_prediction
if ($null -eq $rp -or $rp.status -ne 'PASS' -or $rp.cases -ne 55632 -or $rp.mode_angle_cases -ne 61 -or $rp.sizes -ne 19 -or $rp.raster_cases -ne 8 -or $rp.filter_cases -ne 2 -or $rp.samples -le 0) { throw 'Independent raster prediction missing' }
$rasterInput=Join-Path $root 'raster-pred-vectors.txt'
$rasterOutput=Join-Path (Resolve-Path $BuildDirectory).Path 'raster-pred-windows.txt'
$rasterProbe=Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_raster_prediction_tests.exe'
if ((Digest $rasterInput) -ne $rp.input_sha256) { throw 'Raster prediction input hash mismatch' }
& $rasterProbe --external-vectors $rasterInput $rasterOutput
if ($LASTEXITCODE -ne 0 -or (Digest $rasterOutput) -ne $rp.output_sha256) { throw 'Independent raster prediction Windows mismatch' }
Remove-Item -LiteralPath $rasterOutput -Force
Write-Output "Strict independent raster prediction qualification: $($rp.cases) cases, $($rp.samples) samples, same-run SHA256 PASS"
$fi=$manifest.filter_intra
if ($null -eq $fi -or $fi.status -ne 'PASS' -or $fi.combinations -ne 210 -or $fi.blocks -ne 5040 -or $fi.samples -ne 1203840 -or $fi.sizes -ne 14 -or $fi.modes -ne 5 -or @($fi.depths).Count -ne 3) { throw 'Independent filter intra missing' }
$fiInput=Join-Path $root 'filter-intra-vectors.txt'
$fiOutput=Join-Path (Resolve-Path $BuildDirectory).Path 'filter-intra-windows.txt'
$fiProbe=Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_filter_intra_tests.exe'
if ((Digest $fiInput) -ne $fi.input_sha256) { throw 'Filter intra input hash mismatch' }
& $fiProbe --external-vectors $fiInput $fiOutput
if ($LASTEXITCODE -ne 0 -or (Digest $fiOutput) -ne $fi.output_sha256) { throw 'Independent filter intra Windows mismatch' }
Remove-Item -LiteralPath $fiOutput -Force
Write-Output "Strict independent filter intra qualification: $($fi.combinations) combinations, $($fi.blocks) blocks, $($fi.samples) samples, same-run SHA256 PASS"
$fr=$manifest.filter_raster
if ($null -eq $fr -or $fr.status -ne 'PASS' -or $fr.cases -ne 3360 -or $fr.samples -ne 802560 -or $fr.sizes -ne 14 -or $fr.modes -ne 5 -or $fr.raster_cases -ne 8 -or $fr.filter_cases -ne 2) { throw 'Independent filter raster missing' }
$frInput=Join-Path $root 'filter-raster-vectors.txt'
$frOutput=Join-Path (Resolve-Path $BuildDirectory).Path 'filter-raster-windows.txt'
if ((Digest $frInput) -ne $fr.input_sha256) { throw 'Filter raster input hash mismatch' }
& $rasterProbe --external-vectors $frInput $frOutput
if ($LASTEXITCODE -ne 0 -or (Digest $frOutput) -ne $fr.output_sha256) { throw 'Independent filter raster Windows mismatch' }
Remove-Item -LiteralPath $frOutput -Force
Write-Output "Strict independent filter raster qualification: $($fr.cases) cases, $($fr.samples) samples, same-run SHA256 PASS"
$rf=$manifest.real_filter_raster
if ($null -eq $rf -or $rf.status -ne 'PASS' -or $rf.corpus -ne 50 -or $rf.files -le 0 -or $rf.cases -le 0 -or $rf.samples -le 0) { throw 'Real filter raster qualification missing' }
$rfInput=Join-Path $root 'real-filter-raster-vectors.txt'
$rfOutput=Join-Path (Resolve-Path $BuildDirectory).Path 'real-filter-raster-windows.txt'
if ((Digest $rfInput) -ne $rf.input_sha256) { throw 'Real filter raster input hash mismatch' }
& $rasterProbe --real-filter $rfInput $rfOutput
if ($LASTEXITCODE -ne 0 -or (Digest $rfOutput) -ne $rf.output_sha256) { throw 'Real filter raster Windows mismatch' }
Remove-Item -LiteralPath $rfOutput -Force
Write-Output "Strict real filter raster qualification: $($rf.files) files, $($rf.cases) cases, $($rf.samples) samples, same-run SHA256 PASS"
$pp=$manifest.palette_prediction
if ($null -eq $pp -or $pp.status -ne 'PASS' -or $pp.cases -ne 1596 -or $pp.samples -ne 1141056 -or $pp.sizes -ne 19 -or @($pp.palette_sizes).Count -ne 7 -or @($pp.depths).Count -ne 3) { throw 'Independent palette prediction missing' }
$ppInput=Join-Path $root 'palette-pred-vectors.txt'
$ppOutput=Join-Path (Resolve-Path $BuildDirectory).Path 'palette-pred-windows.txt'
$ppProbe=Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_palette_prediction_tests.exe'
if ((Digest $ppInput) -ne $pp.input_sha256) { throw 'Palette prediction input hash mismatch' }
& $ppProbe --external-vectors $ppInput $ppOutput
if ($LASTEXITCODE -ne 0 -or (Digest $ppOutput) -ne $pp.output_sha256) { throw 'Independent palette prediction Windows mismatch' }
Remove-Item -LiteralPath $ppOutput -Force
Write-Output "Strict independent palette prediction: $($pp.cases) cases, $($pp.samples) samples, same-run SHA256 PASS"
$cf=$manifest.cfl_prediction
if ($null -eq $cf -or $cf.status -ne 'PASS' -or $cf.cases -ne 5400 -or $cf.ac_samples -le 0 -or $cf.ac_samples -ne $cf.prediction_samples -or $cf.sizes -ne 14 -or $cf.alpha_values -ne 33 -or $cf.dc_modes -ne 4 -or @($cf.depths).Count -ne 3 -or @($cf.layouts).Count -ne 3) { throw 'Independent CfL qualification missing' }
$cfInput=Join-Path $root 'cfl-vectors.txt'
$cfOutput=Join-Path (Resolve-Path $BuildDirectory).Path 'cfl-windows.txt'
$cfProbe=Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_cfl_prediction_tests.exe'
if ((Digest $cfInput) -ne $cf.input_sha256) { throw 'CfL input hash mismatch' }
& $cfProbe --external-vectors $cfInput $cfOutput
if ($LASTEXITCODE -ne 0 -or (Digest $cfOutput) -ne $cf.output_sha256) { throw 'CfL output mismatch' }
Remove-Item -LiteralPath $cfOutput -Force
Write-Output "Strict independent CfL prediction: $($cf.cases) cases, $($cf.ac_samples) AC and $($cf.prediction_samples) pixel samples, same-run SHA256 PASS"
$ibp=$manifest.intrabc_prediction
if ($null -eq $ibp -or $ibp.status -ne 'PASS' -or $ibp.cases -ne 1584 -or $ibp.samples -ne 3337344 -or $ibp.sizes -ne 22 -or $ibp.phases -ne 4 -or @($ibp.depths).Count -ne 3) { throw 'Independent IntraBC prediction qualification missing' }
$ibpInput=Join-Path $root 'intrabc-pred-vectors.txt'
$ibpOutput=Join-Path (Resolve-Path $BuildDirectory).Path 'intrabc-pred-windows.txt'
$ibpProbe=Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_intrabc_prediction_tests.exe'
if ((Digest $ibpInput) -ne $ibp.input_sha256) { throw 'IntraBC prediction input hash mismatch' }
& $ibpProbe --external-vectors $ibpInput $ibpOutput
if ($LASTEXITCODE -ne 0 -or (Digest $ibpOutput) -ne $ibp.output_sha256) { throw 'IntraBC prediction output mismatch' }
Remove-Item -LiteralPath $ibpOutput -Force
Write-Output "Strict independent IntraBC prediction: $($ibp.cases) cases, $($ibp.samples) samples, same-run SHA256 PASS"
$rib=$manifest.real_intrabc_raster
if ($null -eq $rib -or $rib.status -ne 'PASS' -or $rib.corpus -ne 50 -or $rib.files -lt 5 -or $rib.cases -le 0 -or $rib.samples -le 0 -or $rib.integer -le 0 -or $rib.fractional -le 0 -or $rib.skip -le 0 -or $rib.coded -le 0 -or $rib.cross_sb_row -le 0 -or @($rib.planes).Count -ne 3) { throw 'Real IntraBC qualification missing' }
$ribInput=Join-Path $root 'real-intrabc-vectors.txt'
$ribOutput=Join-Path (Resolve-Path $BuildDirectory).Path 'real-intrabc-windows.txt'
if ((Digest $ribInput) -ne $rib.input_sha256) { throw 'Real IntraBC input hash mismatch' }
& $ibpProbe --real-intrabc $ribInput $ribOutput
if ($LASTEXITCODE -ne 0 -or (Digest $ribOutput) -ne $rib.output_sha256) { throw 'Real IntraBC output mismatch' }
Write-Output "Strict real IntraBC raster qualification: $($rib.files) files, $($rib.cases) cases, $($rib.samples) samples, same-run SHA256 PASS"
$rcf=$manifest.real_cfl_raster
if ($null -eq $rcf -or $rcf.status -ne 'PASS' -or $rcf.corpus -ne 50 -or $rcf.files -le 0 -or $rcf.cases -le 0 -or $rcf.samples -le 0 -or @($rcf.planes).Count -ne 2) { throw 'Real CfL qualification missing' }
$rcfInput=Join-Path $root 'real-cfl-vectors.txt'
$rcfOutput=Join-Path (Resolve-Path $BuildDirectory).Path 'real-cfl-windows.txt'
if ((Digest $rcfInput) -ne $rcf.input_sha256) { throw 'Real CfL input hash mismatch' }
& $cfProbe --real-cfl $rcfInput $rcfOutput
if ($LASTEXITCODE -ne 0 -or (Digest $rcfOutput) -ne $rcf.output_sha256) { throw 'Real CfL output mismatch' }
Remove-Item -LiteralPath $rcfOutput -Force
Write-Output "Strict real CfL raster qualification: $($rcf.files) files, $($rcf.cases) cases, $($rcf.samples) AC and pixel samples, same-run SHA256 PASS"
$rpPal=$manifest.real_palette_prediction
if ($null -eq $rpPal -or $rpPal.status -ne 'PASS' -or $rpPal.corpus -ne 50 -or $rpPal.files -le 0 -or $rpPal.blocks -le 0 -or $rpPal.samples -le 0 -or $rpPal.tx -le 0 -or @($rpPal.planes).Count -ne 3) { throw 'Real palette prediction qualification missing' }
$pe=$manifest.partition_edges
if ($null -eq $pe -or $pe.status -ne 'PASS' -or $pe.files -ne 47 -or $pe.leaves -le 0 -or @($pe.masks).Count -lt 4) { throw 'Strict real partition edge qualification missing' }
$te=$manifest.prediction_edges
if ($null -eq $te -or $te.status -ne 'PASS' -or $te.files -ne 50 -or $te.ordinary_skip_files -ne 2 -or $te.edge_filter_disabled_files -ne 1 -or $te.files_with_prediction -le 0 -or $te.transforms -le $te.skipped -or $te.skipped -lt 640 -or @($te.planes).Count -ne 3 -or @($te.extension_pairs).Count -ne 4 -or @($te.availability_pairs).Count -ne 4) { throw 'Strict real transform edge qualification missing' }
$sm=$manifest.smooth_context
if ($null -eq $sm -or $sm.status -ne 'PASS' -or $sm.files -ne 50 -or $sm.predictions -ne $te.transforms -or $sm.smooth -le 0 -or $sm.smooth -ge $sm.predictions -or $sm.filtered -le 0 -or $sm.filtered -ge $sm.predictions -or $sm.smooth_filtered -le 0 -or $sm.unfiltered -ne 62 -or $sm.smooth_unfiltered -ne 8 -or @($sm.smooth_planes).Count -ne 3) { throw 'Strict real smooth neighbor qualification missing' }
$out = Join-Path (Resolve-Path $BuildDirectory).Path 'avif-native.obu'
$rows = @()
foreach ($row in $manifest.positive) {
    $src = Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    $raw = & $probe $src $out --validate-direct-header
    if ($LASTEXITCODE -ne 0) { throw "AVIF native probe failed: $src" }
    $got = $raw | ConvertFrom-Json
    $want = $row.expected
    foreach ($field in @('id','width','height','profile','level','depth','monochrome','subsampling_x','subsampling_y','bytes')) {
        if ($got.$field -ne $want.$field) { throw "$src field $field differs" }
    }
    foreach ($field in @('extents','obus')) {
        if ((ConvertTo-Json -InputObject $got.$field -Depth 8 -Compress) -ne (ConvertTo-Json -InputObject $want.$field -Depth 8 -Compress)) { throw "$src array $field differs" }
    }
    if ((Digest $out) -ne $row.obu_sha256 -or (Digest $src) -ne $row.sha256) { throw "$src payload/source mismatch" }
    $sequenceProbe = Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_sequence_probe.exe'
    $seqRaw = & $sequenceProbe $out
    if ($LASTEXITCODE -ne 0) { throw "AV1 sequence probe failed: $src" }
    $seqGot = $seqRaw | ConvertFrom-Json
    $seqWant = $row.sequence_expected
    if ($null -eq $seqWant -or @($seqGot.PSObject.Properties).Count -ne @($seqWant.PSObject.Properties).Count) { throw "$src sequence field count mismatch" }
    foreach ($property in $seqWant.PSObject.Properties) {
        if ($null -eq $seqGot.PSObject.Properties[$property.Name] -or $seqGot.($property.Name) -ne $property.Value) { throw "$src sequence field $($property.Name) differs" }
    }
    $frameProbe = Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_frame_prefix_probe.exe'
    $frameRaw = & $frameProbe $out
    if ($LASTEXITCODE -ne 0) { throw "AV1 frame prefix probe failed: $src" }
    $frameGot = $frameRaw | ConvertFrom-Json
    $frameWant = $row.frame_prefix_expected
    if ($null -eq $frameWant -or @($frameGot.PSObject.Properties).Count -ne @($frameWant.PSObject.Properties).Count) { throw "$src frame prefix field count mismatch" }
    foreach ($property in $frameWant.PSObject.Properties) {
        if ($null -eq $frameGot.PSObject.Properties[$property.Name] -or $frameGot.($property.Name) -ne $property.Value) { throw "$src frame prefix field $($property.Name) differs" }
    }
    $tileProbe = Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_tile_layout_probe.exe'
    $tileRaw = & $tileProbe $out
    if ($LASTEXITCODE -ne 0) { throw "$src tile probe failed" }
    $tileGot = $tileRaw | ConvertFrom-Json
    $tileWant = $row.tile_expected
    if ($null -eq $tileWant -or @($tileGot.PSObject.Properties).Count -ne @($tileWant.PSObject.Properties).Count) { throw "$src tile field count mismatch" }
    foreach ($property in $tileWant.PSObject.Properties) {
        $actual=$tileGot.($property.Name)
        if ($null -eq $tileGot.PSObject.Properties[$property.Name] -or (ConvertTo-Json -InputObject $actual -Compress) -ne (ConvertTo-Json -InputObject $property.Value -Compress)) { throw "$src tile field $($property.Name) differs" }
    }
    $quantProbe = Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_quantization_probe.exe'
    $quantRaw = & $quantProbe $out
    if ($LASTEXITCODE -ne 0) { throw "$src quantization probe failed" }
    $quantGot = $quantRaw | ConvertFrom-Json
    $quantWant = $row.quant_expected
    if ($null -eq $quantWant -or @($quantGot.PSObject.Properties).Count -ne @($quantWant.PSObject.Properties).Count) { throw "$src quantization field count mismatch" }
    foreach ($property in $quantWant.PSObject.Properties) {
        $actual=$quantGot.($property.Name)
        if ($null -eq $quantGot.PSObject.Properties[$property.Name] -or (ConvertTo-Json -InputObject $actual -Compress) -ne (ConvertTo-Json -InputObject $property.Value -Compress)) { throw "$src quantization field $($property.Name) differs" }
    }
    $filterProbe = Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_filter_header_probe.exe'
    $filterRaw = & $filterProbe $out
    if ($LASTEXITCODE -ne 0) { throw "$src filter probe failed" }
    $filterGot = $filterRaw | ConvertFrom-Json
    $filterWant = $row.filter_expected
    if ($null -eq $filterWant -or @($filterGot.PSObject.Properties).Count -ne @($filterWant.PSObject.Properties).Count) { throw "$src filter field count mismatch" }
    foreach ($property in $filterWant.PSObject.Properties) {
        $actual=$filterGot.($property.Name)
        if ($null -eq $filterGot.PSObject.Properties[$property.Name] -or (ConvertTo-Json -InputObject $actual -Compress) -ne (ConvertTo-Json -InputObject $property.Value -Compress)) { throw "$src filter field $($property.Name) differs" }
    }
    $grainProbe = Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_grain_header_probe.exe'
    $grainRaw = & $grainProbe $out
    if ($LASTEXITCODE -ne 0) { throw "$src grain probe failed" }
    $grainGot = $grainRaw | ConvertFrom-Json
    $grainWant = $row.grain_expected
    if ($null -eq $grainWant -or @($grainGot.PSObject.Properties).Count -ne @($grainWant.PSObject.Properties).Count) { throw "$src grain field count mismatch" }
    foreach ($property in $grainWant.PSObject.Properties) {
        $actual=$grainGot.($property.Name)
        if ($null -eq $grainGot.PSObject.Properties[$property.Name] -or (ConvertTo-Json -InputObject $actual -Compress) -ne (ConvertTo-Json -InputObject $property.Value -Compress)) { throw "$src grain field $($property.Name) differs" }
    }
    $groupsProbe = Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_tile_group_probe.exe'
    $groupsRaw = & $groupsProbe $out
    if ($LASTEXITCODE -ne 0) { throw "$src tile group probe failed" }
    $groupsGot = $groupsRaw | ConvertFrom-Json
    $groupsWant = $row.groups_expected
    foreach ($name in @('groups','tiles')) {
        if ($null -eq $groupsGot.PSObject.Properties[$name] -or (ConvertTo-Json -InputObject $groupsGot.$name -Depth 6 -Compress) -ne (ConvertTo-Json -InputObject $groupsWant.$name -Depth 6 -Compress)) { throw "$src tile group $name differs" }
    }
    $itemBytes = [IO.File]::ReadAllBytes($out)
    $digest = [Security.Cryptography.SHA256]::Create()
    try {
        if (@($groupsGot.tiles).Count -ne @($row.tile_sha256).Count) { throw "$src tile hash count differs" }
        for ($i=0; $i -lt @($groupsGot.tiles).Count; $i++) {
            $v = $groupsGot.tiles[$i]
            $hash = [BitConverter]::ToString($digest.ComputeHash($itemBytes,[int]$v[7],[int]$v[8])).Replace('-','').ToLowerInvariant()
            if ($hash -ne $row.tile_sha256[$i]) { throw "$src tile $i hash mismatch" }
        }
    } finally { $digest.Dispose() }
    $rangeProbe = Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_range_probe.exe'
    $rangeRaw = & $rangeProbe $out
    if ($LASTEXITCODE -ne 0) { throw "$src range probe failed" }
    $rangeGot = $rangeRaw | ConvertFrom-Json
    if ($null -eq $row.range_expected -or (ConvertTo-Json -InputObject $rangeGot.states -Depth 6 -Compress) -ne (ConvertTo-Json -InputObject $row.range_expected.states -Depth 6 -Compress)) { throw "$src range arithmetic states differ" }
    $partitionProbe = Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_partition_probe.exe'
    $partitionRaw = & $partitionProbe $out
    if ($LASTEXITCODE -ne 0) { throw "$src partition probe failed" }
    $partitionGot = $partitionRaw | ConvertFrom-Json
    if ($null -eq $row.partition_expected -or (ConvertTo-Json -InputObject $partitionGot.roots -Depth 6 -Compress) -ne (ConvertTo-Json -InputObject $row.partition_expected.roots -Depth 6 -Compress)) { throw "$src partition roots differ" }
    $restProbe = Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_restoration_probe.exe'
    $restRaw = & $restProbe $out
    if ($LASTEXITCODE -ne 0) { throw "$src restoration probe failed" }
    $restGot = $restRaw | ConvertFrom-Json
    foreach ($name in @('roots','units')) {
        if ($null -eq $row.restoration_expected -or (ConvertTo-Json -InputObject $restGot.$name -Depth 6 -Compress) -ne (ConvertTo-Json -InputObject $row.restoration_expected.$name -Depth 6 -Compress)) { throw "$src restoration $name differs" }
    }
    $blockProbe = Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_first_block_probe.exe'
    $blockRaw = & $blockProbe $out
    if ($LASTEXITCODE -ne 0) { throw "$src first block probe failed" }
    $blockGot = $blockRaw | ConvertFrom-Json
    if ($null -eq $row.first_block_expected -or (ConvertTo-Json -InputObject $blockGot.blocks -Depth 6 -Compress) -ne (ConvertTo-Json -InputObject $row.first_block_expected.blocks -Depth 6 -Compress)) { throw "$src first block differs" }
    $intraProbe = Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_intra_prefix_probe.exe'
    $intraRaw = & $intraProbe $out
    if ($LASTEXITCODE -ne 0) { throw "$src intra prefix probe failed" }
    $intraGot = $intraRaw | ConvertFrom-Json
    if ($null -eq $row.intra_expected -or (ConvertTo-Json -InputObject $intraGot.intra -Depth 6 -Compress) -ne (ConvertTo-Json -InputObject $row.intra_expected.intra -Depth 6 -Compress)) { throw "$src intra prefix differs" }
    $toolsProbe = Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_intra_tools_probe.exe'
    $toolsRaw = & $toolsProbe $out
    if ($LASTEXITCODE -ne 0) { throw "$src intra tools probe failed" }
    $toolsGot = $toolsRaw | ConvertFrom-Json
    if ($null -eq $row.tools_expected -or (ConvertTo-Json -InputObject $toolsGot.tools -Depth 6 -Compress) -ne (ConvertTo-Json -InputObject $row.tools_expected.tools -Depth 6 -Compress)) { throw "$src intra tools differs" }
    $mapsProbe = Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_palette_map_probe.exe'
    $mapsRaw = & $mapsProbe $out
    if ($LASTEXITCODE -ne 0) { throw "$src palette maps probe failed" }
    $mapsGot = $mapsRaw | ConvertFrom-Json
    if ($null -eq $row.maps_expected -or (ConvertTo-Json -InputObject $mapsGot.maps -Depth 6 -Compress) -ne (ConvertTo-Json -InputObject $row.maps_expected.maps -Depth 6 -Compress)) { throw "$src palette maps differ" }
    $txProbe = Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_first_tx_size_probe.exe'
    $txRaw = & $txProbe $out
    if ($LASTEXITCODE -ne 0) { throw "$src first TX size probe failed" }
    $txGot = $txRaw | ConvertFrom-Json
    if ($null -eq $row.tx_expected -or (ConvertTo-Json -InputObject $txGot.tx -Depth 6 -Compress) -ne (ConvertTo-Json -InputObject $row.tx_expected.tx -Depth 6 -Compress)) { throw "$src first TX size differs" }
    # Strict reference qualification must have passed on Linux; require identical native trace.
    if ($null -eq $row.residual_audit.inverse64 -or $null -ne $row.residual_audit.inverse64.first_difference -or $row.residual_audit.inverse64.exact -ne $row.residual_audit.inverse64.reference_transforms) { throw "$src inverse64 reference mismatch" }
    if ($null -eq $row.residual_audit.inverse32 -or $null -ne $row.residual_audit.inverse32.first_difference -or $row.residual_audit.inverse32.exact -ne $row.residual_audit.inverse32.reference_transforms) { throw "$src inverse32 reference mismatch" }
    if ($null -eq $row.residual_audit.inverse16 -or $null -ne $row.residual_audit.inverse16.first_difference -or $row.residual_audit.inverse16.exact -ne $row.residual_audit.inverse16.reference_transforms) { throw "$src inverse16 reference mismatch" }
    if ($null -eq $row.residual_audit.inverse8 -or $null -ne $row.residual_audit.inverse8.first_difference -or $row.residual_audit.inverse8.exact -ne $row.residual_audit.inverse8.reference_transforms) { throw "$src inverse8 reference mismatch" }
    if ($null -eq $row.residual_audit.inverse4 -or $null -ne $row.residual_audit.inverse4.first_difference -or $row.residual_audit.inverse4.exact -ne $row.residual_audit.inverse4.reference_transforms) { throw "$src inverse4 reference mismatch" }
    if ($null -eq $row.residual_audit.dequant -or $null -ne $row.residual_audit.dequant.first_difference -or $row.residual_audit.dequant.exact -ne $row.residual_audit.transforms -or $row.residual_audit.dequant.exact -le 0) { throw "$src missing exact dequant qualification" }
    if ($null -eq $row.residual_audit -or $row.residual_audit.status -ne 'EXACT' -or $row.residual_audit.exit -ne 0 -or $row.residual_audit.coverage.tiles -ne @($row.tx_expected.tx).Count) { throw "$src missing exact residual qualification" }
    $resProbe = Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_residual_trace_probe.exe'
    $resOut = Join-Path (Resolve-Path $BuildDirectory).Path 'av1-residual-native.txt'
    $resErr = Join-Path (Resolve-Path $BuildDirectory).Path 'av1-residual-error.txt'
    $proc = Start-Process -FilePath $resProbe -ArgumentList ('"{0}"' -f $out) -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
    $normalized = [IO.File]::ReadAllText($resOut).Replace("`r`n","`n")
    $hash = [Security.Cryptography.SHA256]::Create()
    try { $resDigest = ([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($proc.ExitCode -ne 0 -or $resDigest -ne $row.residual_audit.sha256) { throw "$src strict residual parity mismatch" }
    Remove-Item -LiteralPath $resOut,$resErr -Force
    $rows += [pscustomobject]@{file=$row.file;status='PASS';residual_audit=$row.residual_audit;sha256=$row.sha256;obu_sha256=$row.obu_sha256;sequence=$seqGot;frame_prefix=$frameGot;tile=$tileGot;quantization=$quantGot;filter_header=$filterGot;grain_header=$grainGot;tile_groups=$groupsGot;range=$rangeGot;partition=$partitionGot;restoration=$restGot;first_block=$blockGot;intra=$intraGot;intra_tools=$toolsGot;palette_maps=$mapsGot;first_tx_size=$txGot}
}
if ($manifest.dequant_status -ne 'PASS' -or $manifest.dequant.files -ne 36 -or $manifest.dequant.exact -ne $manifest.dequant.reference_transforms -or $manifest.dequant.nonzero -le 0) { throw 'Strict dequant qualification missing' }
if ($manifest.inverse4_status -ne 'PASS' -or $manifest.inverse4.exact -ne $manifest.inverse4.reference_transforms -or $manifest.inverse4.exact -le 0 -or $manifest.inverse4.lossless -le 0) { throw 'Strict inverse4 qualification missing' }
if ($manifest.inverse64_status -ne 'PASS' -or $manifest.inverse64.exact -ne $manifest.inverse64.reference_transforms -or $manifest.inverse64.exact -le 0) { throw 'Strict inverse64 qualification missing' }
if ($manifest.inverse32_status -ne 'PASS' -or $manifest.inverse32.exact -ne $manifest.inverse32.reference_transforms -or $manifest.inverse32.exact -le 0) { throw 'Strict inverse32 qualification missing' }
if ($manifest.inverse16_status -ne 'PASS' -or $manifest.inverse16.exact -ne $manifest.inverse16.reference_transforms -or $manifest.inverse16.exact -le 0) { throw 'Strict inverse16 qualification missing' }
if ($manifest.inverse8_status -ne 'PASS' -or $manifest.inverse8.exact -ne $manifest.inverse8.reference_transforms -or $manifest.inverse8.exact -le 0) { throw 'Strict inverse8 qualification missing' }
if ($manifest.intrabc_status -ne 'PASS' -or @($manifest.intrabc_qualification).Count -ne 5) { throw 'Screen strict qualification missing' }
foreach ($fmt in @('gray','yuv420p')) {
    $subset = @($manifest.intrabc_qualification | Where-Object { $_.format -eq $fmt })
    if ($subset.Count -eq 0) { throw "Screen format missing: $fmt" }
    foreach ($key in @('intrabc','intrabc_skipped','intrabc_coded','cross_sb_row')) {
        $total = ($subset | ForEach-Object { $_.blocks.$key } | Measure-Object -Sum).Sum
        if ($total -le 0) { throw "Screen coverage missing: $fmt $key" }
    }
}
foreach ($row in $manifest.intrabc_qualification) {
    if ($row.status -ne 'EXACT' -or $row.exit -ne 0 -or -not $row.blocks.exact -or $row.blocks.intrabc -le 0) { throw 'Screen reference mismatch' }
    if ($null -eq $row.inverse64 -or $null -ne $row.inverse64.first_difference -or $row.inverse64.exact -ne $row.inverse64.reference_transforms) { throw 'Screen inverse64 reference mismatch' }
    if ($null -eq $row.inverse32 -or $null -ne $row.inverse32.first_difference -or $row.inverse32.exact -ne $row.inverse32.reference_transforms) { throw 'Screen inverse32 reference mismatch' }
    if ($null -eq $row.inverse16 -or $null -ne $row.inverse16.first_difference -or $row.inverse16.exact -ne $row.inverse16.reference_transforms) { throw 'Screen inverse16 reference mismatch' }
    if ($null -eq $row.inverse8 -or $null -ne $row.inverse8.first_difference -or $row.inverse8.exact -ne $row.inverse8.reference_transforms) { throw 'Screen inverse8 reference mismatch' }
    if ($null -eq $row.inverse4 -or $null -ne $row.inverse4.first_difference -or $row.inverse4.exact -ne $row.inverse4.reference_transforms) { throw 'Screen inverse4 reference mismatch' }
    if ($null -eq $row.dequant -or $null -ne $row.dequant.first_difference -or $row.dequant.exact -ne $row.dequant.reference_transforms -or $row.dequant.exact -le 0) { throw 'Screen dequant reference mismatch' }
    $src = Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    $raw = & $probe $src $out
    if ($LASTEXITCODE -ne 0 -or (Digest $out) -ne $row.obu_sha256 -or (Digest $src) -ne $row.sha256) { throw "$src screen payload mismatch" }
    $proc = Start-Process -FilePath $resProbe -ArgumentList ('"{0}"' -f $out) -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
    $normalized = [IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
    $hash = [Security.Cryptography.SHA256]::Create()
    try { $resDigest = ([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($proc.ExitCode -ne 0 -or $resDigest -ne $row.native_sha256) { throw "$src screen strict parity mismatch" }
    Remove-Item -LiteralPath $resOut,$resErr -Force
    $rows += [pscustomobject]@{file=$row.file;status='PASS';reference_status=$row.status;exit=$row.exit;blocks=$row.blocks;dequant=$row.dequant;inverse4=$row.inverse4;inverse8=$row.inverse8;inverse16=$row.inverse16;inverse32=$row.inverse32;inverse64=$row.inverse64;sha256=$row.sha256}
}
Write-Output 'Strict real IntraBC / Skip qualification: 5/5 same-run traces PASS'
$t = $manifest.inverse_targets
if ($null -eq $t -or $t.status -ne 'PASS' -or $t.files -le 0 -or @($manifest.inverse_target_files).Count -ne $t.files -or @($t.coded_shapes).Count -ne 8 -or @($t.idtx_shapes).Count -ne 5 -or @($t.missing_shapes).Count -ne 0 -or @($t.missing_idtx).Count -ne 0) { throw 'Strict target inverse coverage missing' }
foreach ($shape in @('4x16','16x4','8x32','32x8','16x64','64x16','32x64','64x32')) {
    if ($shape -notin @($t.coded_shapes)) { throw "Target coded shape missing: $shape" }
}
foreach ($shape in @('8x32','32x8','16x32','32x16','32x32')) {
    if ($shape -notin @($t.idtx_shapes)) { throw "Target IDTX shape missing: $shape" }
}
foreach ($row in $manifest.inverse_target_files) {
    if ($row.status -ne 'EXACT' -or $row.exit -ne 0 -or -not $row.blocks.exact -or -not $row.palettes.exact) { throw 'Target reference mismatch' }
    foreach ($key in @('coefficients','dequant','inverse4','inverse8','inverse16','inverse32','inverse64')) {
        $g=$row.$key
        if ($null -eq $g -or $null -ne $g.first_difference -or $g.exact -ne $g.reference_transforms -or $g.exact -ne $g.native_transforms) { throw "Target $key reference mismatch" }
    }
    $src=Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    $raw=& $probe $src $out
    if ($LASTEXITCODE -ne 0 -or (Digest $out) -ne $row.obu_sha256 -or (Digest $src) -ne $row.sha256) { throw "$src target payload mismatch" }
    $proc=Start-Process -FilePath $resProbe -ArgumentList ('"{0}"' -f $out) -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
    $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
    $hash=[Security.Cryptography.SHA256]::Create()
    try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($proc.ExitCode -ne 0 -or $resDigest -ne $row.native_sha256) { throw "$src target trace mismatch" }
    Remove-Item -LiteralPath $resOut,$resErr -Force
    $rows += [pscustomobject]@{file=$row.file;status='PASS';reference_status=$row.status;exit=$row.exit;sha256=$row.sha256;coded_shapes=$row.coded_shapes;idtx_shapes=$row.idtx_shapes}
}
Write-Output "Strict target inverse qualification: $($t.files) files, eight coded shapes, five IDTX shapes, same-run SHA256 PASS"
$half=$manifest.intrabc_fractional_search
if ($null -eq $half -or $half.status -ne 'PASS' -or $half.files -le 0 -or @($half.selected).Count -ne $half.files -or $half.files -ne $rib.targeted_files -or @($half.phases).Count -le 0) { throw 'Real fractional IntraBC fixture missing' }
foreach ($row in $half.selected) {
    if ($row.status -ne 'EXACT' -or $row.exit -ne 0 -or $row.fractional -le 0 -or -not $row.blocks.exact -or -not $row.palettes.exact) { throw 'Fractional IntraBC reference mismatch' }
    foreach ($key in @('coefficients','dequant','inverse4','inverse8','inverse16','inverse32','inverse64')) {
        $g=$row.$key
        if ($null -eq $g -or $null -ne $g.first_difference -or $g.exact -ne $g.reference_transforms -or $g.exact -ne $g.native_transforms) { throw "Fractional IntraBC $key reference mismatch" }
    }
    $src=Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    $raw=& $probe $src $out
    if ($LASTEXITCODE -ne 0 -or (Digest $out) -ne $row.obu_sha256 -or (Digest $src) -ne $row.sha256) { throw "$src fractional IntraBC payload mismatch" }
    $proc=Start-Process -FilePath $resProbe -ArgumentList ('"{0}"' -f $out) -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
    $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
    $hash=[Security.Cryptography.SHA256]::Create()
    try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($proc.ExitCode -ne 0 -or $resDigest -ne $row.native_sha256) { throw "$src fractional IntraBC trace mismatch" }
    Remove-Item -LiteralPath $resOut,$resErr -Force
    $rows += [pscustomobject]@{file=$row.file;status='PASS';reference_status=$row.status;exit=$row.exit;sha256=$row.sha256;fractional=$row.fractional;phases=$row.phases}
}
Write-Output "Strict real fractional IntraBC qualification: $($half.files) files, same-run traces PASS"
$recon=$manifest.real_reconstruction
if ($null -eq $recon -or $recon.status -ne 'PASS' -or $recon.corpus -ne (50+$half.files) -or $recon.files -ne $recon.corpus -or @($recon.rows).Count -ne $recon.files -or $recon.blocks -le 0 -or $recon.samples -le 0) { throw 'Native reconstruction qualification missing' }
foreach ($row in $recon.rows) {
    if ($row.status -ne 'EXACT' -or $row.exit -ne 0 -or $row.blocks -le 0 -or $row.samples -le 0) { throw 'Native reconstruction reference mismatch' }
    $src=Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    $raw=& $probe $src $out
    if ($LASTEXITCODE -ne 0 -or (Digest $out) -ne $row.obu_sha256) { throw "$src reconstruction payload mismatch" }
    $proc=Start-Process -FilePath $resProbe -ArgumentList @(('"{0}"' -f $out),'--reconstruct') -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
    $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
    $hash=[Security.Cryptography.SHA256]::Create()
    try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($proc.ExitCode -ne 0 -or $resDigest -ne $row.native_sha256) { throw "$src reconstruction pixel trace mismatch" }
    Remove-Item -LiteralPath $resOut,$resErr -Force
}
Write-Output "Strict native prefilter reconstruction: $($recon.files) files, $($recon.blocks) blocks, $($recon.samples) samples, same-run SHA256 PASS"
$pf=$manifest.real_prefilter_frames
if ($null -eq $pf -or $pf.status -ne 'PASS' -or $pf.corpus -ne $recon.corpus -or $pf.files -ne $recon.files -or @($pf.rows).Count -ne $pf.files -or $pf.samples -ne $recon.samples -or $pf.visible_samples -le 0 -or $pf.padding_samples -le 0 -or ($pf.visible_samples+$pf.padding_samples) -ne $pf.samples -or $pf.odd_dimensions -le 0 -or $pf.multi_tile -lt 4 -or @($pf.depths).Count -ne 3 -or @($pf.layouts).Count -ne 4) { throw 'Complete prefilter frame qualification missing' }
foreach ($row in $pf.rows) {
    if ($row.status -ne 'EXACT' -or $row.exit -ne 0 -or $row.samples -le 0 -or $row.native_sha256 -ne $row.reference_sha256) { throw 'Complete prefilter reference mismatch' }
    $src=Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    $raw=& $probe $src $out
    if ($LASTEXITCODE -ne 0 -or (Digest $out) -ne $row.obu_sha256) { throw "$src prefilter frame payload mismatch" }
    $proc=Start-Process -FilePath $resProbe -ArgumentList @(('"{0}"' -f $out),'--prefilter-frame') -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
    $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
    $hash=[Security.Cryptography.SHA256]::Create()
    try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($proc.ExitCode -ne 0 -or $resDigest -ne $row.reference_sha256) { throw "$src complete prefilter frame mismatch" }
    Remove-Item -LiteralPath $resOut,$resErr -Force
}
Write-Output "Strict complete prefilter frame qualification: $($pf.files) files, $($pf.samples) samples incl $($pf.padding_samples) padding, $($pf.multi_tile) multi-tile, same-run SHA256 PASS"
$db=$manifest.deblock_kernel
if ($null -eq $db -or $db.status -ne 'PASS' -or $db.cases -ne 18432 -or $db.samples -ne 1179648 -or $db.widths -ne 4 -or @($db.depths).Count -ne 3 -or $db.levels -ne 12 -or $db.sharpness -ne 8 -or $db.directions -ne 2 -or $db.patterns -ne 8 -or $db.changed -le 0 -or $db.unchanged -le 0 -or ($db.changed+$db.unchanged) -ne $db.cases) { throw 'Independent Deblock kernel qualification missing' }
$dbIn=Join-Path $root 'deblock-vectors.txt'
$dbOut=Join-Path (Resolve-Path $BuildDirectory).Path 'deblock-windows.txt'
$dbProbe=Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_deblock_tests.exe'
if ((Digest $dbIn) -ne $db.input_sha256) { throw 'Deblock vector input hash mismatch' }
& $dbProbe --external-vectors $dbIn $dbOut
if ($LASTEXITCODE -ne 0 -or (Digest $dbOut) -ne $db.output_sha256) { throw 'Deblock vector Windows mismatch' }
Remove-Item -LiteralPath $dbOut -Force
Write-Output "Strict independent Deblock kernel: $($db.cases) cases, $($db.samples) samples, same-run SHA256 PASS"
$dl=$manifest.deblock_levels
if ($null -eq $dl -or $dl.status -ne 'PASS' -or $dl.cases -ne 16384 -or $dl.values -ne 65536 -or $dl.active -le 0 -or $dl.zero -le 0 -or ($dl.active+$dl.zero) -ne $dl.cases) { throw 'Independent Deblock level qualification missing' }
$dlIn=Join-Path $root 'deblock-level-vectors.txt'
$dlOut=Join-Path (Resolve-Path $BuildDirectory).Path 'deblock-level-windows.txt'
$dlProbe=Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_deblock_map_tests.exe'
if ((Digest $dlIn) -ne $dl.input_sha256) { throw 'Deblock level input hash mismatch' }
& $dlProbe --external-vectors $dlIn $dlOut
if ($LASTEXITCODE -ne 0 -or (Digest $dlOut) -ne $dl.output_sha256) { throw 'Deblock level Windows mismatch' }
Remove-Item -LiteralPath $dlOut -Force
Write-Output "Strict independent Deblock levels: $($dl.cases) cases, $($dl.values) values, same-run SHA256 PASS"
$dm=$manifest.real_deblock_map
if ($null -eq $dm -or $dm.status -ne 'PASS' -or $dm.files -ne $recon.files -or $dm.corpus -ne $recon.corpus -or @($dm.rows).Count -ne $dm.files -or $dm.edges -le 0 -or $dm.active_files -le 0 -or $dm.inactive_files -le 0 -or ($dm.active_files+$dm.inactive_files) -ne $dm.files -or $dm.multi_tile_active -le 0 -or @($dm.planes).Count -ne 3 -or @($dm.directions).Count -ne 2 -or @($dm.widths).Count -ne 4 -or @($dm.levels).Count -le 1) { throw 'Real Deblock map qualification missing' }
foreach ($row in $dm.rows) {
    if ($row.status -ne 'EXACT' -or $row.exit -ne 0 -or $row.edges -lt 0 -or $row.native_sha256 -ne $row.reference_sha256) { throw 'Real Deblock map reference mismatch' }
    $src=Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    $raw=& $probe $src $out
    if ($LASTEXITCODE -ne 0 -or (Digest $out) -ne $row.obu_sha256) { throw "$src Deblock map payload mismatch" }
    $proc=Start-Process -FilePath $resProbe -ArgumentList @(('"{0}"' -f $out),'--deblock-map') -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
    $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
    $hash=[Security.Cryptography.SHA256]::Create()
    try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($proc.ExitCode -ne 0 -or $resDigest -ne $row.reference_sha256) { throw "$src real Deblock map mismatch" }
    Remove-Item -LiteralPath $resOut,$resErr -Force
}
Write-Output "Strict real Deblock map qualification: $($dm.files) files, $($dm.edges) edges, $($dm.multi_tile_active) active multi-tile, same-run SHA256 PASS"
$df=$manifest.real_deblocked_frames
if ($null -eq $df -or $df.status -ne 'PASS' -or $df.corpus -ne $recon.corpus -or $df.files -ne $recon.files -or @($df.rows).Count -ne $df.files -or $df.samples -ne $pf.visible_samples -or $df.changed_samples -le 0 -or $df.changed_files -le 0 -or $df.unchanged_files -le 0 -or ($df.changed_files+$df.unchanged_files) -ne $df.files -or $df.active_files -ne $dm.active_files -or $df.inactive_files -ne $dm.inactive_files -or $df.multi_tile_changed -le 0 -or @($df.depths).Count -ne 3 -or @($df.layouts).Count -ne 4) { throw 'Integrated Deblock frame qualification missing' }
foreach ($row in $df.rows) {
    if ($row.status -ne 'EXACT' -or $row.exit -ne 0 -or $row.samples -le 0 -or $row.changed_samples -lt 0 -or $row.changed_samples -gt $row.samples -or $row.native_sha256 -ne $row.reference_sha256) { throw 'Integrated Deblock reference mismatch' }
    $src=Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    $raw=& $probe $src $out
    if ($LASTEXITCODE -ne 0 -or (Digest $out) -ne $row.obu_sha256) { throw "$src integrated Deblock payload mismatch" }
    $proc=Start-Process -FilePath $resProbe -ArgumentList @(('"{0}"' -f $out),'--deblocked-frame') -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
    $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
    $hash=[Security.Cryptography.SHA256]::Create()
    try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($proc.ExitCode -ne 0 -or $resDigest -ne $row.reference_sha256) { throw "$src integrated Deblock frame mismatch" }
    Remove-Item -LiteralPath $resOut,$resErr -Force
}
Write-Output "Strict integrated Deblock frame qualification: $($df.files) files, $($df.samples) samples, $($df.changed_samples) changed, same-run SHA256 PASS"
$cd=$manifest.cdef_kernels
if ($null -eq $cd -or $cd.status -ne 'PASS' -or $cd.directions -ne 1152 -or $cd.filters -ne 24192 -or $cd.samples -ne 903168 -or $cd.direction_modes -ne 8 -or $cd.shapes -ne 3 -or @($cd.depths).Count -ne 3 -or $cd.edge_masks -ne 16 -or $cd.changed -le 0 -or $cd.unchanged -le 0 -or ($cd.changed+$cd.unchanged) -ne $cd.filters) { throw 'Independent CDEF kernel qualification missing' }
$cdIn=Join-Path $root 'cdef-vectors.txt'
$cdOut=Join-Path (Resolve-Path $BuildDirectory).Path 'cdef-windows.txt'
$cdProbe=Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_cdef_tests.exe'
if ((Digest $cdIn) -ne $cd.input_sha256) { throw 'CDEF vector input hash mismatch' }
& $cdProbe --external-vectors $cdIn $cdOut
if ($LASTEXITCODE -ne 0 -or (Digest $cdOut) -ne $cd.output_sha256) { throw 'CDEF vector Windows mismatch' }
Remove-Item -LiteralPath $cdOut -Force
Write-Output "Strict independent CDEF kernels: $($cd.directions) directions, $($cd.filters) filters, $($cd.samples) samples, same-run SHA256 PASS"
$cm=$manifest.real_cdef_map
if ($null -eq $cm -or $cm.status -ne 'PASS' -or $cm.corpus -ne $recon.corpus -or $cm.files -ne $recon.files -or @($cm.rows).Count -ne $cm.files -or $cm.blocks -le 0 -or $cm.active_files -le 0 -or $cm.inactive_files -le 0 -or ($cm.active_files+$cm.inactive_files) -ne $cm.files -or $cm.y_blocks -le 0 -or $cm.uv_blocks -le 0 -or $cm.multi_tile_active -le 0 -or @($cm.indices).Count -le 0) { throw 'Real CDEF map qualification missing' }
foreach ($row in $cm.rows) {
    if ($row.status -ne 'EXACT' -or $row.exit -ne 0 -or $row.blocks -lt 0 -or $row.native_sha256 -ne $row.reference_sha256) { throw 'Real CDEF map reference mismatch' }
    $src=Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    $raw=& $probe $src $out
    if ($LASTEXITCODE -ne 0 -or (Digest $out) -ne $row.obu_sha256) { throw "$src CDEF map payload mismatch" }
    $proc=Start-Process -FilePath $resProbe -ArgumentList @(('"{0}"' -f $out),'--cdef-map') -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
    $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
    $hash=[Security.Cryptography.SHA256]::Create()
    try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($proc.ExitCode -ne 0 -or $resDigest -ne $row.reference_sha256) { throw "$src CDEF map mismatch" }
    Remove-Item -LiteralPath $resOut,$resErr -Force
}
Write-Output "Strict real CDEF map qualification: $($cm.files) files, $($cm.blocks) active blocks, same-run SHA256 PASS"
$ca=$manifest.real_cdef_params
if ($null -eq $ca -or $ca.status -ne 'PASS' -or $ca.corpus -ne $cm.corpus -or $ca.files -ne $cm.files -or @($ca.rows).Count -ne $ca.files -or $ca.blocks -ne $cm.blocks -or $ca.samples -ne (64*$ca.blocks) -or $ca.active_files -ne $cm.active_files -or $ca.inactive_files -ne $cm.inactive_files -or $ca.padded_samples -le 0 -or $ca.adjusted -le 0 -or @($ca.direction_modes).Count -ne 8 -or @($ca.edge_masks).Count -le 1) { throw 'Real CDEF parameters qualification missing' }
foreach ($row in $ca.rows) {
    if ($row.status -ne 'EXACT' -or $row.exit -ne 0 -or $row.blocks -lt 0 -or $row.samples -ne (64*$row.blocks) -or $row.native_sha256 -ne $row.reference_sha256) { throw 'Real CDEF parameters reference mismatch' }
    $src=Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    $raw=& $probe $src $out
    if ($LASTEXITCODE -ne 0 -or (Digest $out) -ne $row.obu_sha256) { throw "$src CDEF parameters payload mismatch" }
    $proc=Start-Process -FilePath $resProbe -ArgumentList @(('"{0}"' -f $out),'--cdef-params') -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
    $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
    $hash=[Security.Cryptography.SHA256]::Create()
    try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($proc.ExitCode -ne 0 -or $resDigest -ne $row.reference_sha256) { throw "$src CDEF parameters mismatch" }
    Remove-Item -LiteralPath $resOut,$resErr -Force
}
Write-Output "Strict real CDEF parameters qualification: $($ca.files) files, $($ca.blocks) blocks, $($ca.samples) input samples, $($ca.padded_samples) padded, same-run SHA256 PASS"
$cf=$manifest.real_cdef_frames
if ($null -eq $cf -or $cf.status -ne 'PASS' -or $cf.corpus -ne $cm.corpus -or $cf.files -ne $cm.files -or @($cf.rows).Count -ne $cf.files -or $cf.samples -ne $pf.visible_samples -or $cf.active_files -ne $cm.active_files -or $cf.inactive_files -ne $cm.inactive_files -or $cf.changed_samples -le 0 -or $cf.changed_files -le 0 -or $cf.unchanged_files -le 0 -or ($cf.changed_files+$cf.unchanged_files) -ne $cf.files -or $cf.multi_tile_changed -le 0 -or @($cf.plane_changed).Count -ne 3 -or @($cf.plane_changed | Where-Object { $_ -le 0 }).Count -ne 0 -or @($cf.depths).Count -ne 3 -or @($cf.layouts).Count -ne 4) { throw 'Integrated CDEF frame qualification missing' }
foreach ($row in $cf.rows) {
    if ($row.status -ne 'EXACT' -or $row.exit -ne 0 -or $row.samples -le 0 -or $row.changed_samples -lt 0 -or $row.changed_samples -gt $row.samples -or $row.native_sha256 -ne $row.reference_sha256) { throw 'Integrated CDEF frame reference mismatch' }
    $src=Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    $raw=& $probe $src $out
    if ($LASTEXITCODE -ne 0 -or (Digest $out) -ne $row.obu_sha256) { throw "$src integrated CDEF payload mismatch" }
    $proc=Start-Process -FilePath $resProbe -ArgumentList @(('"{0}"' -f $out),'--cdef-frame') -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
    $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
    $hash=[Security.Cryptography.SHA256]::Create()
    try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($proc.ExitCode -ne 0 -or $resDigest -ne $row.reference_sha256) { throw "$src integrated CDEF frame mismatch" }
    Remove-Item -LiteralPath $resOut,$resErr -Force
}
Write-Output "Strict integrated CDEF frame qualification: $($cf.files) files, $($cf.samples) samples, $($cf.changed_samples) changed, same-run SHA256 PASS"
$wk=$manifest.wiener_kernel
if ($null -eq $wk -or $wk.status -ne 'PASS' -or $wk.cases -ne 7440 -or $wk.samples -ne 9184800 -or $wk.changed -le 0 -or $wk.unchanged -le 0 -or ($wk.changed+$wk.unchanged) -ne $wk.cases -or @($wk.depths).Count -ne 3 -or $wk.edge_masks -ne 16 -or $wk.tap_modes -ne 2 -or $wk.geometries -ne 19 -or $wk.short_cases -ne 1680 -or $wk.short_edge_masks -ne 8 -or $wk.short_geometries -ne 7) { throw 'Independent Wiener kernel qualification missing' }
$wkIn=Join-Path $root 'wiener-vectors.txt'
$wkOut=Join-Path (Resolve-Path $BuildDirectory).Path 'wiener-windows.txt'
$wkProbe=Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_wiener_tests.exe'
if ((Digest $wkIn) -ne $wk.input_sha256) { throw 'Wiener vector input hash mismatch' }
& $wkProbe --external-vectors $wkIn $wkOut
if ($LASTEXITCODE -ne 0 -or (Digest $wkOut) -ne $wk.output_sha256) { throw 'Wiener vector Windows mismatch' }
Remove-Item -LiteralPath $wkOut -Force
Write-Output "Strict independent Wiener kernel: $($wk.cases) cases, $($wk.samples) samples, same-run SHA256 PASS"
$rm=$manifest.real_restoration_map
if ($null -eq $rm -or $rm.status -ne 'PASS' -or $rm.files -ne $cm.files -or $rm.corpus -ne $cm.corpus -or @($rm.rows).Count -ne $rm.files -or $rm.wiener_units -le 0 -or $rm.stripes -le 0 -or $rm.samples -le 0 -or $rm.wiener_files -le 0 -or $rm.inactive_files -le 0 -or ($rm.active_files+$rm.inactive_files) -ne $rm.files -or ($rm.wiener_units+$rm.sgr_units+$rm.none_units) -ne $rm.units) { throw 'Real restoration map qualification missing' }
foreach ($row in $rm.rows) {
    if ($row.status -ne 'EXACT' -or $row.exit -ne 0 -or $row.native_sha256 -ne $row.reference_sha256) { throw 'Real restoration map reference mismatch' }
    $src=Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    $raw=& $probe $src $out
    if ($LASTEXITCODE -ne 0 -or (Digest $out) -ne $row.obu_sha256) { throw "$src restoration map payload mismatch" }
    $proc=Start-Process -FilePath $resProbe -ArgumentList @(('"{0}"' -f $out),'--restoration-map') -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
    $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
    $hash=[Security.Cryptography.SHA256]::Create()
    try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($proc.ExitCode -ne 0 -or $resDigest -ne $row.reference_sha256) { throw "$src restoration map mismatch" }
    Remove-Item -LiteralPath $resOut,$resErr -Force
}
Write-Output "Strict real restoration map qualification: $($rm.files) files, $($rm.units) units, $($rm.stripes) Wiener stripes, same-run SHA256 PASS"
$wh=$manifest.real_wiener_halo
if ($null -eq $wh -or $wh.status -ne 'PASS' -or $wh.files -ne $rm.files -or $wh.corpus -ne $rm.corpus -or @($wh.rows).Count -ne $wh.files -or $wh.stripes -ne $rm.stripes -or $wh.center_samples -ne $rm.samples -or $wh.active_files -ne $rm.wiener_files -or ($wh.active_files+$wh.inactive_files) -ne $wh.files -or $wh.samples -le $wh.center_samples -or $wh.saved_rows_samples -le 0 -or $wh.edge_replication_samples -le 0 -or @($wh.depths).Count -ne 3 -or 1 -notin $wh.planes -or 2 -notin $wh.planes) { throw 'Real Wiener halo qualification missing' }
foreach ($row in $wh.rows) {
    if ($row.status -ne 'EXACT' -or $row.exit -ne 0 -or $row.stripes -lt 0 -or $row.samples -lt 0 -or $row.native_sha256 -ne $row.reference_sha256) { throw 'Real Wiener halo reference mismatch' }
    $src=Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    $raw=& $probe $src $out
    if ($LASTEXITCODE -ne 0 -or (Digest $out) -ne $row.obu_sha256) { throw "$src Wiener halo payload mismatch" }
    $proc=Start-Process -FilePath $resProbe -ArgumentList @(('"{0}"' -f $out),'--wiener-halo') -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
    $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
    $hash=[Security.Cryptography.SHA256]::Create()
    try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($proc.ExitCode -ne 0 -or $resDigest -ne $row.reference_sha256) { throw "$src Wiener halo mismatch" }
    Remove-Item -LiteralPath $resOut,$resErr -Force
}
Write-Output "Strict real Wiener halo qualification: $($wh.files) files, $($wh.stripes) stripes, $($wh.samples) samples, same-run SHA256 PASS"
$wt=$manifest.wiener_extended_targets
if ($null -eq $wt -or $wt.status -ne 'PASS' -or $wt.candidate_limit -ne 54 -or @($wt.attempts).Count -gt $wt.candidate_limit -or $wt.files -lt 1 -or @($wt.rows).Count -ne $wt.files -or $wt.y_stripes -le 0 -or $wt.y_left -le 0 -or $wt.y_right -le 0 -or $wt.horizontal_pairs -le 0 -or $wt.halo_samples -le $wt.center_samples -or $wt.center_samples -le 0) { throw 'Extended Wiener coverage missing' }
foreach ($feature in @('y','y-left','y-right','y-horizontal-pair')) { if ($feature -notin $wt.coverage) { throw "Missing Wiener feature $feature" } }
foreach ($row in $wt.rows) {
    if ($row.status -ne 'EXACT' -or $row.y_stripes -le 0 -or $row.format -ne 'gray') { throw 'Extended Wiener fixture qualification missing' }
    $src=Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    $raw=& $probe $src $out
    if ($LASTEXITCODE -ne 0 -or (Digest $out) -ne $row.obu_sha256) { throw "$src extended Wiener payload mismatch" }
    foreach ($mode in @('restoration-map','wiener-halo')) {
        $pr=$row.probes.($mode.Replace('-','_'))
        if ($null -eq $pr -or $pr.status -ne 'EXACT' -or $pr.exit -ne 0 -or $pr.native_sha256 -ne $pr.reference_sha256) { throw "$src extended Wiener reference mismatch" }
        $proc=Start-Process -FilePath $resProbe -ArgumentList @(('"{0}"' -f $out),("--"+$mode)) -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
        $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
        $hash=[Security.Cryptography.SHA256]::Create()
        try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
        finally { $hash.Dispose() }
        if ($proc.ExitCode -ne 0 -or $resDigest -ne $pr.reference_sha256) { throw "$src extended Wiener $mode mismatch" }
        Remove-Item -LiteralPath $resOut,$resErr -Force
    }
}
Write-Output "Strict extended real Wiener coverage: $($wt.files) files, $($wt.y_stripes) Y stripes, $($wt.horizontal_pairs) horizontal pairs, $($wt.halo_samples) halo samples, same-run SHA256 PASS"
$wf=$manifest.real_wiener_frames
if ($null -eq $wf -or $wf.status -ne 'PASS' -or $wf.corpus -ne ($rm.files+$wt.files) -or $wf.files -ne $wf.corpus -or @($wf.rows).Count -ne $wf.files -or $wf.stripes -ne ($rm.stripes+$wt.stripes) -or $wf.filtered_samples -ne ($rm.samples+$wt.center_samples) -or $wf.active_files -ne ($rm.wiener_files+$wt.files) -or $wf.inactive_files -ne ($rm.files-$rm.wiener_files) -or ($wf.full_oracle_files+$wf.sgr_deferred_files) -ne $wf.files -or $wf.changed_samples -le 0 -or $wf.changed_files -le 0 -or $wf.unchanged_files -le 0 -or ($wf.changed_files+$wf.unchanged_files) -ne $wf.files -or @($wf.plane_changed).Count -ne 3 -or @($wf.plane_changed | Where-Object { $_ -le 0 }).Count -ne 0 -or @($wf.depths).Count -ne 3 -or @($wf.layouts).Count -ne 4) { throw 'Integrated Wiener frame qualification missing' }
foreach ($row in $wf.rows) {
    if ($row.status -ne 'EXACT' -or $row.exit -ne 0 -or $row.samples -le 0 -or $row.filtered_samples -lt 0 -or $row.filtered_samples -gt $row.samples -or $row.changed_samples -lt 0 -or $row.changed_samples -gt $row.filtered_samples -or $row.native_sha256 -ne $row.reference_sha256) { throw 'Integrated Wiener reference mismatch' }
    $src=Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    $raw=& $probe $src $out
    if ($LASTEXITCODE -ne 0 -or (Digest $out) -ne $row.obu_sha256) { throw "$src integrated Wiener payload mismatch" }
    $proc=Start-Process -FilePath $resProbe -ArgumentList @(('"{0}"' -f $out),'--wiener-frame') -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
    $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
    $hash=[Security.Cryptography.SHA256]::Create()
    try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($proc.ExitCode -ne 0 -or $resDigest -ne $row.reference_sha256) { throw "$src integrated Wiener frame mismatch" }
    Remove-Item -LiteralPath $resOut,$resErr -Force
}
Write-Output "Strict integrated Wiener frame qualification: $($wf.files) files, $($wf.samples) samples, $($wf.filtered_samples) filtered, $($wf.changed_samples) changed, $($wf.full_oracle_files) full oracle, same-run SHA256 PASS"
$sg=$manifest.sgr_kernel
if ($null -eq $sg -or $sg.status -ne 'PASS' -or $sg.cases -ne 26496 -or $sg.samples -ne 31732992 -or $sg.short_cases -ne 4608 -or $sg.odd_cases -ne 6912 -or $sg.odd_masks -ne 8 -or $sg.odd_geometries -ne 6 -or $sg.full_masks -ne 16 -or $sg.changed -le 0 -or $sg.unchanged -le 0 -or ($sg.changed+$sg.unchanged) -ne $sg.cases -or @($sg.depths).Count -ne 3 -or @($sg.sets).Count -ne 16 -or @($sg.changed_sets).Count -ne 16 -or $sg.edge_masks -ne 16 -or $sg.geometries -ne 15) { throw 'Independent SGR kernel qualification missing' }
$sgIn=Join-Path $root 'sgr-vectors.txt'
$sgOut=Join-Path (Resolve-Path $BuildDirectory).Path 'sgr-windows.txt'
$sgProbe=Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_sgr_tests.exe'
if ((Digest $sgIn) -ne $sg.input_sha256) { throw 'SGR vector input hash mismatch' }
& $sgProbe --external-vectors $sgIn $sgOut
if ($LASTEXITCODE -ne 0 -or (Digest $sgOut) -ne $sg.output_sha256) { throw 'SGR vector Windows mismatch' }
Remove-Item -LiteralPath $sgOut -Force
Write-Output "Strict independent SGR kernel: $($sg.cases) cases, $($sg.samples) samples, same-run SHA256 PASS"
$sm=$manifest.real_sgr_map
if ($null -eq $sm -or $sm.status -ne 'PASS' -or $sm.files -ne $wf.files -or $sm.corpus -ne $wf.corpus -or @($sm.rows).Count -ne $sm.files -or $sm.units -lt $rm.sgr_units -or $sm.units -le 0 -or $sm.stripes -le 0 -or $sm.samples -le 0 -or $sm.active_files -ne $wf.sgr_deferred_files -or $sm.active_files -le 0 -or $sm.inactive_files -le 0 -or ($sm.active_files+$sm.inactive_files) -ne $sm.files) { throw 'Real SGR map qualification missing' }
foreach ($row in $sm.rows) {
    if ($row.status -ne 'EXACT' -or $row.exit -ne 0 -or $row.native_sha256 -ne $row.reference_sha256 -or $row.units -lt 0 -or $row.stripes -lt 0 -or $row.samples -lt 0) { throw 'Real SGR map reference mismatch' }
    $src=Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    $raw=& $probe $src $out
    if ($LASTEXITCODE -ne 0 -or (Digest $out) -ne $row.obu_sha256) { throw "$src SGR map payload mismatch" }
    $proc=Start-Process -FilePath $resProbe -ArgumentList @(('"{0}"' -f $out),'--sgr-map') -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
    $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
    $hash=[Security.Cryptography.SHA256]::Create()
    try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($proc.ExitCode -ne 0 -or $resDigest -ne $row.reference_sha256) { throw "$src SGR map mismatch" }
    Remove-Item -LiteralPath $resOut,$resErr -Force
}
Write-Output "Strict real SGR map qualification: $($sm.files) files, $($sm.units) units, $($sm.stripes) stripes, $($sm.samples) center samples, same-run SHA256 PASS"
$sh=$manifest.real_sgr_halo
if ($null -eq $sh -or $sh.status -ne 'PASS' -or $sh.files -ne $sm.files -or $sh.corpus -ne $sm.corpus -or @($sh.rows).Count -ne $sh.files -or $sh.stripes -ne $sm.stripes -or $sh.center_samples -ne $sm.samples -or $sh.active_files -ne $sm.active_files -or $sh.inactive_files -ne $sm.inactive_files -or $sh.samples -le $sh.center_samples -or $sh.saved_rows_samples -le 0 -or $sh.edge_replication_samples -le 0) { throw 'Real SGR halo qualification missing' }
foreach ($key in @('planes','depths','masks','sets')) { if ((@($sh.$key) -join ',') -ne (@($sm.$key) -join ',')) { throw "SGR halo coverage mismatch $key" } }
foreach ($row in $sh.rows) {
    if ($row.status -ne 'EXACT' -or $row.exit -ne 0 -or $row.native_sha256 -ne $row.reference_sha256 -or $row.stripes -lt 0 -or $row.samples -lt 0) { throw 'Real SGR halo reference mismatch' }
    $src=Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    $raw=& $probe $src $out
    if ($LASTEXITCODE -ne 0 -or (Digest $out) -ne $row.obu_sha256) { throw "$src SGR halo payload mismatch" }
    $proc=Start-Process -FilePath $resProbe -ArgumentList @(('"{0}"' -f $out),'--sgr-halo') -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
    $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
    $hash=[Security.Cryptography.SHA256]::Create()
    try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($proc.ExitCode -ne 0 -or $resDigest -ne $row.reference_sha256) { throw "$src SGR halo mismatch" }
    Remove-Item -LiteralPath $resOut,$resErr -Force
}
Write-Output "Strict real SGR halo qualification: $($sh.files) files, $($sh.stripes) stripes, $($sh.samples) samples, same-run SHA256 PASS"

$sgt=$manifest.sgr_extended_targets
$requiredSgr=@('depth-8','depth-10','depth-12','plane-0','plane-1','plane-2','radius-both','radius-1','radius-2','left','right','horizontal-pair','saved-top','saved-bottom','odd-terminal')
if ($null -eq $sgt -or $sgt.status -ne 'PASS' -or $sgt.files -lt 3 -or @($sgt.rows).Count -ne $sgt.files -or @($sgt.sets).Count -lt 3 -or $sgt.halo_samples -le $sgt.center_samples -or $sgt.center_samples -le 0 -or @($sgt.attempts).Count -gt 120) { throw 'Extended SGR coverage missing' }
$observedSgr=@();$observedSets=@();$sgrNames=@();$sgrUnits=0;$sgrStripes=0;$sgrCenters=0;$sgrHalos=0
foreach ($row in $sgt.rows) {
    if ($row.status -ne 'EXACT' -or $row.units -le 0 -or $row.stripes -le 0 -or $row.halo_samples -le $row.center_samples -or $row.center_samples -le 0 -or $row.file -notmatch '^sgr-target-[0-9]+\.avif$' -or $sgrNames -contains $row.file) { throw 'Extended SGR target reference mismatch' }
    $sgrNames += $row.file
    $src=Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    $raw=& $probe $src $out
    if ($LASTEXITCODE -ne 0 -or (Digest $out) -ne $row.obu_sha256) { throw "$src extended SGR payload mismatch" }
    foreach ($mode in @('restoration-map','sgr-map','sgr-halo')) {
        $key=$mode.Replace('-','_')
        $pr=$row.probes.$key
        if ($null -eq $pr -or $pr.status -ne 'EXACT' -or $pr.exit -ne 0 -or $pr.native_sha256 -ne $pr.reference_sha256) { throw "$src extended SGR oracle mismatch $mode" }
        $proc=Start-Process -FilePath $resProbe -ArgumentList @(('"{0}"' -f $out),("--"+$mode)) -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
        $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
        $hash=[Security.Cryptography.SHA256]::Create()
        try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
        finally { $hash.Dispose() }
        if ($proc.ExitCode -ne 0 -or $resDigest -ne $pr.reference_sha256) { throw "$src extended SGR mismatch $mode" }
        Remove-Item -LiteralPath $resOut,$resErr -Force
    }
    if ((Digest $src) -ne $row.sha256) { throw "$src extended SGR source modified" }
    $observedSgr+=@($row.coverage);$observedSets+=@($row.sets)
    $sgrUnits+=$row.units;$sgrStripes+=$row.stripes;$sgrCenters+=$row.center_samples;$sgrHalos+=$row.halo_samples
}
$observedSgr=@($observedSgr | Sort-Object -Unique)
$observedSets=@($observedSets | Sort-Object -Unique)
foreach ($feature in $requiredSgr) { if ($observedSgr -notcontains $feature) { throw "Extended SGR coverage missing $feature" } }
if (($observedSgr -join ',') -ne (@($sgt.coverage | Sort-Object) -join ',') -or ($observedSets -join ',') -ne (@($sgt.sets | Sort-Object) -join ',') -or $sgrUnits -ne $sgt.units -or $sgrStripes -ne $sgt.stripes -or $sgrCenters -ne $sgt.center_samples -or $sgrHalos -ne $sgt.halo_samples) { throw 'Extended SGR aggregate mismatch' }
Write-Output "Strict extended real SGR coverage: $($sgt.files) files, $($sgt.stripes) stripes, $($sgt.halo_samples) halo samples, same-run SHA256 PASS"

$sf=$manifest.real_sgr_frames
if ($null -eq $sf -or $sf.status -ne 'PASS' -or $sf.corpus -ne ($sm.files+$sgt.files) -or $sf.files -ne $sf.corpus -or @($sf.rows).Count -ne $sf.files -or $sf.units -ne ($sm.units+$sgt.units) -or $sf.stripes -ne ($sm.stripes+$sgt.stripes) -or $sf.filtered_samples -ne ($sm.samples+$sgt.center_samples) -or $sf.active_files -ne ($sm.active_files+$sgt.files) -or $sf.inactive_files -ne $sm.inactive_files -or ($sf.full_oracle_files+$sf.wiener_deferred_files) -ne $sf.files -or ($sf.changed_files+$sf.unchanged_files) -ne $sf.files -or $sf.changed_samples -le 0 -or $sf.changed_files -le 0 -or $sf.unchanged_files -le 0 -or @($sf.plane_changed).Count -ne 3 -or @($sf.plane_changed | Where-Object { $_ -le 0 }).Count -ne 0 -or (@($sf.active_depths) -join ',') -ne '8,10,12' -or @($sf.layouts).Count -ne 4) { throw 'Integrated SGR frame qualification missing' }
$sfNames=@();$sfUnits=0;$sfStripes=0;$sfSamples=0;$sfFiltered=0;$sfChanged=0;$sfActive=0;$sfFull=0
foreach ($row in $sf.rows) {
    if ($row.status -ne 'EXACT' -or $row.exit -ne 0 -or $row.samples -le 0 -or $row.units -lt 0 -or $row.stripes -lt 0 -or $row.filtered_samples -lt 0 -or $row.filtered_samples -gt $row.samples -or $row.changed_samples -lt 0 -or $row.changed_samples -gt $row.filtered_samples -or $row.native_sha256 -ne $row.reference_sha256 -or $sfNames -contains $row.file) { throw 'Integrated SGR reference mismatch' }
    if ($row.wiener_stripes -eq 0 -and $row.full_sha256 -ne $row.reference_sha256) { throw 'Integrated SGR full oracle mismatch' }
    $sfNames+=$row.file
    $src=Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    $raw=& $probe $src $out
    if ($LASTEXITCODE -ne 0 -or (Digest $out) -ne $row.obu_sha256) { throw "$src integrated SGR payload mismatch" }
    $proc=Start-Process -FilePath $resProbe -ArgumentList @(('"{0}"' -f $out),'--sgr-frame') -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
    $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
    $hash=[Security.Cryptography.SHA256]::Create()
    try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($proc.ExitCode -ne 0 -or $resDigest -ne $row.reference_sha256 -or (Digest $src) -ne $row.sha256) { throw "$src integrated SGR frame mismatch" }
    Remove-Item -LiteralPath $resOut,$resErr -Force
    $sfUnits+=$row.units;$sfStripes+=$row.stripes;$sfSamples+=$row.samples;$sfFiltered+=$row.filtered_samples;$sfChanged+=$row.changed_samples
    if ($row.stripes -gt 0) {$sfActive++}
    if ($row.wiener_stripes -eq 0) {$sfFull++}
}
if ($sfUnits -ne $sf.units -or $sfStripes -ne $sf.stripes -or $sfSamples -ne $sf.samples -or $sfFiltered -ne $sf.filtered_samples -or $sfChanged -ne $sf.changed_samples -or $sfActive -ne $sf.active_files -or $sfFull -ne $sf.full_oracle_files) { throw 'Integrated SGR aggregate mismatch' }
Write-Output "Strict integrated SGR frame qualification: $($sf.files) files, $($sf.samples) samples, $($sf.filtered_samples) filtered, $($sf.changed_samples) changed, $($sf.full_oracle_files) full oracle, same-run SHA256 PASS"

$rf=$manifest.real_restored_frames
if ($null -eq $rf -or $rf.status -ne 'PASS' -or $rf.files -ne $sf.files -or $rf.corpus -ne $rf.files -or @($rf.rows).Count -ne $rf.files -or $rf.samples -ne $sf.samples -or $rf.sgr_stripes -ne $sf.stripes -or $rf.sgr_samples -ne $sf.filtered_samples -or $rf.sgr_changed -ne $sf.changed_samples -or $rf.wiener_stripes -lt $wf.stripes -or $rf.wiener_samples -lt $wf.filtered_samples -or $rf.wiener_changed -lt $wf.changed_samples -or $rf.mixed_files -ne $sf.mixed_files -or $rf.mixed_files -le 0 -or $rf.wiener_only_files -le 0 -or $rf.sgr_only_files -le 0 -or $rf.inactive_files -le 0 -or ($rf.active_files+$rf.inactive_files) -ne $rf.files -or ($rf.changed_files+$rf.unchanged_files) -ne $rf.files -or $rf.changed_samples -ne ($rf.wiener_changed+$rf.sgr_changed) -or @($rf.depths).Count -ne 3 -or @($rf.layouts).Count -ne 4) { throw 'Full restoration frame qualification missing' }
$rfNames=@();$rfSamples=0;$rfW=0;$rfS=0;$rfWS=0;$rfSS=0;$rfWC=0;$rfSC=0;$rfMixed=0;$rfActive=0
foreach ($row in $rf.rows) {
    if ($row.status -ne 'EXACT' -or $row.exit -ne 0 -or $row.samples -le 0 -or $row.wiener_stripes -lt 0 -or $row.sgr_stripes -lt 0 -or $row.wiener_samples -lt 0 -or $row.sgr_samples -lt 0 -or ($row.wiener_samples+$row.sgr_samples) -gt $row.samples -or $row.wiener_changed -lt 0 -or $row.sgr_changed -lt 0 -or $row.wiener_changed -gt $row.wiener_samples -or $row.sgr_changed -gt $row.sgr_samples -or $row.changed_samples -ne ($row.wiener_changed+$row.sgr_changed) -or $row.native_sha256 -ne $row.reference_sha256 -or $rfNames -contains $row.file) { throw 'Full restoration reference mismatch' }
    $prior=@($sf.rows | Where-Object { $_.file -eq $row.file })
    if ($prior.Count -ne 1 -or $prior[0].full_sha256 -ne $row.reference_sha256 -or $prior[0].sha256 -ne $row.sha256 -or $prior[0].obu_sha256 -ne $row.obu_sha256) { throw 'Full restoration prior oracle mismatch' }
    $rfNames+=$row.file
    $src=Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    $raw=& $probe $src $out
    if ($LASTEXITCODE -ne 0 -or (Digest $out) -ne $row.obu_sha256) { throw "$src full restoration payload mismatch" }
    $proc=Start-Process -FilePath $resProbe -ArgumentList @(('"{0}"' -f $out),'--restored-frame') -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
    $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
    $hash=[Security.Cryptography.SHA256]::Create()
    try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($proc.ExitCode -ne 0 -or $resDigest -ne $row.reference_sha256 -or (Digest $src) -ne $row.sha256) { throw "$src full restoration frame mismatch" }
    Remove-Item -LiteralPath $resOut,$resErr -Force
    $rfSamples+=$row.samples;$rfW+=$row.wiener_stripes;$rfS+=$row.sgr_stripes;$rfWS+=$row.wiener_samples;$rfSS+=$row.sgr_samples;$rfWC+=$row.wiener_changed;$rfSC+=$row.sgr_changed
    if ($row.wiener_stripes -gt 0 -or $row.sgr_stripes -gt 0) {$rfActive++}
    if ($row.wiener_stripes -gt 0 -and $row.sgr_stripes -gt 0) {$rfMixed++}
}
if ($rfSamples -ne $rf.samples -or $rfW -ne $rf.wiener_stripes -or $rfS -ne $rf.sgr_stripes -or $rfWS -ne $rf.wiener_samples -or $rfSS -ne $rf.sgr_samples -or $rfWC -ne $rf.wiener_changed -or $rfSC -ne $rf.sgr_changed -or $rfActive -ne $rf.active_files -or $rfMixed -ne $rf.mixed_files) { throw 'Full restoration aggregate mismatch' }
Write-Output "Strict full restoration frame qualification: $($rf.files) files, $($rf.samples) samples, $($rf.changed_samples) changed, $($rf.mixed_files) mixed, same-run SHA256 PASS"

$nr=$manifest.real_native_rasters
if ($null -eq $nr -or $nr.status -ne 'PASS' -or $nr.files -ne $rf.files -or $nr.corpus -ne $nr.files -or @($nr.rows).Count -ne $nr.files -or $nr.samples -ne $rf.samples -or $nr.grain_reference_files -le 0 -or $nr.display_files -ne $nr.dual_oracle_files -or ($nr.display_files+$nr.grain_reference_files) -ne $nr.files -or $nr.independent_headers -ne @($manifest.positive).Count) { throw 'Native compact raster qualification missing' }
$nrNames=@();$nrSamples=0;$nrGrain=0;$nrDual=0
foreach ($row in $nr.rows) {
    if ($row.status -ne 'EXACT' -or $row.exit -ne 0 -or $row.samples -le 0 -or $row.native_sha256 -ne $row.reference_sha256 -or $nrNames -contains $row.file) { throw 'Native compact raster reference mismatch' }
    $prior=@($rf.rows | Where-Object { $_.file -eq $row.file })
    if ($prior.Count -ne 1 -or $prior[0].sha256 -ne $row.sha256 -or $prior[0].obu_sha256 -ne $row.obu_sha256 -or $prior[0].samples -ne $row.samples) { throw 'Native compact raster fixture mismatch' }
    if ($row.grain_pending) {
        if ($row.mode -ne '--native-raster-ungrained' -or $row.strict_exit -ne 0 -or $row.dual_oracle) { throw 'Native compact raster grain evidence' }
    } else {
        if ($row.mode -ne '--native-raster' -or $row.strict_exit -ne 0 -or -not $row.dual_oracle -or $row.libaom_sha256 -ne $prior[0].reference_sha256) { throw 'Native compact raster dual oracle evidence' }
    }
    $nrNames+=$row.file
    $src=Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    $raw=& $probe $src $out
    if ($LASTEXITCODE -ne 0 -or (Digest $out) -ne $row.obu_sha256) { throw "$src compact raster payload mismatch" }
    $proc=Start-Process -FilePath $resProbe -ArgumentList @(('"{0}"' -f $out),$row.mode) -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
    $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
    $hash=[Security.Cryptography.SHA256]::Create()
    try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($proc.ExitCode -ne 0 -or $resDigest -ne $row.reference_sha256) { throw "$src compact raster mismatch" }
    Remove-Item -LiteralPath $resOut,$resErr -Force
    if ($row.grain_pending) { $nrGrain++ } else { $nrDual++ }
    if ((Digest $src) -ne $row.sha256) { throw "$src compact raster source modified" }
    $nrSamples+=$row.samples
}
if ($nrSamples -ne $nr.samples -or $nrGrain -ne $nr.grain_reference_files -or $nrDual -ne $nr.dual_oracle_files) { throw 'Native compact raster aggregate mismatch' }
Write-Output "Strict native compact raster qualification: $($nr.files) files, $($nr.samples) samples, $($nr.dual_oracle_files) dual oracle, $($nr.grain_reference_files) grain reference-only, same-run SHA256 PASS"

$fg=$manifest.grain_primitives
if ($null -eq $fg -or $fg.status -ne 'PASS' -or $fg.counts.R -ne 65616 -or $fg.counts.S -ne 231 -or $fg.counts.G -ne 2496 -or $fg.cases -ne 68343 -or $fg.samples -le 0) { throw 'Grain primitive evidence missing' }
$fgProbe=Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_grain_tests.exe'
$fgIn=Join-Path $root 'grain-vectors.txt'
$fgOut=Join-Path (Resolve-Path $BuildDirectory).Path 'grain-windows.txt'
if ((Digest $fgIn) -ne $fg.input_sha256) { throw 'Grain vector identity' }
& $fgProbe --external-vectors $fgIn $fgOut
if ($LASTEXITCODE -ne 0 -or (Digest $fgOut) -ne $fg.output_sha256) { throw 'Grain primitive Windows mismatch' }
Remove-Item -LiteralPath $fgOut -Force
Write-Output "Strict independent grain primitives: $($fg.cases) cases, $($fg.samples) values, same-run SHA256 PASS"
$fga=$manifest.grain_application
if ($null -eq $fga -or $fga.status -ne 'PASS' -or $fga.cases -ne 1404 -or $fga.samples -le 0 -or $fga.changed -le 0 -or $fga.regions.corner -le 0 -or $fga.regions.horizontal -le 0 -or $fga.regions.vertical -le 0 -or $fga.regions.interior -le 0) { throw 'Grain application evidence missing' }
$fgIn=Join-Path $root 'grain-application-vectors.txt'
$fgOut=Join-Path (Resolve-Path $BuildDirectory).Path 'grain-application-windows.txt'
if ((Digest $fgIn) -ne $fga.input_sha256) { throw 'Grain application vector identity' }
& $fgProbe --external-vectors $fgIn $fgOut
if ($LASTEXITCODE -ne 0 -or (Digest $fgOut) -ne $fga.output_sha256) { throw 'Grain application Windows mismatch' }
Remove-Item -LiteralPath $fgOut -Force
Write-Output "Strict independent grain application: $($fga.cases) cases, $($fga.samples) samples, $($fga.changed) changed, same-run SHA256 PASS"
$sr=$manifest.superres_kernel
if ($null -eq $sr -or $sr.status -ne 'PASS' -or $sr.cases -ne 3840 -or $sr.samples -ne 3068160 -or $sr.constant -ne 1536 -or $sr.variable -ne 2304 -or ($sr.constant+$sr.variable) -ne $sr.cases -or $sr.odd_cases -ne 2400 -or $sr.phases -ne 64 -or (@($sr.depths) -join ',') -ne '8,10,12' -or (@($sr.denominators) -join ',') -ne '9,10,11,12,13,14,15,16' -or (@($sr.subsampling) -join ',') -ne '0,1') { throw 'Independent superres kernel qualification missing' }
if ($sr.input_sha256 -ne '636f2d3cd160dd54d2ccd87b8ff07689b328f481177bf53f1973c9be5b191945' -or $sr.output_sha256 -ne '4e8a451900dcd4576db8a0739f7c3c359e8aa1644aa1af17c285e129dde3fe72') { throw 'Superres previous Linux PASS identity mismatch' }
$srIn=Join-Path $root 'superres-vectors.txt'
$srOut=Join-Path (Resolve-Path $BuildDirectory).Path 'superres-windows.txt'
$srProbe=Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_superres_tests.exe'
if ((Digest $srIn) -ne $sr.input_sha256) { throw 'Superres input hash mismatch' }
& $srProbe --external-vectors $srIn $srOut
if ($LASTEXITCODE -ne 0 -or (Digest $srOut) -ne $sr.output_sha256) { throw 'Superres Windows vector mismatch' }
Remove-Item -LiteralPath $srOut -Force
Write-Output "Strict independent superres kernel: $($sr.cases) cases, $($sr.samples) samples, 64 phases, same-run SHA256 PASS"
$srp=$sr.padded
if ($null -eq $srp -or $srp.status -ne 'PASS' -or $srp.cases -le 0 -or $srp.samples -le 0 -or $srp.affected -le 0 -or (@($srp.padding) -join ',') -ne '1,2,3,4,5,6,7') { throw 'Padded superres evidence missing' }
$srpIn=Join-Path $root 'superres-padded-vectors.txt'
$srpOut=Join-Path (Resolve-Path $BuildDirectory).Path 'superres-padded-windows.txt'
if ((Digest $srpIn) -ne $srp.input_sha256) { throw 'Padded superres vector identity' }
& $srProbe --padded-vectors $srpIn $srpOut
if ($LASTEXITCODE -ne 0 -or (Digest $srpOut) -ne $srp.output_sha256) { throw 'Padded superres Windows mismatch' }
Remove-Item -LiteralPath $srpOut -Force
Write-Output "Strict independent padded superres kernel: $($srp.cases) cases, $($srp.samples) samples, $($srp.affected) affected, same-run SHA256 PASS"

$srf=$manifest.real_superres_frames
if ($null -eq $srf -or $srf.status -ne 'PASS' -or $srf.files -ne 8 -or $srf.dual_oracle_files -ne 8 -or @($srf.rows).Count -ne 8 -or $srf.samples -le 0 -or (@($srf.depths) -join ',') -ne '8,10,12' -or (@($srf.denominators) -join ',') -ne '9,10,11,12,13,14,15,16' -or @($srf.layouts).Count -ne 4) { throw 'Real superres qualification missing' }
$srfNames=@();$srfSamples=0;$srfDens=@()
foreach ($row in $srf.rows) {
    if ($row.file -notmatch '^superres-real-(09|1[0-6])\.obu$' -or $srfNames -contains $row.file -or $srfDens -contains $row.denominator -or $row.status -ne 'EXACT' -or $row.exit -ne 0 -or -not $row.dual_oracle -or $row.samples -le 0 -or $row.width -le $row.coded_width -or $row.native_sha256 -ne $row.reference_sha256) { throw 'Real superres row evidence' }
    $srfNames+=$row.file;$srfDens+=$row.denominator
    $src=Join-Path $root $row.file
    if ((Digest $src) -ne $row.sha256) { throw 'Real superres source identity' }
    $proc=Start-Process -FilePath $resProbe -ArgumentList @(('"{0}"' -f $src),'--native-raster') -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
    $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
    $hash=[Security.Cryptography.SHA256]::Create()
    try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($proc.ExitCode -ne 0 -or $resDigest -ne $row.reference_sha256 -or (Digest $src) -ne $row.sha256) { throw "$src real superres raster mismatch" }
    Remove-Item -LiteralPath $resOut,$resErr -Force
    $srfSamples+=$row.samples
}
if ($srfSamples -ne $srf.samples -or (($srfDens | Sort-Object) -join ',') -ne '9,10,11,12,13,14,15,16') { throw 'Real superres aggregate mismatch' }
Write-Output "Strict real superres frame qualification: $($srf.files) files, $($srf.samples) samples, dual oracle, same-run SHA256 PASS"

$srl=$manifest.real_superres_restoration
if ($null -eq $srl -or $srl.status -ne 'PASS' -or $srl.files -le 0 -or $srl.files -ne $srl.dual_oracle_files -or @($srl.rows).Count -ne $srl.files -or $srl.wiener_changed -le 0 -or $srl.sgr_changed -le 0 -or $srl.samples -le 0) { throw 'Superres LR evidence missing' }
foreach ($feature in @('wiener','sgr','depth-8','depth-10','depth-12','saved-top','saved-bottom')) { if (@($srl.coverage) -notcontains $feature) { throw "Superres LR coverage missing $feature" } }
$srlNames=@();$srlSamples=0;$srlW=0;$srlS=0
foreach ($row in $srl.rows) {
    if ($row.file -notmatch '^superres-lr-[0-9]{3}\.obu$' -or $srlNames -contains $row.file -or $row.status -ne 'EXACT' -or -not $row.dual_oracle -or $row.samples -le 0) { throw 'Superres LR row evidence' }
    $srlNames+=$row.file;$src=Join-Path $root $row.file
    if ((Digest $src) -ne $row.sha256) { throw 'Superres LR source identity' }
    foreach ($mode in @('--restoration-map','--sgr-map','--wiener-halo','--sgr-halo','--upscaled-cdef','--native-raster')) {
        $expected=$row.evidence.PSObject.Properties[$mode].Value
        if ($expected -notmatch '^[0-9a-f]{64}$') { throw 'Superres LR evidence hash' }
        $proc=Start-Process -FilePath $resProbe -ArgumentList @(('"{0}"' -f $src),$mode) -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
        $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
        $hash=[Security.Cryptography.SHA256]::Create()
        try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
        finally { $hash.Dispose() }
        if ($proc.ExitCode -ne 0 -or $resDigest -ne $expected -or (Digest $src) -ne $row.sha256) { throw "$src superres LR $mode mismatch" }
        Remove-Item -LiteralPath $resOut,$resErr -Force
    }
    $srlSamples+=$row.samples;$srlW+=$row.wiener_changed;$srlS+=$row.sgr_changed
}
if ($srlSamples -ne $srl.samples -or $srlW -ne $srl.wiener_changed -or $srlS -ne $srl.sgr_changed) { throw 'Superres LR aggregate mismatch' }
Write-Output "Strict superres LR qualification: $($srl.files) files, $($srl.samples) samples, $srlW Wiener changed, $srlS SGR changed, same-run SHA256 PASS"
$srm=$manifest.real_superres_multi
if ($null -eq $srm -or $srm.status -ne 'PASS' -or $srm.files -le 0 -or $srm.files -ne $srm.dual_oracle_files -or @($srm.rows).Count -ne $srm.files -or $srm.wiener_changed -le 0 -or $srm.sgr_changed -le 0 -or $srm.samples -le 0) { throw 'Superres multi evidence missing' }
foreach ($feature in @('wiener','sgr','depth-8','depth-10','depth-12','saved-top','saved-bottom','horizontal-tiles','vertical-tiles','grid-tiles','no-lr','active-lr','cross-x','cross-y')) { if (@($srm.coverage) -notcontains $feature) { throw "Superres multi coverage missing $feature" } }
$srmNames=@();$srmSamples=0;$srmW=0;$srmS=0
foreach ($row in $srm.rows) {
    if ($row.file -notmatch '^superres-multi-[0-9]{3}\.obu$' -or $srmNames -contains $row.file -or $row.status -ne 'EXACT' -or -not $row.dual_oracle -or $row.samples -le 0) { throw 'Superres multi row evidence' }
    if (@($row.tiles).Count -ne 2 -or ($row.tiles[0]*$row.tiles[1]) -lt 2) { throw 'Superres multi tile geometry' }
    $srmNames+=$row.file;$src=Join-Path $root $row.file
    if ((Digest $src) -ne $row.sha256) { throw 'Superres multi source identity' }
    foreach ($mode in @('--restoration-map','--sgr-map','--wiener-halo','--sgr-halo','--upscaled-cdef','--native-raster')) {
        $expected=$row.evidence.PSObject.Properties[$mode].Value
        if ($expected -notmatch '^[0-9a-f]{64}$') { throw 'Superres multi evidence hash' }
        $proc=Start-Process -FilePath $resProbe -ArgumentList @(('"{0}"' -f $src),$mode) -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
        $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
        $hash=[Security.Cryptography.SHA256]::Create()
        try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
        finally { $hash.Dispose() }
        if ($proc.ExitCode -ne 0 -or $resDigest -ne $expected -or (Digest $src) -ne $row.sha256) { throw "$src superres multi $mode mismatch" }
        Remove-Item -LiteralPath $resOut,$resErr -Force
    }
    $srmSamples+=$row.samples;$srmW+=$row.wiener_changed;$srmS+=$row.sgr_changed
}
if ($srmSamples -ne $srm.samples -or $srmW -ne $srm.wiener_changed -or $srmS -ne $srm.sgr_changed) { throw 'Superres multi aggregate mismatch' }
Write-Output "Strict superres multi qualification: $($srm.files) files, $($srm.samples) samples, $srmW Wiener changed, $srmS SGR changed, same-run SHA256 PASS"

$gr=$manifest.real_grain_frames
if ($null -eq $gr -or $gr.status -ne 'PASS' -or $gr.files -le 0 -or $gr.files -ne $gr.dual_oracle_files -or @($gr.rows).Count -ne $gr.files -or $gr.samples -le 0 -or $gr.changed -le 0) { throw 'Integrated grain evidence missing' }
foreach ($feature in @('baseline','depth-8','depth-10','depth-12','layout-00','layout-10','layout-11','mono','overlap','superres','multi-tile','active-lr','no-superres')) { if (@($gr.coverage) -notcontains $feature) { throw "Integrated grain coverage missing $feature" } }
$grNames=@();$grSamples=0;$grChanged=0;$grBaseline=0
foreach ($row in $gr.rows) {
    if ($row.file -notmatch '^grain-real-(baseline-)?[0-9]{2}\.obu$' -or $grNames -contains $row.file -or $row.status -ne 'EXACT' -or -not $row.dual_oracle -or $row.samples -le 0 -or $row.changed -le 0 -or $row.grain.apply -ne 1) { throw 'Integrated grain row' }
    $grNames+=$row.file;$src=Join-Path $root $row.file
    if ($row.file -match '^grain-real-baseline-') { $grBaseline++ }
    if ((Digest $src) -ne $row.sha256) { throw 'Integrated grain source identity' }
    foreach ($mode in @('--native-raster-ungrained','--native-raster')) {
        $expected=$row.evidence.PSObject.Properties[$mode].Value
        if ($expected -notmatch '^[0-9a-f]{64}$') { throw 'Integrated grain hash' }
        $proc=Start-Process -FilePath $resProbe -ArgumentList @(('"{0}"' -f $src),$mode) -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
        $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
        $hash=[Security.Cryptography.SHA256]::Create()
        try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
        finally { $hash.Dispose() }
        if ($proc.ExitCode -ne 0 -or $resDigest -ne $expected -or (Digest $src) -ne $row.sha256) { throw "$src integrated grain $mode mismatch" }
        Remove-Item -LiteralPath $resOut,$resErr -Force
    }
    $grSamples+=$row.samples;$grChanged+=$row.changed
}
if ($grSamples -ne $gr.samples -or $grChanged -ne $gr.changed -or $grBaseline -ne $nr.grain_reference_files) { throw 'Integrated grain aggregate' }
Write-Output "Strict integrated grain qualification: $($gr.files) files, $grSamples samples, $grChanged changed, same-run SHA256 PASS"

$ac=$manifest.av1_color
if ($null -eq $ac -or $ac.status -ne 'PASS' -or $ac.real -ne $gr.files -or $ac.synthetic -le 0 -or ($ac.real+$ac.synthetic) -ne $ac.cases -or $ac.pixels -le 0 -or $ac.bytes -ne 4*$ac.pixels -or @($ac.coverage).Count -ne 20) { throw 'AV1 SDR color evidence missing' }
$acProbe=Join-Path (Resolve-Path $BuildDirectory).Path 'Release\av1_color_tests.exe'
$acIn=Join-Path $root 'av1-color-vectors.txt'
$acOut=Join-Path (Resolve-Path $BuildDirectory).Path 'av1-color-windows.bin'
if ((Digest $acIn) -ne $ac.input_sha256) { throw 'AV1 color vector identity' }
& $acProbe --external-vectors $acIn $acOut
if ($LASTEXITCODE -ne 0 -or (Digest $acOut) -ne $ac.output_sha256 -or (Get-Item -LiteralPath $acOut).Length -ne $ac.bytes) { throw 'AV1 color Windows mismatch' }
Remove-Item -LiteralPath $acOut -Force
Write-Output "Strict AV1 SDR color qualification: $($ac.cases) cases, $($ac.pixels) pixels, $($ac.real) real, same-run SHA256 PASS"

$ad=$manifest.avif_direct
$adRequired=@('depth-8','depth-10','depth-12','mono','layout-00','layout-10','layout-11',
    'original-containers','active-grain','superres-grain','grain-color-after-synthesis',
    'idat','split-idat','mdat','split-mdat','no-colr','nclx-fill','nclx-unspecified',
    'specified-cicp','square-pasp','config-sequence','padding','temporal-delimiter',
    'metadata-exif','metadata-mime','unknown-nonessential','malformed','unsupported',
    'range-conflict','cicp-conflict','hdr','icc','transforms','dependencies')
if ($null -eq $ad -or $ad.status -ne 'PASS' -or $ad.original_files -ne 58 -or $ad.original_files -ne $nr.files -or
    $ad.grain_files -ne 13 -or $ad.grain_files -ne $gr.files -or $ad.authored_files -ne 25 -or $ad.positive -ne 96 -or
    $ad.positive -ne ($ad.original_files+$ad.grain_files+$ad.authored_files) -or
    @($ad.rows).Count -ne $ad.positive -or $ad.negative -ne 51 -or @($ad.negative_rows).Count -ne $ad.negative -or
    $ad.pixels -le 0 -or @($ad.required_coverage).Count -ne $adRequired.Count -or
    $ad.independent_headers -ne 72 -or @($ad.header_proofs).Count -ne 72 -or
    $ad.baseline_headers -ne 31 -or $ad.traced_headers -ne 41) { throw 'Direct AVIF complete raster evidence missing' }
foreach ($feature in $adRequired) {
    if (@($ad.required_coverage) -notcontains $feature -or @($ad.coverage) -notcontains $feature) { throw "Direct AVIF coverage missing $feature" }
}
$adRewrite=$ad.cicp_rewrite
if ($null -eq $adRewrite -or $adRewrite.status -ne 'PASS' -or $adRewrite.file -ne 'direct-cicp.obu' -or
    $adRewrite.sha256 -notmatch '^[0-9a-f]{64}$' -or $adRewrite.frame_sha256 -notmatch '^[0-9a-f]{64}$' -or
    $adRewrite.reference_samples_sha256 -notmatch '^[0-9a-f]{64}$' -or
    $adRewrite.reference_samples_sha256 -ne $adRewrite.decoded_samples_sha256 -or
    @($adRewrite.color).Count -ne 4 -or $adRewrite.color[0] -ne 1 -or $adRewrite.color[1] -ne 13 -or
    $adRewrite.color[2] -ne 1 -or $adRewrite.color[3] -notin @(0,1)) { throw 'Direct AVIF independent CICP rewrite evidence' }
if ((Digest (Join-Path $root $adRewrite.file)) -ne $adRewrite.sha256) { throw 'Direct AVIF rewritten OBU identity' }
$adRewritePrior=@($nr.rows | Where-Object { $_.file -eq $adRewrite.source })
if ($adRewritePrior.Count -ne 1 -or $adRewritePrior[0].sha256 -ne $adRewrite.source_sha256 -or
    $adRewritePrior[0].obu_sha256 -ne $adRewrite.source_obu_sha256 -or -not $adRewritePrior[0].dual_oracle) { throw 'Direct AVIF CICP rewrite source proof' }
$adOrder=$ad.grain_color_order
if ($null -eq $adOrder -or $adOrder.status -ne 'PASS' -or $adOrder.file -ne 'direct-grain-range.obu' -or
    $adOrder.sha256 -notmatch '^[0-9a-f]{64}$' -or $adOrder.frame_sha256 -notmatch '^[0-9a-f]{64}$' -or
    $adOrder.reference_samples_sha256 -notmatch '^[0-9a-f]{64}$' -or
    $adOrder.decoders.libdav1d -ne $adOrder.reference_samples_sha256 -or
    $adOrder.decoders.'libaom-av1' -ne $adOrder.reference_samples_sha256 -or
    @($adOrder.decoders.PSObject.Properties.Name).Count -ne 2 -or
    $adOrder.reference_bgra_sha256 -notmatch '^[0-9a-f]{64}$' -or $adOrder.premature_bgra_sha256 -notmatch '^[0-9a-f]{64}$' -or
    $adOrder.reference_bgra_sha256 -eq $adOrder.premature_bgra_sha256 -or $adOrder.counterfactual_changed_bytes -le 0 -or
    $adOrder.clip -ne 1 -or $adOrder.depth -notin @(8,10,12) -or @($adOrder.sequence_color).Count -ne 4 -or
    $adOrder.sequence_color[2] -ne 2 -or $adOrder.sequence_color[3] -ne 1 -or
    @($adOrder.display_color).Count -ne 4 -or $adOrder.display_color[2] -ne 0 -or $adOrder.display_color[3] -ne 1 -or
    $adOrder.display_color[0] -ne $adOrder.sequence_color[0] -or $adOrder.display_color[1] -ne $adOrder.sequence_color[1]) { throw 'Direct AVIF grain/colour nonvacuous ordering evidence' }
if ((Digest (Join-Path $root $adOrder.file)) -ne $adOrder.sha256) { throw 'Direct AVIF grain range OBU identity' }
$adOrderPrior=@($gr.rows | Where-Object { $_.file -eq $adOrder.source })
if ($adOrderPrior.Count -ne 1 -or $adOrderPrior[0].sha256 -ne $adOrder.source_sha256 -or
    $adOrderPrior[0].depth -ne $adOrder.depth -or -not $adOrderPrior[0].dual_oracle -or
    $adOrderPrior[0].grain.clip -ne 1 -or
    (-not $adOrderPrior[0].grain.chroma_from_luma -and @($adOrderPrior[0].grain.cb_values).Count -eq 0) -or
    (-not $adOrderPrior[0].grain.chroma_from_luma -and @($adOrderPrior[0].grain.cr_values).Count -eq 0)) { throw 'Direct AVIF grain range source proof' }
$adOrderRows=@($ad.rows | Where-Object { $_.file -eq 'direct-grain-identity.avif' })
if ($adOrderRows.Count -ne 1 -or $adOrderRows[0].reference_sha256 -ne $adOrder.reference_bgra_sha256 -or
    $adOrderRows[0].obu_sha256 -ne $adOrder.sha256 -or $adOrder.counterfactual_changed_bytes -gt $adOrderRows[0].bytes) { throw 'Direct AVIF grain ordering raster link' }
$adExpectedHeaders=[System.Collections.Generic.HashSet[string]]::new()
foreach ($row in $nr.rows) { [void]$adExpectedHeaders.Add([string]$row.obu_sha256) }
foreach ($row in $gr.rows) { [void]$adExpectedHeaders.Add([string]$row.sha256) }
[void]$adExpectedHeaders.Add([string]$adRewrite.sha256);[void]$adExpectedHeaders.Add([string]$adOrder.sha256)
if ($adExpectedHeaders.Count -ne 72) { throw 'Direct AVIF independent header corpus extent' }
$adSeenHeaders=[System.Collections.Generic.HashSet[string]]::new();$adBaselineHeaders=0;$adTracedHeaders=0
foreach ($header in $ad.header_proofs) {
    if (-not $adExpectedHeaders.Contains([string]$header.obu_sha256) -or -not $adSeenHeaders.Add([string]$header.obu_sha256) -or
        $header.description -notin @(0,1) -or $header.profile -notin @(0,1,2) -or $header.chroma_position -notin @(0,1,2) -or
        @($header.color).Count -ne 4 -or $header.color[3] -notin @(0,1)) { throw 'Direct AVIF independent header evidence' }
    if ($header.method -eq 'baseline-trace') {
        $adHeaderPrior=@($manifest.positive | Where-Object { $_.obu_sha256 -eq $header.obu_sha256 })
        if ($adHeaderPrior.Count -ne 1 -or $adHeaderPrior[0].file -ne $header.source -or
            $adHeaderPrior[0].sha256 -ne $header.source_sha256) { throw 'Direct AVIF baseline independent header source' }
        $adSeq=$adHeaderPrior[0].sequence_expected
        if ($adSeq.profile -ne $header.profile -or $adSeq.color_description -ne $header.description -or
            $adSeq.chroma_position -ne $header.chroma_position -or $adSeq.primaries -ne $header.color[0] -or
            $adSeq.transfer -ne $header.color[1] -or $adSeq.matrix -ne $header.color[2] -or
            $adSeq.full_range -ne $header.color[3]) { throw 'Direct AVIF baseline independent header fields' }
        $adBaselineHeaders++
    } elseif ($header.method -eq 'trace-headers') {
        if ($header.trace_file -ne ('direct-header-'+$header.obu_sha256+'.txt') -or
            $header.trace_sha256 -notmatch '^[0-9a-f]{64}$' -or
            (Digest (Join-Path $root $header.trace_file)) -ne $header.trace_sha256) { throw 'Direct AVIF independent coded header trace identity' }
        $adTracedHeaders++
    } else { throw 'Direct AVIF unknown independent header proof' }
}
if ($adSeenHeaders.Count -ne 72 -or $adBaselineHeaders -ne 31 -or $adTracedHeaders -ne 41) { throw 'Direct AVIF independent header aggregate' }
$adProbe=Join-Path (Resolve-Path $BuildDirectory).Path 'Release\avif_direct_probe.exe'
$adOutput=Join-Path (Resolve-Path $BuildDirectory).Path 'avif-direct-windows.bgra'
$adMeta=Join-Path (Resolve-Path $BuildDirectory).Path 'avif-direct-metadata-windows.txt'
$adError=Join-Path (Resolve-Path $BuildDirectory).Path 'avif-direct-errors-windows.txt'
$adNames=@();$adPixels=0L;$adOriginal=0;$adGrain=0;$adAuthored=0;$adInvalid=0;$adUnsupported=0
$adObserved=[System.Collections.Generic.HashSet[string]]::new()
foreach ($row in $ad.rows) {
    if ($row.status -ne 'EXACT' -or $row.origin -notin @('original','grain','authored') -or
        $row.width -le 0 -or $row.height -le 0 -or $row.bytes -ne 4*$row.width*$row.height -or
        $row.reference_sha256 -notmatch '^[0-9a-f]{64}$' -or $row.native_sha256 -ne $row.reference_sha256 -or
        $row.plane_sha256 -notmatch '^[0-9a-f]{64}$' -or $row.obu_sha256 -notmatch '^[0-9a-f]{64}$' -or
        $row.config_sha256 -notmatch '^[0-9a-f]{64}$' -or @($row.color).Count -ne 4 -or
        $row.color[3] -notin @(0,1) -or $adNames -contains $row.file) { throw 'Direct AVIF positive row evidence' }
    $adProof=$row.source
    if ($null -eq $adProof -or -not $adProof.dual_oracle -or $adProof.sha256 -notmatch '^[0-9a-f]{64}$' -or
        $adProof.obu_sha256 -notmatch '^[0-9a-f]{64}$' -or $adProof.raster_sha256 -notmatch '^[0-9a-f]{64}$') { throw 'Direct AVIF independent plane proof missing' }
    if ($adProof.file -match '^[a-z0-9-]+\.avif$') {
        $adPrior=@($nr.rows | Where-Object { $_.file -eq $adProof.file })
        if ($adPrior.Count -ne 1 -or $adPrior[0].sha256 -ne $adProof.sha256 -or $adPrior[0].obu_sha256 -ne $adProof.obu_sha256) { throw 'Direct AVIF source not in qualified corpus' }
        if ($adPrior[0].grain_pending) {
            $adPlanePrior=@($gr.rows | Where-Object { $_.sha256 -eq $adProof.obu_sha256 })
            if ($adPlanePrior.Count -ne 1 -or -not $adPlanePrior[0].dual_oracle -or
                $adPlanePrior[0].evidence.'--native-raster' -ne $adProof.raster_sha256) { throw 'Direct AVIF grain-on plane proof' }
        } elseif (-not $adPrior[0].dual_oracle -or $adPrior[0].reference_sha256 -ne $adProof.raster_sha256) {
            throw 'Direct AVIF original plane proof'
        }
    } elseif ($adProof.file -match '^grain-real-(baseline-)?[0-9]{2}\.obu$') {
        $adPlanePrior=@($gr.rows | Where-Object { $_.file -eq $adProof.file })
        if ($adPlanePrior.Count -ne 1 -or -not $adPlanePrior[0].dual_oracle -or
            $adPlanePrior[0].sha256 -ne $adProof.sha256 -or $adProof.sha256 -ne $adProof.obu_sha256 -or
            $adPlanePrior[0].evidence.'--native-raster' -ne $adProof.raster_sha256) { throw 'Direct AVIF authored grain plane proof' }
    } else { throw 'Direct AVIF plane source filename' }
    if ((Digest (Join-Path $root $adProof.file)) -ne $adProof.sha256) { throw 'Direct AVIF plane source changed' }
    if ($null -ne $adProof.PSObject.Properties['rewritten_obu']) {
        $adRewriteLink=if ($adProof.rewritten_obu -eq $adRewrite.file) { $adRewrite } elseif ($adProof.rewritten_obu -eq $adOrder.file) { $adOrder } else { throw 'Direct AVIF unqualified OBU rewrite' }
        if ($adProof.rewritten_sha256 -ne $adRewriteLink.sha256 -or $adProof.file -ne $adRewriteLink.source -or
            $row.obu_sha256 -ne $adRewriteLink.sha256) { throw 'Direct AVIF rewritten plane proof mismatch' }
    }
    $src=Source $row
    Remove-Item -LiteralPath $adOutput,$adMeta,$adError -Force -ErrorAction SilentlyContinue
    $proc=Start-Process -FilePath $adProbe -ArgumentList @(('"{0}"' -f $src),('"{0}"' -f $adOutput)) -Wait -PassThru -NoNewWindow -RedirectStandardOutput $adMeta -RedirectStandardError $adError
    if ($proc.ExitCode -ne 0 -or -not (Test-Path -LiteralPath $adOutput)) { throw "$src direct AVIF decode failed: $(Get-Content -LiteralPath $adError -Raw)" }
    $adGot=Get-Content -LiteralPath $adMeta -Raw | ConvertFrom-Json
    if (@($adGot.PSObject.Properties.Name).Count -ne 3 -or $adGot.width -ne $row.width -or
        $adGot.height -ne $row.height -or $adGot.bytes -ne $row.bytes -or
        (Get-Item -LiteralPath $adOutput).Length -ne $row.bytes -or (Digest $adOutput) -ne $row.reference_sha256 -or
        (Digest $src) -ne $row.sha256) { throw "$src direct AVIF complete BGRA/metadata/source mismatch" }
    Remove-Item -LiteralPath $adOutput,$adMeta,$adError -Force
    $adNames+=$row.file;$adPixels+=[long]$row.width*$row.height
    if ($row.origin -eq 'original') { $adOriginal++ } elseif ($row.origin -eq 'grain') { $adGrain++ } else { $adAuthored++ }
    foreach ($feature in $row.coverage) { [void]$adObserved.Add([string]$feature) }
}
foreach ($row in $ad.negative_rows) {
    if ($row.exit -notin @(2,3) -or $adNames -contains $row.file) { throw 'Direct AVIF negative row evidence' }
    $src=Source $row
    Remove-Item -LiteralPath $adOutput,$adMeta,$adError -Force -ErrorAction SilentlyContinue
    $proc=Start-Process -FilePath $adProbe -ArgumentList @(('"{0}"' -f $src),('"{0}"' -f $adOutput)) -Wait -PassThru -NoNewWindow -RedirectStandardOutput $adMeta -RedirectStandardError $adError
    if ($proc.ExitCode -ne $row.exit -or (Test-Path -LiteralPath $adOutput) -or (Digest $src) -ne $row.sha256) { throw "$src direct AVIF negative classification/output/source mismatch" }
    Remove-Item -LiteralPath $adMeta,$adError -Force
    $adNames+=$row.file
    if ($row.exit -eq 2) { $adInvalid++ } else { $adUnsupported++ }
    foreach ($feature in $row.coverage) { [void]$adObserved.Add([string]$feature) }
}
if ($adPixels -ne $ad.pixels -or $adOriginal -ne $ad.original_files -or $adGrain -ne $ad.grain_files -or
    $adAuthored -ne $ad.authored_files -or ($adInvalid+$adUnsupported) -ne $ad.negative -or
    $adInvalid -le 0 -or $adUnsupported -le 0 -or $adNames.Count -ne ($ad.positive+$ad.negative) -or
    $adObserved.Count -ne @($ad.coverage).Count) { throw 'Direct AVIF aggregate identity mismatch' }
foreach ($feature in $ad.coverage) { if (-not $adObserved.Contains([string]$feature)) { throw "Direct AVIF observed coverage missing $feature" } }
Write-Output "Strict direct AVIF BGRA qualification: $($ad.positive) positive, $($ad.negative) negative, $adPixels pixels, $adOriginal original and $adGrain grain containers, same-run SHA256 PASS"
Write-Output "Strict direct AVIF independent header qualification: $adBaselineHeaders baseline and $adTracedHeaders new coded header traces; grain ordering control changes $($adOrder.counterfactual_changed_bytes) BGRA bytes PASS"
& (Join-Path $PSScriptRoot 'verify_avif_raster_windows.ps1') -BuildDirectory $BuildDirectory
if (@($manifest.ordinary_intra_skip).Count -ne 2) { throw 'Ordinary intra skip fixture count' }
foreach ($row in $manifest.ordinary_intra_skip) {
    $expectedPred=if ($row.format -eq 'gray') { 256 } elseif ($row.format -eq 'yuv420p') { 384 } else { throw 'Ordinary skip format' }
    if ($row.status -ne 'EXACT' -or $row.exit -ne 0 -or -not $row.blocks.exact -or
        $row.blocks.reference_leaves -ne 1 -or $row.blocks.skipped -ne 1 -or $row.blocks.intrabc -ne 0 -or
        $row.expected_predictions -ne $expectedPred -or $row.blocks.prediction_edges -ne $expectedPred -or
        $row.blocks.prediction_edge_skipped -ne $expectedPred -or $row.coefficients.reference_transforms -ne 0 -or
        $row.dequant.reference_transforms -ne 0) { throw 'Ordinary intra skip reference mismatch' }
    $src=Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    $raw=& $probe $src $out
    if ($LASTEXITCODE -ne 0 -or (Digest $out) -ne $row.obu_sha256 -or (Digest $src) -ne $row.sha256) { throw "$src ordinary skip payload mismatch" }
    $proc=Start-Process -FilePath $resProbe -ArgumentList ('"{0}"' -f $out) -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
    $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
    $hash=[Security.Cryptography.SHA256]::Create()
    try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($proc.ExitCode -ne 0 -or $resDigest -ne $row.native_sha256) { throw "$src ordinary skip trace mismatch" }
    Remove-Item -LiteralPath $resOut,$resErr -Force
    $rows += [pscustomobject]@{file=$row.file;status='PASS';reference_status=$row.status;exit=$row.exit;sha256=$row.sha256;prediction_edges=$expectedPred}
}
if (@($manifest.ordinary_intra_skip | Where-Object { $_.format -eq 'gray' }).Count -ne 1 -or @($manifest.ordinary_intra_skip | Where-Object { $_.format -eq 'yuv420p' }).Count -ne 1) { throw 'Ordinary skip format coverage' }
Write-Output 'Strict ordinary intra skip qualification: 2/2 AVIF, 640 predictions, same-run SHA256 PASS'
if (@($manifest.edge_filter_disabled).Count -ne 1) { throw 'Edge filter disabled fixture count' }
foreach ($row in $manifest.edge_filter_disabled) {
    if ($row.status -ne 'EXACT' -or $row.exit -ne 0 -or -not $row.blocks.exact -or
        $row.sequence_flag -ne 0 -or $row.changed_bits -ne 1 -or $row.blocks.prediction_edges -ne 62 -or
        $row.blocks.prediction_filtered -ne 0 -or $row.blocks.prediction_smooth -ne 8 -or
        @($row.blocks.prediction_smooth_planes).Count -ne 3 -or
        $row.pixel_sha256.libdav1d -ne 'a73ac266945e5a920f5df3d2ad0f0ac60d18354a43747c70d35de8c30d0adfd6' -or
        $row.pixel_sha256.'libaom-av1' -ne $row.pixel_sha256.libdav1d) { throw 'Edge filter disabled reference mismatch' }
    $src=Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    $raw=& $probe $src $out
    if ($LASTEXITCODE -ne 0 -or (Digest $out) -ne $row.obu_sha256 -or (Digest $src) -ne $row.sha256) { throw "$src filter disabled payload mismatch" }
    $proc=Start-Process -FilePath $resProbe -ArgumentList ('"{0}"' -f $out) -Wait -PassThru -NoNewWindow -RedirectStandardOutput $resOut -RedirectStandardError $resErr
    $normalized=[IO.File]::ReadAllText($resOut).Replace([string][char]13+[char]10,[string][char]10)
    $hash=[Security.Cryptography.SHA256]::Create()
    try { $resDigest=([BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($normalized)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($proc.ExitCode -ne 0 -or $resDigest -ne $row.native_sha256) { throw "$src filter disabled trace mismatch" }
    Remove-Item -LiteralPath $resOut,$resErr -Force
    $rows += [pscustomobject]@{file=$row.file;status='PASS';reference_status=$row.status;exit=$row.exit;sha256=$row.sha256;prediction_edges=62}
}
Write-Output 'Strict edge filter disabled fixture: 62 predictions, 8 smooth, same-run SHA256 PASS'
foreach ($row in $manifest.negative) {
    $src = Source $row
    Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
    # Capture expected stderr without treating native nonzero exit as a PowerShell terminating error.
    $proc = Start-Process -FilePath $probe -ArgumentList @(('"{0}"' -f $src),('"{0}"' -f $out)) -Wait -PassThru -NoNewWindow
    if ($proc.ExitCode -ne $row.exit -or (Test-Path -LiteralPath $out) -or (Digest $src) -ne $row.sha256) { throw "$src negative classification/source mismatch" }
    $rows += [pscustomobject]@{file=$row.file;status='PASS';exit=$proc.ExitCode;sha256=$row.sha256}
}
Remove-Item -LiteralPath $out -Force -ErrorAction SilentlyContinue
@{revision=$env:GITHUB_SHA;positive=31;intrabc_positive=5;negative=30;dequant=$manifest.dequant;inverse4=$manifest.inverse4;inverse8=$manifest.inverse8;inverse16=$manifest.inverse16;inverse32=$manifest.inverse32;inverse64=$manifest.inverse64;inverse_vectors=$manifest.inverse_vectors;inverse_targets=$manifest.inverse_targets;basic_prediction=$manifest.basic_prediction;filter_intra=$manifest.filter_intra;filter_raster=$manifest.filter_raster;real_filter_raster=$manifest.real_filter_raster;palette_prediction=$manifest.palette_prediction;cfl_prediction=$manifest.cfl_prediction;intrabc_prediction=$manifest.intrabc_prediction;real_intrabc_raster=$manifest.real_intrabc_raster;real_reconstruction=$manifest.real_reconstruction;real_prefilter_frames=$manifest.real_prefilter_frames;deblock_kernel=$manifest.deblock_kernel;deblock_levels=$manifest.deblock_levels;real_deblock_map=$manifest.real_deblock_map;real_deblocked_frames=$manifest.real_deblocked_frames;cdef_kernels=$manifest.cdef_kernels;real_cdef_map=$manifest.real_cdef_map;real_cdef_params=$manifest.real_cdef_params;real_cdef_frames=$manifest.real_cdef_frames;wiener_kernel=$manifest.wiener_kernel;real_restoration_map=$manifest.real_restoration_map;real_wiener_halo=$manifest.real_wiener_halo;wiener_extended_targets=$manifest.wiener_extended_targets;real_wiener_frames=$manifest.real_wiener_frames;sgr_kernel=$manifest.sgr_kernel;real_sgr_map=$manifest.real_sgr_map;real_sgr_halo=$manifest.real_sgr_halo;sgr_extended_targets=$manifest.sgr_extended_targets;real_sgr_frames=$manifest.real_sgr_frames;real_restored_frames=$manifest.real_restored_frames;real_native_rasters=$manifest.real_native_rasters;grain_primitives=$manifest.grain_primitives;grain_application=$manifest.grain_application;superres_kernel=$manifest.superres_kernel;real_superres_frames=$manifest.real_superres_frames;real_superres_restoration=$manifest.real_superres_restoration;real_superres_multi=$manifest.real_superres_multi;real_grain_frames=$manifest.real_grain_frames;av1_color=$manifest.av1_color;avif_direct=$manifest.avif_direct;avif_raster=$manifest.avif_raster;intrabc_fractional_search=$manifest.intrabc_fractional_search;real_cfl_raster=$manifest.real_cfl_raster;real_palette_prediction=$manifest.real_palette_prediction;directional_prediction=$manifest.directional_prediction;filtered_prediction=$manifest.filtered_prediction;edge_preparation=$manifest.edge_preparation;raster_prediction=$manifest.raster_prediction;partition_edges=$manifest.partition_edges;prediction_edges=$manifest.prediction_edges;ordinary_intra_skip=$manifest.ordinary_intra_skip;smooth_context=$manifest.smooth_context;edge_filter_disabled=$manifest.edge_filter_disabled;status='PASS';rows=$rows} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path (Resolve-Path $BuildDirectory).Path 'avif-real-windows.json') -Encoding UTF8
Write-Output "Strict real palette prediction: $($rpPal.files) files, $($rpPal.blocks) blocks, $($rpPal.samples) samples, $($rpPal.tx) TX, same-run traces PASS"
Write-Output "Strict real partition edge qualification: $($pe.files) files, $($pe.leaves) leaves, same-run traces PASS"
Write-Output "Strict real transform edge qualification: $($te.files) files, $($te.transforms) predictions including $($te.skipped) skipped blocks, same-run traces PASS"
Write-Output "Strict real smooth neighbor qualification: $($sm.predictions) predictions, $($sm.smooth) smooth contexts, $($sm.smooth_filtered) smooth+filter, same-run traces PASS"
Write-Output 'Strict real inverse 64-side qualification: same-run traces PASS'
Write-Output 'Strict real inverse large qualification: same-run traces PASS'
Write-Output 'Strict real inverse medium qualification: same-run traces PASS'
Write-Output 'Strict real inverse 8x8/4x8/8x4 qualification: same-run traces PASS'
Write-Output 'Strict real inverse 4x4 qualification: same-run traces PASS'
Write-Output 'Strict real dequant qualification: 36/36 same-run traces PASS'
Write-Output 'Strict real residual parity and tile termination: 31/31 same-run traces PASS'
Write-Output 'Real AVIF Windows direct primary: 31/31 exact; 30/30 classified negatives PASS; native sequence 31/31 PASS; native frame prefix 31/31 PASS; native tile layout 31/31 PASS; native quantization 31/31 PASS; native filter header 31/31 PASS; native grain header 31/31 PASS; native tile group 31/31 PASS; native range arithmetic 31/31 PASS; partition root model 31/31 PASS; restoration/root model 31/31 PASS; first block model 31/31 PASS; intra prefix model 31/31 PASS; intra tools model 31/31 PASS; palette map model 31/31 PASS; first TX size model 31/31 PASS'
