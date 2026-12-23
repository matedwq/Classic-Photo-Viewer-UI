# Restricted to clean, ephemeral Windows VMs. Never deploy to the self-hosted runner.
param([Parameter(Mandatory=$true)][string]$BaselineDirectory)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
function Require([bool]$ok,[string]$why){ if(!$ok){throw $why} }
Require ($env:RUNNER_ENVIRONMENT -ceq 'github-hosted' -and $env:GITHUB_ACTIONS -ceq 'true') 'Requires a disposable hosted runner'
Require ([Environment]::Is64BitProcess -and ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) 'Needs elevated AMD64 Windows'
$build=(Resolve-Path .\build).Path
$release=Join-Path $build 'Release'
$setup=Join-Path $release 'ClassicPhotoViewerSetup.exe'
$baseline=(Resolve-Path $BaselineDirectory).Path
$default=Join-Path $env:ProgramFiles 'ClassicPhotoViewer'
$custom=Join-Path $env:ProgramFiles ('CPV '+[char]0x424+[char]0x43e+[char]0x442+[char]0x43e+' '+$env:GITHUB_RUN_ID)
$legacy=Join-Path $env:LOCALAPPDATA 'Programs\ClassicPhotoViewer'
$machine='HKLM:\Software\matedwq\ClassicPhotoViewer'
$user='HKCU:\Software\matedwq\ClassicPhotoViewer'
$remove='HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\ClassicPhotoViewer'
$class='HKLM:\Software\Classes\CLSID\{FD222548-4EDF-4680-8A28-354F72EFD8AD}'
foreach($entry in @($default,$custom,$legacy,$machine,$user,$remove,$class)){Require (!(Test-Path -LiteralPath $entry)) "Refusing nonempty test environment $entry"}
function Run-Setup([string]$exe,[string]$arguments,[int]$expected=0){
    $process=Start-Process -FilePath $exe -ArgumentList $arguments -PassThru -Wait
    Require ($process.ExitCode -eq $expected) "Setup $arguments exit $($process.ExitCode), expected $expected"
}
function Assert-Binary([string]$root,[string]$name){
    Require ((Get-FileHash -LiteralPath (Join-Path $root $name)).Hash -ceq (Get-FileHash -LiteralPath (Join-Path $release $name)).Hash) "Installed file identity $name"
}
function Check-Registration([string]$root){
    Require ((Get-ItemPropertyValue -LiteralPath $machine -Name InstallDirectory) -ieq $root) 'Machine directory identity'
    Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.7.7') 'Machine uninstall entry version'
    Require (!(Test-Path -LiteralPath $user)) 'Unexpected user installation'
    Assert-Binary $root 'ClassicPhotoViewer.exe'
    Assert-Binary $root 'ClassicPhotoViewerUninstall.exe'
    $exe=Join-Path $root 'ClassicPhotoViewerUninstall.exe'
    $entry=Get-ItemProperty -LiteralPath $remove
    Require ($entry.NoModify -eq 1 -and $entry.NoRepair -eq 1 -and !($entry.PSObject.Properties.Name -contains 'ModifyPath')) 'Separate repair or modify command still present'
    Require ($entry.UninstallString -ceq ('"'+$exe+'" --uninstall') -and $entry.QuietUninstallString -ceq ('"'+$exe+'" --uninstall --quiet')) 'Wrong removal command'
    Require ((Get-Item -LiteralPath $machine).GetValueKind('InstallState') -eq 'Binary') 'Missing ownership state'
    foreach ($name in @('ClassicPhotoViewerSetup.exe','install-state.cpv','install-transaction.cpv')) {
        Require (!(Test-Path -LiteralPath (Join-Path $root $name))) "Unexpected installed file $name"
    }
}
function Get-QueuedPaths {
    # Windows Server 2022 can prefix a native deletion path with *1.
    # Normalize only the observed flag. Compare the entire NT path.
    $items=(Get-Item -LiteralPath 'HKLM:\SYSTEM\CurrentControlSet\Control\Session Manager').GetValue('PendingFileRenameOperations')
    foreach ($item in $items) { $item -replace '^\*1(?=\\\?\?\\)','' }
}
function Assert-WorkerCleanup {
    $workers=@(Get-ChildItem -LiteralPath $env:ProgramData -Force -Directory -Filter 'CPV-Uninstall-*')
    foreach($folder in $workers) {
        Require ($folder.Name -cmatch '^CPV-Uninstall-[0-9a-f]{32}$') 'Unexpected uninstall worker name'
        Assert-Binary $folder.FullName 'ClassicPhotoViewerUninstall.exe'
        $pending=@(Get-QueuedPaths)
        foreach($path in @($folder.FullName,(Join-Path $folder.FullName 'ClassicPhotoViewerUninstall.exe'))) {
            if(!($pending -contains ('\??\'+$path))){
                Write-Output "Missing queue entry for $path"
                @($pending) | Where-Object { $_ -match 'CPV-Uninstall-' } | Write-Output
                throw 'Retained uninstaller not scheduled for deletion'
            }
        }
    }
}
function Check-Removed {
    Assert-WorkerCleanup
    foreach($entry in @($machine,$remove,$class)){Require (!(Test-Path -LiteralPath $entry)) "Stale registration $entry"}
}
$previous=Join-Path $baseline 'ClassicPhotoViewerSetup.exe'
function Assert-NoRelay {
    Require (@(Get-ChildItem -LiteralPath $env:LOCALAPPDATA -Directory -Force -Filter 'CPV-Setup-*').Count -eq 0) 'Temporary setup relay left behind'
}
Assert-NoRelay
Run-Setup $previous '--install --quiet --no-associations'
Require ((Test-Path -LiteralPath $user) -and (Test-Path -LiteralPath $legacy)) 'Expected genuine P6 installation'
& (Join-Path $release 'install_windows_tests.exe') --installed-migration $setup (Join-Path $release 'ClassicPhotoViewer.exe')
Require ($LASTEXITCODE -eq 0) 'Installed P6 Reload to P9 machine migration failed'
Check-Registration $default
Assert-NoRelay
Require (!(Test-Path -LiteralPath (Join-Path $legacy 'ClassicPhotoViewer.exe'))) 'Prior P6 copy remained'
Require (!(Test-Path -LiteralPath $class) -and !(Test-Path -LiteralPath ($machine+'\Capabilities'))) 'P6 opt-outs must persist'
Run-Setup (Join-Path $default 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $default)) 'Default directory not removed'
$select='010000000000001'
# Check an upgrade from the exact public machine-wide P7 package before
# repeating the clean installation with the candidate.
. (Join-Path $PSScriptRoot 'fetch_p6_baseline.ps1')
Add-Type -AssemblyName System.Net.Http
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.0.5.2/ClassicPhotoViewerSetup.exe'
    bytes=3849728
    sha256='ae90200d3b44d1027634872f64421c4fd877f15cb44232205fb4826a9c70159b'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-P9-Upgrade')
$p7=Join-Path $build 'P7-Setup.exe'
try { Save-CpvP6Asset $http $pin $p7 } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $p7 ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.0.5.2') 'P7 baseline version'
Run-Setup $setup '--install --quiet'
Check-Registration $custom
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedP9=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedP9 | Sort-Object) -join '|') -ceq '.avif|.jpg') 'P7 extension choices must survive the P9 upgrade'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'P7 thumbnail option must survive the P9 upgrade'
Run-Setup $setup '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.0.5.2 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'

$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.0.5.3/ClassicPhotoViewerSetup.exe'
    bytes=3873280
    sha256='9a1855bb6d24e6e20c3285dea1b8fbde27111bbc351a8e1bd9d8caa18ae46c81'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-P9-Upgrade')
$p8=Join-Path $build 'P8-Setup.exe'
try { Save-CpvP6Asset $http $pin $p8 } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $p8 ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.0.5.3') 'P8 baseline version'
Run-Setup $setup '--install --quiet'
Check-Registration $custom
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedP9=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedP9 | Sort-Object) -join '|') -ceq '.avif|.jpg') 'P8 extension choices must survive the P9 upgrade'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'P8 thumbnail option must survive the P9 upgrade'
Run-Setup $setup '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.0.5.3 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.0.5.4/ClassicPhotoViewerSetup.exe'
    bytes=4855808
    sha256='8240ce6cb7c8a0e0fa499a3561c0b41fb7728c32173b657829ec4e573bd66c13'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-P9-Upgrade')
$p9=Join-Path $build 'P9-Setup.exe'
try { Save-CpvP6Asset $http $pin $p9 } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $p9 ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.0.5.4') 'P9 baseline version'
Run-Setup $setup '--install --quiet'
Check-Registration $custom
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedP9=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedP9 | Sort-Object) -join '|') -ceq '.avif|.jpg') 'P9 extension choices must survive the P9 upgrade'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'P9 thumbnail option must survive the P9 upgrade'
Run-Setup $setup '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.0.5.4 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$select=$select+'1'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.0.6/ClassicPhotoViewerSetup.exe'
    bytes=5175808
    sha256='903b8a929d63c1a61e6a5518df27d2f66cbaf22789afb054cd10fc94d168c746'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-JXL-Upgrade')
$jxl=Join-Path $build 'JXL-Setup.exe'
try { Save-CpvP6Asset $http $pin $jxl } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $jxl ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.0.6') 'JXL baseline version'
Run-Setup $setup '--install --quiet'
Check-Registration $custom
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedJXL=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedJXL | Sort-Object) -join '|') -ceq '.avif|.jpg|.jxl') 'JXL extension choices must survive the JXL upgrade'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'JXL thumbnail option must survive the JXL upgrade'
Run-Setup $setup '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.0.6 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$select=$select+'1'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.0.7/ClassicPhotoViewerSetup.exe'
    bytes=5271040
    sha256='431e57a00102739ebbc4a994bf040eb0ac8d8759afa2bf1eac7572d2b01af87e'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-DNG-Upgrade')
$dng=Join-Path $build 'DNG-Setup.exe'
try { Save-CpvP6Asset $http $pin $dng } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $dng ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.0.7') 'DNG baseline version'
Run-Setup $setup '--install --quiet'
Check-Registration $custom
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedDNG=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedDNG | Sort-Object) -join '|') -ceq '.avif|.dng|.jpg|.jxl') 'DNG extension choices must survive the HEIC update'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'DNG thumbnail option must survive the HEIC update'
Run-Setup $setup '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.0.7 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'

$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.0.7.1/ClassicPhotoViewerSetup.exe'
    bytes=5304320
    sha256='ae804610d7579a6af10044d91f4ea2ac80547f73a6f586391e0b016b2dc9de19'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-HEIC-Upgrade')
$heic=Join-Path $build 'HEIC-Setup.exe'
try { Save-CpvP6Asset $http $pin $heic } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $heic ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.0.7.1') 'HEIC baseline version'
Run-Setup $setup '--install --quiet'
Check-Registration $custom
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedHEIC=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedHEIC | Sort-Object) -join '|') -ceq '.avif|.dng|.jpg|.jxl') 'HEIC extension choices must survive the HEIC update'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'HEIC thumbnail option must survive the HEIC update'
Run-Setup $setup '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.0.7.1 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'

$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.0.7.2/ClassicPhotoViewerSetup.exe'
    bytes=5308416
    sha256='2ea2f5ecea1ebe159b9a2a9b5dabeb1a90124d398dd2b81e1e1da539d62e46a5'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-HEIC-Upgrade')
$heic=Join-Path $build 'HEIC-grid-Setup.exe'
try { Save-CpvP6Asset $http $pin $heic } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $heic ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.0.7.2') 'HEIC baseline version'
Run-Setup $setup '--install --quiet'
Check-Registration $custom
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedHEIC=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedHEIC | Sort-Object) -join '|') -ceq '.avif|.dng|.jpg|.jxl') 'HEIC extension choices must survive the HEIC update'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'HEIC thumbnail option must survive the HEIC update'
Run-Setup $setup '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.0.7.2 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'

$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.0.7.3/ClassicPhotoViewerSetup.exe'
    bytes=5341696
    sha256='05d23634b460f1ac3e6bd8173013a9818566bd3265bdc3e975048a3061dab420'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-HEIC-Upgrade')
$heic=Join-Path $build 'HEIC-JPEG-Setup.exe'
try { Save-CpvP6Asset $http $pin $heic } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $heic ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.0.7.3') 'HEIC baseline version'
Require ((Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerSetup.exe')) -and (Test-Path -LiteralPath (Join-Path $custom 'install-state.cpv'))) '0.0.7.3 must have legacy maintenance files'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedHEIC=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedHEIC | Sort-Object) -join '|') -ceq '.avif|.dng|.jpg|.jxl') 'HEIC extension choices must survive the HEIC update'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'HEIC thumbnail option must survive the HEIC update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.0.7.3 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.0.7.4/ClassicPhotoViewerSetup.exe'
    bytes=5802496
    sha256='6f2ec738b4d97a22ee6107290e5cd864094c2f062bc90b7b6612c56f4b2e4a8d'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-CameraRaw-Upgrade')
$compact=Join-Path $build 'CameraRaw-JPEG-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.0.7.4') 'CameraRaw baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.0.7.4 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedCameraRaw=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedCameraRaw | Sort-Object) -join '|') -ceq '.avif|.dng|.jpg|.jxl') 'CameraRaw extension choices must survive the CameraRaw update'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'CameraRaw thumbnail option must survive the CameraRaw update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.0.7.4 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$select=$select+'1111111111'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.0.8/ClassicPhotoViewerSetup.exe'
    bytes=6140928
    sha256='2d9d02346512c330bea4842cb097b5a6101498e152262caeb17bf72921082c55'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-CameraRaw-Upgrade')
$compact=Join-Path $build 'CameraRaw-008-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.0.8') 'CameraRaw baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.0.8 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedCameraRaw=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedCameraRaw | Sort-Object) -join '|') -ceq '.arw|.avif|.cr2|.cr3|.dng|.jpg|.jxl|.nef|.nrw|.orf|.pef|.raf|.rw2|.srw') 'CameraRaw extension choices must survive the CameraRaw update'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'CameraRaw thumbnail option must survive the CameraRaw update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.0.8 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.0.8.1/ClassicPhotoViewerSetup.exe'
    bytes=6214144
    sha256='3402a8ff85327039af0f6cae0544641f4400c23e1c8ab431d07a523fdb0579d5'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-CameraRaw-Upgrade')
$compact=Join-Path $build 'CameraRaw-0081-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.0.8.1') 'CameraRaw baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.0.8.1 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedCameraRaw=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedCameraRaw | Sort-Object) -join '|') -ceq '.arw|.avif|.cr2|.cr3|.dng|.jpg|.jxl|.nef|.nrw|.orf|.pef|.raf|.rw2|.srw') 'CameraRaw extension choices must survive the CameraRaw update'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'CameraRaw thumbnail option must survive the CameraRaw update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.0.8.1 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.0.8.2/ClassicPhotoViewerSetup.exe'
    bytes=6320128
    sha256='980287ef1008a5ad02259af45329f0b09532a2087d42fd00101d4d44af0e6760'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-CameraRaw-Upgrade')
$compact=Join-Path $build 'CameraRaw-0082-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.0.8.2') 'CameraRaw baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.0.8.2 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedCameraRaw=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedCameraRaw | Sort-Object) -join '|') -ceq '.arw|.avif|.cr2|.cr3|.dng|.jpg|.jxl|.nef|.nrw|.orf|.pef|.raf|.rw2|.srw') 'CameraRaw extension choices must survive the CameraRaw update'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'CameraRaw thumbnail option must survive the CameraRaw update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.0.8.2 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$select=$select+'1111111'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.0.9/ClassicPhotoViewerSetup.exe'
    bytes=6438912
    sha256='47a8d7630871c40806894c21f3e9f71afde77c80ee7e9cf94a991649c37f8a1d'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-009-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.0.9') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.0.9 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.arw|.avif|.cin|.cr2|.cr3|.dng|.dpx|.exr|.hdr|.jpg|.jxl|.nef|.nrw|.orf|.pef|.psb|.psd|.raf|.rw2|.srw|.tga') 'Professional extension choices must survive the Professional update'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.0.9 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.0.9.1/ClassicPhotoViewerSetup.exe'
    bytes=6440960
    sha256='012107bc7a35882f06475dd2eba07531a39d112a1487a3b32cb1f74067dfce22'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-0091-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.0.9.1') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.0.9.1 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.arw|.avif|.cin|.cr2|.cr3|.dng|.dpx|.exr|.hdr|.jpg|.jxl|.nef|.nrw|.orf|.pef|.psb|.psd|.raf|.rw2|.srw|.tga') 'Professional extension choices must survive the Professional update'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.0.9.1 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$select=$select+'11'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.1.0/ClassicPhotoViewerSetup.exe'
    bytes=6510080
    sha256='dbb52b51b44a7d014c63dd2ccb017710a2a00894e4cb66ad83400d1b76d4126b'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-010-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.1.0') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.1.0 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.arw|.avif|.cin|.cr2|.cr3|.dng|.dpx|.exr|.hdr|.j2k|.jp2|.jpg|.jxl|.nef|.nrw|.orf|.pef|.psb|.psd|.raf|.rw2|.srw|.tga') 'Professional extension choices must survive the Professional update'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.1.0 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$select=$select+'111'+('0'*25)+'1000011000110011'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.1.1/ClassicPhotoViewerSetup.exe'
    bytes=7170560
    sha256='dd283ffae0ef4aad8dce6974f3a28a51bf64e3b331c996ba9b6c8e6f04a0df6c'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-011-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.1.1') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.1.1 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.arw|.avif|.cin|.cr2|.cr3|.crw|.dcx|.dng|.dpx|.exr|.hdr|.ico|.j2k|.jp2|.jpg|.jxl|.jxr|.mrw|.nef|.nrw|.orf|.pcx|.pef|.psb|.psd|.raf|.rw2|.srw|.svg|.tga|.xbm|.xpm') 'Professional extension choices must survive the Professional update'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.1.1 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
# Add SRF, X3F and SVGZ after verifying the prior selection.
$select=$select+'111'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.1.2/ClassicPhotoViewerSetup.exe'
    bytes=7381504
    sha256='542880ed918555a4b492cc8173b4e681a497f509d79fef6a7dfd6e63e1b26488'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-012-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.1.2') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.1.2 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.arw|.avif|.cin|.cr2|.cr3|.crw|.dcx|.dng|.dpx|.exr|.hdr|.ico|.j2k|.jp2|.jpg|.jxl|.jxr|.mrw|.nef|.nrw|.orf|.pcx|.pef|.psb|.psd|.raf|.rw2|.srf|.srw|.svg|.svgz|.tga|.x3f|.xbm|.xpm') 'Professional extension choices must survive the Professional update'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.1.2 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.1.3/ClassicPhotoViewerSetup.exe'
    bytes=7512576
    sha256='8560457a2c002e057f373e68ea7254e139de5293b5c31dac19d5ec5bdf23e0b2'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-013-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.1.3') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.1.3 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.arw|.avif|.cin|.cr2|.cr3|.crw|.dcx|.dng|.dpx|.exr|.hdr|.ico|.j2k|.jp2|.jpg|.jxl|.jxr|.mrw|.nef|.nrw|.orf|.pcx|.pef|.psb|.psd|.raf|.rw2|.srf|.srw|.svg|.svgz|.tga|.x3f|.xbm|.xpm') 'Professional extension choices must survive the Professional update'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.1.3 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.1.4/ClassicPhotoViewerSetup.exe'
    bytes=7578112
    sha256='0a6605632dfe33c98b503313612256d6e7675f7e2e12ee2cc9c0cd52c473eca1'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-014-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.1.4') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.1.4 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.arw|.avif|.cin|.cr2|.cr3|.crw|.dcx|.dng|.dpx|.exr|.hdr|.ico|.j2k|.jp2|.jpg|.jxl|.jxr|.mrw|.nef|.nrw|.orf|.pcx|.pef|.psb|.psd|.raf|.rw2|.srf|.srw|.svg|.svgz|.tga|.x3f|.xbm|.xpm') 'Professional extension choices must survive the Professional update'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.1.4 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$select=$select+'11111'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.1.5/ClassicPhotoViewerSetup.exe'
    bytes=7600640
    sha256='9304c132032f7e6aaf2c6c787321d4b5a149770544af9a262046ce7a9a3af0f2'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-015-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.1.5') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.1.5 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.arw|.avif|.avifs|.cin|.cr2|.cr3|.crw|.dcx|.dng|.dpx|.exr|.hdr|.hif|.ico|.j2k|.jfi|.jif|.jp2|.jpg|.jxl|.jxr|.mpo|.mrw|.nef|.nrw|.orf|.pcx|.pef|.psb|.psd|.raf|.rw2|.srf|.srw|.svg|.svgz|.tga|.x3f|.xbm|.xpm') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.1.5 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.1.6/ClassicPhotoViewerSetup.exe'
    bytes=7683584
    sha256='11c5e7be790609cfeecfadf4628c7ddfeb1bc38c2445e5f0c280b40ef86407b9'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-016-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.1.6') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.1.6 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.arw|.avif|.avifs|.cin|.cr2|.cr3|.crw|.dcx|.dng|.dpx|.exr|.hdr|.hif|.ico|.j2k|.jfi|.jif|.jp2|.jpg|.jxl|.jxr|.mpo|.mrw|.nef|.nrw|.orf|.pcx|.pef|.psb|.psd|.raf|.rw2|.srf|.srw|.svg|.svgz|.tga|.x3f|.xbm|.xpm') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.1.6 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.1.7/ClassicPhotoViewerSetup.exe'
    bytes=7869440
    sha256='c75eb8c722188a31c0972edbe74a4171d0d2cdf8f06ed7dcd2ecdd0ddac7fe57'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-017-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.1.7') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.1.7 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.arw|.avif|.avifs|.cin|.cr2|.cr3|.crw|.dcx|.dng|.dpx|.exr|.hdr|.hif|.ico|.j2k|.jfi|.jif|.jp2|.jpg|.jxl|.jxr|.mpo|.mrw|.nef|.nrw|.orf|.pcx|.pef|.psb|.psd|.raf|.rw2|.srf|.srw|.svg|.svgz|.tga|.x3f|.xbm|.xpm') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.1.7 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.1.8/ClassicPhotoViewerSetup.exe'
    bytes=7962624
    sha256='6f715e63b574a0fade160d367b253323d2d41d4efed6e3ae64161ace0d7b9697'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-018-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.1.8') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.1.8 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.arw|.avif|.avifs|.cin|.cr2|.cr3|.crw|.dcx|.dng|.dpx|.exr|.hdr|.hif|.ico|.j2k|.jfi|.jif|.jp2|.jpg|.jxl|.jxr|.mpo|.mrw|.nef|.nrw|.orf|.pcx|.pef|.psb|.psd|.raf|.rw2|.srf|.srw|.svg|.svgz|.tga|.x3f|.xbm|.xpm') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.1.8 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
# The previous releases above take exactly their original association widths.
$select=$select+'1111111'
Require ($select.Length -eq 95) '0.1.9 selection width'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.1.9/ClassicPhotoViewerSetup.exe'
    bytes=8681472
    sha256='e093d6774700a17ff45e6a057bf2df2a4cddc5a7cda199b4ad2a433984172769'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-019-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.1.9') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.1.9 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.ani|.arw|.avif|.avifs|.cin|.cr2|.cr3|.crw|.dcx|.dng|.dpx|.emf|.exr|.hdr|.hif|.ico|.j2k|.jfi|.jif|.jng|.jp2|.jpg|.jxl|.jxr|.lottie|.mng|.mpo|.mrw|.nef|.nrw|.orf|.pcx|.pef|.psb|.psd|.raf|.rw2|.srf|.srw|.svg|.svgz|.tga|.tgs|.wmf|.x3f|.xbm|.xpm') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.1.9 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$select=$select+'1111111'
Require ($select.Length -eq 102) '0.2.0 selection width'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.2.0/ClassicPhotoViewerSetup.exe'
    bytes=8841216
    sha256='9ccc902fd356e7429199de83bba080e437b61106f6463ec8545ffb8698bee5cf'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-020-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.2.0') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.2.0 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.ani|.arw|.avif|.avifs|.cin|.cr2|.cr3|.crw|.dcr|.dcx|.dng|.dpx|.emf|.exr|.fff|.hdr|.hif|.ico|.iiq|.j2k|.jfi|.jif|.jng|.jp2|.jpg|.jxl|.jxr|.kdc|.lottie|.mng|.mos|.mpo|.mrw|.nef|.nrw|.orf|.ori|.pcx|.pef|.psb|.psd|.raf|.raw|.rw2|.srf|.srw|.svg|.svgz|.tga|.tgs|.wmf|.x3f|.xbm|.xpm') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.2.0 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$select=$select+'1111111111'
Require ($select.Length -eq 112) '0.2.1 selection width'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.2.1/ClassicPhotoViewerSetup.exe'
    bytes=9082368
    sha256='63d252ecbb3497da9dec36587839eae875a0e243738bc0aefc6d3df604920ac0'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-021-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.2.1') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.2.1 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.afphoto|.ani|.arw|.ase|.aseprite|.avif|.avifs|.cin|.clip|.cr2|.cr3|.crw|.dcr|.dcx|.dng|.dpx|.emf|.exr|.fff|.hdr|.hif|.ico|.iiq|.j2k|.jfi|.jif|.jng|.jp2|.jpg|.jxl|.jxr|.kdc|.kra|.lottie|.mng|.mos|.mpo|.mrw|.nef|.nrw|.ora|.orf|.ori|.pcx|.pdn|.pef|.psb|.psd|.psp|.pspimage|.raf|.raw|.rw2|.srf|.srw|.svg|.svgz|.tga|.tgs|.wmf|.x3f|.xbm|.xcf|.xpm') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.2.1 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$select=$select+'111'
Require ($select.Length -eq 115) '0.2.2 selection width'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.2.2/ClassicPhotoViewerSetup.exe'
    bytes=9211904
    sha256='ca268133f2240021167aa93c5f2274d07388151870d06ad53ef29ce01ade10d4'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-022-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.2.2') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.2.2 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.aces|.afphoto|.ani|.arw|.ase|.aseprite|.avif|.avifs|.cin|.clip|.cr2|.cr3|.crw|.dcr|.dcx|.dng|.dpx|.emf|.exr|.fff|.hdr|.hif|.ico|.iiq|.j2k|.jfi|.jif|.jng|.jp2|.jpg|.jxl|.jxr|.kdc|.kra|.lottie|.mng|.mos|.mpo|.mrw|.nef|.nrw|.ora|.orf|.ori|.pcx|.pdn|.pef|.psb|.psd|.psp|.pspimage|.raf|.raw|.rgbe|.rw2|.srf|.srw|.svg|.svgz|.tga|.tgs|.wmf|.x3f|.xbm|.xcf|.xpm|.xyze') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.2.2 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$select=$select+'1111111111'
Require ($select.Length -eq 125) '0.2.3 selection width'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.2.3/ClassicPhotoViewerSetup.exe'
    bytes=9420288
    sha256='2f1c303908608a3259f333c94395447a9a30b209ebc7b3c7e5a40edc69e13515'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-023-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.2.3') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.2.3 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.aces|.afphoto|.ani|.arw|.ase|.aseprite|.astc|.avif|.avifs|.basis|.blp|.cin|.clip|.cr2|.cr3|.crw|.dcr|.dcx|.dng|.dpx|.emf|.exr|.fff|.hdr|.hif|.ico|.iiq|.j2k|.jfi|.jif|.jng|.jp2|.jpg|.jxl|.jxr|.kdc|.kra|.ktx|.ktx2|.lottie|.mng|.mos|.mpo|.mrw|.nef|.nrw|.ora|.orf|.ori|.pcx|.pdn|.pef|.pkm|.psb|.psd|.psp|.pspimage|.pvr|.raf|.raw|.rgbe|.rw2|.srf|.srw|.svg|.svgz|.tga|.tgs|.vtf|.wad|.wal|.wmf|.x3f|.xbm|.xcf|.xpm|.xyze') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.2.3 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$select=$select+'111111111111111111111'
Require ($select.Length -eq 146) '0.2.4 selection width'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.2.4/ClassicPhotoViewerSetup.exe'
    bytes=9603584
    sha256='78c73364a8a3a05b0a9c3cb2b7cde2dd4fea6270abbb7c957a503b622240d828'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-024-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.2.4') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.2.4 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.aces|.afphoto|.ani|.arw|.ase|.aseprite|.astc|.avif|.avifs|.basis|.blp|.bpg|.cin|.clip|.cr2|.cr3|.crw|.dcr|.dcx|.dng|.dpx|.emf|.exr|.fff|.flif|.fpx|.hdr|.hif|.ico|.iff|.iiq|.ilbm|.j2k|.jfi|.jif|.jls|.jng|.jp2|.jpf|.jpg|.jpm|.jpx|.jxl|.jxr|.jxs|.kdc|.kra|.ktx|.ktx2|.lbm|.lottie|.mac|.macp|.mj2|.mjp2|.mng|.mos|.mpo|.mrw|.nef|.nrw|.ora|.orf|.ori|.otb|.pcd|.pct|.pcx|.pdn|.pef|.pict|.pkm|.psb|.psd|.psp|.pspimage|.pvr|.raf|.raw|.rgbe|.rw2|.srf|.srw|.svg|.svgz|.tga|.tgs|.vtf|.wad|.wal|.wbm|.wbmp|.wmf|.x3f|.xbm|.xcf|.xpm|.xyze') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.2.4 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$select=$select+'11111111111'
Require ($select.Length -eq 157) '0.2.5 selection width'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.2.5/ClassicPhotoViewerSetup.exe'
    bytes=10024960
    sha256='c5e4e7304d4c766e7c811d49be4f2a76b435aecf8789cb1eeabb9ad215ca68a1'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-025-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.2.5') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.2.5 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.aces|.afphoto|.ai|.ani|.arw|.ase|.aseprite|.astc|.avif|.avifs|.basis|.blp|.bpg|.cbr|.cbz|.cin|.clip|.cr2|.cr3|.crw|.dcr|.dcx|.djv|.djvu|.dng|.dpx|.emf|.eps|.epsf|.exr|.fff|.flif|.fpx|.hdr|.hif|.ico|.iff|.iiq|.ilbm|.j2k|.jfi|.jif|.jls|.jng|.jp2|.jpf|.jpg|.jpm|.jpx|.jxl|.jxr|.jxs|.kdc|.kra|.ktx|.ktx2|.lbm|.lottie|.mac|.macp|.mj2|.mjp2|.mng|.mos|.mpo|.mrw|.nef|.nrw|.ora|.orf|.ori|.otb|.oxps|.pcd|.pct|.pcx|.pdf|.pdn|.pef|.pict|.pkm|.ps|.psb|.psd|.psp|.pspimage|.pvr|.raf|.raw|.rgbe|.rw2|.srf|.srw|.svg|.svgz|.tga|.tgs|.vtf|.wad|.wal|.wbm|.wbmp|.wmf|.x3f|.xbm|.xcf|.xpm|.xps|.xyze') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.2.5 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$select=$select+'11111111111111'
Require ($select.Length -eq 171) '0.2.6 selection width'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.2.6/ClassicPhotoViewerSetup.exe'
    bytes=10164736
    sha256='745ddb647c35e642428b61b2d8eb31e2c42101d22430d98989db15911081711f'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-026-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.2.6') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.2.6 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.aces|.afphoto|.ai|.ani|.arw|.ase|.aseprite|.astc|.avif|.avifs|.basis|.blp|.bpg|.cbr|.cbz|.cin|.clip|.cr2|.cr3|.crw|.czi|.dcm|.dcr|.dcx|.dicom|.djv|.djvu|.dng|.dpx|.emf|.eps|.epsf|.exr|.fff|.flif|.fpx|.geotif|.geotiff|.hdr|.hif|.ico|.iff|.iiq|.ilbm|.ima|.img|.j2k|.jfi|.jif|.jls|.jng|.jp2|.jpf|.jpg|.jpm|.jpx|.jxl|.jxr|.jxs|.kdc|.kra|.ktx|.ktx2|.lbm|.lottie|.lsm|.mac|.macp|.map|.mj2|.mjp2|.mng|.mos|.mpo|.mrc|.mrcs|.mrw|.nef|.nii|.nrrd|.nrw|.ora|.orf|.ori|.otb|.oxps|.pcd|.pct|.pcx|.pdf|.pdn|.pef|.pict|.pkm|.ps|.psb|.psd|.psp|.pspimage|.pvr|.raf|.raw|.rgbe|.rw2|.srf|.srw|.svg|.svgz|.svs|.tga|.tgs|.vtf|.wad|.wal|.wbm|.wbmp|.wmf|.x3f|.xbm|.xcf|.xpm|.xps|.xyze') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.2.6 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.2.9/ClassicPhotoViewerSetup.exe'
    bytes=10326016
    sha256='33bcab92881289e29f5bbf7748cbe9d4a5b2ea278b40bc681cb17434a9f5dc46'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-029-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.2.9') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.2.9 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.aces|.afphoto|.ai|.ani|.arw|.ase|.aseprite|.astc|.avif|.avifs|.basis|.blp|.bpg|.cbr|.cbz|.cin|.clip|.cr2|.cr3|.crw|.czi|.dcm|.dcr|.dcx|.dicom|.djv|.djvu|.dng|.dpx|.emf|.eps|.epsf|.exr|.fff|.flif|.fpx|.geotif|.geotiff|.hdr|.hif|.ico|.iff|.iiq|.ilbm|.ima|.img|.j2k|.jfi|.jif|.jls|.jng|.jp2|.jpf|.jpg|.jpm|.jpx|.jxl|.jxr|.jxs|.kdc|.kra|.ktx|.ktx2|.lbm|.lottie|.lsm|.mac|.macp|.map|.mj2|.mjp2|.mng|.mos|.mpo|.mrc|.mrcs|.mrw|.nef|.nii|.nrrd|.nrw|.ora|.orf|.ori|.otb|.oxps|.pcd|.pct|.pcx|.pdf|.pdn|.pef|.pict|.pkm|.ps|.psb|.psd|.psp|.pspimage|.pvr|.raf|.raw|.rgbe|.rw2|.srf|.srw|.svg|.svgz|.svs|.tga|.tgs|.vtf|.wad|.wal|.wbm|.wbmp|.wmf|.x3f|.xbm|.xcf|.xpm|.xps|.xyze') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.2.9 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$select=$select+'1'
Require ($select.Length -eq 172) '0.3.8 selection width'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.3.2/ClassicPhotoViewerSetup.exe'
    bytes=10467840
    sha256='19fb58e79e4783175967bbea8de88cfce4cddbe9fa0ae80744e8a1239f262504'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-032-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.3.2') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.3.2 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.aces|.afphoto|.ai|.ani|.arw|.ase|.aseprite|.astc|.avif|.avifs|.basis|.blp|.bpg|.cbr|.cbz|.cin|.clip|.cr2|.cr3|.crw|.czi|.dcm|.dcr|.dcx|.dicom|.djv|.djvu|.dng|.dpx|.emf|.eps|.epsf|.exr|.fb2|.fff|.flif|.fpx|.geotif|.geotiff|.hdr|.hif|.ico|.iff|.iiq|.ilbm|.ima|.img|.j2k|.jfi|.jif|.jls|.jng|.jp2|.jpf|.jpg|.jpm|.jpx|.jxl|.jxr|.jxs|.kdc|.kra|.ktx|.ktx2|.lbm|.lottie|.lsm|.mac|.macp|.map|.mj2|.mjp2|.mng|.mos|.mpo|.mrc|.mrcs|.mrw|.nef|.nii|.nrrd|.nrw|.ora|.orf|.ori|.otb|.oxps|.pcd|.pct|.pcx|.pdf|.pdn|.pef|.pict|.pkm|.ps|.psb|.psd|.psp|.pspimage|.pvr|.raf|.raw|.rgbe|.rw2|.srf|.srw|.svg|.svgz|.svs|.tga|.tgs|.vtf|.wad|.wal|.wbm|.wbmp|.wmf|.x3f|.xbm|.xcf|.xpm|.xps|.xyze') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.3.2 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.3.5/ClassicPhotoViewerSetup.exe'
    bytes=10540544
    sha256='29fccb2f41036f000c27d5aee4a8f3d111c526ced5e8201ac61b95b529e73661'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-035-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.3.5') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.3.5 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.aces|.afphoto|.ai|.ani|.arw|.ase|.aseprite|.astc|.avif|.avifs|.basis|.blp|.bpg|.cbr|.cbz|.cin|.clip|.cr2|.cr3|.crw|.czi|.dcm|.dcr|.dcx|.dicom|.djv|.djvu|.dng|.dpx|.emf|.eps|.epsf|.exr|.fb2|.fff|.flif|.fpx|.geotif|.geotiff|.hdr|.hif|.ico|.iff|.iiq|.ilbm|.ima|.img|.j2k|.jfi|.jif|.jls|.jng|.jp2|.jpf|.jpg|.jpm|.jpx|.jxl|.jxr|.jxs|.kdc|.kra|.ktx|.ktx2|.lbm|.lottie|.lsm|.mac|.macp|.map|.mj2|.mjp2|.mng|.mos|.mpo|.mrc|.mrcs|.mrw|.nef|.nii|.nrrd|.nrw|.ora|.orf|.ori|.otb|.oxps|.pcd|.pct|.pcx|.pdf|.pdn|.pef|.pict|.pkm|.ps|.psb|.psd|.psp|.pspimage|.pvr|.raf|.raw|.rgbe|.rw2|.srf|.srw|.svg|.svgz|.svs|.tga|.tgs|.vtf|.wad|.wal|.wbm|.wbmp|.wmf|.x3f|.xbm|.xcf|.xpm|.xps|.xyze') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.3.5 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.3.8/ClassicPhotoViewerSetup.exe'
    bytes=10585600
    sha256='16ca80c2a5e2318b317cc73fa44f254af11f46ba1b692fb650ed3d32f96a4bd3'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-038-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.3.8') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.3.8 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.aces|.afphoto|.ai|.ani|.arw|.ase|.aseprite|.astc|.avif|.avifs|.basis|.blp|.bpg|.cbr|.cbz|.cin|.clip|.cr2|.cr3|.crw|.czi|.dcm|.dcr|.dcx|.dicom|.djv|.djvu|.dng|.dpx|.emf|.eps|.epsf|.exr|.fb2|.fff|.flif|.fpx|.geotif|.geotiff|.hdr|.hif|.ico|.iff|.iiq|.ilbm|.ima|.img|.j2k|.jfi|.jif|.jls|.jng|.jp2|.jpf|.jpg|.jpm|.jpx|.jxl|.jxr|.jxs|.kdc|.kra|.ktx|.ktx2|.lbm|.lottie|.lsm|.mac|.macp|.map|.mj2|.mjp2|.mng|.mos|.mpo|.mrc|.mrcs|.mrw|.nef|.nii|.nrrd|.nrw|.ora|.orf|.ori|.otb|.oxps|.pcd|.pct|.pcx|.pdf|.pdn|.pef|.pict|.pkm|.ps|.psb|.psd|.psp|.pspimage|.pvr|.raf|.raw|.rgbe|.rw2|.srf|.srw|.svg|.svgz|.svs|.tga|.tgs|.vtf|.wad|.wal|.wbm|.wbmp|.wmf|.x3f|.xbm|.xcf|.xpm|.xps|.xyze') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.3.8 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$select=$select+'11'
Require ($select.Length -eq 174) '0.4.1 selection width'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.4.1/ClassicPhotoViewerSetup.exe'
    bytes=10744832
    sha256='adb3ef8a38c73d8cda1ce04f8d950a99768720329eeb85b1a56bc6a7ca2703cb'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-041-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.4.1') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.4.1 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.aces|.afphoto|.ai|.ani|.arw|.ase|.aseprite|.astc|.avif|.avifs|.basis|.blp|.bpg|.cbr|.cbz|.cin|.clip|.cr2|.cr3|.crw|.czi|.dcm|.dcr|.dcx|.dicom|.djv|.djvu|.dng|.dpx|.emf|.eps|.epsf|.exr|.fb2|.fff|.flif|.fpx|.geotif|.geotiff|.gpr|.hdr|.hif|.ico|.iff|.iiq|.ilbm|.ima|.img|.j2k|.jfi|.jif|.jls|.jng|.jp2|.jpf|.jpg|.jpm|.jpx|.jxl|.jxr|.jxs|.kdc|.kra|.ktx|.ktx2|.lbm|.lottie|.lsm|.mac|.macp|.map|.mdc|.mj2|.mjp2|.mng|.mos|.mpo|.mrc|.mrcs|.mrw|.nef|.nii|.nrrd|.nrw|.ora|.orf|.ori|.otb|.oxps|.pcd|.pct|.pcx|.pdf|.pdn|.pef|.pict|.pkm|.ps|.psb|.psd|.psp|.pspimage|.pvr|.raf|.raw|.rgbe|.rw2|.srf|.srw|.svg|.svgz|.svs|.tga|.tgs|.vtf|.wad|.wal|.wbm|.wbmp|.wmf|.x3f|.xbm|.xcf|.xpm|.xps|.xyze') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.4.1 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$select=$select+'11'
Require ($select.Length -eq 176) '0.4.4 selection width'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.4.4/ClassicPhotoViewerSetup.exe'
    bytes=10818048
    sha256='2121c093f6c280707ba8381b18c806335c3359c3dd7246868ee91bb69b8374c4'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-044-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.4.4') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.4.4 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.aces|.afphoto|.ai|.ani|.arw|.ase|.aseprite|.astc|.avif|.avifs|.basis|.blp|.bpg|.cbr|.cbz|.cin|.clip|.cr2|.cr3|.crw|.czi|.dcm|.dcr|.dcx|.dicom|.djv|.djvu|.dng|.dpx|.emf|.eps|.epsf|.exr|.fb2|.fff|.flif|.fpx|.geotif|.geotiff|.gpr|.hdr|.hif|.ico|.iff|.iiq|.ilbm|.ima|.img|.j2k|.jfi|.jhc|.jif|.jls|.jng|.jp2|.jpf|.jpg|.jph|.jpm|.jpx|.jxl|.jxr|.jxs|.kdc|.kra|.ktx|.ktx2|.lbm|.lottie|.lsm|.mac|.macp|.map|.mdc|.mj2|.mjp2|.mng|.mos|.mpo|.mrc|.mrcs|.mrw|.nef|.nii|.nrrd|.nrw|.ora|.orf|.ori|.otb|.oxps|.pcd|.pct|.pcx|.pdf|.pdn|.pef|.pict|.pkm|.ps|.psb|.psd|.psp|.pspimage|.pvr|.raf|.raw|.rgbe|.rw2|.srf|.srw|.svg|.svgz|.svs|.tga|.tgs|.vtf|.wad|.wal|.wbm|.wbmp|.wmf|.x3f|.xbm|.xcf|.xpm|.xps|.xyze') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.4.4 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$select=$select+('1'*14)
Require ($select.Length -eq 190) '0.5.3 selection width'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.4.7/ClassicPhotoViewerSetup.exe'
    bytes=11091456
    sha256='d7b782197fe1a8b1f3852fd6f80fb93d85fc9fcafb8dad9aca771c90ddfab9dd'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-047-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.4.7') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.4.7 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.abr|.aces|.afphoto|.ai|.ani|.arw|.ase|.aseprite|.astc|.avif|.avifs|.basis|.blp|.bpg|.cbr|.cbz|.cin|.clip|.cr2|.cr3|.crw|.cut|.czi|.dcm|.dcr|.dcx|.dicom|.djv|.djvu|.dng|.dpx|.emf|.eps|.epsf|.exr|.fax|.fb2|.fff|.flif|.fpx|.g3|.gbr|.geotif|.geotiff|.gih|.gpr|.hdr|.hif|.ico|.iff|.iiq|.ilbm|.ima|.img|.j2k|.jb2|.jbg|.jbig|.jbig2|.jfi|.jhc|.jif|.jls|.jng|.jp2|.jpf|.jpg|.jph|.jpm|.jpx|.jxl|.jxr|.jxs|.kdc|.kra|.ktx|.ktx2|.lbm|.lottie|.lsm|.mac|.macp|.map|.mdc|.mj2|.mjp2|.mng|.mos|.mpo|.mrc|.mrcs|.mrw|.nef|.nii|.nrrd|.nrw|.ora|.orf|.ori|.otb|.oxps|.pat|.pcd|.pct|.pcx|.pdf|.pdn|.pef|.pict|.pkm|.ps|.psb|.psd|.psp|.pspimage|.pvr|.raf|.raw|.rgbe|.rw2|.srf|.srw|.svg|.svgz|.svs|.tga|.tgs|.viff|.vtf|.wad|.wal|.wbm|.wbmp|.wmf|.wpg|.x3f|.xbm|.xcf|.xpm|.xps|.xv|.xyze') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.4.7 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.5.0/ClassicPhotoViewerSetup.exe'
    bytes=11161088
    sha256='d564bfde8bc75b1b71501461d1733749be058f6f8bfc922b8a699ce81ce76309'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-050-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.5.0') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.5.0 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.abr|.aces|.afphoto|.ai|.ani|.arw|.ase|.aseprite|.astc|.avif|.avifs|.basis|.blp|.bpg|.cbr|.cbz|.cin|.clip|.cr2|.cr3|.crw|.cut|.czi|.dcm|.dcr|.dcx|.dicom|.djv|.djvu|.dng|.dpx|.emf|.eps|.epsf|.exr|.fax|.fb2|.fff|.flif|.fpx|.g3|.gbr|.geotif|.geotiff|.gih|.gpr|.hdr|.hif|.ico|.iff|.iiq|.ilbm|.ima|.img|.j2k|.jb2|.jbg|.jbig|.jbig2|.jfi|.jhc|.jif|.jls|.jng|.jp2|.jpf|.jpg|.jph|.jpm|.jpx|.jxl|.jxr|.jxs|.kdc|.kra|.ktx|.ktx2|.lbm|.lottie|.lsm|.mac|.macp|.map|.mdc|.mj2|.mjp2|.mng|.mos|.mpo|.mrc|.mrcs|.mrw|.nef|.nii|.nrrd|.nrw|.ora|.orf|.ori|.otb|.oxps|.pat|.pcd|.pct|.pcx|.pdf|.pdn|.pef|.pict|.pkm|.ps|.psb|.psd|.psp|.pspimage|.pvr|.raf|.raw|.rgbe|.rw2|.srf|.srw|.svg|.svgz|.svs|.tga|.tgs|.viff|.vtf|.wad|.wal|.wbm|.wbmp|.wmf|.wpg|.x3f|.xbm|.xcf|.xpm|.xps|.xv|.xyze') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.5.0 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.5.3/ClassicPhotoViewerSetup.exe'
    bytes=11207168
    sha256='0e2f79452bfeb50c32f691abdccb9aa5588f3ee3c431110ff73a4ef38f567a3d'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-053-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.5.3') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.5.3 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.abr|.aces|.afphoto|.ai|.ani|.arw|.ase|.aseprite|.astc|.avif|.avifs|.basis|.blp|.bpg|.cbr|.cbz|.cin|.clip|.cr2|.cr3|.crw|.cut|.czi|.dcm|.dcr|.dcx|.dicom|.djv|.djvu|.dng|.dpx|.emf|.eps|.epsf|.exr|.fax|.fb2|.fff|.flif|.fpx|.g3|.gbr|.geotif|.geotiff|.gih|.gpr|.hdr|.hif|.ico|.iff|.iiq|.ilbm|.ima|.img|.j2k|.jb2|.jbg|.jbig|.jbig2|.jfi|.jhc|.jif|.jls|.jng|.jp2|.jpf|.jpg|.jph|.jpm|.jpx|.jxl|.jxr|.jxs|.kdc|.kra|.ktx|.ktx2|.lbm|.lottie|.lsm|.mac|.macp|.map|.mdc|.mj2|.mjp2|.mng|.mos|.mpo|.mrc|.mrcs|.mrw|.nef|.nii|.nrrd|.nrw|.ora|.orf|.ori|.otb|.oxps|.pat|.pcd|.pct|.pcx|.pdf|.pdn|.pef|.pict|.pkm|.ps|.psb|.psd|.psp|.pspimage|.pvr|.raf|.raw|.rgbe|.rw2|.srf|.srw|.svg|.svgz|.svs|.tga|.tgs|.viff|.vtf|.wad|.wal|.wbm|.wbmp|.wmf|.wpg|.x3f|.xbm|.xcf|.xpm|.xps|.xv|.xyze') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.5.3 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$select=$select+'1111'
Require ($select.Length -eq 194) '0.5.6 selection width'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.5.6/ClassicPhotoViewerSetup.exe'
    bytes=11264512
    sha256='4bb79a52893a511d216e0c35bf5953d4d02840e9dc0d9c73f27a6bb9023ed8b4'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-056-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.5.6') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.5.6 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.abr|.aces|.afphoto|.ai|.ani|.arw|.ase|.aseprite|.astc|.avif|.avifs|.basis|.blp|.bpg|.cbr|.cbz|.cin|.clip|.cr2|.cr3|.crw|.cut|.czi|.dcm|.dcr|.dcx|.dicom|.djv|.djvu|.dng|.dpx|.emf|.eps|.epsf|.exr|.fax|.fb2|.fff|.flif|.fpx|.g3|.gbr|.geotif|.geotiff|.gih|.gpr|.hdr|.hif|.ico|.iff|.iiq|.ilbm|.ima|.img|.insp|.j2k|.jb2|.jbg|.jbig|.jbig2|.jfi|.jhc|.jif|.jls|.jng|.jp2|.jpf|.jpg|.jph|.jpm|.jps|.jpx|.jxl|.jxr|.jxs|.kdc|.kra|.ktx|.ktx2|.lbm|.lottie|.lsm|.mac|.macp|.map|.mdc|.mj2|.mjp2|.mng|.mos|.mpo|.mrc|.mrcs|.mrw|.nef|.nii|.nrrd|.nrw|.ora|.orf|.ori|.otb|.oxps|.pat|.pcd|.pct|.pcx|.pdf|.pdn|.pef|.pict|.pkm|.pns|.ps|.psb|.psd|.psp|.pspimage|.pvr|.raf|.raw|.rgbe|.rw2|.srf|.srw|.svg|.svgz|.svs|.tga|.tgs|.thm|.viff|.vtf|.wad|.wal|.wbm|.wbmp|.wmf|.wpg|.x3f|.xbm|.xcf|.xpm|.xps|.xv|.xyze') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.5.6 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$select=$select+'1111'
Require ($select.Length -eq 198) '0.5.9 selection width'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.5.9/ClassicPhotoViewerSetup.exe'
    bytes=11442688
    sha256='0fd3777c870ca4f90a18f4aa10a4d592f3493131abbc13ccad9c8cca6986c97f'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-059-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.5.9') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.5.9 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.abr|.aces|.afphoto|.ai|.ani|.anim|.arw|.ase|.aseprite|.astc|.avif|.avifs|.basis|.blp|.bpg|.cbr|.cbz|.cin|.clip|.cr2|.cr3|.crw|.cut|.czi|.dcm|.dcr|.dcx|.dicom|.djv|.djvu|.dng|.dpx|.emf|.eps|.epsf|.exr|.fax|.fb2|.fff|.flc|.fli|.flif|.fpx|.g3|.gbr|.geotif|.geotiff|.gih|.gpr|.hdr|.hif|.ico|.iff|.iiq|.ilbm|.ima|.img|.insp|.j2k|.jb2|.jbg|.jbig|.jbig2|.jfi|.jhc|.jif|.jls|.jng|.jp2|.jpf|.jpg|.jph|.jpm|.jps|.jpx|.jxl|.jxr|.jxs|.kdc|.kra|.ktx|.ktx2|.lbm|.lottie|.lsm|.mac|.macp|.map|.mdc|.mj2|.mjp2|.mng|.mos|.mpo|.mrc|.mrcs|.mrw|.nef|.nii|.nrrd|.nrw|.ora|.orf|.ori|.otb|.oxps|.pat|.pcd|.pct|.pcx|.pdf|.pdn|.pef|.pict|.pkm|.pns|.ps|.psb|.psd|.psp|.pspimage|.pvr|.raf|.raw|.rgbe|.rw2|.srf|.srw|.svg|.svgz|.svs|.tga|.tgs|.thm|.tvg|.viff|.vtf|.wad|.wal|.wbm|.wbmp|.wmf|.wpg|.x3f|.xbm|.xcf|.xpm|.xps|.xv|.xyze') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.5.9 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$select=$select+'11'
Require ($select.Length -eq 200) '0.6.2 selection width'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.6.2/ClassicPhotoViewerSetup.exe'
    bytes=11511808
    sha256='e17aeb3c7ba556b61d5fa330007e1bcb41062aea376eaa84796b98a2c94f3ae3'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-062-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.6.2') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.6.2 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.abr|.aces|.afphoto|.ai|.ani|.anim|.arw|.ase|.aseprite|.astc|.avif|.avifs|.basis|.blp|.bpg|.cbr|.cbz|.cdr|.cin|.clip|.cpt|.cr2|.cr3|.crw|.cut|.czi|.dcm|.dcr|.dcx|.dicom|.djv|.djvu|.dng|.dpx|.emf|.eps|.epsf|.exr|.fax|.fb2|.fff|.flc|.fli|.flif|.fpx|.g3|.gbr|.geotif|.geotiff|.gih|.gpr|.hdr|.hif|.ico|.iff|.iiq|.ilbm|.ima|.img|.insp|.j2k|.jb2|.jbg|.jbig|.jbig2|.jfi|.jhc|.jif|.jls|.jng|.jp2|.jpf|.jpg|.jph|.jpm|.jps|.jpx|.jxl|.jxr|.jxs|.kdc|.kra|.ktx|.ktx2|.lbm|.lottie|.lsm|.mac|.macp|.map|.mdc|.mj2|.mjp2|.mng|.mos|.mpo|.mrc|.mrcs|.mrw|.nef|.nii|.nrrd|.nrw|.ora|.orf|.ori|.otb|.oxps|.pat|.pcd|.pct|.pcx|.pdf|.pdn|.pef|.pict|.pkm|.pns|.ps|.psb|.psd|.psp|.pspimage|.pvr|.raf|.raw|.rgbe|.rw2|.srf|.srw|.svg|.svgz|.svs|.tga|.tgs|.thm|.tvg|.viff|.vtf|.wad|.wal|.wbm|.wbmp|.wmf|.wpg|.x3f|.xbm|.xcf|.xpm|.xps|.xv|.xyze') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.6.2 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.6.5/ClassicPhotoViewerSetup.exe'
    bytes=11638272
    sha256='b6a9784fb336d357a619fa8b2749ee298e6d2e2071c87990697265f5f10e587a'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-065-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.6.5') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.6.5 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.abr|.aces|.afphoto|.ai|.ani|.anim|.arw|.ase|.aseprite|.astc|.avif|.avifs|.basis|.blp|.bpg|.cbr|.cbz|.cdr|.cin|.clip|.cpt|.cr2|.cr3|.crw|.cut|.czi|.dcm|.dcr|.dcx|.dicom|.djv|.djvu|.dng|.dpx|.emf|.eps|.epsf|.exr|.fax|.fb2|.fff|.flc|.fli|.flif|.fpx|.g3|.gbr|.geotif|.geotiff|.gih|.gpr|.hdr|.hif|.ico|.iff|.iiq|.ilbm|.ima|.img|.insp|.j2k|.jb2|.jbg|.jbig|.jbig2|.jfi|.jhc|.jif|.jls|.jng|.jp2|.jpf|.jpg|.jph|.jpm|.jps|.jpx|.jxl|.jxr|.jxs|.kdc|.kra|.ktx|.ktx2|.lbm|.lottie|.lsm|.mac|.macp|.map|.mdc|.mj2|.mjp2|.mng|.mos|.mpo|.mrc|.mrcs|.mrw|.nef|.nii|.nrrd|.nrw|.ora|.orf|.ori|.otb|.oxps|.pat|.pcd|.pct|.pcx|.pdf|.pdn|.pef|.pict|.pkm|.pns|.ps|.psb|.psd|.psp|.pspimage|.pvr|.raf|.raw|.rgbe|.rw2|.srf|.srw|.svg|.svgz|.svs|.tga|.tgs|.thm|.tvg|.viff|.vtf|.wad|.wal|.wbm|.wbmp|.wmf|.wpg|.x3f|.xbm|.xcf|.xpm|.xps|.xv|.xyze') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.6.5 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$select=$select+'11111111'
Require ($select.Length -eq 208) '0.7.7 selection width'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.6.8/ClassicPhotoViewerSetup.exe'
    bytes=11711488
    sha256='18b4c7f0ec5d558babe206daa022e54d31c4867628949311c4e468c196151ba8'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-068-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.6.8') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.6.8 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.abr|.aces|.afphoto|.ai|.ani|.anim|.arw|.ase|.aseprite|.astc|.avif|.avifs|.basis|.blp|.bpg|.cbr|.cbz|.cdr|.cin|.clip|.cpt|.cr2|.cr3|.crw|.cut|.czi|.dcm|.dcr|.dcx|.dicom|.djv|.djvu|.dng|.dpx|.emf|.eps|.epsf|.exr|.fax|.fb2|.fff|.flc|.fli|.flif|.fpx|.g3|.gbr|.geotif|.geotiff|.gih|.gpr|.hdr|.hif|.icb|.ico|.iff|.iiq|.ilbm|.ima|.img|.insp|.j2k|.jb2|.jbg|.jbig|.jbig2|.jfi|.jhc|.jif|.jls|.jng|.jp2|.jpf|.jpg|.jph|.jpm|.jps|.jpx|.jxl|.jxr|.jxs|.kdc|.kra|.ktx|.ktx2|.lbm|.lottie|.lsm|.mac|.macp|.map|.mdc|.mj2|.mjp2|.mng|.mos|.mpo|.mrc|.mrcs|.mrw|.nef|.nii|.nrrd|.nrw|.ora|.orf|.ori|.otb|.oxps|.pat|.pcd|.pct|.pcx|.pdf|.pdn|.pef|.pic|.pict|.pkm|.pns|.ps|.psb|.psd|.psp|.pspimage|.pvr|.raf|.raw|.rgbe|.rla|.rpf|.rw2|.six|.sixel|.srf|.srw|.svg|.svgz|.svs|.tga|.tgs|.thm|.tvg|.vda|.viff|.vst|.vtf|.wad|.wal|.wbm|.wbmp|.wmf|.wpg|.x3f|.xbm|.xcf|.xpm|.xps|.xv|.xyze') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.6.8 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.7.1/ClassicPhotoViewerSetup.exe'
    bytes=11755008
    sha256='cb169df9c9d38e63f848b4f44dd6a6df7ef18b87096583a0e87f619732f6ae67'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-071-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.7.1') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.7.1 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.abr|.aces|.afphoto|.ai|.ani|.anim|.arw|.ase|.aseprite|.astc|.avif|.avifs|.basis|.blp|.bpg|.cbr|.cbz|.cdr|.cin|.clip|.cpt|.cr2|.cr3|.crw|.cut|.czi|.dcm|.dcr|.dcx|.dicom|.djv|.djvu|.dng|.dpx|.emf|.eps|.epsf|.exr|.fax|.fb2|.fff|.flc|.fli|.flif|.fpx|.g3|.gbr|.geotif|.geotiff|.gih|.gpr|.hdr|.hif|.icb|.ico|.iff|.iiq|.ilbm|.ima|.img|.insp|.j2k|.jb2|.jbg|.jbig|.jbig2|.jfi|.jhc|.jif|.jls|.jng|.jp2|.jpf|.jpg|.jph|.jpm|.jps|.jpx|.jxl|.jxr|.jxs|.kdc|.kra|.ktx|.ktx2|.lbm|.lottie|.lsm|.mac|.macp|.map|.mdc|.mj2|.mjp2|.mng|.mos|.mpo|.mrc|.mrcs|.mrw|.nef|.nii|.nrrd|.nrw|.ora|.orf|.ori|.otb|.oxps|.pat|.pcd|.pct|.pcx|.pdf|.pdn|.pef|.pic|.pict|.pkm|.pns|.ps|.psb|.psd|.psp|.pspimage|.pvr|.raf|.raw|.rgbe|.rla|.rpf|.rw2|.six|.sixel|.srf|.srw|.svg|.svgz|.svs|.tga|.tgs|.thm|.tvg|.vda|.viff|.vst|.vtf|.wad|.wal|.wbm|.wbmp|.wmf|.wpg|.x3f|.xbm|.xcf|.xpm|.xps|.xv|.xyze') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.7.1 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
$pin=[pscustomobject]@{
    browser_download_url='https://github.com/matedwq/Classic-Photo-Viewer-UI/releases/download/0.7.4/ClassicPhotoViewerSetup.exe'
    bytes=12082176
    sha256='102cb4124764334df6946235f1f971b84ac88a45356e64889e425a519fdb791b'
}
$handler=New-Object Net.Http.HttpClientHandler
$handler.AllowAutoRedirect=$false
$handler.UseCookies=$false
$http=New-Object Net.Http.HttpClient($handler)
$http.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-Professional-Upgrade')
$compact=Join-Path $build 'Professional-074-Setup.exe'
try { Save-CpvP6Asset $http $pin $compact } finally { $http.Dispose();$handler.Dispose() }
Run-Setup $compact ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.7.4') 'Professional baseline version'
Require (Test-Path -LiteralPath (Join-Path $custom 'ClassicPhotoViewerUninstall.exe')) '0.7.4 compact uninstaller missing'
$oldProvider=Join-Path $custom '~RF9b095471.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $oldProvider
Run-Setup $setup '--install --quiet'
Require (!(Test-Path -LiteralPath $oldProvider)) 'Old verified provider copy survived upgrade'
Check-Registration $custom
$thumbProgId='HKLM:\Software\Classes\ClassicPhotoViewer.Image\shellex\{E357FCCD-A995-4576-B01F-234630154E96}'
Require ((Get-Item -LiteralPath $thumbProgId).GetValue('') -ieq '{FD222548-4EDF-4680-8A28-354F72EFD8AD}') 'Missing ProgID thumbnail registration'
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$selectedProfessional=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($selectedProfessional | Sort-Object) -join '|') -ceq '.3fr|.abr|.aces|.afphoto|.ai|.ani|.anim|.arw|.ase|.aseprite|.astc|.avif|.avifs|.basis|.blp|.bpg|.cbr|.cbz|.cdr|.cin|.clip|.cpt|.cr2|.cr3|.crw|.cut|.czi|.dcm|.dcr|.dcx|.dicom|.djv|.djvu|.dng|.dpx|.emf|.eps|.epsf|.exr|.fax|.fb2|.fff|.flc|.fli|.flif|.fpx|.g3|.gbr|.geotif|.geotiff|.gih|.gpr|.hdr|.hif|.icb|.ico|.iff|.iiq|.ilbm|.ima|.img|.insp|.j2k|.jb2|.jbg|.jbig|.jbig2|.jfi|.jhc|.jif|.jls|.jng|.jp2|.jpf|.jpg|.jph|.jpm|.jps|.jpx|.jxl|.jxr|.jxs|.kdc|.kra|.ktx|.ktx2|.lbm|.lottie|.lsm|.mac|.macp|.map|.mdc|.mj2|.mjp2|.mng|.mos|.mpo|.mrc|.mrcs|.mrw|.nef|.nii|.nrrd|.nrw|.ora|.orf|.ori|.otb|.oxps|.pat|.pcd|.pct|.pcx|.pdf|.pdn|.pef|.pic|.pict|.pkm|.pns|.ps|.psb|.psd|.psp|.pspimage|.pvr|.raf|.raw|.rgbe|.rla|.rpf|.rw2|.six|.sixel|.srf|.srw|.svg|.svgz|.svs|.tga|.tgs|.thm|.tvg|.vda|.viff|.vst|.vtf|.wad|.wal|.wbm|.wbmp|.wmf|.wpg|.x3f|.xbm|.xcf|.xpm|.xps|.xv|.xyze') 'Camera and professional selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Professional thumbnail option must survive the Professional update'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $thumbProgId)) 'ProgID handler survived uninstall'
Require (!(Test-Path -LiteralPath $custom)) 'Upgraded install cleaned'
Write-Output '0.7.4 to 0.7.7 PASS including Unicode directory, thumbnails and exact format selection'
Run-Setup $setup ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Check-Registration $custom
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$types=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($types | Sort-Object) -join '|') -ceq '.3fr|.abr|.aces|.afphoto|.ai|.ani|.anim|.arw|.ase|.aseprite|.astc|.avif|.avifs|.basis|.blp|.bpg|.cbr|.cbz|.cdr|.cin|.clip|.cpt|.cr2|.cr3|.crw|.cut|.czi|.dcm|.dcr|.dcx|.dicom|.djv|.djvu|.dng|.dpx|.emf|.eps|.epsf|.exr|.fax|.fb2|.fff|.flc|.fli|.flif|.fpx|.g3|.gbr|.geotif|.geotiff|.gih|.gpr|.hdr|.hif|.icb|.ico|.iff|.iiq|.ilbm|.ima|.img|.insp|.j2k|.jb2|.jbg|.jbig|.jbig2|.jfi|.jhc|.jif|.jls|.jng|.jp2|.jpf|.jpg|.jph|.jpm|.jps|.jpx|.jxl|.jxr|.jxs|.kdc|.kra|.ktx|.ktx2|.lbm|.lottie|.lsm|.mac|.macp|.map|.mdc|.mj2|.mjp2|.mng|.mos|.mpo|.mrc|.mrcs|.mrw|.nef|.nii|.nrrd|.nrw|.ora|.orf|.ori|.otb|.oxps|.pat|.pcd|.pct|.pcx|.pdf|.pdn|.pef|.pic|.pict|.pkm|.pns|.ps|.psb|.psd|.psp|.pspimage|.pvr|.raf|.raw|.rgbe|.rla|.rpf|.rw2|.six|.sixel|.srf|.srw|.svg|.svgz|.svs|.tga|.tgs|.thm|.tvg|.vda|.viff|.vst|.vtf|.wad|.wal|.wbm|.wbmp|.wmf|.wpg|.x3f|.xbm|.xcf|.xpm|.xps|.xv|.xyze') 'Camera, professional and vector selections must match'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Machine COM server identity'
Run-Setup $setup '--install --quiet --directory "C:\Program Files\CPV different folder"' 2
Remove-Item -LiteralPath (Join-Path $custom 'ClassicPhotoViewer.exe')
Run-Setup $setup '--repair --quiet' 2
Run-Setup $setup '--install --quiet'
Check-Registration $custom
$note=Join-Path $custom 'user-note.txt'
[IO.File]::WriteAllText($note,'preserve me')
$known=Join-Path $custom '~RF9b095471.TMP'
$other=Join-Path $custom '~RF00000000.TMP'
Copy-Item -LiteralPath (Join-Path $custom 'ClassicPhotoThumbnail.dll') -Destination $known
[IO.File]::WriteAllText($other,'not our DLL')
$ready=Join-Path $release 'provider-ready'
Require (!(Test-Path -LiteralPath $ready)) 'Unexpected startup marker'
$hostProcess=Start-Process -FilePath (Join-Path $release 'install_windows_tests.exe') -ArgumentList '--hold-installed-provider' -PassThru
$deadline=[DateTime]::UtcNow.AddSeconds(15)
while (!(Test-Path -LiteralPath $ready) -and !$hostProcess.HasExited -and [DateTime]::UtcNow -lt $deadline) { Start-Sleep -Milliseconds 50 }
Require ((Test-Path -LiteralPath $ready) -and !$hostProcess.HasExited) 'Provider host did not start'
Run-Setup (Join-Path $custom 'ClassicPhotoViewerUninstall.exe') '--uninstall --quiet'
Require ($hostProcess.WaitForExit(15000) -and $hostProcess.ExitCode -eq 0) 'Provider host failed during uninstall'
Check-Removed
$pending=@(Get-QueuedPaths)
Require (!($pending -contains ('\??\'+(Join-Path $custom 'ClassicPhotoThumbnail.dll')))) 'Never schedule the live provider path'
foreach($dir in @(Get-ChildItem -LiteralPath $env:ProgramFiles -Directory -Force -Filter '.cpv-*')) {
    Require ($dir.Name -cmatch '^\.cpv-[0-9a-f]{32}$') 'Unexpected retirement directory'
    Require ($pending -contains ('\??\'+$dir.FullName)) 'Missing retirement directory cleanup'
    foreach($image in @(Get-ChildItem -LiteralPath $dir.FullName -Force)){
        Require ((Get-FileHash -LiteralPath $image.FullName).Hash -ceq (Get-FileHash -LiteralPath (Join-Path $release 'ClassicPhotoThumbnail.dll')).Hash) 'Retired DLL identity mismatch'
        Require ($pending -contains ('\??\'+$image.FullName)) 'Retired DLL is missing restart cleanup'
    }
}
Require (!(Test-Path -LiteralPath $known) -and [IO.File]::ReadAllText($other) -ceq 'not our DLL') 'Legacy temporary DLL cleanup must match content'
Remove-Item -LiteralPath $other
Require (([IO.File]::ReadAllText($note) -ceq 'preserve me') -and @(Get-ChildItem -LiteralPath $custom -Force).Count -eq 1) 'Preserve unrelated data'
Remove-Item -LiteralPath $note
[IO.Directory]::Delete($custom)
[ordered]@{status='PASS';revision=$env:GITHUB_SHA;version='0.7.7';scope='machine';previous_machine='0.7.4';previous_formats='0.1.1';previous_performance='0.1.0';previous_professional='0.0.9';previous_raw_recovery='0.0.8.2';previous_compatibility='0.0.8.1';previous_raw='0.0.8';previous_compact='0.0.7.4';previous_jpeg='0.0.7.3';previous_grid='0.0.7.2';previous_heic='0.0.7.1';previous_dng='0.0.7';previous_jxl='0.0.6';previous_p9='0.0.5.4';previous_ui='0.0.5.3';earlier_machine='0.0.5.2';previous='0.0.5.1';default_path=$default;custom_path=$custom;formats=$types;viewer_sha256=(Get-FileHash (Join-Path $release 'ClassicPhotoViewer.exe')).Hash;setup_sha256=(Get-FileHash $setup).Hash;thumbnail_sha256=(Get-FileHash (Join-Path $release 'ClassicPhotoThumbnail.dll')).Hash} | ConvertTo-Json | Set-Content (Join-Path $build 'machine-install.json') -Encoding UTF8
Write-Output 'Machine setup PASS including installed P6 Reload, custom Unicode path, opt-outs, selected formats, thumbnails, update, compact uninstall and preservation'
