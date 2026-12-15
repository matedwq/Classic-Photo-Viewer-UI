# Test-only same-run Windows performance baseline.
param([Parameter(Mandatory=$true)][string]$BuildDirectory,
    [string]$QualificationContextPath,[string]$QualificationContextSha256)
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'qualification_context.ps1')
$qualification=Get-CpvQualificationContext -Path $QualificationContextPath -ExpectedSha256 $QualificationContextSha256 -RequiredArtifact 'HEIF-performance-fixtures-0.0.5-RC'
$build=(Resolve-Path -LiteralPath $BuildDirectory).Path
$fixtures=Join-Path $build 'heif-performance-fixtures'
$out=Join-Path $build 'heif-performance-windows'
New-Item -ItemType Directory -Path $out -Force | Out-Null
$m=Get-Content -LiteralPath (Join-Path $fixtures 'manifest.json') -Raw | ConvertFrom-Json
if ($m.revision -cne $qualification.subject_revision -or @($m.files).Count -ne 12 -or $m.expected_count -ne 12) { throw 'Fixture revision/count' }
$rows=@()
$abSummary=$null
function Save-Report([string]$status) {
    $cpu=(Get-CimInstance Win32_Processor | Select-Object -First 1 -ExpandProperty Name)
    $report=[ordered]@{status=$status; revision=$qualification.subject_revision; platform=[Environment]::OSVersion.VersionString; cpu=$cpu; items=$rows; ab_summary=$abSummary}
    Add-CpvQualificationContextFields -Report $report -Context $qualification
    $report |
      ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $out 'report.json') -Encoding UTF8
}
# Keep a real Process handle and drain both pipes concurrently; Start-Process on
# Windows PowerShell 5.1 can lose the exit code after a fast child exits.
function Run-Bounded([string]$exe,[string[]]$arguments,[string]$stdout,[string]$stderr,[int]$expectedExit=0) {
    $si=New-Object System.Diagnostics.ProcessStartInfo
    $si.FileName=$exe
    $si.Arguments=($arguments -join ' ')
    $si.UseShellExecute=$false
    $si.CreateNoWindow=$true
    $si.RedirectStandardOutput=$true
    $si.RedirectStandardError=$true
    $p=New-Object System.Diagnostics.Process
    $p.StartInfo=$si
    $started=$false
    $utf8=New-Object System.Text.UTF8Encoding($false)
    try {
        $started=$p.Start()
        if (!$started) { throw "Process start failed: $exe" }
        $handle=$p.Handle
        $ot=$p.StandardOutput.ReadToEndAsync()
        $et=$p.StandardError.ReadToEndAsync()
        $finished=$p.WaitForExit(660000)
        if (!$finished) { $p.Kill(); $p.WaitForExit() }
        $p.WaitForExit()
        $code=$p.ExitCode
        $o=$ot.GetAwaiter().GetResult()
        $e=$et.GetAwaiter().GetResult()
        [IO.File]::WriteAllText($stdout,$o,$utf8)
        [IO.File]::WriteAllText($stderr,$e,$utf8)
        if (!$finished) { throw "Process deadline exceeded: $exe" }
        if ($null -eq $code) { throw "Missing process exit code: $exe" }
        if ($code -ne $expectedExit) { throw "Process failed: $exe exit=$code expected=$expectedExit stderr=$e stdout=$o" }
    } finally {
        if ($started -and !$p.HasExited) { $p.Kill(); $p.WaitForExit() }
        $p.Dispose()
    }
}
# Negative process contract: the actual native benchmark without an argument
# must exit 1 and emit a usage diagnostic; normal fixture calls must exit 0.
$benchmark=Join-Path $build 'Release\heif_benchmark.exe'
$contractOut=Join-Path $out 'process-contract.stdout.log'
$contractErr=Join-Path $out 'process-contract.stderr.log'
try {
    Run-Bounded $benchmark @() $contractOut $contractErr 1
    if ((Get-Content -LiteralPath $contractErr -Raw) -notmatch 'usage: heif_benchmark input') { throw 'Missing expected usage diagnostic' }
    Write-Output 'HEIF Windows benchmark process contract: PASS (exit 1 and stderr)'
} catch { Save-Report 'FAIL'; throw }
foreach ($e in $m.files) {
    if ($e.name -cnotmatch '^[a-zA-Z0-9-]+\.heic$') { throw 'Invalid fixture name' }
    $path=Join-Path $fixtures $e.name
    $row=[ordered]@{file=$e.name;sha256=$e.sha256;status='FAIL'}
    try {
        if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ine $e.sha256) { throw 'Input hash' }
        $dest=Join-Path $out 'native.tmp'
        if (Test-Path -LiteralPath $dest) { Remove-Item -LiteralPath $dest }
        Run-Bounded (Join-Path $build 'Release\webp_dispatch_probe.exe') @(('"' + $path + '"'),('"' + $dest + '"')) (Join-Path $out ($e.name+'.dispatch.log')) (Join-Path $out ($e.name+'.dispatch-error.log'))
        if ((Get-FileHash -LiteralPath $dest -Algorithm SHA256).Hash -ine $e.raster_sha256) { throw 'Exact raster hash' }
        $log=Join-Path $out ($e.name+'.json')
        $controlLog=Join-Path $out ($e.name+'.baseline.json')
        $controlExe=Join-Path $build 'Release\heif_benchmark_baseline.exe'
        $argsFile=@(('"' + $path + '"'))
        $previousLog=Join-Path $out ($e.name+'.previous.json')
        $previousExe=Join-Path $build 'Release\heif_benchmark_previous.exe'
        if ($rows.Count % 2 -eq 0) {
            Run-Bounded $controlExe $argsFile $controlLog (Join-Path $out ($e.name+'.baseline.error.log'))
            Run-Bounded $previousExe $argsFile $previousLog (Join-Path $out ($e.name+'.previous.error.log'))
            Run-Bounded $benchmark $argsFile $log (Join-Path $out ($e.name+'.error.log'))
            $row.ab_order=@('baseline','previous','candidate')
        } else {
            Run-Bounded $benchmark $argsFile $log (Join-Path $out ($e.name+'.error.log'))
            Run-Bounded $previousExe $argsFile $previousLog (Join-Path $out ($e.name+'.previous.error.log'))
            Run-Bounded $controlExe $argsFile $controlLog (Join-Path $out ($e.name+'.baseline.error.log'))
            $row.ab_order=@('candidate','previous','baseline')
        }
        $q=Get-Content -LiteralPath $log -Raw | ConvertFrom-Json
        $control=Get-Content -LiteralPath $controlLog -Raw | ConvertFrom-Json
        if ($q.variant -cne 'candidate' -or $control.variant -cne 'g2a_transform' -or $control.width -ne $e.width -or $control.height -ne $e.height -or $control.fnv64 -cne $e.fnv64 -or @($control.decode_ms).Count -ne 5 -or $control.median_ms -le 0 -or $control.peak_rss_kib -le 0 -or $control.memory_metric -cne 'windows_peak_working_set') { throw 'Baseline raster/timing' }
        $previous=Get-Content -LiteralPath $previousLog -Raw | ConvertFrom-Json
        if ($previous.variant -cne 'g2b1_sao' -or $previous.width -ne $e.width -or $previous.height -ne $e.height -or $previous.fnv64 -cne $e.fnv64 -or @($previous.decode_ms).Count -ne 5 -or $previous.median_ms -le 0 -or $previous.peak_rss_kib -le 0 -or $previous.memory_metric -cne 'windows_peak_working_set') { throw 'Previous raster/timing' }
        $expectedRepeats=1
        if ([long]$e.width*$e.height -le 65536) { $expectedRepeats=64 }
        foreach ($v in @($q,$control,$previous)) {
            if ($v.warm_repeats -ne $expectedRepeats -or $v.median_ms -le 0) { throw 'Warm repeat contract' }
        }
        $row.baseline=$control
        $row.previous=$previous
        $row.cumulative_speedup=$control.median_ms/$q.median_ms
        $row.speedup=$previous.median_ms/$q.median_ms
        if ($e.width -ge 3840) {
            $phaseLog=Join-Path $out ($e.name+'.phase.json')
            Run-Bounded (Join-Path $build 'Release\heif_phase_probe.exe') $argsFile $phaseLog (Join-Path $out ($e.name+'.phase.error.log'))
            $phase=Get-Content -LiteralPath $phaseLog -Raw | ConvertFrom-Json
            foreach ($key in @('parse_ms','visible_ms','color_ms','transform_ms','reconstruction_ms','deblock_ms','sao_ms','crop_ms')) {
                $v=$phase.PSObject.Properties[$key]
                if ($null -eq $v -or $null -eq $v.Value -or [double]::IsNaN([double]$v.Value) -or [double]::IsInfinity([double]$v.Value) -or [double]$v.Value -lt 0) { throw "Invalid phase metric $key" }
            }
            $phaseSum=$phase.reconstruction_ms+$phase.deblock_ms+$phase.sao_ms+$phase.crop_ms
            if ([Math]::Abs($phaseSum-$phase.visible_ms) -gt 0.01) { throw 'Phase sum mismatch' }
            if ($phase.fnv64 -cne $e.fnv64 -or $phase.width -ne $e.width -or $phase.height -ne $e.height -or $phase.parse_ms -lt 0 -or $phase.visible_ms -lt 0 -or $phase.color_ms -lt 0 -or $phase.transform_ms -lt 0) { throw 'Phase profile raster/timing' }
            $previousPhaseLog=Join-Path $out ($e.name+'.previous.phase.json')
            Run-Bounded (Join-Path $build 'Release\heif_phase_probe_previous.exe') $argsFile $previousPhaseLog (Join-Path $out ($e.name+'.previous.phase.error.log'))
            $previousPhase=Get-Content -LiteralPath $previousPhaseLog -Raw | ConvertFrom-Json
            if ($previousPhase.fnv64 -cne $e.fnv64 -or $previousPhase.width -ne $e.width -or $previousPhase.height -ne $e.height) { throw 'Previous phase raster' }
            foreach ($key in @('parse_ms','visible_ms','color_ms','transform_ms','reconstruction_ms','deblock_ms','sao_ms','crop_ms')) {
                $v=$previousPhase.PSObject.Properties[$key]
                if ($null -eq $v -or $null -eq $v.Value -or [double]::IsNaN([double]$v.Value) -or [double]::IsInfinity([double]$v.Value) -or [double]$v.Value -lt 0) { throw "Invalid previous phase metric $key" }
            }
            if ([Math]::Abs($previousPhase.reconstruction_ms+$previousPhase.deblock_ms+$previousPhase.sao_ms+$previousPhase.crop_ms-$previousPhase.visible_ms) -gt 0.01) { throw 'Previous phase sum mismatch' }
            $row.phase=$phase
            $row.previous_phase=$previousPhase
        }
        if ($q.width -ne $e.width -or $q.height -ne $e.height -or $q.fnv64 -cne $e.fnv64 -or @($q.decode_ms).Count -ne 5 -or $q.median_ms -le 0 -or $q.peak_rss_kib -le 0 -or $q.memory_metric -cne 'windows_peak_working_set') { throw 'Benchmark raster/timing' }
        if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ine $e.sha256) { throw 'Source modified' }
        $row.status='PASS';$row.measurement=$q
    } catch { $row.error=$_.Exception.Message }
    $rows+= $row; Save-Report 'IN_PROGRESS'
    Write-Output ("HEIF Windows performance: " + (ConvertTo-Json -InputObject $row -Depth 8 -Compress))
}
if (Test-Path -LiteralPath (Join-Path $out 'native.tmp')) { Remove-Item -LiteralPath (Join-Path $out 'native.tmp') }
if (@($rows | Where-Object {$_.status -eq 'PASS'}).Count -ne 12) { Save-Report 'FAIL';throw 'HEIF Windows baseline failed' }
# Windows PowerShell 5.1 Measure-Object does not reliably enumerate
# OrderedDictionary keys as object properties. Use explicit key access.
function Get-LargeAbSummary($items) {
    $large=@($items | Where-Object { $_['status'] -eq 'PASS' -and $_['measurement'].width -ge 3840 })
    if ($large.Count -ne 4) { throw 'Large A/B count' }
    $product=1.0
    $minimum=[double]::PositiveInfinity
    foreach ($r in $large) {
        $ratio=[double]$r['speedup']
        if ($ratio -le 0 -or [double]::IsNaN($ratio) -or [double]::IsInfinity($ratio)) { throw 'Invalid A/B ratio' }
        $product*=$ratio
        $minimum=[Math]::Min($minimum,$ratio)
    }
    $geomean=[Math]::Pow($product,0.25)
    $decision='REVIEW'
    if ($geomean -ge 1.02 -and $minimum -ge (1/1.10)) { $decision='PASS' }
    return [ordered]@{geomean_speedup=$geomean;min_speedup=$minimum;status=$decision;count=$large.Count}
}
try {
    # Regression of actual OrderedDictionary shape, including REVIEW.
    $synthetic=@()
    foreach ($v in @(2.0,2.0,2.0,2.0)) {
        $synthetic+= [ordered]@{status='PASS';measurement=[pscustomobject]@{width=4000};speedup=$v}
    }
    $check=Get-LargeAbSummary $synthetic
    if ($check['status'] -ne 'PASS' -or [Math]::Abs($check['geomean_speedup']-2.0) -gt 1e-9 -or $check['min_speedup'] -ne 2.0) { throw 'A/B summary synthetic PASS contract' }
    $synthetic[0]['speedup']=0.8
    $check=Get-LargeAbSummary $synthetic
    if ($check['status'] -ne 'REVIEW' -or [Math]::Abs($check['min_speedup']-0.8) -gt 1e-9) { throw 'A/B summary synthetic REVIEW contract' }
    Write-Output 'HEIF Windows A/B aggregation contract: PASS'
    $abSummary=Get-LargeAbSummary $rows
    $cum=1.0
    foreach ($r in @($rows | Where-Object { $_['measurement'].width -ge 3840 })) { $cum*=[double]$r['cumulative_speedup'] }
    $abSummary['cumulative_geomean_speedup']=[Math]::Pow($cum,0.25)
    Write-Output ("HEIF same-run large A/B: " + (ConvertTo-Json -Compress -InputObject $abSummary))
    Save-Report 'PASS'
} catch {
    Save-Report 'FAIL'
    throw
}
Write-Output 'HEIF Windows performance baseline: 12/12 PASS'
