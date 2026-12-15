param([Parameter(Mandatory=$true)][string]$BuildDirectory)
$ErrorActionPreference='Stop'
$build=(Resolve-Path $BuildDirectory).Path
$root=Join-Path $build 'avif-real-fixtures'
$manifest=Get-Content -LiteralPath (Join-Path $root 'manifest.json') -Raw | ConvertFrom-Json
if ($manifest.revision -ne $env:GITHUB_SHA) { throw 'AVIF raster same-run revision mismatch' }
$r=$manifest.avif_raster
if ($null -eq $r -or $r.status -ne 'PASS' -or $r.positive -ne 81 -or $r.negative -ne 59 -or
    @($r.rows).Count -ne 81 -or @($r.negative_rows).Count -ne 59 -or $r.pixels -le 0 -or
    $r.alpha_zero -le 0 -or $r.alpha_partial -le 0 -or $r.alpha_opaque -le 0 -or
    $r.straight_alpha_sensitive_bytes -le 0 -or $manifest.avif_direct.status -ne 'PASS') { throw 'AVIF raster independent qualification missing' }
function RasterDigest([string]$path) { (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant() }
function RasterSource($row) {
    if ($row.file -notmatch '^raster-[a-z0-9-]+\.avif$' -or $row.sha256 -notmatch '^[0-9a-f]{64}$') { throw 'AVIF raster fixture identity' }
    $path=Join-Path $root $row.file
    if ((RasterDigest $path) -ne $row.sha256) { throw "AVIF raster changed fixture: $path" }
    return $path
}
function Run-RasterProbe([string]$source,[string]$target) {
    foreach ($argument in @($source,$target)) {
        if ($argument -match '["\r\n]' -or $argument.EndsWith('\')) { throw 'Unsafe raster process argument' }
    }
    $info=New-Object System.Diagnostics.ProcessStartInfo
    $info.FileName=$probe;$info.Arguments='"'+$source+'" "'+$target+'"'
    $info.UseShellExecute=$false;$info.CreateNoWindow=$true
    $info.RedirectStandardOutput=$true;$info.RedirectStandardError=$true
    $process=New-Object System.Diagnostics.Process
    $process.StartInfo=$info;$started=$false
    try {
        $started=$process.Start()
        if (-not $started) { throw 'AVIF raster process did not start' }
        # Retain the process handle before a fast rejection exits (PowerShell 5.1).
        $handle=$process.Handle
        $stdout=$process.StandardOutput.ReadToEndAsync();$stderr=$process.StandardError.ReadToEndAsync()
        $finished=$process.WaitForExit(120000)
        if (-not $finished) { $process.Kill();$process.WaitForExit() }
        $process.WaitForExit()
        $code=$process.ExitCode
        $text=$stdout.GetAwaiter().GetResult();$errorText=$stderr.GetAwaiter().GetResult()
        [IO.File]::WriteAllText($metadata,$text);[IO.File]::WriteAllText($errors,$errorText)
        if (-not $finished) { throw 'AVIF raster process timeout' }
        return [pscustomobject]@{ExitCode=$code;stdout=$text;stderr=$errorText}
    } finally {
        if ($started -and -not $process.HasExited) { $process.Kill();$process.WaitForExit() }
        $process.Dispose()
    }
}
$required=@('depth-8','depth-10','depth-12','mono','layout-00','layout-10','layout-11',
    'direct','rotate-0','rotate-1','rotate-2','rotate-3','mirror-0','mirror-1',
    'clap','rational-clap','single-pixel','transform-order','square-pasp','grid',
    'grid-cropped','grid-repeated','grid-order','grid-global-chroma','grid-wide-fields',
    'grid-odd-444','grid-odd-mono','grid-color','idat','mdat','split-extents',
    'unselected-graph','alpha-direct','alpha-grid','alpha-8','alpha-10','alpha-12',
    'alpha-colr-ignored','alpha-before-transforms','independent-alpha-grid','straight-alpha',
    'malformed','unsupported','graph-rejection','geometry-rejection','budget-rejection')
if ((($required | Sort-Object) -join ',') -cne (($r.required_coverage | Sort-Object) -join ',')) { throw 'AVIF raster required feature inventory' }
foreach ($feature in $required) { if ($r.coverage -cnotcontains $feature) { throw "AVIF raster missing $feature" } }
$probe=Join-Path $build 'Release\avif_raster_probe.exe'
$output=Join-Path $build 'avif-raster-windows.bgra'
$metadata=Join-Path $build 'avif-raster-metadata-windows.txt'
$errors=Join-Path $build 'avif-raster-errors-windows.txt'
$names=[Collections.Generic.HashSet[string]]::new()
$observed=[Collections.Generic.HashSet[string]]::new()
$sources=[Collections.Generic.HashSet[string]]::new()
$pixels=0L;$zeros=0L;$partial=0L;$opaque=0L;$sensitivity=0L;$invalid=0;$unsupported=0
foreach ($row in $r.rows) {
    if ($row.status -ne 'EXACT' -or $row.width -le 0 -or $row.height -le 0 -or
        $row.bytes -ne 4L*$row.width*$row.height -or $row.reference_sha256 -notmatch '^[0-9a-f]{64}$' -or
        $row.native_sha256 -ne $row.reference_sha256 -or -not $names.Add([string]$row.file) -or
        @($row.sources).Count -eq 0 -or $row.alpha_zero -lt 0 -or $row.alpha_partial -lt 0 -or $row.alpha_opaque -lt 0 -or
        ($row.alpha_zero+$row.alpha_partial+$row.alpha_opaque) -ne [long]$row.width*$row.height -or
        $row.straight_alpha_sensitive_bytes -lt 0 -or $row.straight_alpha_sensitive_bytes -gt 3L*$row.width*$row.height) { throw 'AVIF raster positive evidence' }
    $rowSources=[Collections.Generic.HashSet[string]]::new()
    foreach ($proof in $row.sources) {
        if ($proof.file -notmatch '^[a-z0-9-]+\.avif$' -or -not $rowSources.Add([string]$proof.file) -or
            $proof.sha256 -notmatch '^[0-9a-f]{64}$' -or $proof.obu_sha256 -notmatch '^[0-9a-f]{64}$' -or
            $proof.raster_sha256 -notmatch '^[0-9a-f]{64}$' -or $proof.plane_sha256 -notmatch '^[0-9a-f]{64}$') { throw 'AVIF raster independent source evidence' }
        $prior=@($manifest.real_native_rasters.rows | Where-Object { $_.file -eq $proof.file })
        $direct=@($manifest.avif_direct.rows | Where-Object { $_.origin -eq 'original' -and $_.file -eq $proof.file })
        $header=@($manifest.avif_direct.header_proofs | Where-Object { $_.obu_sha256 -eq $proof.obu_sha256 })
        if ($prior.Count -ne 1 -or $prior[0].status -ne 'EXACT' -or -not $prior[0].dual_oracle -or
            $prior[0].grain_pending -or $prior[0].sha256 -ne $proof.sha256 -or
            $prior[0].obu_sha256 -ne $proof.obu_sha256 -or $prior[0].reference_sha256 -ne $proof.raster_sha256 -or
            $prior[0].native_sha256 -ne $proof.raster_sha256 -or $direct.Count -ne 1 -or
            $direct[0].plane_sha256 -ne $proof.plane_sha256 -or $header.Count -ne 1) { throw 'AVIF raster source not independently qualified' }
        if ($sources.Add([string]$proof.file) -and (RasterDigest (Join-Path $root $proof.file)) -ne $proof.sha256) { throw 'AVIF raster source changed' }
    }
    $src=RasterSource $row
    Remove-Item -LiteralPath $output,$metadata,$errors -Force -ErrorAction SilentlyContinue
    $process=Run-RasterProbe $src $output
    if ($process.ExitCode -ne 0 -or -not (Test-Path -LiteralPath $output)) { throw "AVIF raster decode failed: $src $(Get-Content -LiteralPath $errors -Raw)" }
    $got=Get-Content -LiteralPath $metadata -Raw | ConvertFrom-Json
    if (@($got.PSObject.Properties.Name).Count -ne 3 -or $got.width -ne $row.width -or $got.height -ne $row.height -or
        $got.bytes -ne $row.bytes -or (Get-Item -LiteralPath $output).Length -ne $row.bytes -or
        (RasterDigest $output) -ne $row.reference_sha256 -or (RasterDigest $src) -ne $row.sha256) { throw "AVIF raster complete BGRA/metadata/source mismatch: $src" }
    Remove-Item -LiteralPath $output,$metadata,$errors -Force
    $pixels+=[long]$row.width*$row.height;$zeros+=$row.alpha_zero;$partial+=$row.alpha_partial;$opaque+=$row.alpha_opaque
    $sensitivity+=$row.straight_alpha_sensitive_bytes
    foreach ($feature in $row.coverage) { [void]$observed.Add([string]$feature) }
}
foreach ($row in $r.negative_rows) {
    if ($row.exit -notin @(2,3) -or -not $names.Add([string]$row.file) -or $row.file -notmatch '^raster-reject-') { throw 'AVIF raster negative evidence' }
    $src=RasterSource $row
    Remove-Item -LiteralPath $output,$metadata,$errors -Force -ErrorAction SilentlyContinue
    $process=Run-RasterProbe $src $output
    if ($process.ExitCode -ne $row.exit -or (Test-Path -LiteralPath $output) -or (RasterDigest $src) -ne $row.sha256) { throw "AVIF raster rejection classification/output/source mismatch: $src" }
    Remove-Item -LiteralPath $metadata,$errors -Force
    if ($row.exit -eq 2) { $invalid++ } else { $unsupported++ }
    foreach ($feature in $row.coverage) { [void]$observed.Add([string]$feature) }
}
if ($pixels -ne $r.pixels -or $zeros -ne $r.alpha_zero -or $partial -ne $r.alpha_partial -or $opaque -ne $r.alpha_opaque -or
    $sensitivity -ne $r.straight_alpha_sensitive_bytes -or $names.Count -ne 140 -or ($invalid+$unsupported) -ne 59 -or
    $invalid -eq 0 -or $unsupported -eq 0 -or $observed.Count -ne @($r.coverage).Count) { throw 'AVIF raster aggregate evidence' }
foreach ($feature in $r.coverage) { if (-not $observed.Contains([string]$feature)) { throw "AVIF raster unobserved $feature" } }
$control=$r.global_chroma_control
$seams=@($r.rows | Where-Object { $_.file -eq 'raster-grid-order-seams.avif' })
if ($null -eq $control -or $seams.Count -ne 1 -or $control.changed_bytes -le 0 -or
    $control.changed_bytes -gt $seams[0].bytes -or $control.reference_sha256 -ne $seams[0].reference_sha256 -or
    $control.per_tile_bgra_sha256 -notmatch '^[0-9a-f]{64}$' -or $control.per_tile_bgra_sha256 -eq $control.reference_sha256) { throw 'AVIF raster global chroma nonvacuous control' }
if (@($r.mutations).Count -ne 1) { throw 'AVIF raster header mutation evidence count' }
$mutation=$r.mutations[0];$header=$mutation.header
$prior=@($manifest.real_native_rasters.rows | Where-Object { $_.file -eq $mutation.source })
if ($mutation.kind -ne 'alpha-limited-range' -or $mutation.file -ne 'raster-alpha-limited.obu' -or
    $mutation.sha256 -notmatch '^[0-9a-f]{64}$' -or $mutation.frame_sha256 -notmatch '^[0-9a-f]{64}$' -or
    $prior.Count -ne 1 -or -not $prior[0].dual_oracle -or $prior[0].sha256 -ne $mutation.source_sha256 -or
    $prior[0].obu_sha256 -ne $mutation.source_obu_sha256 -or (RasterDigest (Join-Path $root $mutation.file)) -ne $mutation.sha256 -or
    $header.method -ne 'trace-headers' -or $header.obu_sha256 -ne $mutation.sha256 -or @($header.color).Count -ne 4 -or
    $header.color[3] -ne 0 -or $header.trace_file -ne ('direct-header-'+$mutation.sha256+'.txt') -or
    (RasterDigest (Join-Path $root $header.trace_file)) -ne $header.trace_sha256) { throw 'AVIF raster independent limited alpha header proof' }
$guiRoot=Join-Path $root 'avif-gui'
$gui=Get-Content -LiteralPath (Join-Path $guiRoot 'manifest.json') -Raw | ConvertFrom-Json
if ($gui.revision -ne $env:GITHUB_SHA -or $r.gui.revision -ne $env:GITHUB_SHA -or @($gui.files).Count -ne 4 -or @($gui.cases).Count -ne 2 -or
    @($r.gui.files).Count -ne 4 -or @($r.gui.cases).Count -ne 2 -or
    ((Get-ChildItem -LiteralPath $guiRoot -File -Recurse | ForEach-Object { $_.Name } | Sort-Object) -join ',') -cne '01.avif,01.bgra,03.AVIF,03.bgra,manifest.json') { throw 'AVIF GUI fixture inventory/revision' }
foreach ($file in $gui.files) {
    $expected=@($r.gui.files | Where-Object { $_.name -ceq $file.name })
    if ($file.name -cnotin @('01.avif','03.AVIF','01.bgra','03.bgra') -or $expected.Count -ne 1 -or
        $file.sha256 -ne $expected[0].sha256 -or $file.kind -ne $expected[0].kind -or
        (RasterDigest (Join-Path $guiRoot $file.name)) -ne $file.sha256) { throw 'AVIF GUI file identity' }
}
foreach ($case in $gui.cases) {
    $expected=@($r.rows | Where-Object { $_.file -eq $case.source_case })
    $record=@($r.gui.cases | Where-Object { $_.name -ceq $case.name })
    if ($expected.Count -ne 1 -or $record.Count -ne 1 -or $record[0].source_case -ne $case.source_case -or
        $case.name -cnotin @('01.avif','03.AVIF') -or $case.reference -cne ([IO.Path]::GetFileNameWithoutExtension($case.name)+'.bgra') -or
        $case.width -ne $expected[0].width -or $case.height -ne $expected[0].height -or $case.width -gt 2048 -or $case.height -gt 2048 -or
        $expected[0].alpha_partial -le 0 -or $expected[0].alpha_zero -le 0 -or
        $case.pixels_sha256 -ne $expected[0].reference_sha256 -or (RasterDigest (Join-Path $guiRoot $case.name)) -ne $expected[0].sha256) { throw 'AVIF GUI independent raster link' }
    $bytes=[IO.File]::ReadAllBytes((Join-Path $guiRoot $case.reference))
    if ($bytes.Length -ne 8+$expected[0].bytes -or [BitConverter]::ToUInt32($bytes,0) -ne $case.width -or
        [BitConverter]::ToUInt32($bytes,4) -ne $case.height) { throw 'AVIF GUI reference framing' }
    $sha=[Security.Cryptography.SHA256]::Create()
    try { $digest=([BitConverter]::ToString($sha.ComputeHash($bytes,8,$bytes.Length-8))).Replace('-','').ToLowerInvariant() }
    finally { $sha.Dispose() }
    if ($digest -ne $case.pixels_sha256) { throw 'AVIF GUI independently qualified BGRA pixels' }
}
@{revision=$env:GITHUB_SHA;status='PASS';positive=$r.positive;negative=$r.negative;pixels=$pixels;
    invalid=$invalid;unsupported=$unsupported;alpha_zero=$zeros;alpha_partial=$partial;alpha_opaque=$opaque;
    straight_alpha_sensitive_bytes=$sensitivity;coverage=$r.coverage;global_chroma_control=$control;
    gui=$gui;rows=$r.rows;negative_rows=$r.negative_rows} | ConvertTo-Json -Depth 12 |
    Set-Content -LiteralPath (Join-Path $build 'avif-raster-windows.json') -Encoding UTF8
Write-Output "Strict AVIF graph raster qualification: $($r.positive) positive, $($r.negative) negative, $pixels pixels, $partial partial alpha pixels, same-run SHA256 PASS"
Write-Output "Strict AVIF graph independent controls: $($control.changed_bytes) global chroma bytes and $sensitivity straight alpha bytes distinguish incorrect composition; two GUI references PASS"
