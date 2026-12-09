# Test-only. Creates an isolated fixture directory; never accepts user photo paths.
param(
    [Parameter(Mandatory=$true)][string]$BuildDirectory,
    [switch]$Acl
)
$ErrorActionPreference = 'Stop'
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$probe = Join-Path $build 'Release\cpv_visual_probe.exe'
$sample = Join-Path $build 'visual\cpv-reference-fixture.bmp'
if (!(Test-Path -LiteralPath $probe -PathType Leaf) -or !(Test-Path -LiteralPath $sample -PathType Leaf)) { throw 'Missing prior visual qualification fixture or probe' }
$root = Join-Path $build ('readonly-qualification-' + [Guid]::NewGuid().ToString('N'))
$photos = Join-Path $root 'photos'
$reports = Join-Path $root 'reports'
New-Item -ItemType Directory -Path $photos,$reports | Out-Null
$first = Join-Path $photos '01.bmp'
$last = Join-Path $photos '03.bmp'
[byte[]]$bytes = [IO.File]::ReadAllBytes($sample)
if ($bytes.Length -lt 58 -or $bytes[0] -ne 66 -or $bytes[1] -ne 77) { throw 'Invalid generated BMP fixture' }
[IO.File]::WriteAllBytes($first,$bytes)
# Change a pixel, preserving structure and metadata. Only generated fixtures.
$offset = [BitConverter]::ToUInt32($bytes,10)
if ($offset -ge $bytes.Length) { throw 'Invalid fixture pixel offset' }
$bytes[$offset] = $bytes[$offset] -bxor 255
[IO.File]::WriteAllBytes($last,$bytes)
[IO.File]::WriteAllText((Join-Path $photos '02.bmp'),'corrupt test fixture')
[IO.File]::WriteAllBytes((Join-Path $photos 'zero.bin'),[byte[]]@())
[IO.File]::WriteAllText((Join-Path $photos 'sentinel.txt'),'unrelated source folder file')
New-Item -ItemType Directory -Path (Join-Path $photos 'empty-subdir') | Out-Null
if ($Acl) {
    # Named NTFS streams on generated images only.
    Set-Content -LiteralPath $first -Stream 'CPVMetadata' -Value 'fixture metadata 01' -Encoding ASCII -NoNewline
    Set-Content -LiteralPath $last -Stream 'CPVMetadata' -Value 'fixture metadata 03' -Encoding ASCII -NoNewline
    Set-Content -LiteralPath $last -Stream 'Zone.Identifier' -Value "[ZoneTransfer]`r`nZoneId=3" -Encoding ASCII -NoNewline
}
[IO.File]::SetAttributes($first,([IO.File]::GetAttributes($first) -bor [IO.FileAttributes]::ReadOnly))
function Get-Snapshot([string]$dir) {
    $items = @(Get-Item -LiteralPath $dir -Force) + @(Get-ChildItem -LiteralPath $dir -Force -Recurse)
    foreach ($item in ($items | Sort-Object FullName)) {
        $relative = if ($item.FullName -eq $dir) { '.' } else { $item.FullName.Substring($dir.Length+1) }
        $size = $null; $hash = $null; $header = $null; $streams = @(); $sddl = $null
        if ($Acl) { $sddl = (Get-Acl -LiteralPath $item.FullName).Sddl }
        if (!$item.PSIsContainer) {
            $size = $item.Length
            $hash = (Get-FileHash -LiteralPath $item.FullName -Algorithm SHA256).Hash
            if ($Acl) {
                $streams = @(Get-Item -LiteralPath $item.FullName -Stream * | Where-Object { $_.Stream -ne ':$DATA' -and $_.Stream -ne '$DATA' } | Sort-Object Stream | ForEach-Object {
                    $stream = $_
                    [byte[]]$content = Get-Content -LiteralPath $item.FullName -Stream $stream.Stream -Encoding Byte -ReadCount 0
                    if ($null -eq $content) { $content = [byte[]]@() }
                    $sha = [Security.Cryptography.SHA256]::Create()
                    try { $digest = [BitConverter]::ToString($sha.ComputeHash($content)).Replace('-','') } finally { $sha.Dispose() }
                    if ($content.Length -ne $stream.Length) { throw 'ADS length mismatch' }
                    [ordered]@{name=$stream.Stream; size=$stream.Length; sha256=$digest}
                })
            }
            if ($item.Extension -eq '.bmp' -and $size -ge 54) {
                # Independent BMP header/metadata bytes; full SHA-256 covers all remaining data.
                $data = [IO.File]::ReadAllBytes($item.FullName)
                $sha = [Security.Cryptography.SHA256]::Create()
                try { $header = [BitConverter]::ToString($sha.ComputeHash($data,0,54)).Replace('-','') } finally { $sha.Dispose() }
            }
        }
        [ordered]@{path=$relative; directory=[bool]$item.PSIsContainer; size=$size; sha256=$hash; headerSha256=$header; attributes=[int]$item.Attributes; creationUtc=$item.CreationTimeUtc.Ticks; lastWriteUtc=$item.LastWriteTimeUtc.Ticks; streams=$streams; sddl=$sddl}
    }
}
$artifact = Join-Path $build 'readonly-report'
if ($Acl) { $artifact = Join-Path $build 'readonly-acl-report' }
New-Item -ItemType Directory -Path $artifact -Force | Out-Null
$savedAcls = @()
try {
    if ($Acl) {
        # Positive control: same token and same existing normal file/directory,
        # before adding deny rules. No actual write/delete operation.
        $control = Join-Path $reports 'access-control.txt'
        $p = Start-Process -FilePath $probe -WorkingDirectory $reports -ArgumentList @('--access-control',('"' + $photos + '"'),('"' + $control + '"')) -Wait -PassThru
        if (Test-Path -LiteralPath $control) { Get-Content -LiteralPath $control }
        if ($p.ExitCode -ne 0) { throw "ACL positive control failed: $($p.ExitCode)" }
        $sid = [Security.Principal.WindowsIdentity]::GetCurrent().User
        if ($null -eq $sid) { throw 'Cannot identify fixture runner principal' }
        $fileRights = [Security.AccessControl.FileSystemRights]::WriteData -bor [Security.AccessControl.FileSystemRights]::AppendData -bor [Security.AccessControl.FileSystemRights]::WriteAttributes -bor [Security.AccessControl.FileSystemRights]::WriteExtendedAttributes -bor [Security.AccessControl.FileSystemRights]::Delete
        $dirRights = [Security.AccessControl.FileSystemRights]::CreateFiles -bor [Security.AccessControl.FileSystemRights]::CreateDirectories -bor [Security.AccessControl.FileSystemRights]::DeleteSubdirectoriesAndFiles -bor [Security.AccessControl.FileSystemRights]::WriteAttributes -bor [Security.AccessControl.FileSystemRights]::WriteExtendedAttributes -bor [Security.AccessControl.FileSystemRights]::Delete
        $targets = @(Get-ChildItem -LiteralPath $photos -Force -Recurse) + @(Get-Item -LiteralPath $photos)
        foreach ($item in $targets) {
            $path = $item.FullName
            # Both ACL objects are fetched independently; save original for finally.
            $originalAcl = Get-Acl -LiteralPath $path
            $modifiedAcl = Get-Acl -LiteralPath $path
            $rights = if ($item.PSIsContainer) { $dirRights } else { $fileRights }
            $rule = New-Object Security.AccessControl.FileSystemAccessRule($sid, $rights, [Security.AccessControl.AccessControlType]::Deny)
            $modifiedAcl.AddAccessRule($rule)
            $savedAcls += [pscustomobject]@{Path=$path; Acl=$originalAcl}
            Set-Acl -LiteralPath $path -AclObject $modifiedAcl
        }
        Write-Output "ACL applied to $($savedAcls.Count) generated fixture entries only"
    }
    $before = @(Get-Snapshot $photos)
    if ($Acl) {
        $namedCount = 0
        foreach ($entry in $before) { $namedCount += @($entry.streams).Count }
        if ($namedCount -ne 3) { throw "Expected 3 named streams, found $namedCount" }
    }
    $beforeJson = ConvertTo-Json -InputObject $before -Depth 8
    $beforeJson | Set-Content -LiteralPath (Join-Path $reports 'before.json') -Encoding UTF8
    $report = Join-Path $reports 'operations.txt'
    $mode = if ($Acl) { '--readonly-acl' } else { '--readonly' }
    $p = Start-Process -FilePath $probe -WorkingDirectory $reports -ArgumentList @($mode,('"' + $photos + '"'),('"' + $report + '"')) -Wait -PassThru
    if (Test-Path -LiteralPath $report) { Get-Content -LiteralPath $report }
    $after = @(Get-Snapshot $photos)
    $afterJson = ConvertTo-Json -InputObject $after -Depth 8
    $afterJson | Set-Content -LiteralPath (Join-Path $reports 'after.json') -Encoding UTF8
    if ($p.ExitCode -ne 0) { throw "Read-only operation probe failed: $($p.ExitCode)" }
    if ($beforeJson -cne $afterJson) { throw 'Read-only source snapshot mismatch (compare before/after JSON)' }
    Write-Output "Read-only source snapshot: $($before.Count)/$($after.Count) entries exact PASS; SHA256, size, BMP headers, attributes, creation/last-write and directory inventory unchanged"
    if ($Acl) { Write-Output 'ACL qualification: 6/6 positive and 6/6 denied access requests, 3/3 named streams SHA256/size exact, security descriptors unchanged PASS' }
    Write-Output 'LastAccessTime excluded by design.'
} finally {
    # Restore original test ACLs, directory first. Never touch any user paths.
    $restoreErrors = @()
    for ($i=$savedAcls.Count-1; $i -ge 0; $i--) {
        try { Set-Acl -LiteralPath $savedAcls[$i].Path -AclObject $savedAcls[$i].Acl -ErrorAction Stop }
        catch { $restoreErrors += $_ }
    }
    Copy-Item -Path (Join-Path $reports '*') -Destination $artifact -Force -ErrorAction SilentlyContinue
    if ($restoreErrors.Count) { throw "Failed to restore $($restoreErrors.Count) generated fixture ACLs" }
}
