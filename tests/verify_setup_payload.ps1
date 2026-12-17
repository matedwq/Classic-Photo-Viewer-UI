# Read-only execution of the production Setup identity report, bounded on PS5.1.
param([Parameter(Mandatory=$true)][string]$BuildDirectory)
$ErrorActionPreference='Stop'
$build=(Resolve-Path -LiteralPath $BuildDirectory).Path
$setup=Join-Path $build 'Release\ClassicPhotoViewerSetup.exe'
$viewer=Join-Path $build 'Release\ClassicPhotoViewer.exe'
$uninstall=Join-Path $build 'Release\ClassicPhotoViewerUninstall.exe'
& (Join-Path $PSScriptRoot 'verify_release_pe.ps1') -Exe $uninstall -Report (Join-Path $build 'uninstall-pe.json') -Role Uninstall
if (!$?) { throw 'Uninstaller PE failed' }
$thumbnail=Join-Path $build 'Release\ClassicPhotoThumbnail.dll'
$report=Join-Path $build 'setup-payload.json'
$info=New-Object System.Diagnostics.ProcessStartInfo
$info.FileName=$setup
$info.Arguments='--verify-package --quiet'
$info.WorkingDirectory=Split-Path -Parent $setup
$info.UseShellExecute=$false
$info.CreateNoWindow=$true
$info.RedirectStandardOutput=$true
$info.RedirectStandardError=$true
$process=New-Object System.Diagnostics.Process
$process.StartInfo=$info
try {
    if (!$process.Start()) { throw 'Native Setup verification did not start' }
    $retainedHandle=$process.Handle
    $stdout=$process.StandardOutput.ReadToEndAsync()
    $stderr=$process.StandardError.ReadToEndAsync()
    if (!$process.WaitForExit(45000)) {
        $process.Kill()
        [void]$process.WaitForExit(5000)
        throw 'Native Setup verification exceeded 45 seconds'
    }
    $text=$stdout.GetAwaiter().GetResult()
    $errorText=$stderr.GetAwaiter().GetResult()
    if ($process.ExitCode -ne 0) { throw "Native Setup verification failed ($($process.ExitCode)): $errorText" }
    $payload=$text | ConvertFrom-Json
    $viewerHash=(Get-FileHash -LiteralPath $viewer -Algorithm SHA256).Hash
    $setupHash=(Get-FileHash -LiteralPath $setup -Algorithm SHA256).Hash
    $thumbnailHash=(Get-FileHash -LiteralPath $thumbnail -Algorithm SHA256).Hash
    $version=[Diagnostics.FileVersionInfo]::GetVersionInfo($viewer).FileVersion
    if ($payload.viewer_sha256 -ine $viewerHash -or $payload.setup_sha256 -ine $setupHash -or
        $payload.viewer_bytes -ne (Get-Item -LiteralPath $viewer).Length -or
        $payload.uninstall_sha256 -ine (Get-FileHash -LiteralPath $uninstall -Algorithm SHA256).Hash -or
        $payload.uninstall_bytes -ne (Get-Item -LiteralPath $uninstall).Length -or
        $payload.uninstall_bytes -ge 1MB -or
        $payload.setup_bytes -ne (Get-Item -LiteralPath $setup).Length -or
        $payload.thumbnail_sha256 -ine $thumbnailHash -or $payload.thumbnail_bytes -ne (Get-Item -LiteralPath $thumbnail).Length -or
        $payload.version -cne $version) {
        throw 'Setup contains a different viewer, version or package identity'
    }
    [IO.File]::WriteAllText($report,$text,(New-Object Text.UTF8Encoding($false)))
    Write-Output $text
} finally {
    $process.Dispose()
}
