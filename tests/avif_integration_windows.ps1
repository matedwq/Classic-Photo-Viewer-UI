# Windows PowerShell 5.1; no Python or external image decoder is required.
param([Parameter(Mandatory=$true)][string]$BuildDirectory)
$ErrorActionPreference='Stop'
$build=(Resolve-Path -LiteralPath $BuildDirectory).Path
$fixtures=Join-Path $build 'avif-real-fixtures'
$output=Join-Path $build 'avif-integration-windows'
New-Item -ItemType Directory -Path $output -Force | Out-Null
$reportPath=Join-Path $output 'report.json'
$directCount=96;$rasterCount=81;$negativeCount=59
$displayCases=@('raster-reject-fractional-clap-origin.avif','raster-reject-nonzero-clap-origin.avif',
    'raster-reject-conflicting-grid-color.avif','raster-reject-alpha-limited-range.avif')
$displayCount=$rasterCount+$displayCases.Count
$rejectCount=$negativeCount-$displayCases.Count
$report=[ordered]@{schema_version=1;status='IN_PROGRESS';scope='same_run_reference_sdk';
    revision=$env:GITHUB_SHA;run_id=$env:GITHUB_RUN_ID;run_attempt=$env:GITHUB_RUN_ATTEMPT;
    platform=[Environment]::OSVersion.VersionString;direct_positive=0;raster_positive=0;
    positive=0;negative=0;pixels=0L;bytes=0L;rows=@()}
$rows=New-Object 'System.Collections.Generic.List[object]'
function Save-Report {
    $report.rows=@($rows.ToArray())
    $report | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath $reportPath -Encoding UTF8
}
function Digest([string]$path) {
    return (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()
}
function Assert-Hash($value) {
    if ($value -isnot [string] -or $value -cnotmatch '^[a-f0-9]{64}$') { throw 'Invalid SHA256 value' }
}
function Integer($value,[long]$minimum,[long]$maximum,[string]$message) {
    if (($value -isnot [int] -and $value -isnot [long]) -or $value -lt $minimum -or $value -gt $maximum) {
        throw $message
    }
    return [long]$value
}
function Fixture($row) {
    if ($row.file -isnot [string] -or $row.file -cnotmatch '^[a-z0-9][a-z0-9.-]*\.avif$') { throw 'Unsafe fixture filename' }
    Assert-Hash $row.sha256
    $path=Join-Path $fixtures $row.file
    $item=Get-Item -LiteralPath $path
    if ($item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) { throw 'Indirect fixture path' }
    [void](Integer $item.Length 1 (256L*1024*1024) 'Encoded size')
    if ((Digest $path) -cne $row.sha256) { throw "Fixture SHA256 $($row.file)" }
    return $path
}
function Run-Probe([string]$source,[string]$target) {
    foreach ($argument in @($source,$target)) {
        if ($argument -match '["\r\n]' -or $argument.EndsWith('\')) { throw 'Unsafe process argument' }
    }
    $info=New-Object System.Diagnostics.ProcessStartInfo
    $info.FileName=$probe;$info.Arguments='"'+$source+'" "'+$target+'"'
    $info.UseShellExecute=$false;$info.CreateNoWindow=$true
    $info.RedirectStandardOutput=$true;$info.RedirectStandardError=$true
    $process=New-Object System.Diagnostics.Process
    $process.StartInfo=$info;$started=$false
    try {
        $started=$process.Start()
        if (!$started) { throw 'Production dispatch process did not start' }
        $handle=$process.Handle
        $stdout=$process.StandardOutput.ReadToEndAsync();$stderr=$process.StandardError.ReadToEndAsync()
        $finished=$process.WaitForExit(120000)
        if (!$finished) { $process.Kill();$process.WaitForExit() }
        $process.WaitForExit()
        $code=$process.ExitCode
        $text=$stdout.GetAwaiter().GetResult();$errorText=$stderr.GetAwaiter().GetResult()
        if (!$finished) { throw 'Production dispatch timeout' }
        return [pscustomobject]@{exit=$code;stdout=$text;stderr=$errorText}
    } finally {
        if ($started -and !$process.HasExited) { $process.Kill();$process.WaitForExit() }
        $process.Dispose()
    }
}
Save-Report
try {
    if ($env:GITHUB_SHA -cnotmatch '^([a-f0-9]{40}|[a-f0-9]{64})$' -or
        $env:GITHUB_RUN_ID -cnotmatch '^[1-9][0-9]*$' -or $env:GITHUB_RUN_ATTEMPT -cnotmatch '^[1-9][0-9]*$') {
        throw 'Workflow source/run identity is required'
    }
    $manifestPath=Join-Path $fixtures 'manifest.json'
    $linuxPath=Join-Path $fixtures 'avif-integration-linux.json'
    $manifest=Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
    $linux=Get-Content -LiteralPath $linuxPath -Raw | ConvertFrom-Json
    $report.fixture_manifest_sha256=Digest $manifestPath
    $report.linux_report_sha256=Digest $linuxPath
    if ($manifest.revision -cne $env:GITHUB_SHA -or $linux.schema_version -ne 1 -or $linux.status -cne 'PASS' -or
        $linux.scope -cne 'same_run_reference_sdk' -or $linux.revision -cne $env:GITHUB_SHA -or
        $linux.fixture_revision -cne $env:GITHUB_SHA -or $linux.run_id -cne $env:GITHUB_RUN_ID -or
        $linux.run_attempt -isnot [string] -or $linux.run_attempt -cnotmatch '^[1-9][0-9]*$' -or
        $linux.fixture_manifest_sha256 -cne $report.fixture_manifest_sha256) { throw 'Same-run Linux report/manifest identity' }
    # A retry of only the Windows job retains the successful Linux artifact.
    # The workflow run ID and head are immutable; reject artifacts from a future attempt.
    if ([long]$env:GITHUB_RUN_ATTEMPT -lt [long]$linux.run_attempt) { throw 'Future Linux producer attempt' }
    $report.producer_attempt=$linux.run_attempt
    $report.reference_report_sha256=$linux.reference_report_sha256
    Assert-Hash $linux.reference_report_sha256
    Assert-Hash $linux.probe_sha256
    if ($linux.direct_positive -ne $directCount -or $linux.raster_positive -ne $displayCount -or
        $linux.positive -ne ($directCount+$displayCount) -or $linux.negative -ne $rejectCount -or
        @($linux.rows).Count -ne ($directCount+$rasterCount+$negativeCount)) { throw 'Incomplete Linux production coverage' }
    $linuxRows=New-Object 'System.Collections.Generic.Dictionary[string,object]'
    foreach ($row in $linux.rows) {
        $key=$row.group+'/'+$row.kind+'/'+$row.file
        if ($row.status -cne 'PASS' -or $row.source_immutable -ne $true -or $linuxRows.ContainsKey($key)) {
            throw 'Invalid or duplicate Linux production row'
        }
        $linuxRows.Add($key,$row)
    }
    $cases=New-Object 'System.Collections.Generic.List[object]'
    $names=New-Object 'System.Collections.Generic.HashSet[string]'
    foreach ($group in @('avif_direct','avif_raster')) {
        $section=$manifest.$group
        $expected=$directCount;if ($group -ceq 'avif_raster') { $expected=$rasterCount }
        if ($section.status -cne 'PASS' -or $section.positive -ne $expected -or @($section.rows).Count -ne $expected -or
            @($section.required_coverage).Count -eq 0) { throw "Mandatory positive coverage $group" }
        foreach ($feature in $section.required_coverage) {
            if (@($section.coverage) -cnotcontains $feature) { throw "Missing coverage $feature" }
        }
        foreach ($row in $section.rows) {
            $width=Integer $row.width 1 65536 'Positive width'
            $height=Integer $row.height 1 65536 'Positive height'
            [void](Integer $row.bytes 4 (256L*1024*1024) 'Positive byte count')
            if ($row.status -cne 'EXACT' -or $width*$height -gt 64L*1024*1024 -or $row.bytes -ne $width*$height*4 -or
                $row.native_sha256 -cne $row.reference_sha256) { throw 'Independent positive raster proof' }
            Assert-Hash $row.reference_sha256
            if (!$names.Add([string]$row.file)) { throw 'Duplicate production fixture' }
            $cases.Add([pscustomobject]@{group=$group;kind='positive';expected=$row;source=(Fixture $row)})
        }
    }
    $section=$manifest.avif_raster
    if ($section.negative -ne $negativeCount -or @($section.negative_rows).Count -ne $negativeCount) {
        throw 'Mandatory graph negative coverage'
    }
    $invalid=0;$unsupported=0
    foreach ($row in $section.negative_rows) {
        if ($row.exit -notin @(2,3) -or !$names.Add([string]$row.file)) { throw 'Graph negative classification/identity' }
        if ($row.exit -eq 2) { $invalid++ } else { $unsupported++ }
        $kind='negative'
        if ($displayCases -ccontains $row.file) {
            Assert-Hash $row.reference_sha256
            if ($row.bytes -ne 4L*$row.width*$row.height -or $row.bytes -le 0 -or $row.bytes -gt 256L*1024*1024) {
                throw 'Independent display reference size'
            }
            $kind='positive'
        }
        $cases.Add([pscustomobject]@{group='avif_raster';kind=$kind;expected=$row;source=(Fixture $row)})
    }
    if ($invalid -eq 0 -or $unsupported -eq 0) { throw 'Malformed and unsupported controls required' }
    $probe=Join-Path $build 'Release\webp_dispatch_probe.exe'
    $report.probe_sha256=Digest $probe
    Save-Report
    foreach ($case in $cases) {
        $expected=$case.expected
        $key=$case.group+'/'+$case.kind+'/'+$expected.file
        if (!$linuxRows.ContainsKey($key)) { throw 'Linux production row missing' }
        $prior=$linuxRows[$key]
        if ($prior.sha256 -cne $expected.sha256) { throw 'Linux fixture SHA256 disagreement' }
        $row=[ordered]@{group=$case.group;kind=$case.kind;file=$expected.file;sha256=$expected.sha256;
            encoded_bytes=(Get-Item -LiteralPath $case.source).Length;status='FAIL';expected_exit=0}
        if ($case.kind -ceq 'negative') { $row.expected_exit=1 }
        $rows.Add($row)
        $target=Join-Path $output ('dispatch-'+[guid]::NewGuid().ToString('N')+'.bgra')
        try {
            if ($prior.expected_exit -ne $row.expected_exit -or $prior.exit -ne $row.expected_exit -or
                $prior.encoded_bytes -ne $row.encoded_bytes) { throw 'Linux process contract disagreement' }
            $process=Run-Probe $case.source $target
            $row.exit=$process.exit
            $row.source_immutable=((Get-Item -LiteralPath $case.source).Length -eq $row.encoded_bytes -and
                                   (Digest $case.source) -ceq $expected.sha256)
            if (!$row.source_immutable) { throw "Source modified $($expected.file)" }
            if ($process.exit -ne $row.expected_exit -or $process.stdout -cne '') {
                throw "Production process exit/stdout $($expected.file): $($process.stderr)"
            }
            if ($case.kind -ceq 'negative') {
                $row.strict_exit=$expected.exit;$row.no_output=!(Test-Path -LiteralPath $target)
                $row.error=$process.stderr
                if (!$row.no_output -or $process.stderr -ceq '' -or $prior.no_output -ne $true -or
                    $prior.strict_exit -ne $row.strict_exit) { throw 'Negative output/diagnostic contract' }
                $report.negative++
            } else {
                if ($process.stderr -cne '' -or !(Test-Path -LiteralPath $target) -or
                    (Get-Item -LiteralPath $target).Length -ne 8+$expected.bytes) { throw 'Complete production output contract' }
                $raw=[IO.File]::ReadAllBytes($target)
                $width=[BitConverter]::ToUInt32($raw,0);$height=[BitConverter]::ToUInt32($raw,4)
                $sha=[Security.Cryptography.SHA256]::Create()
                try { $hash=[BitConverter]::ToString($sha.ComputeHash($raw,8,$raw.Length-8)).Replace('-','').ToLowerInvariant() }
                finally { $sha.Dispose() }
                if ($width -ne $expected.width -or $height -ne $expected.height -or $hash -cne $expected.reference_sha256 -or
                    $prior.width -ne $width -or $prior.height -ne $height -or $prior.bytes -ne $expected.bytes -or
                    $prior.reference_sha256 -cne $hash -or $prior.pixels_sha256 -cne $hash) { throw 'Independent BGRA / Linux replay mismatch' }
                $row.width=$width;$row.height=$height;$row.bytes=$expected.bytes
                $row.reference_sha256=$expected.reference_sha256;$row.pixels_sha256=$hash
                $report.positive++
                if ($case.group -ceq 'avif_direct') { $report.direct_positive++ } else { $report.raster_positive++ }
                $report.pixels += [long]$width*$height;$report.bytes += $expected.bytes
            }
            $row.status='PASS'
        } catch {
            $row.error=$_.Exception.Message
            throw
        } finally {
            Save-Report
            if (Test-Path -LiteralPath $target) { Remove-Item -LiteralPath $target -Force }
        }
        if ($rows.Count % 32 -eq 0) { Write-Output "AVIF production integration: $($rows.Count)/$($cases.Count) PASS" }
    }
    foreach ($case in $cases) {
        if ((Digest $case.source) -cne $case.expected.sha256) { throw 'Fixture source changed after replay' }
    }
    if ((Digest $manifestPath) -cne $report.fixture_manifest_sha256 -or (Digest $linuxPath) -cne $report.linux_report_sha256 -or
        (Digest $probe) -cne $report.probe_sha256) { throw 'Manifest/Linux report/probe changed during replay' }
    if ($report.direct_positive -ne $directCount -or $report.raster_positive -ne $displayCount -or
        $report.positive -ne ($directCount+$displayCount) -or $report.negative -ne $rejectCount -or
        $report.pixels -ne $linux.pixels -or $report.bytes -ne $linux.bytes) { throw 'Complete production coverage mismatch' }
    $report.status='PASS'
    Write-Output "AVIF production decode_image PASS: $($report.positive) exact BGRA, $($report.negative) rejected without output, $($report.pixels) pixels; sources immutable; same-run SHA256"
} catch {
    $report.status='FAIL';$report.error=$_.Exception.Message
    throw
} finally {
    Save-Report
}
