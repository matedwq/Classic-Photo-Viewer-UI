# Test-only identity for an explicitly pinned continuation. Never changes
# GITHUB_* or substitutes the fixture producer for the actual execution run.
function Get-CpvQualificationContext {
    param([string]$Path,[string]$ExpectedSha256,[string]$RequiredArtifact='')
    if ([string]::IsNullOrEmpty($Path) -and [string]::IsNullOrEmpty($ExpectedSha256)) {
        return [pscustomobject]@{continuation=$false;subject_revision=$env:GITHUB_SHA;
            producer_run_id=$env:GITHUB_RUN_ID;producer_run_attempt=$env:GITHUB_RUN_ATTEMPT;
            execution_run_id=$env:GITHUB_RUN_ID;execution_run_attempt=$env:GITHUB_RUN_ATTEMPT;
            execution_revision=$env:GITHUB_SHA;context_sha256=$null}
    }
    if ([string]::IsNullOrEmpty($Path) -or $ExpectedSha256 -cnotmatch '^[a-f0-9]{64}$') {
        throw 'Qualification context path and SHA256 must be supplied together'
    }
    $item=Get-Item -LiteralPath $Path -Force
    if ($item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -or $item.Length -gt 65536) {
        throw 'Qualification context must be a bounded regular JSON file'
    }
    $actualHash=(Get-FileHash -LiteralPath $item.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($actualHash -cne $ExpectedSha256) { throw 'Qualification context SHA256 mismatch' }
    [byte[]]$bytes=[IO.File]::ReadAllBytes($item.FullName)
    $offset=0
    if ($bytes.Length -ge 3 -and $bytes[0] -eq 239 -and $bytes[1] -eq 187 -and $bytes[2] -eq 191) { $offset=3 }
    $utf8=New-Object System.Text.UTF8Encoding($false,$true)
    $text=$utf8.GetString($bytes,$offset,$bytes.Length-$offset)
    $context=$text | ConvertFrom-Json
    $keys=@('schema_version','mode','subject_revision','producer_run_id','producer_run_attempt',
        'producer_linux_job_id','producer_windows_job_id','execution_run_id','execution_run_attempt',
        'execution_revision','source_exe_sha256','artifacts')
    if ($null -eq $context -or
        ((@($context.PSObject.Properties.Name) | Sort-Object) -join '|') -cne (($keys | Sort-Object) -join '|')) {
        throw 'Qualification context schema mismatch'
    }
    if ($context.schema_version -isnot [int] -or $context.schema_version -ne 1 -or
        $context.mode -isnot [string] -or $context.mode -cne 'windows_continuation' -or
        $context.subject_revision -cne 'b8a8989d97452575c0f789f05d8ec92d5fe2b728d379b852f08a4a7401bc6888' -or
        $context.producer_run_id -cne '49601673456' -or $context.producer_run_attempt -cne '1' -or
        $context.producer_linux_job_id -cne '152746390477' -or $context.producer_windows_job_id -cne '152775547605' -or
        $context.source_exe_sha256 -cne 'd28a61d24a8f77394aab5941b76f0b205e24a72ea84e4cd11f196764c66caa87') {
        throw 'Qualification context does not identify the pinned source and producer'
    }
    foreach ($name in @('subject_revision','execution_revision','source_exe_sha256')) {
        if ($context.$name -isnot [string] -or $context.$name -cnotmatch '^[a-f0-9]{64}$') {
            throw "Qualification context SHA syntax: $name"
        }
    }
    foreach ($name in @('producer_run_id','producer_run_attempt','producer_linux_job_id','producer_windows_job_id',
        'execution_run_id','execution_run_attempt')) {
        if ($context.$name -isnot [string] -or $context.$name -cnotmatch '^[1-9][0-9]*$') {
            throw "Qualification context identifier syntax: $name"
        }
    }
    if ($env:GITHUB_REPOSITORY -cne 'matedwq/Classic-Photo-Viewer-UI' -or
        $context.execution_run_id -cne $env:GITHUB_RUN_ID -or
        $context.execution_run_attempt -cne $env:GITHUB_RUN_ATTEMPT -or
        $context.execution_revision -cne $env:GITHUB_SHA -or
        $context.execution_run_id -ceq $context.producer_run_id) {
        throw 'Qualification context must retain the actual distinct execution run/head/attempt'
    }
    $pinned=@{
        'AVIF-performance-fixtures-0.0.5-RC'=@('16911607753','46d8e51ac21933f5c3b377931d130c4c6a0079bc61befe990f4752427c79fb73')
        'Checksum-fixtures-0.0.5-RC'=@('16910424668','c13b5e3f19176c1b36da0fe7c2accc77e2327014270e6ce1e0a421400a011334')
        'HEIF-windows-fixtures-0.0.5-RC'=@('16912191417','52b81021c631dae7dd8b42b7594b9e7d204282c0a9830c874c2e543830346d0a')
        'AVIF-real-fixtures-P3.3a2.2'=@('16911381536','501414c093f78b7461db7284d43d9c17dff8fe3430dab9a0b56377c121332ea2')
        'HEIF-performance-fixtures-0.0.5-RC'=@('16914410320','7ae84eb421e56b6bfad25affd53c758519eab6011b0b0a2ce7966b13c14044bc')
        'Properties-corpus-Linux-0.0.5-RC'=@('16914015750','962ebb5f7db2e0b879d455ec74caf735e01c96458070e354ba67a6d867f1fbd3')
    }
    $seen=New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::Ordinal)
    if (@($context.artifacts).Count -ne 6) { throw 'Qualification context requires exactly six pinned fixture artifacts' }
    foreach ($artifact in $context.artifacts) {
        if ((@($artifact.PSObject.Properties.Name | Sort-Object) -join '|') -cne 'id|name|sha256' -or
            $artifact.name -isnot [string] -or -not ($pinned.Keys -ccontains $artifact.name) -or
            -not $seen.Add($artifact.name) -or
            ($artifact.id -isnot [string] -and $artifact.id -isnot [int] -and $artifact.id -isnot [long]) -or
            [string]$artifact.id -cne $pinned[$artifact.name][0] -or
            $artifact.sha256 -isnot [string] -or $artifact.sha256 -cne $pinned[$artifact.name][1]) {
            throw 'Qualification context artifact inventory/identity mismatch'
        }
    }
    if ($RequiredArtifact -and -not $seen.Contains($RequiredArtifact)) { throw 'Required fixture artifact absent from context' }
    # All admitted strings are whitespace-free ASCII identifiers. Comparing the
    # compressed representation also rejects duplicate JSON keys and escapes
    # that would otherwise be normalized silently by ConvertFrom-Json.
    $canonical=ConvertTo-Json -InputObject $context -Depth 6 -Compress
    if (($text -replace '\s','') -cne $canonical) { throw 'Qualification context must use an unambiguous JSON representation' }
    if ((Get-FileHash -LiteralPath $item.FullName -Algorithm SHA256).Hash.ToLowerInvariant() -cne $ExpectedSha256) {
        throw 'Qualification context changed while reading'
    }
    return [pscustomobject]@{continuation=$true;subject_revision=$context.subject_revision;
        producer_run_id=$context.producer_run_id;producer_run_attempt=$context.producer_run_attempt;
        producer_linux_job_id=$context.producer_linux_job_id;producer_windows_job_id=$context.producer_windows_job_id;
        execution_run_id=$context.execution_run_id;execution_run_attempt=$context.execution_run_attempt;
        execution_revision=$context.execution_revision;source_exe_sha256=$context.source_exe_sha256;
        context_sha256=$ExpectedSha256;artifacts=$context.artifacts}
}

function Add-CpvQualificationContextFields {
    param([System.Collections.IDictionary]$Report,$Context)
    if (-not $Context.continuation) { return }
    $Report['qualification_mode']='windows_continuation'
    foreach ($name in @('subject_revision','producer_run_id','producer_run_attempt','producer_linux_job_id',
        'producer_windows_job_id','execution_run_id','execution_run_attempt','execution_revision','source_exe_sha256')) {
        $Report[$name]=$Context.$name
    }
    $Report['qualification_context_sha256']=$Context.context_sha256
    $Report['run_id']=$Context.execution_run_id
    $Report['run_attempt']=$Context.execution_run_attempt
}
