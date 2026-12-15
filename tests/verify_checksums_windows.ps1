# Test-only Windows verification against same-run independent Linux oracle.
param([Parameter(Mandatory=$true)][string]$BuildDirectory,
    [string]$QualificationContextPath,[string]$QualificationContextSha256)
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'qualification_context.ps1')
$qualification=Get-CpvQualificationContext -Path $QualificationContextPath -ExpectedSha256 $QualificationContextSha256 -RequiredArtifact 'Checksum-fixtures-0.0.5-RC'
$build=(Resolve-Path -LiteralPath $BuildDirectory).Path
$fixtures=Join-Path $build 'checksum-fixtures'
$m=Get-Content -LiteralPath (Join-Path $fixtures 'manifest.json') -Raw | ConvertFrom-Json
if ($m.revision -cne $qualification.subject_revision -or $m.expected_count -ne 316 -or @($m.files).Count -ne 33) { throw 'Checksum manifest revision/count' }
$rows=@()
$exe=Join-Path $build 'Release\checksum_probe.exe'
foreach ($e in $m.files) {
    if ($e.name -cnotmatch '^[0-9]+\.bin$') { throw 'Invalid fixture name' }
    $path=Join-Path $fixtures $e.name
    $hash=(Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash
    if ($hash -ine $e.expected[4]) { throw 'Input hash mismatch' }
    foreach ($chunk in $e.chunks) {
        $row=[ordered]@{file=$e.name;chunk=$chunk;status='FAIL'}
        try {
            $line=& $exe $path $chunk
            if ($LASTEXITCODE -ne 0) { throw 'Native probe failed' }
            $q=("$line").Trim() -split '\s+'
            if ($q.Count -ne 7 -or ($q[0..5] -join ' ') -cne ($e.expected -join ' ')) { throw 'Checksum oracle mismatch' }
            $row.status='PASS';$row.elapsed_ms=$q[6]
        } catch { $row.error=$_.Exception.Message }
        $rows+=$row
    }
    if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ine $hash) { throw 'Source modified' }
}
$passed=@($rows | Where-Object { $_['status'] -eq 'PASS' }).Count
$status='FAIL'
if ($rows.Count -eq 316 -and $passed -eq 316) { $status='PASS' }
$report=[ordered]@{revision=$qualification.subject_revision;status=$status;items=$rows}
Add-CpvQualificationContextFields -Report $report -Context $qualification
$report | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $build 'checksum-report.json') -Encoding UTF8
Write-Output "Native checksum independent parity: $passed/316 $status"
if ($status -ne 'PASS') { throw 'Checksum oracle failed' }
