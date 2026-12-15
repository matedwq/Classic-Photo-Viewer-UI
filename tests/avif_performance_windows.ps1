# Same-run independent large AVIF fixtures; Windows PowerShell 5.1 compatible.
param([Parameter(Mandatory=$true)][string]$BuildDirectory,
    [string]$QualificationContextPath,[string]$QualificationContextSha256)
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'qualification_context.ps1')
$qualification=Get-CpvQualificationContext -Path $QualificationContextPath -ExpectedSha256 $QualificationContextSha256 -RequiredArtifact 'AVIF-performance-fixtures-0.0.5-RC'
$build=(Resolve-Path -LiteralPath $BuildDirectory).Path
$fixtures=Join-Path $build 'avif-performance-fixtures'
$out=Join-Path $build 'avif-performance-windows'
New-Item -ItemType Directory -Path $out -Force | Out-Null
$rows=@()
$cold='first_decode_in_fresh_process_input_already_read'
$simd='not_applicable_no_avif_simd'
$cpu=(Get-CimInstance Win32_Processor | Select-Object -First 1 -ExpandProperty Name)
function Save-Report([string]$status) {
    $report=[ordered]@{schema_version=1;status=$status;revision=$qualification.subject_revision;expected_count=4;
        run_id=$env:GITHUB_RUN_ID;run_attempt=$env:GITHUB_RUN_ATTEMPT;
        platform=[Environment]::OSVersion.VersionString;processor=$cpu;cold_definition=$cold;
        simd_comparison=$simd;rows=$rows}
    Add-CpvQualificationContextFields -Report $report -Context $qualification
    $report | ConvertTo-Json -Depth 14 |
        Set-Content -LiteralPath (Join-Path $out 'report.json') -Encoding UTF8
}
function Assert-Hash([string]$hash) {
    if ($hash -cnotmatch '^[a-f0-9]{64}$') { throw 'Invalid SHA256 value' }
}
function Fixture([string]$name,[string]$hash) {
    if ($name -cnotmatch '^[a-z0-9][a-z0-9.-]+$') { throw 'Unsafe fixture filename' }
    Assert-Hash $hash
    $path=Join-Path $fixtures $name
    if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ine $hash) { throw "Fixture hash $name" }
    return $path
}
function Number($object,[string]$name,[double]$minimum,[double]$maximum) {
    $property=$object.PSObject.Properties[$name]
    if ($null -eq $property -or $null -eq $property.Value) { throw "Missing numeric field $name" }
    $value=$property.Value
    if ($value -isnot [int] -and $value -isnot [long] -and $value -isnot [double] -and $value -isnot [decimal]) {
        throw "Nonnumeric field $name"
    }
    $number=[double]$value
    if ([double]::IsNaN($number) -or [double]::IsInfinity($number) -or $number -lt $minimum -or $number -gt $maximum) {
        throw "Invalid numeric field $name"
    }
    return $number
}
function Measurement($q,$e,[string]$metric) {
    $required=@('schema_version','decoder','simd_comparison','cold_definition','width','height','bytes',
        'input_sha256','bgra_sha256','read_ms','first_decode_ms','warm_median_ms','warm_min_ms','warm_max_ms',
        'megapixels_per_second','peak_rss_kib','memory_metric','decode_ms')
    if ((@($q.PSObject.Properties.Name | Sort-Object) -join '|') -cne (@($required | Sort-Object) -join '|')) {
        throw 'Benchmark schema keys'
    }
    if ($q.schema_version -ne 1 -or $q.decoder -cne 'native_avif_scalar' -or $q.simd_comparison -cne $simd -or
        $q.cold_definition -cne $cold -or $q.memory_metric -cne $metric) { throw 'Benchmark method' }
    foreach ($key in @('schema_version','width','height','bytes','peak_rss_kib')) {
        $value=Number $q $key 1 ([double]::MaxValue)
        if ($value -ne [Math]::Floor($value)) { throw "Nonintegral benchmark field $key" }
    }
    [void](Number $q 'first_decode_ms' 0 600000)
    if ($q.width -ne $e.width -or $q.height -ne $e.height -or $q.bytes -ne ([long]$e.width*$e.height*4) -or
        $q.input_sha256 -cne $e.sha256 -or $q.bgra_sha256 -cne $e.reference_sha256) { throw 'Benchmark exact pixels/geometry' }
    if (@($q.decode_ms).Count -ne 3) { throw 'Three decoder timings required' }
    foreach ($value in $q.decode_ms) {
        if ($value -isnot [int] -and $value -isnot [long] -and $value -isnot [double] -and $value -isnot [decimal]) { throw 'Nonnumeric decode timing' }
        if ([double]::IsNaN([double]$value) -or [double]::IsInfinity([double]$value) -or $value -le 0 -or $value -gt 600000) {
            throw 'Decode timing range'
        }
    }
    if ($q.first_decode_ms -ne $q.decode_ms[0]) { throw 'First decode timing identity' }
    $median=([double]$q.decode_ms[1]+[double]$q.decode_ms[2])/2
    $expected=@{warm_median_ms=$median;warm_min_ms=[Math]::Min($q.decode_ms[1],$q.decode_ms[2]);
        warm_max_ms=[Math]::Max($q.decode_ms[1],$q.decode_ms[2]);megapixels_per_second=([double]$e.width*$e.height/1000/$median)}
    foreach ($name in $expected.Keys) {
        $value=Number $q $name 0 ([double]::MaxValue)
        if ([Math]::Abs($value-$expected[$name]) -gt [Math]::Max(1e-7,1e-9*[Math]::Abs($expected[$name]))) {
            throw "Derived metric $name"
        }
    }
    [void](Number $q 'read_ms' 0 ([double]::MaxValue))
    [void](Number $q 'peak_rss_kib' 1 (2*1024*1024))
}
function Run-Bounded([string]$exe,[string[]]$arguments,[string]$stem,[int]$expectedExit=0) {
    $quoted=@()
    foreach ($argument in $arguments) {
        if ($argument -match '["\r\n]' -or $argument.EndsWith('\')) { throw 'Unsafe process argument' }
        $quoted+=('"'+$argument+'"')
    }
    $si=New-Object System.Diagnostics.ProcessStartInfo
    $si.FileName=$exe;$si.Arguments=$quoted -join ' ';$si.UseShellExecute=$false;$si.CreateNoWindow=$true
    $si.RedirectStandardOutput=$true;$si.RedirectStandardError=$true
    $process=New-Object System.Diagnostics.Process
    $process.StartInfo=$si;$started=$false
    try {
        $started=$process.Start()
        if (!$started) { throw 'Benchmark process did not start' }
        $handle=$process.Handle
        $stdout=$process.StandardOutput.ReadToEndAsync();$stderr=$process.StandardError.ReadToEndAsync()
        $finished=$process.WaitForExit(1800000)
        if (!$finished) { $process.Kill();$process.WaitForExit() }
        $process.WaitForExit()
        $code=$process.ExitCode
        $text=$stdout.GetAwaiter().GetResult();$errorText=$stderr.GetAwaiter().GetResult()
        $utf8=New-Object System.Text.UTF8Encoding($false)
        [IO.File]::WriteAllText((Join-Path $out ($stem+'.stdout.json')),$text,$utf8)
        [IO.File]::WriteAllText((Join-Path $out ($stem+'.stderr.log')),$errorText,$utf8)
        if (!$finished) { throw 'Benchmark timeout' }
        if ($null -eq $code -or $code -ne $expectedExit) { throw "Benchmark exit $code expected $expectedExit : $errorText" }
        return [pscustomobject]@{stdout=$text;stderr=$errorText}
    } finally {
        if ($started -and !$process.HasExited) { $process.Kill();$process.WaitForExit() }
        $process.Dispose()
    }
}
Save-Report 'IN_PROGRESS'
try {
    if ($env:GITHUB_SHA -cnotmatch '^([a-f0-9]{40}|[a-f0-9]{64})$' -or
        $env:GITHUB_RUN_ID -cnotmatch '^[1-9][0-9]*$' -or $env:GITHUB_RUN_ATTEMPT -cnotmatch '^[1-9][0-9]*$') {
        throw 'Workflow source/run identity is required'
    }
    $manifest=Get-Content -LiteralPath (Join-Path $fixtures 'manifest.json') -Raw | ConvertFrom-Json
    if ($manifest.schema_version -ne 1 -or $manifest.status -cne 'PASS' -or $manifest.scope -cne 'same_run_reference_sdk' -or
        $manifest.revision -cne $qualification.subject_revision -or $manifest.run_id -cne $qualification.producer_run_id -or
        $manifest.run_attempt -isnot [string] -or $manifest.run_attempt -cnotmatch '^[1-9][0-9]*$' -or
        $manifest.expected_count -ne 4 -or @($manifest.files).Count -ne 4 -or
        $manifest.cold_definition -cne $cold -or $manifest.simd_comparison -cne $simd -or $manifest.process_contract -cne 'PASS' -or
        $manifest.reference_control.status -cne 'PASS' -or $manifest.reference_control.cases -ne 12 -or
        $manifest.reference_control.pixels -ne 420 -or $manifest.report_file -cne 'reference-report.json') { throw 'Fixture manifest contract' }
    if ([long]$qualification.producer_run_attempt -lt [long]$manifest.run_attempt) { throw 'Future Linux performance producer attempt' }
    $referencePath=Fixture $manifest.report_file $manifest.report_sha256
    $reference=Get-Content -LiteralPath $referencePath -Raw | ConvertFrom-Json
    if ($reference.status -cne 'PASS' -or $reference.scope -cne 'same_run_reference_sdk' -or
        $reference.revision -cne $qualification.subject_revision -or $reference.run_id -cne $manifest.run_id -or
        $reference.run_attempt -cne $manifest.run_attempt -or @($reference.rows).Count -ne 4) { throw 'Independent report identity' }
    Assert-Hash $reference.reference_report_sha256
    $benchmark=Join-Path $build 'Release\avif_benchmark.exe'
    $contract=Run-Bounded $benchmark @() 'process-contract' 1
    if ($contract.stdout -ne '' -or $contract.stderr -notmatch 'usage: avif_benchmark INPUT') { throw 'Benchmark process contract' }
    $seen=New-Object 'System.Collections.Generic.HashSet[string]'
    foreach ($e in $manifest.files) {
        $row=[ordered]@{file=$e.file;sha256=$e.sha256;status='FAIL'}
        try {
            if ($e.width -notin @(3840,4000) -or $e.depth -notin @(8,10) -or
                ($e.width -eq 3840 -and $e.height -ne 2160) -or ($e.width -eq 4000 -and $e.height -ne 3000)) { throw 'Large fixture geometry/depth' }
            $stem='perf-'+$e.width+'x'+$e.height+'-d'+$e.depth
            if ($e.file -cne ($stem+'.avif') -or !$seen.Add($stem) -or $e.status -cne 'PASS') { throw 'Large fixture identity/count' }
            $source=Fixture $e.file $e.sha256
            if ((Get-Item -LiteralPath $source).Length -ne $e.encoded_bytes) { throw 'Encoded byte count' }
            Assert-Hash $e.source_raw_sha256;Assert-Hash $e.obu_sha256;Assert-Hash $e.config_sha256
            if ((@($e.color) -join ',') -cne '1,1,1,0' -or
                ($e.depth -eq 8 -and $e.pixel_format -cne 'yuv420p') -or
                ($e.depth -eq 10 -and $e.pixel_format -cne 'yuv420p10le')) { throw 'Large fixture colour/format' }
            $yuv=Fixture $e.reference_yuv_file $e.reference_yuv_sha256
            $bgra=Fixture $e.reference_file $e.reference_sha256
            $sampleBytes=1;if ($e.depth -eq 10) { $sampleBytes=2 }
            if ($e.reference_yuv_bytes -ne ([long]$e.width*$e.height*3/2*$sampleBytes) -or
                (Get-Item -LiteralPath $yuv).Length -ne $e.reference_yuv_bytes -or
                $e.reference_bytes -ne ([long]$e.width*$e.height*4) -or (Get-Item -LiteralPath $bgra).Length -ne $e.reference_bytes) { throw 'Reference raster lengths' }
            if ((@($e.decoder_sha256.PSObject.Properties.Name | Sort-Object) -join ',') -cne 'libaom-av1,libdav1d' -or
                $e.decoder_sha256.libdav1d -cne $e.reference_yuv_sha256 -or
                $e.decoder_sha256.'libaom-av1' -cne $e.reference_yuv_sha256) { throw 'Independent dual decoder proof' }
            $proof=$e.header_proof
            if ($proof.method -cne 'trace-headers' -or $proof.obu_sha256 -cne $e.obu_sha256 -or
                $proof.profile -ne 0 -or $proof.chroma_position -ne 0 -or (@($proof.color) -join ',') -cne '1,1,1,0') { throw 'Independent header identity' }
            [void](Fixture $proof.trace_file $proof.trace_sha256)
            $ivfPath=Fixture $proof.ivf_file $proof.ivf_sha256
            $ivf=[IO.File]::ReadAllBytes($ivfPath)
            if ($ivf.Length -le 44 -or [Text.Encoding]::ASCII.GetString($ivf,0,4) -cne 'DKIF' -or
                [BitConverter]::ToUInt16($ivf,6) -ne 32 -or [Text.Encoding]::ASCII.GetString($ivf,8,4) -cne 'AV01' -or
                [BitConverter]::ToUInt16($ivf,12) -ne $e.width -or [BitConverter]::ToUInt16($ivf,14) -ne $e.height -or
                [BitConverter]::ToUInt32($ivf,24) -ne 1 -or [BitConverter]::ToUInt32($ivf,32) -ne ($ivf.Length-44)) { throw 'Independent header IVF framing' }
            $hash=[Security.Cryptography.SHA256]::Create()
            try { $payloadHash=([BitConverter]::ToString($hash.ComputeHash($ivf,44,$ivf.Length-44))).Replace('-','').ToLowerInvariant() }
            finally { $hash.Dispose() }
            if ($payloadHash -cne $e.obu_sha256) { throw 'Independent trace payload link' }
            $origin=@($reference.rows | Where-Object { $_.file -ceq $e.file })
            if ($origin.Count -ne 1 -or $origin[0].status -cne 'PASS') { throw 'Independent report row count' }
            foreach ($key in @('sha256','source_raw_sha256','obu_sha256','config_sha256','reference_sha256','reference_yuv_sha256','width','height','depth')) {
                if ($origin[0].PSObject.Properties[$key].Value -cne $e.PSObject.Properties[$key].Value) { throw "Independent report row $key" }
            }
            Measurement $e.measurement $e 'linux_vm_hwm'
            $result=Run-Bounded $benchmark @($source) $stem
            $measurement=$result.stdout | ConvertFrom-Json
            Measurement $measurement $e 'windows_peak_working_set'
            [void](Fixture $e.file $e.sha256)
            $row.measurement=$measurement;$row.status='PASS'
        } catch { $row.error=$_.Exception.Message }
        $rows+=$row;Save-Report 'IN_PROGRESS'
        Write-Output ('AVIF Windows performance: '+(ConvertTo-Json -InputObject $row -Depth 8 -Compress))
    }
    if ($seen.Count -ne 4 -or $rows.Count -ne 4 -or @($rows | Where-Object { $_['status'] -eq 'PASS' }).Count -ne 4) { throw 'Mandatory four-fixture Windows performance gate failed' }
    Save-Report 'PASS'
    Write-Output 'AVIF Windows performance PASS: 4/4 exact independent large images; first + two warm decodes; no speedup claim'
} catch { Save-Report 'FAIL';throw }
