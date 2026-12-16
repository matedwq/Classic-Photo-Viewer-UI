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
    Require ((Get-ItemPropertyValue -LiteralPath $remove -Name DisplayVersion) -ceq '0.0.5.3') 'Machine uninstall entry version'
    Require (!(Test-Path -LiteralPath $user)) 'Unexpected user installation'
    Assert-Binary $root 'ClassicPhotoViewer.exe'
    Assert-Binary $root 'ClassicPhotoViewerSetup.exe'
}
function Check-Removed {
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
Require ($LASTEXITCODE -eq 0) 'Installed P6 Reload to P7 machine migration failed'
Check-Registration $default
Assert-NoRelay
Require (!(Test-Path -LiteralPath (Join-Path $legacy 'ClassicPhotoViewer.exe'))) 'Prior P6 copy remained'
Require (!(Test-Path -LiteralPath $class) -and !(Test-Path -LiteralPath ($machine+'\Capabilities'))) 'P6 opt-outs must persist'
Run-Setup (Join-Path $default 'ClassicPhotoViewerSetup.exe') '--uninstall --quiet'
Check-Removed
Require (!(Test-Path -LiteralPath $default)) 'Default directory not removed'
$select='010000000000001'
Run-Setup $setup ('--install --quiet --directory "'+$custom+'" --formats '+$select+' --thumbnails')
Check-Registration $custom
Assert-Binary $custom 'ClassicPhotoThumbnail.dll'
$types=(Get-Item -LiteralPath ($machine+'\Capabilities\FileAssociations')).GetValueNames()
Require ((($types | Sort-Object) -join '|') -ceq '.avif|.jpg') 'JPG/AVIF selection must exclude JPEG and all other extensions'
Require ((Get-Item -LiteralPath ($class+'\InprocServer32')).GetValue('') -ieq (Join-Path $custom 'ClassicPhotoThumbnail.dll')) 'Machine COM server identity'
Run-Setup $setup '--install --quiet --directory "C:\Program Files\CPV different folder"' 2
Remove-Item -LiteralPath (Join-Path $custom 'ClassicPhotoViewer.exe')
Run-Setup $setup '--repair --quiet'
Check-Registration $custom
$note=Join-Path $custom 'user-note.txt'
[IO.File]::WriteAllText($note,'preserve me')
Run-Setup $setup '--uninstall --quiet'
Check-Removed
Require (([IO.File]::ReadAllText($note) -ceq 'preserve me') -and @(Get-ChildItem -LiteralPath $custom -Force).Count -eq 1) 'Preserve unrelated data'
Remove-Item -LiteralPath $note
[IO.Directory]::Delete($custom)
[ordered]@{status='PASS';revision=$env:GITHUB_SHA;version='0.0.5.3';scope='machine';previous='0.0.5.1';default_path=$default;custom_path=$custom;formats=$types;viewer_sha256=(Get-FileHash (Join-Path $release 'ClassicPhotoViewer.exe')).Hash;setup_sha256=(Get-FileHash $setup).Hash;thumbnail_sha256=(Get-FileHash (Join-Path $release 'ClassicPhotoThumbnail.dll')).Hash} | ConvertTo-Json | Set-Content (Join-Path $build 'machine-install.json') -Encoding UTF8
Write-Output 'Machine setup PASS including installed P6 Reload, custom Unicode path, opt-outs, selected formats, thumbnails, repair, uninstall and preservation'
