param(
    [Parameter(Mandatory=$true)][string]$InstalledDll,
    [Parameter(Mandatory=$true)][string]$ExpectedDllSha256,
    [Parameter(Mandatory=$true)][string]$ShellProbe,
    [Parameter(Mandatory=$true)][string]$DirectProbe,
    [Parameter(Mandatory=$true)][string]$Fixtures,
    [Parameter(Mandatory=$true)][string]$CaseId,
    [Parameter(Mandatory=$true)][string]$ReportPath,
    [string]$TemporaryTestExtension = '',
    [ValidateRange(4,8)][int]$ConcurrentRequests=4
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
if ($PSVersionTable.PSEdition -ne 'Desktop' -or $PSVersionTable.PSVersion.Major -ne 5) { throw 'Windows PowerShell 5.1 is required' }
function Require([bool]$Value,[string]$Message) { if (-not $Value) { throw $Message } }
function Hash([string]$Path) { return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant() }
function Run-Native([string]$Executable,[string[]]$Values,[string]$Log) {
    $start = New-Object Diagnostics.ProcessStartInfo
    $start.FileName = $Executable
    $quoted = foreach ($value in $Values) { Require (-not $value.Contains('"')) 'Invalid native argument'; '"' + $value + '"' }
    $start.Arguments = $quoted -join ' '; $start.UseShellExecute = $false; $start.CreateNoWindow = $true
    $start.RedirectStandardOutput = $true; $start.RedirectStandardError = $true
    $process = New-Object Diagnostics.Process; $process.StartInfo = $start
    try {
        Require ($process.Start()) 'Start Shell qualification probe'
        $retainedHandle = $process.Handle
        $stdout = $process.StandardOutput.ReadToEndAsync(); $stderr = $process.StandardError.ReadToEndAsync()
        if (-not $process.WaitForExit(60000)) { try { $process.Kill() } catch {}; throw 'Shell probe exceeded 60-second process guard' }
        $process.WaitForExit(); $code = $process.ExitCode
        $text = $stdout.GetAwaiter().GetResult(); $errors = $stderr.GetAwaiter().GetResult()
        [IO.File]::WriteAllText($Log,$text+$errors,(New-Object Text.UTF8Encoding($false)))
        Require ($code -eq 0 -and [string]::IsNullOrWhiteSpace($errors)) "Shell/native probe failed: $errors"
        return ($text | ConvertFrom-Json)
    } finally {
        try { if (-not $process.HasExited) { $process.Kill(); $process.WaitForExit() } } catch {}
        $process.Dispose()
    }
}
$InstalledDll = (Resolve-Path -LiteralPath $InstalledDll).Path
$ShellProbe = (Resolve-Path -LiteralPath $ShellProbe).Path; $DirectProbe = (Resolve-Path -LiteralPath $DirectProbe).Path
$Fixtures = (Resolve-Path -LiteralPath $Fixtures).Path
$ReportPath = [IO.Path]::GetFullPath($ReportPath); $output = [IO.Path]::GetDirectoryName($ReportPath)
[IO.Directory]::CreateDirectory($output) | Out-Null
Require ($ExpectedDllSha256 -cmatch '^[0-9a-f]{64}$' -and (Hash $InstalledDll) -ceq $ExpectedDllSha256) 'Installed qualified DLL identity'
$clsid = '{FD222548-4EDF-4680-8A28-354F72EFD8AD}'
$slot = '{E357FCCD-A995-4576-B01F-234630154E96}'
$classPath = 'Registry::HKEY_LOCAL_MACHINE\Software\Classes\CLSID\' + $clsid
$class = Get-Item -LiteralPath $classPath
$server = Get-Item -LiteralPath ($classPath + '\InprocServer32')
Require ([string]$server.GetValue('') -ieq $InstalledDll -and [string]$server.GetValue('ThreadingModel') -ceq 'Apartment') 'Machine COM registration identity/threading'
Require ($null -eq $class.GetValue('DisableProcessIsolation') -and $null -eq $server.GetValue('DisableProcessIsolation')) 'Isolation override is forbidden'
$manifestPath = Join-Path $Fixtures 'manifest.json'; $manifestHash = Hash $manifestPath
$manifest = [IO.File]::ReadAllText($manifestPath) | ConvertFrom-Json
Require ($manifest.schema -eq 1 -and $manifest.status -ceq 'PASS' -and $manifest.revision -ceq $env:GITHUB_SHA -and $manifest.run_id -ceq $env:GITHUB_RUN_ID -and [int]$manifest.run_attempt -le [int]$env:GITHUB_RUN_ATTEMPT) 'Same-run independent fixture binding'
$matches = @($manifest.rows | Where-Object { $_.id -ceq $CaseId })
Require ($matches.Count -eq 1) 'Exact Shell fixture ID'
$row = $matches[0]
Require ($row.file -cmatch '^[A-Za-z0-9][A-Za-z0-9_.-]*[A-Za-z0-9]$' -and -not $row.file.Contains('..')) 'Fixture basename'
Require ($row.edge -eq 256) 'Shell smoke uses the standard 256-pixel cache bucket'
$source = Join-Path $Fixtures $row.file; $extension = [IO.Path]::GetExtension($source)
$registrationScope = 'installed-qualified-format'
if (-not [string]::IsNullOrEmpty($TemporaryTestExtension)) {
    $expectedExtension = '.cpv' + ([long]$env:GITHUB_RUN_ID).ToString('x') + 'a' + $env:GITHUB_RUN_ATTEMPT
    Require ($TemporaryTestExtension -ceq $expectedExtension) 'Temporary mapping must be unique to this actual run/attempt'
    $extension = $TemporaryTestExtension; $registrationScope = 'guarded-temporary-test-extension'
}
Require ((Hash $source) -ceq $row.sha256 -and $row.native_sha256 -ceq $row.reference_sha256) 'Independent source/native reference identity'
$association = Get-Item -LiteralPath ('Registry::HKEY_LOCAL_MACHINE\Software\Classes\' + $extension + '\shellex\' + $slot)
Require ([string]$association.GetValue('') -ceq $clsid) 'Installer must own this qualified extension; no foreign-handler takeover is performed by this test'
$files = @(); $originalAcls = @(); $snapshots = @(); $sentinel = [Text.Encoding]::UTF8.GetBytes('CPV-shell-thumbnail-ADS-proof')
try {
    for ($index=0; $index -lt $ConcurrentRequests; ++$index) {
        $path = Join-Path $output ('shell-source-' + $index + $extension)
        Copy-Item -LiteralPath $source -Destination $path -Force
        $files += $path; $originalAcls += (Get-Acl -LiteralPath $path)
        [IO.File]::SetAttributes($path,[IO.FileAttributes]::Normal)
        # The Windows PowerShell 5.1 FileSystem provider accepts named NTFS streams.
        Set-Content -LiteralPath $path -Stream cpv_thumbnail_probe -Encoding Byte -Value $sentinel -ErrorAction Stop
        $written = [byte[]](Get-Content -LiteralPath $path -Stream cpv_thumbnail_probe -Encoding Byte -ReadCount 0 -ErrorAction Stop)
        Require ([Convert]::ToBase64String($written) -ceq [Convert]::ToBase64String($sentinel)) 'ADS sentinel write/read mismatch'
        if ($index % 2 -eq 0) { [IO.File]::SetAttributes($path,[IO.FileAttributes]::ReadOnly) }
        else {
            $sid = [Security.Principal.WindowsIdentity]::GetCurrent().User
            $rights = [Security.AccessControl.FileSystemRights]'WriteData,AppendData,WriteAttributes,WriteExtendedAttributes,Delete'
            $rule = New-Object Security.AccessControl.FileSystemAccessRule($sid,$rights,[Security.AccessControl.AccessControlType]::Deny)
            $acl = Get-Acl -LiteralPath $path; $acl.AddAccessRule($rule); Set-Acl -LiteralPath $path -AclObject $acl
        }
        $blocked = $false
        try { $stream = [IO.File]::Open($path,[IO.FileMode]::Open,[IO.FileAccess]::Write,[IO.FileShare]::ReadWrite); $stream.Dispose() }
        catch [UnauthorizedAccessException] { $blocked = $true }
        Require $blocked 'Protected Shell source remains writable'
        $item = Get-Item -LiteralPath $path
        $snapshots += [pscustomobject]@{ sha256=(Hash $path); modified=$item.LastWriteTimeUtc.Ticks; attributes=[int]$item.Attributes; sddl=(Get-Acl -LiteralPath $path).Sddl }
    }
    $directPath = Join-Path $output 'direct-reference.bgra'
    $direct = Run-Native $DirectProbe @($InstalledDll,$files[0],'256',$directPath) (Join-Path $output 'direct.log')
    Require ($direct.status -ceq 'PASS' -and (Hash $directPath) -ceq $row.reference_sha256) 'Installed provider independent HBITMAP reference'
    $bitmapDirectory = Join-Path $output 'cache-bitmaps'
    $result = Run-Native $ShellProbe (@($InstalledDll,'256',$bitmapDirectory)+$files) (Join-Path $output 'shell.log')
    Require ($result.status -ceq 'PASS' -and $result.mode -ceq 'system-thumbnail-cache' -and $result.isolated_host_pid -gt 0 -and $result.concurrent_requests -eq $ConcurrentRequests) 'Actual system cache/isolated-host evidence'
    Require ($result.rows -is [array] -and $result.rows.Count -eq $ConcurrentRequests -and $result.observed_surrogate_peak_working_set_bytes -gt 0) 'Concurrent Shell result/memory inventory'
    $rows = @()
    for ($index=0; $index -lt $ConcurrentRequests; ++$index) {
        $actual = $result.rows[$index]
        Require ($actual.index -eq $index -and $actual.width -eq $row.width -and $actual.height -eq $row.height -and ($actual.cache_flags -band 2) -ne 0) 'Cache geometry/order/cache-only evidence'
        $coldHash = Hash (Join-Path $bitmapDirectory ($index.ToString()+'.bgra'))
        $cachedHash = Hash (Join-Path $bitmapDirectory ($index.ToString()+'-cached.bgra'))
        Require ($actual.cached_pixels_identical -is [bool] -and $actual.cached_pixels_identical -eq ($coldHash -ceq $cachedHash)) 'Cache equality reporting'
        $item = Get-Item -LiteralPath $files[$index]; $before = $snapshots[$index]
        Require ((Hash $files[$index]) -ceq $before.sha256 -and $item.LastWriteTimeUtc.Ticks -eq $before.modified -and [int]$item.Attributes -eq $before.attributes -and (Get-Acl -LiteralPath $files[$index]).Sddl -ceq $before.sddl) 'Shell modified source content/metadata/ACL'
        Require ([Convert]::ToBase64String([byte[]](Get-Content -LiteralPath $files[$index] -Stream cpv_thumbnail_probe -Encoding Byte -ReadCount 0 -ErrorAction Stop)) -ceq [Convert]::ToBase64String($sentinel)) 'Shell modified source ADS'
        $rows += [pscustomobject]@{ index=$index; source_sha256=$before.sha256; source_write_denied=$true; ads_unchanged=$true; cold_sha256=$coldHash; cached_sha256=$cachedHash; cold_matches_native=($coldHash -ceq $row.reference_sha256); cached_matches_native=($cachedHash -ceq $row.reference_sha256); measurement=$actual }
    }
    Require ((Hash $InstalledDll) -ceq $ExpectedDllSha256 -and (Hash $source) -ceq $row.sha256 -and (Hash $manifestPath) -ceq $manifestHash) 'Shell qualification inputs changed'
    $report = [ordered]@{ schema=1; status='PASS'; revision=$env:GITHUB_SHA; run_id=$env:GITHUB_RUN_ID; run_attempt=$env:GITHUB_RUN_ATTEMPT; manifest_sha256=$manifestHash; case_id=$CaseId; dll_sha256=$ExpectedDllSha256; clsid=$clsid; extension=$extension; registration_scope=$registrationScope; isolated_host_pid=$result.isolated_host_pid; concurrent_requests=$ConcurrentRequests; windows_cache_used=$true; provider_pixel_reference_sha256=$row.reference_sha256; observed_surrogate_peak_working_set_bytes=$result.observed_surrogate_peak_working_set_bytes; observed_surrogate_peak_commit_bytes=$result.observed_surrogate_peak_commit_bytes; client_peak_working_set_bytes=$result.client_peak_working_set_bytes; rows=$rows; cache_pixel_policy='Windows owns cache encoding; direct native HBITMAP is independently exact, cache equality is measured' }
    [IO.File]::WriteAllText($ReportPath,($report | ConvertTo-Json -Depth 10),(New-Object Text.UTF8Encoding($false)))
    Write-Output "Native thumbnail isolated Shell/cache qualification: $ConcurrentRequests concurrent protected inputs PASS; dllhost PID $($result.isolated_host_pid)"
} finally {
    for ($index=0; $index -lt $files.Count; ++$index) {
        Set-Acl -LiteralPath $files[$index] -AclObject $originalAcls[$index]
        [IO.File]::SetAttributes($files[$index],[IO.FileAttributes]::Normal)
        Remove-Item -LiteralPath $files[$index] -Force
    }
}
