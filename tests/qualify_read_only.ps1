# Test-only. Creates an isolated fixture directory; never accepts user photo paths.
param(
    [Parameter(Mandatory=$true)][string]$BuildDirectory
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
[IO.File]::SetAttributes($first,([IO.File]::GetAttributes($first) -bor [IO.FileAttributes]::ReadOnly))
function Get-Snapshot([string]$dir) {
    $items = @(Get-Item -LiteralPath $dir -Force) + @(Get-ChildItem -LiteralPath $dir -Force -Recurse)
    foreach ($item in ($items | Sort-Object FullName)) {
        $relative = if ($item.FullName -eq $dir) { '.' } else { $item.FullName.Substring($dir.Length+1) }
        $size = $null; $hash = $null; $header = $null
        if (!$item.PSIsContainer) {
            $size = $item.Length
            $hash = (Get-FileHash -LiteralPath $item.FullName -Algorithm SHA256).Hash
            if ($item.Extension -eq '.bmp' -and $size -ge 54) {
                # Independent BMP header/metadata bytes; full SHA-256 covers all remaining data.
                $data = [IO.File]::ReadAllBytes($item.FullName)
                $sha = [Security.Cryptography.SHA256]::Create()
                try { $header = [BitConverter]::ToString($sha.ComputeHash($data,0,54)).Replace('-','') } finally { $sha.Dispose() }
            }
        }
        [ordered]@{path=$relative; directory=[bool]$item.PSIsContainer; size=$size; sha256=$hash; headerSha256=$header; attributes=[int]$item.Attributes; creationUtc=$item.CreationTimeUtc.Ticks; lastWriteUtc=$item.LastWriteTimeUtc.Ticks}
    }
}
$before = @(Get-Snapshot $photos)
$beforeJson = ConvertTo-Json -InputObject $before -Depth 4
$beforeJson | Set-Content -LiteralPath (Join-Path $reports 'before.json') -Encoding UTF8
$report = Join-Path $reports 'operations.txt'
$p = Start-Process -FilePath $probe -WorkingDirectory $reports -ArgumentList @('--readonly',('"' + $photos + '"'),('"' + $report + '"')) -Wait -PassThru
if (Test-Path -LiteralPath $report) { Get-Content -LiteralPath $report }
$after = @(Get-Snapshot $photos)
$afterJson = ConvertTo-Json -InputObject $after -Depth 4
$afterJson | Set-Content -LiteralPath (Join-Path $reports 'after.json') -Encoding UTF8
$changed = $beforeJson -cne $afterJson
# Preserve reports outside the photographed directory, even on failure.
$artifact = Join-Path $build 'readonly-report'
New-Item -ItemType Directory -Path $artifact -Force | Out-Null
Copy-Item -Path (Join-Path $reports '*') -Destination $artifact -Force
if ($p.ExitCode -ne 0) { throw "Read-only operation probe failed: $($p.ExitCode)" }
if ($changed) { throw 'Read-only source snapshot mismatch (compare before/after JSON)' }
Write-Output "Read-only source snapshot: $($before.Count)/$($after.Count) entries exact PASS; SHA256, size, BMP headers, attributes, creation/last-write and directory inventory unchanged"
Write-Output 'LastAccessTime excluded by design; ACL deny-write/delete and ADS qualification are next.'
