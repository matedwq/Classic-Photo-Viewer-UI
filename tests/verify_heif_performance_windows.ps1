# Test-only same-run Windows performance baseline.
param([Parameter(Mandatory=$true)][string]$BuildDirectory)
$ErrorActionPreference='Stop'
$build=(Resolve-Path -LiteralPath $BuildDirectory).Path
$fixtures=Join-Path $build 'heif-performance-fixtures'
$out=Join-Path $build 'heif-performance-windows'
New-Item -ItemType Directory -Path $out -Force | Out-Null
$m=Get-Content -LiteralPath (Join-Path $fixtures 'manifest.json') -Raw | ConvertFrom-Json
if ($m.revision -cne $env:GITHUB_SHA -or @($m.files).Count -ne 8) { throw 'Fixture revision/count' }
$rows=@()
function Save-Report([string]$status) {
    $cpu=(Get-CimInstance Win32_Processor | Select-Object -First 1 -ExpandProperty Name)
    [ordered]@{status=$status; revision=$env:GITHUB_SHA; platform=[Environment]::OSVersion.VersionString; cpu=$cpu; items=$rows} |
      ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $out 'report.json') -Encoding UTF8
}
function Run-Bounded([string]$exe,[string[]]$arguments,[string]$stdout,[string]$stderr) {
    $p=Start-Process -FilePath $exe -ArgumentList $arguments -RedirectStandardOutput $stdout -RedirectStandardError $stderr -PassThru -NoNewWindow
    try {
        if (!$p.WaitForExit(660000)) { $p.Kill(); $p.WaitForExit(); throw 'Process deadline exceeded' }
        if ($p.ExitCode -ne 0) { throw "Process failed: $($p.ExitCode) $(Get-Content -LiteralPath $stderr -Raw)" }
    } finally { if (!$p.HasExited) { $p.Kill();$p.WaitForExit() }; $p.Dispose() }
}
foreach ($e in $m.files) {
    if ($e.name -cnotmatch '^[a-zA-Z0-9-]+\.heic$') { throw 'Invalid fixture name' }
    $path=Join-Path $fixtures $e.name
    $row=[ordered]@{file=$e.name;sha256=$e.sha256;status='FAIL'}
    try {
        if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ine $e.sha256) { throw 'Input hash' }
        $dest=Join-Path $out 'native.tmp'
        if (Test-Path -LiteralPath $dest) { Remove-Item -LiteralPath $dest }
        Run-Bounded (Join-Path $build 'Release\webp_dispatch_probe.exe') @(('"' + $path + '"'),('"' + $dest + '"')) (Join-Path $out 'dispatch.log') (Join-Path $out 'dispatch-error.log')
        if ((Get-FileHash -LiteralPath $dest -Algorithm SHA256).Hash -ine $e.raster_sha256) { throw 'Exact raster hash' }
        $log=Join-Path $out ($e.name+'.json')
        Run-Bounded (Join-Path $build 'Release\heif_benchmark.exe') @(('"' + $path + '"')) $log (Join-Path $out ($e.name+'.error.log'))
        $q=Get-Content -LiteralPath $log -Raw | ConvertFrom-Json
        if ($q.width -ne $e.width -or $q.height -ne $e.height -or $q.fnv64 -cne $e.fnv64 -or @($q.decode_ms).Count -ne 5 -or $q.median_ms -le 0 -or $q.peak_rss_kib -le 0) { throw 'Benchmark raster/timing' }
        if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ine $e.sha256) { throw 'Source modified' }
        $row.status='PASS';$row.measurement=$q
    } catch { $row.error=$_.Exception.Message }
    $rows+= $row; Save-Report 'IN_PROGRESS'
    Write-Output ("HEIF Windows performance: " + (ConvertTo-Json -InputObject $row -Depth 8 -Compress))
}
if (Test-Path -LiteralPath (Join-Path $out 'native.tmp')) { Remove-Item -LiteralPath (Join-Path $out 'native.tmp') }
if (@($rows | Where-Object {$_.status -eq 'PASS'}).Count -ne 8) { Save-Report 'FAIL';throw 'HEIF Windows baseline failed' }
Save-Report 'PASS'
Write-Output 'HEIF Windows performance baseline: 8/8 PASS'
