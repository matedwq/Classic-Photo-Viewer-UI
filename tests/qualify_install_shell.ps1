param(
    [Parameter(Mandatory=$true)][string]$Dll,
    [Parameter(Mandatory=$true)][string]$ExpectedDllSha256,
    [Parameter(Mandatory=$true)][string]$ShellProbe,
    [Parameter(Mandatory=$true)][string]$DirectProbe,
    [Parameter(Mandatory=$true)][string]$Fixtures,
    [Parameter(Mandatory=$true)][string]$CaseId,
    [Parameter(Mandatory=$true)][string]$ReportPath
)
$ErrorActionPreference = 'Stop'
if ($env:RUNNER_ENVIRONMENT -ne 'github-hosted' -or !([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    throw 'Guarded machine registration test requires a disposable elevated GitHub-hosted Windows VM'
}
Set-StrictMode -Version Latest
function Require([bool]$Value,[string]$Message) { if (-not $Value) { throw $Message } }
function Hash([string]$Path) { return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant() }
Require ($PSVersionTable.PSEdition -ceq 'Desktop' -and $PSVersionTable.PSVersion.Major -eq 5 -and [IntPtr]::Size -eq 8) 'Windows PowerShell 5.1 AMD64 is required'
Require ($env:GITHUB_ACTIONS -ceq 'true' -and $env:GITHUB_RUN_ID -cmatch '^[1-9][0-9]*$' -and $env:GITHUB_RUN_ATTEMPT -cmatch '^[1-9][0-9]*$' -and $env:GITHUB_SHA -cmatch '^[0-9a-f]{64}$') 'This guarded Shell scope requires an actual SHA256-Git CI execution'
Require ($ExpectedDllSha256 -cmatch '^[0-9a-f]{64}$') 'Expected DLL SHA256'
$Dll = (Resolve-Path -LiteralPath $Dll).Path
$ShellProbe = (Resolve-Path -LiteralPath $ShellProbe).Path
$DirectProbe = (Resolve-Path -LiteralPath $DirectProbe).Path
$Fixtures = (Resolve-Path -LiteralPath $Fixtures).Path
Require (((Get-Item -LiteralPath $Dll).Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0 -and (Hash $Dll) -ceq $ExpectedDllSha256) 'Qualified DLL input identity'
$file = Get-Item -LiteralPath $Dll
Require ($file.Length -ge 512 -and $file.Length -le 268435456) 'Bounded provider size'
$bytes = [IO.File]::ReadAllBytes($Dll)
Require ($bytes[0] -eq 0x4d -and $bytes[1] -eq 0x5a) 'Provider DOS header'
$pe = [BitConverter]::ToUInt32($bytes,0x3c)
Require ($pe -ge 64 -and $pe -le $bytes.Length - 264) 'Provider PE header bounds'
Require ([BitConverter]::ToUInt32($bytes,$pe) -eq 0x4550 -and [BitConverter]::ToUInt16($bytes,$pe+4) -eq 0x8664 -and [BitConverter]::ToUInt16($bytes,$pe+24) -eq 0x20b -and ([BitConverter]::ToUInt16($bytes,$pe+22) -band 0x2000) -ne 0) 'AMD64 PE32+ DLL identity'
$version = [Diagnostics.FileVersionInfo]::GetVersionInfo($Dll)
Require ($version.OriginalFilename -ceq 'ClassicPhotoThumbnail.dll' -and $version.ProductName -ceq 'Classic Photo Viewer UI' -and $version.CompanyName -ceq 'matedwq') 'Provider version-resource product identity'
$ReportPath = [IO.Path]::GetFullPath($ReportPath)
$output = [IO.Path]::GetDirectoryName($ReportPath)
[IO.Directory]::CreateDirectory($output) | Out-Null
for ($ancestor = Get-Item -LiteralPath $output; $null -ne $ancestor; $ancestor = $ancestor.Parent) { Require (($ancestor.Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0) 'Shell evidence directory must not traverse a reparse point' }
$scopeId = $env:GITHUB_RUN_ID + '-' + $env:GITHUB_RUN_ATTEMPT
$directory = Join-Path $output ('provider-' + $scopeId)
Require (-not (Test-Path -LiteralPath $directory)) 'Fresh provider evidence directory required'
[IO.Directory]::CreateDirectory($directory) | Out-Null
$installed = Join-Path $directory 'ClassicPhotoThumbnail.dll'
[IO.File]::WriteAllBytes($installed,$bytes)
Require ((Hash $installed) -ceq $ExpectedDllSha256) 'Exact provider copy for the isolated Shell host'
$bytes = $null
$extension = '.cpv' + ([long]$env:GITHUB_RUN_ID).ToString('x') + 'a' + $env:GITHUB_RUN_ATTEMPT
$clsid = '{FD222548-4EDF-4680-8A28-354F72EFD8AD}'
$slot = '{E357FCCD-A995-4576-B01F-234630154E96}'
$classKey = 'Software\Classes\CLSID\' + $clsid
$extensionKey = 'Software\Classes\' + $extension
$progId = 'CPV.ThumbnailTest.' + $scopeId
$progKey = 'Software\Classes\' + $progId
$owner = [Guid]::NewGuid().ToString('N')
$consumer = Join-Path $PSScriptRoot 'thumbnail_shell_windows.ps1'
Require (Test-Path -LiteralPath $consumer -PathType Leaf) 'Actual Shell/cache consumer is required'
$consumerHash = Hash $consumer
$cacheReport = Join-Path $output 'cache-report.json'
$keys = New-Object 'System.Collections.Generic.Dictionary[string,object]' ([StringComparer]::OrdinalIgnoreCase)
$created = New-Object 'System.Collections.Generic.List[string]'
if (-not ('CpvGuardedThumbnailRegistry' -as [type])) { Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class CpvGuardedThumbnailRegistry {
    [DllImport("advapi32.dll", CharSet=CharSet.Unicode)]
    public static extern int RegCreateKeyExW(IntPtr root, string subkey, uint reserved, string cls, uint options, uint access, IntPtr security, out IntPtr key, out uint disposition);
    [DllImport("shell32.dll")]
    public static extern void SHChangeNotify(uint change, uint flags, IntPtr item1, IntPtr item2);
}
'@
}
$base = [Microsoft.Win32.RegistryKey]::OpenBaseKey([Microsoft.Win32.RegistryHive]::LocalMachine,[Microsoft.Win32.RegistryView]::Registry64)
function New-OwnedKey([string]$Path) {
    $handle = [IntPtr]::Zero; [uint32]$disposition = 0
    $code = [CpvGuardedThumbnailRegistry]::RegCreateKeyExW([IntPtr](-2147483646),$Path,0,$null,0,0x2011f,[IntPtr]::Zero,[ref]$handle,[ref]$disposition)
    Require ($code -eq 0 -and $handle -ne [IntPtr]::Zero) "Cannot create guarded key: $Path ($code)"
    $safe = New-Object Microsoft.Win32.SafeHandles.SafeRegistryHandle($handle,$true)
    $key = [Microsoft.Win32.RegistryKey]::FromHandle($safe,[Microsoft.Win32.RegistryView]::Registry64)
    if ($disposition -ne 1) { $key.Dispose(); throw "Preexisting registration is preserved: $Path" }
    $keys.Add($Path,[pscustomobject]@{ key=$key; values=@{} })
    $created.Add($Path)
}
function Set-Owned([string]$Path,[string]$Name,[string]$Value) {
    Require ($keys.ContainsKey($Path)) 'Write requires a freshly created owned key'
    $entry = $keys[$Path]
    $entry.key.SetValue($Name,$Value,[Microsoft.Win32.RegistryValueKind]::String)
    $entry.values.Add($Name,$Value)
    $entry.key.Flush()
}
function Assert-Owned([string]$Path) {
    $entry = $keys[$Path]
    $current = $base.OpenSubKey($Path,$false)
    Require ($null -ne $current) "Owned registration disappeared: $Path"
    try {
        $names = @($current.GetValueNames())
        Require ($names.Count -eq $entry.values.Count) "Changed registration values preserved: $Path"
        foreach ($name in $names) {
            Require ($entry.values.ContainsKey($name) -and $current.GetValueKind($name) -eq [Microsoft.Win32.RegistryValueKind]::String -and [string]$current.GetValue($name,$null,[Microsoft.Win32.RegistryValueOptions]::DoNotExpandEnvironmentNames) -ceq $entry.values[$name]) "Changed registration data preserved: $Path"
        }
        $expectedChildren = @($created | Where-Object { $_.StartsWith($Path + '\',[StringComparison]::OrdinalIgnoreCase) -and -not $_.Substring($Path.Length+1).Contains('\') } | ForEach-Object { $_.Substring($Path.Length+1) } | Sort-Object)
        Require ((@($current.GetSubKeyNames() | Sort-Object) -join '|') -ceq ($expectedChildren -join '|')) "Changed registry subtree preserved: $Path"
    } finally { $current.Dispose() }
}
$failure = $null; $cleanup = $false; $cache = $null
try {
    # Check all three temporary roots before creating any keys.
    foreach ($path in @($classKey,$extensionKey,$progKey)) { $existing=$base.OpenSubKey($path,$false); if ($null -ne $existing) { $existing.Dispose(); throw "Preexisting Shell registration is preserved: $path" } }
    New-OwnedKey $classKey
    Set-Owned $classKey '' 'Classic Photo Viewer Thumbnail Provider qualification'
    Set-Owned $classKey 'CPVTestOwner' $owner
    New-OwnedKey ($classKey + '\InprocServer32')
    Set-Owned ($classKey + '\InprocServer32') '' $installed
    Set-Owned ($classKey + '\InprocServer32') 'ThreadingModel' 'Apartment'
    New-OwnedKey $extensionKey
    Set-Owned $extensionKey 'CPVTestOwner' $owner
    Set-Owned $extensionKey '' $progId
    New-OwnedKey $progKey
    Set-Owned $progKey '' 'CPV thumbnail qualification image'
    New-OwnedKey ($progKey + '\shellex')
    New-OwnedKey ($progKey + '\shellex\' + $slot)
    Set-Owned ($progKey + '\shellex\' + $slot) '' $clsid
    New-OwnedKey ($extensionKey + '\shellex')
    New-OwnedKey ($extensionKey + '\shellex\' + $slot)
    Set-Owned ($extensionKey + '\shellex\' + $slot) '' $clsid
    foreach ($path in $created) { Assert-Owned $path }
    [CpvGuardedThumbnailRegistry]::SHChangeNotify(0x08000000,0,[IntPtr]::Zero,[IntPtr]::Zero)
    # Check visibility through the merged Classes view as well as the
    # installer-owned machine keys. Keep the real cache gate mandatory.
    $classes = [Microsoft.Win32.RegistryKey]::OpenBaseKey([Microsoft.Win32.RegistryHive]::ClassesRoot,[Microsoft.Win32.RegistryView]::Registry64)
    try {
        foreach ($relative in @($extension,($extension+'\shellex\'+$slot),($progId+'\shellex\'+$slot),('CLSID\'+$clsid+'\InprocServer32'))) {
            $view = $classes.OpenSubKey($relative,$false)
            if ($null -eq $view) { Write-Output "Shell merged registration missing $relative";continue }
            try {
                $expected = if ($relative -ceq $extension) { $progId } elseif ($relative.StartsWith('CLSID\')) { $installed } else { $clsid }
                Write-Output ("Shell merged registration {0} matches={1}" -f $relative,([string]$view.GetValue('') -ieq $expected))
            } finally { $view.Dispose() }
        }
    } finally { $classes.Dispose() }
    & $consumer -InstalledDll $installed -ExpectedDllSha256 $ExpectedDllSha256 -ShellProbe $ShellProbe -DirectProbe $DirectProbe -Fixtures $Fixtures -CaseId $CaseId -ReportPath $cacheReport -TemporaryTestExtension $extension -ConcurrentRequests 4
    $cache = [IO.File]::ReadAllText($cacheReport) | ConvertFrom-Json
    Require ($cache.status -ceq 'PASS' -and $cache.registration_scope -ceq 'guarded-temporary-test-extension' -and $cache.concurrent_requests -eq 4 -and $cache.isolated_host_pid -gt 0 -and $cache.dll_sha256 -ceq $ExpectedDllSha256 -and $cache.extension -ceq $extension) 'Actual isolated-host/cache qualification must succeed'
    Require ((Hash $Dll) -ceq $ExpectedDllSha256 -and (Hash $installed) -ceq $ExpectedDllSha256 -and (Hash $consumer) -ceq $consumerHash) 'Shell qualification inputs changed'
} catch { $failure = $_ }
finally {
    try {
        # Check the complete tree before deleting any leaf. Unexpected values
        # or subkeys cause preservation, not a recursive takeover/removal.
        foreach ($path in $created) { Assert-Owned $path }
        foreach ($path in @($created | Sort-Object Length -Descending)) {
            $keys[$path].key.Dispose()
            $base.DeleteSubKey($path,$true)
        }
        foreach ($path in @($classKey,$extensionKey,$progKey)) {
            if ($created.Contains($path)) { $remaining=$base.OpenSubKey($path,$false); if ($null -ne $remaining) { $remaining.Dispose(); throw "Owned Shell registration remains: $path" } }
        }
        $cleanup = $true
        [CpvGuardedThumbnailRegistry]::SHChangeNotify(0x08000000,0,[IntPtr]::Zero,[IntPtr]::Zero)
    } catch { if ($null -eq $failure) { $failure = $_ } else { Write-Warning ('Guarded registration cleanup preserved changed state: ' + $_.Exception.Message) } }
    foreach ($entry in $keys.Values) { $entry.key.Dispose() }
    $base.Dispose()
}
if ($null -ne $failure) {
    $failed = [ordered]@{ schema=1; status='FAIL'; scope='guarded_temporary_shell_registration'; revision=$env:GITHUB_SHA; run_id=$env:GITHUB_RUN_ID; run_attempt=$env:GITHUB_RUN_ATTEMPT; dll_sha256=$ExpectedDllSha256; extension=$extension; clsid=$clsid; registration_restored=$cleanup; retained_provider_evidence=$installed; error=$failure.Exception.Message }
    [IO.File]::WriteAllText($ReportPath,($failed | ConvertTo-Json -Depth 8),(New-Object Text.UTF8Encoding($false)))
    throw $failure
}
Require $cleanup 'Guarded registration cleanup did not complete'
$report = [ordered]@{ schema=1; status='PASS'; scope='guarded_temporary_shell_registration'; revision=$env:GITHUB_SHA; run_id=$env:GITHUB_RUN_ID; run_attempt=$env:GITHUB_RUN_ATTEMPT; dll_sha256=$ExpectedDllSha256; dll_bytes=$file.Length; extension=$extension; clsid=$clsid; class_was_absent=$true; extension_was_absent=$true; registration_restored=$true; protected_inputs=4; isolated_host_pid=$cache.isolated_host_pid; cache_report_sha256=(Hash $cacheReport); consumer_sha256=$consumerHash; retained_provider_evidence=$installed; mapped_image_policy='The hash-bound test DLL is retained as evidence; no Explorer or shared dllhost process is terminated' }
[IO.File]::WriteAllText($ReportPath,($report | ConvertTo-Json -Depth 8),(New-Object Text.UTF8Encoding($false)))
Write-Output 'Native thumbnail isolated Shell/cache: four protected inputs PASS; only owned temporary registration removed'
