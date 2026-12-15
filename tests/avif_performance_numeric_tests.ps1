# Focused regression of the actual performance validator under PowerShell 5.1.
# Does not decode images or modify the original fixture manifest.
param([Parameter(Mandatory=$true)][string]$BuildDirectory,
    [string]$QualificationContextPath,[string]$QualificationContextSha256)
$ErrorActionPreference='Stop'
if ($PSVersionTable.PSVersion.Major -ne 5 -or $PSVersionTable.PSVersion.Minor -ne 1 -or
    $PSVersionTable.PSEdition -cne 'Desktop') { throw 'Numeric regression requires Windows PowerShell 5.1 Desktop' }
. (Join-Path $PSScriptRoot 'qualification_context.ps1')
$qualification=Get-CpvQualificationContext -Path $QualificationContextPath -ExpectedSha256 $QualificationContextSha256 -RequiredArtifact 'AVIF-performance-fixtures-0.0.5-RC'
$build=(Resolve-Path -LiteralPath $BuildDirectory).Path
$out=Join-Path $build 'avif-performance-numeric'
New-Item -ItemType Directory -Path $out -Force | Out-Null
$helper=Join-Path $PSScriptRoot 'avif_performance_windows.ps1'
$helperHash=(Get-FileHash -LiteralPath $helper -Algorithm SHA256).Hash.ToLowerInvariant()
$manifestPath=Join-Path $build 'avif-performance-fixtures/manifest.json'
$manifestHash=(Get-FileHash -LiteralPath $manifestPath -Algorithm SHA256).Hash.ToLowerInvariant()
$report=[ordered]@{schema_version=1;status='IN_PROGRESS';scope='powershell_numeric_regression';
    revision=$qualification.subject_revision;run_id=$env:GITHUB_RUN_ID;run_attempt=$env:GITHUB_RUN_ATTEMPT;
    powershell=$PSVersionTable.PSVersion.ToString();measurement_script_sha256=$helperHash;
    fixture_manifest_sha256=$manifestHash;expected_positive=4;expected_negative=10;positive=0;negative=0;
    rows=@();negative_rows=@()}
Add-CpvQualificationContextFields -Report $report -Context $qualification
function Save-NumericReport {
    $report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $out 'report.json') -Encoding UTF8
}
Save-NumericReport
try {
    $tokens=$null;$parseErrors=$null
    $ast=[Management.Automation.Language.Parser]::ParseFile($helper,[ref]$tokens,[ref]$parseErrors)
    if (@($parseErrors).Count) { throw 'Performance helper syntax error' }
    $definitions=@($ast.FindAll({
        param($node)
        $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -cin @('Number','Measurement')
    },$false))
    if ($definitions.Count -ne 2 -or
        (($definitions | ForEach-Object { $_.Name } | Sort-Object) -join ',') -cne 'Measurement,Number') {
        throw 'Expected exactly the actual Number and Measurement functions'
    }
    foreach ($definition in $definitions) {
        . ([scriptblock]::Create($definition.Extent.Text))
    }
    $cold='first_decode_in_fresh_process_input_already_read'
    $simd='not_applicable_no_avif_simd'
    $manifest=Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
    if ($manifest.status -cne 'PASS' -or $manifest.scope -cne 'same_run_reference_sdk' -or
        $manifest.revision -cne $qualification.subject_revision -or $manifest.run_id -cne $qualification.producer_run_id -or
        $manifest.run_attempt -isnot [string] -or $manifest.run_attempt -cnotmatch '^[1-9][0-9]*$' -or
        [long]$manifest.run_attempt -gt [long]$qualification.producer_run_attempt -or
        $manifest.expected_count -ne 4 -or @($manifest.files).Count -ne 4) {
        throw 'Original Linux performance manifest identity/count mismatch'
    }
    $seen=New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::Ordinal)
    foreach ($entry in $manifest.files) {
        if (-not $seen.Add([string]$entry.file) -or $entry.status -cne 'PASS') { throw 'Unique qualified numeric fixture required' }
        $decimalCount=@($entry.measurement.decode_ms | Where-Object { $_ -is [decimal] }).Count
        if ($decimalCount -lt 1) { throw 'Original manifest must exercise actual Decimal timing values in PowerShell 5.1' }
        Measurement $entry.measurement $entry 'linux_vm_hwm'
        $report.rows+= [ordered]@{file=$entry.file;status='PASS';decimal_timings=$decimalCount}
        $report.positive++
    }
    $seed=$manifest.files[0]
    $cases=@(
        @{name='string';value='12.5';error='Nonnumeric decode timing'},
        @{name='boolean';value=$true;error='Nonnumeric decode timing'},
        @{name='nan';value=[double]::NaN;error='Decode timing range'},
        @{name='positive-infinity';value=[double]::PositiveInfinity;error='Decode timing range'},
        @{name='negative-infinity';value=[double]::NegativeInfinity;error='Decode timing range'},
        @{name='zero';value=[decimal]0;error='Decode timing range'},
        @{name='negative-decimal';value=[decimal](-1);error='Decode timing range'},
        @{name='over-bound-decimal';value=[decimal]600001;error='Decode timing range'},
        @{name='two-timings';count=2;error='Three decoder timings required'},
        @{name='four-timings';count=4;error='Three decoder timings required'}
    )
    foreach ($case in $cases) {
        $measurement=ConvertTo-Json -InputObject $seed.measurement -Depth 6 | ConvertFrom-Json
        if ($case.ContainsKey('count')) {
            if ($case.count -eq 2) { $measurement.decode_ms=@($measurement.decode_ms[0],$measurement.decode_ms[1]) }
            else { $measurement.decode_ms=@($measurement.decode_ms[0],$measurement.decode_ms[1],$measurement.decode_ms[2],$measurement.decode_ms[0]) }
        } else { $measurement.decode_ms[1]=$case.value }
        $rejection=$null
        try { Measurement $measurement $seed 'linux_vm_hwm' }
        catch { $rejection=$_.Exception.Message }
        if ($rejection -cne $case.error) {
            throw "Numeric negative $($case.name) expected '$($case.error)', observed '$rejection'"
        }
        $report.negative_rows+= [ordered]@{case=$case.name;status='PASS';rejection=$rejection}
        $report.negative++
    }
    if ($report.positive -ne 4 -or $report.negative -ne 10 -or $seen.Count -ne 4) { throw 'Exact numeric regression counts' }
    if ((Get-FileHash -LiteralPath $helper -Algorithm SHA256).Hash.ToLowerInvariant() -cne $helperHash -or
        (Get-FileHash -LiteralPath $manifestPath -Algorithm SHA256).Hash.ToLowerInvariant() -cne $manifestHash) {
        throw 'Numeric regression modified its helper or original fixture manifest'
    }
    $report.status='PASS';Save-NumericReport
    Write-Output 'PowerShell 5.1 actual performance validator: 4 Decimal measurements accepted; 10 type/range/count negatives rejected; source manifest unchanged PASS'
} catch {
    $report.status='FAIL';$report.error=$_.Exception.Message;Save-NumericReport
    throw
}
