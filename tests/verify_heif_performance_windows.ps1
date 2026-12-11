# Test-only same-run Windows performance baseline.
param([Parameter(Mandatory=$true)][string]$BuildDirectory)
$ErrorActionPreference='Stop'
$build=(Resolve-Path -LiteralPath $BuildDirectory).Path
$fixtures=Join-Path $build 'heif-performance-fixtures'
$out=Join-Path $build 'heif-performance-windows'
New-Item -ItemType Directory -Path $out -Force | Out-Null
$m=Get-Content -LiteralPath (Join-Path $fixtures 'manifest.json') -Raw | ConvertFrom-Json
if ($m.revision -cne $env:GITHUB_SHA -or @($m.files).Count -ne 12 -or $m.expected_count -ne 12) { throw 'Fixture revision/count' }
$rows=@()
function Save-Report([string]$status) {
    $cpu=(Get-CimInstance Win32_Processor | Select-Object -First 1 -ExpandProperty Name)
    [ordered]@{status=$status; revision=$env:GITHUB_SHA; platform=[Environment]::OSVersion.VersionString; cpu=$cpu; items=$rows} |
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
        Run-Bounded (Join-Path $build 'Release\heif_benchmark.exe') @(('"' + $path + '"')) $log (Join-Path $out ($e.name+'.error.log'))
        $q=Get-Content -LiteralPath $log -Raw | ConvertFrom-Json
        if ($q.width -ne $e.width -or $q.height -ne $e.height -or $q.fnv64 -cne $e.fnv64 -or @($q.decode_ms).Count -ne 5 -or $q.median_ms -le 0 -or $q.peak_rss_kib -le 0 -or $q.memory_metric -cne 'windows_peak_working_set') { throw 'Benchmark raster/timing' }
        if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ine $e.sha256) { throw 'Source modified' }
        $row.status='PASS';$row.measurement=$q
    } catch { $row.error=$_.Exception.Message }
    $rows+= $row; Save-Report 'IN_PROGRESS'
    Write-Output ("HEIF Windows performance: " + (ConvertTo-Json -InputObject $row -Depth 8 -Compress))
}
if (Test-Path -LiteralPath (Join-Path $out 'native.tmp')) { Remove-Item -LiteralPath (Join-Path $out 'native.tmp') }
if (@($rows | Where-Object {$_.status -eq 'PASS'}).Count -ne 12) { Save-Report 'FAIL';throw 'HEIF Windows baseline failed' }
Save-Report 'PASS'
Write-Output 'HEIF Windows performance baseline: 12/12 PASS'
