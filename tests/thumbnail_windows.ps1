param(
    [Parameter(Mandatory=$true)][string]$Dll,
    [Parameter(Mandatory=$true)][string]$Probe,
    [Parameter(Mandatory=$true)][string]$ComTests,
    [Parameter(Mandatory=$true)][string]$Fixtures,
    [Parameter(Mandatory=$true)][ValidateSet('base','heif','avif')][string]$Family,
    [Parameter(Mandatory=$true)][string]$ReportPath,
    [switch]$AllowLocalFixtures
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
if ($PSVersionTable.PSEdition -ne 'Desktop' -or $PSVersionTable.PSVersion.Major -ne 5) { throw 'Windows PowerShell 5.1 is required' }
function Require([bool]$Value,[string]$Message) { if (-not $Value) { throw $Message } }
function Hash([string]$Path) { return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant() }
function Digest([byte[]]$Bytes) {
    $algorithm = [Security.Cryptography.SHA256]::Create()
    try { return ([BitConverter]::ToString($algorithm.ComputeHash($Bytes))).Replace('-','').ToLowerInvariant() }
    finally { $algorithm.Dispose() }
}
function Integer($Value,[long]$Low,[long]$High,[string]$Label) {
    Require ($Value -isnot [string] -and $Value -isnot [bool] -and $null -ne $Value) "$Label type"
    $number = [double]$Value
    Require (-not [double]::IsNaN($number) -and -not [double]::IsInfinity($number) -and $number -ge $Low -and $number -le $High -and [Math]::Floor($number) -eq $number) "$Label range"
    return [long]$number
}
function SafeFile([string]$Name) {
    Require ($Name -cmatch '^[A-Za-z0-9][A-Za-z0-9_.-]*[A-Za-z0-9]$' -and -not $Name.Contains('..')) 'Unsafe fixture basename'
    $path = Join-Path $Fixtures $Name
    Require (Test-Path -LiteralPath $path -PathType Leaf) "Missing fixture $Name"
    Require (((Get-Item -LiteralPath $path).Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0) 'Fixture reparse point'
    return $path
}
function Run-Native([string]$Executable,[string[]]$Values,[string]$Label) {
    $start = New-Object Diagnostics.ProcessStartInfo
    $start.FileName = $Executable
    $quoted = foreach ($value in $Values) {
        Require (-not $value.Contains('"') -and -not $value.Contains([char]0)) 'Unsupported native argument'
        '"' + $value + '"'
    }
    $start.Arguments = $quoted -join ' '
    $start.UseShellExecute = $false; $start.CreateNoWindow = $true
    $start.RedirectStandardOutput = $true; $start.RedirectStandardError = $true
    $process = New-Object Diagnostics.Process
    $process.StartInfo = $start
    try {
        Require ($process.Start()) "Start $Label"
        $retainedHandle = $process.Handle
        $stdout = $process.StandardOutput.ReadToEndAsync(); $stderr = $process.StandardError.ReadToEndAsync()
        if (-not $process.WaitForExit(60000)) { try { $process.Kill() } catch {}; throw "$Label exceeded process guard 60 seconds" }
        $process.WaitForExit()
        $exitCode = $process.ExitCode
        $text = $stdout.GetAwaiter().GetResult(); $errors = $stderr.GetAwaiter().GetResult()
        [IO.File]::WriteAllText((Join-Path $outputDirectory ($Label + '.log')), $text + $errors, (New-Object Text.UTF8Encoding($false)))
        return [pscustomobject]@{ exit=$exitCode; stdout=$text; stderr=$errors }
    } finally {
        try { if (-not $process.HasExited) { $process.Kill(); $process.WaitForExit() } } catch {}
        $process.Dispose()
    }
}
function Snapshot([string]$Path) {
    $item = Get-Item -LiteralPath $Path
    return [pscustomobject]@{ sha256=(Hash $Path); bytes=$item.Length; modified=$item.LastWriteTimeUtc.Ticks; attributes=[int]$item.Attributes; sddl=(Get-Acl -LiteralPath $Path).Sddl }
}
function Unchanged($Before,[string]$Path) {
    $after = Snapshot $Path
    Require (($Before | ConvertTo-Json -Compress) -ceq ($after | ConvertTo-Json -Compress)) 'Source content/metadata/ACL changed'
}
function Replay($Row,[string]$InputPath,[string]$OutputPath,[string]$Label) {
    $before = Snapshot $InputPath
    $run = Run-Native $Probe @($Dll,$InputPath,[string]$Row.edge,$OutputPath) $Label
    Require ($run.exit -eq 0 -and [string]::IsNullOrWhiteSpace($run.stderr)) "COM extraction failed: $Label $($run.stderr)"
    $metadata = $run.stdout | ConvertFrom-Json
    Require ($metadata.status -ceq 'PASS' -and $metadata.mode -ceq 'direct-com') 'COM probe status'
    Require ((Integer $metadata.width 1 1024 'bitmap width') -eq $Row.width -and (Integer $metadata.height 1 1024 'bitmap height') -eq $Row.height) 'HBITMAP geometry mismatch'
    Require ((Integer $metadata.bytes 4 (4*1024*1024) 'bitmap bytes') -eq 4*$Row.width*$Row.height) 'HBITMAP byte count'
    $expectedAlpha = if ($Row.alpha) { 2 } else { 1 }
    Require ((Integer $metadata.alpha 1 2 'alpha type') -eq $expectedAlpha) 'HBITMAP alpha declaration'
    Require ((Hash $OutputPath) -ceq $Row.reference_sha256) 'Independent premultiplied HBITMAP hash mismatch'
    Unchanged $before $InputPath
    return $metadata
}

$Dll = (Resolve-Path -LiteralPath $Dll).Path; $Probe = (Resolve-Path -LiteralPath $Probe).Path
$ComTests = (Resolve-Path -LiteralPath $ComTests).Path; $Fixtures = (Resolve-Path -LiteralPath $Fixtures).Path
$ReportPath = [IO.Path]::GetFullPath($ReportPath)
$outputDirectory = [IO.Path]::GetDirectoryName($ReportPath)
[IO.Directory]::CreateDirectory($outputDirectory) | Out-Null
$manifestPath = SafeFile 'manifest.json'; $manifestHash = Hash $manifestPath
$manifest = [IO.File]::ReadAllText($manifestPath) | ConvertFrom-Json
Require ($manifest.schema -eq 1 -and $manifest.status -ceq 'PASS' -and $manifest.family -ceq $Family) 'Linux thumbnail manifest schema/status/family'
Require ($manifest.registration_enabled -is [bool] -and -not $manifest.registration_enabled) 'Fixture manifest cannot authorize registration'
if ($AllowLocalFixtures) {
    Require ($env:GITHUB_ACTIONS -cne 'true' -and $manifest.run_id -ceq 'local') 'Local fixture mode forbidden in CI'
} else {
    Require (-not [string]::IsNullOrWhiteSpace($env:GITHUB_SHA) -and $manifest.revision -ceq $env:GITHUB_SHA) 'Fixture/source revision binding'
    Require ($manifest.run_id -ceq $env:GITHUB_RUN_ID -and [int]$manifest.run_attempt -le [int]$env:GITHUB_RUN_ATTEMPT -and [int]$manifest.run_attempt -ge 1) 'Same-run fixture identity'
}
$positiveIds = @(); $negativeIds = @()
if ($Family -ceq 'base') {
    $positiveIds = @('bmp-8','bmp-19','bmp-1024','png-1','png-8','png-19','png-exif-1','png-exif-2','png-exif-3','png-exif-4','png-exif-5','png-exif-6','png-exif-7','png-exif-8','apng-default','gif-first','gif-animation-first','webp-lossless','webp-animation-first','tiff-orientation-1','tiff-orientation-6','bigtiff-btf','bigtiff-tf8','bigtiff-bigtiff','jpeg-48mp-reduced','jpeg-48mp-exif','tiff-48mp-reduced-ifd','tiff-alpha-preview-match','tiff-alpha-preview-associated','tiff-alpha-preview-opaque-fallback','tiff-alpha-preview-invalid-fallback','tiff-alpha-preview-large')
    $negativeIds = @('unknown-signature','png-truncated','png-bad-crc','jpeg-truncated','bmp-dimension-budget','gif-truncated','tiff-reject-alpha-preview-opaque-budget','tiff-reject-alpha-preview-invalid-budget','tiff-reject-primary-alpha-declaration')
} elseif ($Family -ceq 'heif') {
    $positiveIds = @('heif-primary-fallback','heif-24mp-thumbnail','heif-48mp-thumbnail','heif-smallest-thumbnail','heif-rotated','heif-rotated-mirrored')
    $negativeIds = @('heif-reject-reversed','heif-reject-duplicate','heif-reject-unknown-reference','heif-reject-wrong-ispe','heif-reject-icc','heif-reject-too-small','heif-reject-aspect','heif-reject-primary-budget')
} else {
    $positiveIds = @('avif-primary-fallback','avif-24mp-thumbnail','avif-48mp-thumbnail','avif-smallest-thumbnail','avif-next-size-thumbnail','avif-rotated-thumbnail','avif-rotated-mirrored-thumbnail','avif-cropped-thumbnail','avif-alpha-thumbnail','avif-alpha-rotated-thumbnail','avif-10bit-thumbnail','avif-12bit-thumbnail','avif-duplicate-preview-fallback','avif-broken-preview-fallback','avif-essential-preview-fallback','avif-alpha-preview-fallback','avif-nonessential-preview')
    $negativeIds = @('avif-reject-primary-budget','avif-reject-too-small','avif-reject-aspect','avif-reject-reversed','avif-reject-duplicate','avif-reject-preview-cycle','avif-reject-unknown-reference','avif-reject-hidden-primary','avif-reject-wrong-ispe','avif-reject-icc','avif-reject-transform-order','avif-reject-alpha-geometry','avif-reject-missing-primary','avif-reject-sequence-brand')
}
Require ($manifest.rows -is [array] -and $manifest.negative_rows -is [array] -and $manifest.rows.Count -eq $positiveIds.Count -and $manifest.negative_rows.Count -eq $negativeIds.Count) 'Exact fixture cardinality'
Require ($manifest.positive -eq $positiveIds.Count -and $manifest.negative -eq $negativeIds.Count) 'Manifest count fields'
Require ((@($manifest.rows | ForEach-Object { $_.id }) -join '|') -ceq ($positiveIds -join '|')) 'Positive fixture order/identity'
Require ((@($manifest.negative_rows | ForEach-Object { $_.id }) -join '|') -ceq ($negativeIds -join '|')) 'Negative fixture order/identity'
$dllHash = Hash $Dll; $probeHash = Hash $Probe; $testsHash = Hash $ComTests
$abiRun = Run-Native $ComTests @($Dll) 'com-abi'
Require ($abiRun.exit -eq 0 -and [string]::IsNullOrWhiteSpace($abiRun.stderr)) 'COM ABI test process'
$abi = $abiRun.stdout | ConvertFrom-Json
Require ($abi.status -ceq 'PASS' -and $abi.checks -eq 62 -and $abi.concurrent_requests -eq 6 -and $abi.peak_active -eq 2 -and $abi.source_writes -eq 0 -and $abi.live_streams -eq 0) 'COM ABI/lifetime/queue inventory'
$rows = @(); $negativeRows = @()
$seen = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
foreach ($row in $manifest.rows) {
    Require ($seen.Add([string]$row.file)) 'Duplicate source filename'
    $file = SafeFile $row.file; $reference = SafeFile $row.reference_file
    Require ($row.sha256 -cmatch '^[0-9a-f]{64}$' -and (Hash $file) -ceq $row.sha256) 'Fixture input SHA256'
    Require ($row.reference_sha256 -cmatch '^[0-9a-f]{64}$' -and $row.native_sha256 -ceq $row.reference_sha256 -and (Hash $reference) -ceq $row.reference_sha256) 'Independent Linux/native reference binding'
    Require ($row.alpha -is [bool]) 'Fixture alpha type'
    [void](Integer $row.edge 1 1024 'edge'); [void](Integer $row.width 1 1024 'width'); [void](Integer $row.height 1 1024 'height')
    Require ((Get-Item -LiteralPath $reference).Length -eq 4*$row.width*$row.height) 'Reference byte count'
    $output = Join-Path $outputDirectory ($row.id + '.bgra')
    Remove-Item -LiteralPath $output -ErrorAction SilentlyContinue
    $metadata = Replay $row $file $output $row.id
    $rows += [pscustomobject]@{ id=$row.id; source_sha256=$row.sha256; reference_sha256=$row.reference_sha256; native_sha256=(Hash $output); result=$metadata }
}
foreach ($row in $manifest.negative_rows) {
    Require ($seen.Add([string]$row.file)) 'Duplicate negative filename'
    $file = SafeFile $row.file; Require ((Hash $file) -ceq $row.sha256 -and $row.expected_exit -eq 1) 'Negative fixture binding'
    [void](Integer $row.edge 1 1024 'negative edge')
    $output = Join-Path $outputDirectory ($row.id + '.bgra')
    Remove-Item -LiteralPath $output -ErrorAction SilentlyContinue
    $before = Snapshot $file
    $run = Run-Native $Probe @($Dll,$file,[string]$row.edge,$output) $row.id
    Require ($run.exit -eq 1 -and [string]::IsNullOrWhiteSpace($run.stdout) -and -not [string]::IsNullOrWhiteSpace($run.stderr) -and -not (Test-Path -LiteralPath $output)) 'Rejected input produced output or unexpected exit'
    Unchanged $before $file
    $negativeRows += [pscustomobject]@{ id=$row.id; sha256=$row.sha256; exit=$run.exit }
}
$protectionRows = @(); $sentinel = [Text.Encoding]::UTF8.GetBytes('CPV-thumbnail-ADS-read-only-proof')
foreach ($mode in @('readonly','deny-write-acl')) {
    $row = $manifest.rows[0]; $original = SafeFile $row.file
    $copy = Join-Path $outputDirectory ('protected-' + $mode + [IO.Path]::GetExtension($original))
    Copy-Item -LiteralPath $original -Destination $copy -Force
    $savedAcl = Get-Acl -LiteralPath $copy
    try {
        [IO.File]::SetAttributes($copy,[IO.FileAttributes]::Normal)
        # The Windows PowerShell 5.1 FileSystem provider accepts named NTFS streams.
        Set-Content -LiteralPath $copy -Stream cpv_thumbnail_probe -Encoding Byte -Value $sentinel -ErrorAction Stop
        $written = [byte[]](Get-Content -LiteralPath $copy -Stream cpv_thumbnail_probe -Encoding Byte -ReadCount 0 -ErrorAction Stop)
        Require ([Convert]::ToBase64String($written) -ceq [Convert]::ToBase64String($sentinel)) 'ADS sentinel write/read mismatch'
        if ($mode -ceq 'readonly') { [IO.File]::SetAttributes($copy,[IO.FileAttributes]::ReadOnly) }
        else {
            $sid = [Security.Principal.WindowsIdentity]::GetCurrent().User
            $rights = [Security.AccessControl.FileSystemRights]'WriteData,AppendData,WriteAttributes,WriteExtendedAttributes,Delete'
            $rule = New-Object Security.AccessControl.FileSystemAccessRule($sid,$rights,[Security.AccessControl.AccessControlType]::Deny)
            $acl = Get-Acl -LiteralPath $copy; $acl.AddAccessRule($rule); Set-Acl -LiteralPath $copy -AclObject $acl
        }
        $blocked = $false
        try { $write = [IO.File]::Open($copy,[IO.FileMode]::Open,[IO.FileAccess]::Write,[IO.FileShare]::ReadWrite); $write.Dispose() }
        catch [UnauthorizedAccessException] { $blocked = $true }
        Require $blocked 'Protection case did not actually deny source writes'
        $adsBefore = Digest $written
        $output = Join-Path $outputDirectory ('protected-' + $mode + '.bgra')
        $metadata = Replay $row $copy $output ('protected-' + $mode)
        Require ((Digest ([byte[]](Get-Content -LiteralPath $copy -Stream cpv_thumbnail_probe -Encoding Byte -ReadCount 0 -ErrorAction Stop))) -ceq $adsBefore) 'Source ADS changed'
        $protectionRows += [pscustomobject]@{ mode=$mode; write_denied=$blocked; source_sha256=(Hash $copy); ads_sha256=$adsBefore; result=$metadata }
    } finally {
        Set-Acl -LiteralPath $copy -AclObject $savedAcl
        [IO.File]::SetAttributes($copy,[IO.FileAttributes]::Normal)
        Remove-Item -LiteralPath $copy -Force
    }
}
Require ((Hash $manifestPath) -ceq $manifestHash -and (Hash $Dll) -ceq $dllHash -and (Hash $Probe) -ceq $probeHash -and (Hash $ComTests) -ceq $testsHash) 'Qualification inputs changed'
$status = if ($AllowLocalFixtures) { 'LOCAL_PASS' } else { 'PASS' }
$report = [ordered]@{ schema=1; status=$status; family=$Family; revision=$manifest.revision; run_id=$env:GITHUB_RUN_ID; run_attempt=$env:GITHUB_RUN_ATTEMPT; producer_run_id=$manifest.run_id; producer_run_attempt=$manifest.run_attempt; manifest_sha256=$manifestHash; dll_sha256=$dllHash; probe_sha256=$probeHash; com_tests_sha256=$testsHash; positive=$rows.Count; negative=$negativeRows.Count; protection_cases=$protectionRows.Count; abi=$abi; rows=$rows; negative_rows=$negativeRows; protection_rows=$protectionRows }
[IO.File]::WriteAllText($ReportPath,($report | ConvertTo-Json -Depth 12), (New-Object Text.UTF8Encoding($false)))
Write-Output "Native thumbnail $Family Windows: $($rows.Count) positive / $($negativeRows.Count) negative / $($protectionRows.Count) read-only/ACL+ADS cases $status"
