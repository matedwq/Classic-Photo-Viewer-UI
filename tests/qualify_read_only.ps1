# Test-only. Creates an isolated fixture directory; never accepts user photo paths.
param(
    [Parameter(Mandatory=$true)][string]$BuildDirectory,
    [switch]$Acl,
    [switch]$Jpeg,
    [switch]$Progressive,
    [switch]$Multiscan,
    [switch]$Cmyk,
    [switch]$Png,
    [switch]$Apng,
    [switch]$Gif,
    [switch]$Tiff,
    [switch]$Webp,
    [switch]$Heif,
    [switch]$Avif,
    [string]$QualificationContextPath,
    [string]$QualificationContextSha256
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'qualification_context.ps1')
$requiredArtifact=''
if ($Avif) { $requiredArtifact='AVIF-real-fixtures-P3.3a2.2' }
elseif ($Heif) { $requiredArtifact='HEIF-windows-fixtures-0.0.5-RC' }
$qualification=Get-CpvQualificationContext -Path $QualificationContextPath -ExpectedSha256 $QualificationContextSha256 -RequiredArtifact $requiredArtifact
if ($Progressive -and $Multiscan) { throw 'Select one JPEG fixture mode' }
if ($Cmyk -and ($Progressive -or $Multiscan)) { throw 'Select one JPEG fixture mode' }
if ($Progressive -or $Multiscan -or $Cmyk) { $Jpeg = $true }
if (($Png -or $Apng) -and $Jpeg) { throw 'Select one fixture mode' }
if ($Png -and $Apng) { throw 'Select one PNG fixture mode' }
if ($Gif -and ($Jpeg -or $Png -or $Apng)) { throw 'Select one fixture mode' }
if ($Tiff -and ($Jpeg -or $Png -or $Apng -or $Gif)) { throw 'Select one fixture mode' }
if ($Webp -and ($Jpeg -or $Png -or $Apng -or $Gif -or $Tiff)) { throw 'Select one fixture mode' }
if ($Heif -and ($Webp -or $Tiff -or $Gif -or $Png -or $Apng -or $Jpeg)) { throw 'Select one fixture mode' }
if ($Avif -and ($Heif -or $Webp -or $Tiff -or $Gif -or $Png -or $Apng -or $Jpeg)) { throw 'Select one fixture mode' }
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
$bad = Join-Path $photos '02.bmp'
if ($Jpeg) { $first = Join-Path $photos '01.jpg'; $last = Join-Path $photos '03.JPEG'; $bad = Join-Path $photos '02.jpeg' }
if ($Png -or $Apng) { $first = Join-Path $photos '01.png'; $last = Join-Path $photos '03.PNG'; $bad = Join-Path $photos '02.png' }
if ($Gif) { $first = Join-Path $photos '01.gif'; $last = Join-Path $photos '03.GIF'; $bad = Join-Path $photos '02.gif' }
if ($Tiff) { $first = Join-Path $photos '01.tif'; $last = Join-Path $photos '03.BTF'; $bad = Join-Path $photos '02.tiff' }
if ($Webp) { $first = Join-Path $photos '01.webp'; $last = Join-Path $photos '03.WEBP'; $bad = Join-Path $photos '02.webp' }
if ($Heif) { $first = Join-Path $photos '01.heic'; $last = Join-Path $photos '03.HEIF'; $bad = Join-Path $photos '02.heic' }
if ($Avif) { $first = Join-Path $photos '01.avif'; $last = Join-Path $photos '03.AVIF'; $bad = Join-Path $photos '02.avif' }
[byte[]]$bytes = [IO.File]::ReadAllBytes($sample)
if ($bytes.Length -lt 58 -or $bytes[0] -ne 66 -or $bytes[1] -ne 77) { throw 'Invalid generated BMP fixture' }
if ($Heif -or $Avif) {
    $fixtures = if ($Avif) { Join-Path $build 'avif-real-fixtures\avif-gui' } else { Join-Path $build 'heif-windows-fixtures' }
    $fixtureFirst = if ($Avif) { '01.avif' } else { '01.heic' }
    $fixtureLast = if ($Avif) { '03.AVIF' } else { '03.HEIF' }
    $manifest = Get-Content -LiteralPath (Join-Path $fixtures 'manifest.json') -Raw | ConvertFrom-Json
    if ($manifest.revision -cne $qualification.subject_revision -or @($manifest.files).Count -ne 4) { throw 'HEIF fixture provenance mismatch' }
    foreach ($entry in $manifest.files) {
        if ($entry.name -notin @($fixtureFirst,$fixtureLast,'01.bgra','03.bgra')) { throw 'Unexpected HEIF fixture' }
        if ((Get-FileHash -LiteralPath (Join-Path $fixtures $entry.name) -Algorithm SHA256).Hash -ine $entry.sha256) { throw 'HEIF fixture hash mismatch' }
    }
    Copy-Item -LiteralPath (Join-Path $fixtures $fixtureFirst) -Destination $first
    Copy-Item -LiteralPath (Join-Path $fixtures $fixtureLast) -Destination $last
    Copy-Item -LiteralPath (Join-Path $fixtures '01.bgra') -Destination $reports
    Copy-Item -LiteralPath (Join-Path $fixtures '03.bgra') -Destination $reports
    [byte[]]$badBrand = if ($Avif) { @(97,118,105,102) } else { @(104,101,105,99) }
    [IO.File]::WriteAllBytes($bad,([byte[]]@(0,0,0,16,102,116,121,112)+$badBrand+[byte[]]@(0,0,0,0)))
    [IO.File]::WriteAllBytes((Join-Path $photos '04.bmp'),$bytes)
    [IO.File]::WriteAllBytes((Join-Path $photos '05.jpg'),[IO.File]::ReadAllBytes((Join-Path $build 'jpeg-wic\3.jpg')))
} elseif ($Webp) {
    # Independently qualified 2x2 VP8L constant straight BGRA (10,20,30,128).
    # Hand-assembled ANMF with 6x4 canvas, two offset rectangles, 30/40ms.
    [IO.File]::WriteAllBytes($first,[byte[]]@(82,73,70,70,136,0,0,0,87,69,66,80,86,80,56,88,10,0,0,0,18,0,0,0,5,0,0,3,0,0,65,78,73,77,6,0,0,0,9,8,7,6,0,0,65,78,77,70,42,0,0,0,0,0,0,0,0,0,1,0,0,1,0,0,30,0,0,2,86,80,56,76,17,0,0,0,47,1,64,0,16,7,80,138,122,84,161,128,129,136,232,127,0,0,65,78,77,70,42,0,0,0,1,0,0,1,0,0,1,0,0,1,0,0,40,0,0,3,86,80,56,76,17,0,0,0,47,1,64,0,16,7,80,138,122,84,161,128,129,136,232,127,0,0))
    [IO.File]::WriteAllBytes($last,[byte[]]@(82,73,70,70,136,0,0,0,87,69,66,80,86,80,56,88,10,0,0,0,18,0,0,0,5,0,0,3,0,0,65,78,73,77,6,0,0,0,9,8,7,6,2,0,65,78,77,70,42,0,0,0,0,0,0,0,0,0,1,0,0,1,0,0,30,0,0,2,86,80,56,76,17,0,0,0,47,1,64,0,16,7,80,138,122,84,161,128,129,136,232,127,0,0,65,78,77,70,42,0,0,0,1,0,0,1,0,0,1,0,0,1,0,0,40,0,0,3,86,80,56,76,17,0,0,0,47,1,64,0,16,7,80,138,122,84,161,128,129,136,232,127,0,0))
    [IO.File]::WriteAllBytes($bad,[byte[]]@(82,73,70,70,4,0,0,0,87,69,66,80))
    [IO.File]::WriteAllBytes((Join-Path $photos '04.bmp'),$bytes)
    [IO.File]::WriteAllBytes((Join-Path $photos '05.webp'),[byte[]]@(82,73,70,70,30,0,0,0,87,69,66,80,86,80,56,76,17,0,0,0,47,1,64,0,16,7,80,138,122,84,161,128,129,136,232,127,0,0))
    [IO.File]::WriteAllBytes((Join-Path $photos '06.webp'),[byte[]]@(82,73,70,70,86,0,0,0,87,69,66,80,86,80,56,88,10,0,0,0,18,0,0,0,5,0,0,3,0,0,65,78,73,77,6,0,0,0,9,8,7,6,0,0,65,78,77,70,42,0,0,0,0,0,0,0,0,0,1,0,0,1,0,0,30,0,0,2,86,80,56,76,17,0,0,0,47,1,64,0,16,7,80,138,122,84,161,128,129,136,232,127,0,0))
    [IO.File]::WriteAllBytes((Join-Path $photos '07.gif'),[byte[]]@(71,73,70,56,55,97,1,0,1,0,128,0,0,41,23,17,0,0,0,44,0,0,0,0,1,0,1,0,0,2,2,68,1,0,59))
} elseif ($Tiff) {
    # Independently constructed 9x5 straight RGBA classic TIFF, and 5x9
    # BigTIFF with orientation 6; both display as 9x5, distinct pixels.
    [IO.File]::WriteAllBytes($first,[Convert]::FromBase64String('SUkqAAgAAAAMAAABBAABAAAACQAAAAEBBAABAAAABQAAAAIBAwAEAAAAngAAAAMBAwABAAAAAQAAAAYBAwABAAAAAgAAABEBBAABAAAApgAAABIBAwABAAAAAQAAABUBAwABAAAABAAAABYBBAABAAAABQAAABcBBAABAAAAtAAAABwBAwABAAAAAQAAAFIBAwABAAAAAgAAAAAAAAAIAAgACAAIABEpU4AYLlalHzNZyiY4XO8tPV8UNEJiOTtHZV5CTGiDSVFrqBQrV5MbMFq4IjVd3Sk6YAIwP2MnN0RmTD5JaXFFTmyWTFNvuxctW6YeMl7LJTdh8Cw8ZBUzQWc6OkZqX0FLbYRIUHCpT1VzzhovX7khNGLeKDllAy8+aCg2Q2tNPUhuckRNcZdLUnS8Uld34R0xY8wkNmbxKztpFjJAbDs5RW9gQEpyhUdPdapOVHjPVVl79A=='))
    [IO.File]::WriteAllBytes($last,[Convert]::FromBase64String('SUkrAAgAAAAQAAAAAAAAAAwAAAAAAAAAAAEEAAEAAAAAAAAABQAAAAAAAAABAQQAAQAAAAAAAAAJAAAAAAAAAAIBAwAEAAAAAAAAAAgACAAIAAgAAwEDAAEAAAAAAAAAAQAAAAAAAAAGAQMAAQAAAAAAAAACAAAAAAAAABEBEAABAAAAAAAAABABAAAAAAAAEgEDAAEAAAAAAAAABgAAAAAAAAAVAQMAAQAAAAAAAAAEAAAAAAAAABYBBAABAAAAAAAAAAkAAAAAAAAAFwEQAAEAAAAAAAAAtAAAAAAAAAAcAQMAAQAAAAAAAAABAAAAAAAAAFIBAwABAAAAAAAAAAIAAAAAAAAAAAAAAAAAAABVXXmoWF99u1thgc5eY4XhYWWJ9E5YdoNRWnqWVFx+qVdegrxaYIbPR1NzXkpVd3FNV3uEUFl/l1Nbg6pATnA5Q1B0TEZSeF9JVHxyTFaAhTlJbRQ8S3EnP011OkJPeU1FUX1gMkRq7zVGbgI4SHIVO0p2KD5MejsrP2fKLkFr3TFDb/A0RXMDN0d3FiQ6ZKUnPGi4Kj5syy1AcN4wQnTxHTVhgCA3ZZMjOWmmJjttuSk9ccw='))
    [IO.File]::WriteAllBytes($bad,[byte[]]@(73,73,43,0,8,0,0,0))
    [IO.File]::WriteAllBytes((Join-Path $photos '04.bmp'),$bytes)
    [IO.File]::WriteAllBytes((Join-Path $photos '05.jpg'),[IO.File]::ReadAllBytes((Join-Path $build 'jpeg-wic\3.jpg')))
} elseif ($Gif) {
    # Immutable fixtures shared with the independently qualified Pillow oracle.
    function Write-GifFixture([string]$path,[string]$base64,[string]$expected) {
        [IO.File]::WriteAllBytes($path,[Convert]::FromBase64String($base64))
        if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne $expected) { throw 'GIF fixture hash mismatch' }
    }
    Write-GifFixture $first 'R0lGODlhCQAHAIEAAAAAABS+UAAAAAAAACH/C05FVFNDQVBFMi4wAwEAAAAh+QQFAwAAACwAAAAACQAHAAAIFwABCBw4MIDBAAQBHERIcGHChxAjPgwIACH5BAkHAAAALAAAAQAFAAQAgQAAADJQ3AAAAAAAAAgOAAEEGBhAIEGDAxEGCAgAIfkEDQQAAAAsAgABAAQAAwCBAAAAFL5QAAAAAAAACAgAAwgcSFBgQAAh+QQFCgAAACwCAAEABQAEAIEAAAAyUNwAAAAAAAAIDgABBBgYQCBBgwMRBggIADs=' '800f2da0e71faba5e02aa2dbf60654f500514d02ff6e0a50e9a7e348b4490913'
    Write-GifFixture $last 'R0lGODlhCQAHAIEBANwyRhS+UAAAAAAAACH/C05FVFNDQVBFMi4wAwECAAAh+QQEAwAAACwAAAAACQAHAAAIFwABCBw4MIDBAAQBHERIcGHChxAjPgwIACH5BAkHAAIALAAAAQAFAAQAgdwyRjJQ3AAAAAAAAAgPAAEEGBhAIEGDAwUQDBAQACH5BAwEAAAALAAAAAAJAAcAgdwyRhS+UAAAAAAAAAgXAAEIHEgQQICDAQoiTEhwYcGHECMSDAgAIfkEBQoAAgAsAgABAAUABACB3DJGMlDcAAAAAAAACA8AAQQYGEAgQYMDBRAMEBAAOw==' 'a05a35558faf7d4919a9a9d684aa9ce76b4c98799fc36a43be8cbfac701a742f'
    Write-GifFixture (Join-Path $photos '07.gif') 'R0lGODlhCQAHAIEBANwyRhS+UAAAAAAAACH5BAQDAAAALAAAAAAJAAcAAAgXAAEIHDgwgMEABAEcREhwYcKHECM+DAgAIfkECQcAAgAsAAABAAUABACB3DJGMlDcAAAAAAAACA8AAQQYGEAgQYMDBRAMEBAAIfkEDAQAAAAsAAAAAAkABwCB3DJGFL5QAAAAAAAACBcAAQgcSBBAgIMBCiJMSHBhwYcQIxIMCAAh+QQFCgACACwCAAEABQAEAIHcMkYyUNwAAAAAAAAIDwABBBgYQCBBgwMFEAwQEAA7' '6a7c626422dcc21677b6ef76293a91b5f73a3c58985dddca46e4b1218d7ba707'
    Write-GifFixture (Join-Path $photos '05.gif') 'R0lGODlhBwAFAIMAAAAAAB8RST4ikl0z23xEJJtVbbpmttl3/xeZkTaq2lW7I3TMbJPdtdH/RwAAAAAAACH5BAEAAAMALAAAAAAHAAUAAAgoAAEMMIBgQQMBBRAwCJCQQYIGBBAcWBCgQQEFCQBYJKBAgQABCBAEBAA7' '3e3f255856bfaf66005ec6164b6554376b9a0bc02b664bbcfa9ed5826534c69c'
    [IO.File]::WriteAllBytes($bad,[byte[]]@(71,73,70,56,57,97))
    [IO.File]::WriteAllBytes((Join-Path $photos '04.bmp'),$bytes)
    [IO.File]::WriteAllBytes((Join-Path $photos '06.apng'),[IO.File]::ReadAllBytes((Join-Path $build 'apng-frames\poster0-indexed0-adam0.png')))
} elseif ($Apng) {
    [IO.File]::WriteAllBytes($first,[IO.File]::ReadAllBytes((Join-Path $build 'apng-frames\poster0-indexed0-adam0.png')))
    [IO.File]::WriteAllBytes($last,[IO.File]::ReadAllBytes((Join-Path $build 'apng-frames\poster1-indexed1-adam1.png')))
    [IO.File]::WriteAllBytes((Join-Path $photos '05.APNG'),[IO.File]::ReadAllBytes((Join-Path $build 'apng-frames\poster0-indexed0-adam0.png')))
    [IO.File]::WriteAllBytes($bad,[byte[]]@(137,80,78,71,13,10,26,10))
    [IO.File]::WriteAllBytes((Join-Path $photos '04.bmp'),$bytes)
} elseif ($Png) {
    [IO.File]::WriteAllBytes($first,[IO.File]::ReadAllBytes((Join-Path $build 'png-static-wic\type6-depth8-trns0-adam0.png')))
    [IO.File]::WriteAllBytes($last,[IO.File]::ReadAllBytes((Join-Path $build 'png-static-wic\type3-depth4-trns1-adam1.png')))
    [IO.File]::WriteAllBytes($bad,[byte[]]@(137,80,78,71,13,10,26,10))
    [IO.File]::WriteAllBytes((Join-Path $photos '04.bmp'),$bytes)
    [IO.File]::WriteAllBytes((Join-Path $photos '05.jpg'),[IO.File]::ReadAllBytes((Join-Path $build 'jpeg-wic\3.jpg')))
} elseif ($Jpeg) {
    # Independent WIC encoder outputs, generated by the preceding oracle step.
    if ($Cmyk) {
        [IO.File]::WriteAllBytes($first,[IO.File]::ReadAllBytes((Join-Path $build 'jpeg-cmyk\0-independent.jpg')))
        [IO.File]::WriteAllBytes($last,[IO.File]::ReadAllBytes((Join-Path $build 'jpeg-cmyk\1-independent.jpg')))
    } elseif ($Multiscan) {
        [IO.File]::WriteAllBytes($first,[IO.File]::ReadAllBytes((Join-Path $build 'jpeg-multiscan\0-multiscan.jpg')))
        [IO.File]::WriteAllBytes($last,[IO.File]::ReadAllBytes((Join-Path $build 'jpeg-multiscan\2-extended.jpg')))
    } elseif ($Progressive) {
        [IO.File]::WriteAllBytes($first,[IO.File]::ReadAllBytes((Join-Path $build 'jpeg-progressive\1-progressive.jpg')))
        [IO.File]::WriteAllBytes($last,[IO.File]::ReadAllBytes((Join-Path $build 'jpeg-progressive\3-progressive.jpg')))
    } else {
        [IO.File]::WriteAllBytes($first,[IO.File]::ReadAllBytes((Join-Path $build 'jpeg-wic\3.jpg')))
        [IO.File]::WriteAllBytes($last,[IO.File]::ReadAllBytes((Join-Path $build 'jpeg-wic\8.jpg')))
    }
    [IO.File]::WriteAllBytes((Join-Path $photos '04.bmp'),$bytes)
    [IO.File]::WriteAllBytes($bad,[byte[]]@(255,216,255,217))
} else {
    [IO.File]::WriteAllBytes($first,$bytes)
    # Change a pixel, preserving structure and metadata. Only generated fixtures.
    $offset = [BitConverter]::ToUInt32($bytes,10)
    if ($offset -ge $bytes.Length) { throw 'Invalid fixture pixel offset' }
    $bytes[$offset] = $bytes[$offset] -bxor 255
    [IO.File]::WriteAllBytes($last,$bytes)
    [IO.File]::WriteAllText($bad,'corrupt test fixture')
}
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
if ($Jpeg) { $artifact = Join-Path $build 'readonly-jpeg-report'; if ($Acl) { $artifact = Join-Path $build 'readonly-jpeg-acl-report' } }
if ($Progressive) { $artifact = Join-Path $build 'readonly-progressive-report'; if ($Acl) { $artifact = Join-Path $build 'readonly-progressive-acl-report' } }
if ($Multiscan) { $artifact = Join-Path $build 'readonly-multiscan-report'; if ($Acl) { $artifact = Join-Path $build 'readonly-multiscan-acl-report' } }
if ($Cmyk) { $artifact = Join-Path $build 'readonly-cmyk-report'; if ($Acl) { $artifact = Join-Path $build 'readonly-cmyk-acl-report' } }
if ($Png) { $artifact = Join-Path $build 'readonly-png-report'; if ($Acl) { $artifact = Join-Path $build 'readonly-png-acl-report' } }
if ($Apng) { $artifact = Join-Path $build 'readonly-apng-report'; if ($Acl) { $artifact = Join-Path $build 'readonly-apng-acl-report' } }
if ($Gif) { $artifact = Join-Path $build 'readonly-gif-report'; if ($Acl) { $artifact = Join-Path $build 'readonly-gif-acl-report' } }
if ($Tiff) { $artifact = Join-Path $build 'readonly-tiff-report'; if ($Acl) { $artifact = Join-Path $build 'readonly-tiff-acl-report' } }
if ($Webp) { $artifact = Join-Path $build 'readonly-webp-report'; if ($Acl) { $artifact = Join-Path $build 'readonly-webp-acl-report' } }
if ($Heif) { $artifact = Join-Path $build 'readonly-heif-report'; if ($Acl) { $artifact = Join-Path $build 'readonly-heif-acl-report' } }
if ($Avif) { $artifact = Join-Path $build 'readonly-avif-report'; if ($Acl) { $artifact = Join-Path $build 'readonly-avif-acl-report' } }
New-Item -ItemType Directory -Path $artifact -Force | Out-Null
$savedAcls = @()
$qualificationPassed=$false
$mode=$null
try {
    if ($Acl) {
        # Positive control: same token and same existing normal file/directory,
        # before adding deny rules. No actual write/delete operation.
        $control = Join-Path $reports 'access-control.txt'
        $controlMode = if ($Avif) { '--access-control-avif' } elseif ($Heif) { '--access-control-heif' } elseif ($Webp) { '--access-control-webp' } elseif ($Tiff) { '--access-control-tiff' } elseif ($Gif) { '--access-control-gif' } elseif ($Png -or $Apng) { '--access-control-png' } elseif ($Jpeg) { '--access-control-jpeg' } else { '--access-control' }
        $p = Start-Process -FilePath $probe -WorkingDirectory $reports -ArgumentList @($controlMode,('"' + $photos + '"'),('"' + $control + '"')) -Wait -PassThru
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
    if ($Jpeg) { $mode = if ($Acl) { '--readonly-jpeg-acl' } else { '--readonly-jpeg' } }
    if ($Progressive) { $mode = if ($Acl) { '--readonly-progressive-acl' } else { '--readonly-progressive' } }
    if ($Multiscan) { $mode = if ($Acl) { '--readonly-multiscan-acl' } else { '--readonly-multiscan' } }
    if ($Cmyk) { $mode = if ($Acl) { '--readonly-cmyk-acl' } else { '--readonly-cmyk' } }
    if ($Png) { $mode = if ($Acl) { '--readonly-png-acl' } else { '--readonly-png' } }
    if ($Apng) { $mode = if ($Acl) { '--readonly-apng-acl' } else { '--readonly-apng' } }
    if ($Gif) { $mode = if ($Acl) { '--readonly-gif-acl' } else { '--readonly-gif' } }
    if ($Tiff) { $mode = if ($Acl) { '--readonly-tiff-acl' } else { '--readonly-tiff' } }
    if ($Webp) { $mode = if ($Acl) { '--readonly-webp-acl' } else { '--readonly-webp' } }
    if ($Heif) { $mode = if ($Acl) { '--readonly-heif-acl' } else { '--readonly-heif' } }
    if ($Avif) { $mode = if ($Acl) { '--readonly-avif-acl' } else { '--readonly-avif' } }
    $p = Start-Process -FilePath $probe -WorkingDirectory $reports -ArgumentList @($mode,('"' + $photos + '"'),('"' + $report + '"')) -Wait -PassThru
    if (Test-Path -LiteralPath $report) { Get-Content -LiteralPath $report }
    if ($p.ExitCode -ne 0) { throw "Read-only operation probe failed: $($p.ExitCode)" }
    if ($Tiff -or $Webp -or $Heif -or $Avif) {
        # Test-only Win32 enumeration on the runner's own window station/desktop.
        # Process.MainWindowHandle ignores invisible/owned windows and can
        # miss a real top-level viewer in a noninteractive runner session.
        if (-not ('CpvQualificationWindows' -as [type])) {
            Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
public static class CpvQualificationWindows {
    private delegate bool EnumCallback(IntPtr hwnd, IntPtr lParam);
    [DllImport("user32.dll", SetLastError=true)]
    private static extern bool EnumWindows(EnumCallback callback, IntPtr lParam);
    [DllImport("user32.dll")]
    private static extern uint GetWindowThreadProcessId(IntPtr hwnd, out uint processId);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)]
    private static extern int GetClassName(IntPtr hwnd, StringBuilder text, int size);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)]
    private static extern int GetWindowText(IntPtr hwnd, StringBuilder text, int size);
    [DllImport("user32.dll")]
    private static extern bool IsWindowVisible(IntPtr hwnd);
    [DllImport("user32.dll", SetLastError=true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool PostMessage(IntPtr hwnd, uint msg, IntPtr wParam, IntPtr lParam);
    public sealed class Window {
        public IntPtr Handle;
        public string ClassName;
        public string Title;
        public bool Visible;
    }
    public static Window[] ForProcess(uint pid) {
        var windows = new List<Window>();
        EnumCallback cb = delegate(IntPtr hwnd, IntPtr ignored) {
            uint owner;
            GetWindowThreadProcessId(hwnd, out owner);
            if (owner == pid) {
                var cls = new StringBuilder(256);
                var title = new StringBuilder(32768);
                GetClassName(hwnd, cls, cls.Capacity);
                GetWindowText(hwnd, title, title.Capacity);
                windows.Add(new Window {Handle=hwnd, ClassName=cls.ToString(), Title=title.ToString(), Visible=IsWindowVisible(hwnd)});
            }
            return true;
        };
        if (!EnumWindows(cb, IntPtr.Zero))
            throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error());
        GC.KeepAlive(cb);
        return windows.ToArray();
    }
    public static bool Close(IntPtr hwnd, uint pid) {
        uint owner;
        GetWindowThreadProcessId(hwnd, out owner);
        return owner == pid && PostMessage(hwnd, 0x0010, IntPtr.Zero, IntPtr.Zero);
    }
}
'@
        }
        $viewer = Join-Path $build 'Release\ClassicPhotoViewer.exe'
        foreach ($path in @($first,$last)) {
            $expected = [IO.Path]::GetFileName($path) + ' - Classic Photo Viewer UI'
            $process = Start-Process -FilePath $viewer -WorkingDirectory $reports -WindowStyle Normal -ArgumentList ('"' + $path + '"') -PassThru
            try {
                $window = $null
                $clock = [Diagnostics.Stopwatch]::StartNew()
                $lastState = ''
                while ($clock.ElapsedMilliseconds -lt 15000) {
                    $process.Refresh()
                    if ($process.HasExited) { throw "Production viewer exited prematurely: $($process.ExitCode)" }
                    $windows = @([CpvQualificationWindows]::ForProcess([uint32]$process.Id))
                    $state = ($windows | ForEach-Object { "handle=$($_.Handle) class=$($_.ClassName) title='$($_.Title)' visible=$($_.Visible)" }) -join '; '
                    if ($state -cne $lastState) {
                        $diagnostic = "Production EXE PID=$($process.Id) session=$($process.SessionId): $state"
                        Add-Content -LiteralPath $report -Value $diagnostic
                        Write-Output $diagnostic
                        $lastState = $state
                    }
                    $matches = @($windows | Where-Object { $_.ClassName -ceq 'CPVNativeWindow' -and $_.Title -ceq $expected })
                    if ($matches.Count -eq 1) { $window = $matches[0]; break }
                    if ($matches.Count -gt 1) { throw 'Ambiguous production window' }
                    Start-Sleep -Milliseconds 100
                }
                if ($null -eq $window) { throw "Production viewer did not open $expected; PID=$($process.Id), session=$($process.SessionId), last windows=$lastState" }
                if (![CpvQualificationWindows]::Close($window.Handle,[uint32]$process.Id) -or !$process.WaitForExit(10000)) { throw 'Production viewer failed graceful WM_CLOSE' }
                if ($process.ExitCode -ne 0) { throw "Production viewer exit $($process.ExitCode)" }
                "Production EXE launch/close: $expected PASS" | Add-Content -LiteralPath $report
                Write-Output "Production EXE launch/close: $expected PASS"
            } finally {
                if (!$process.HasExited) { $process.Kill(); $process.WaitForExit() }
                $process.Dispose()
            }
        }
    }
    $after = @(Get-Snapshot $photos)
    $afterJson = ConvertTo-Json -InputObject $after -Depth 8
    $afterJson | Set-Content -LiteralPath (Join-Path $reports 'after.json') -Encoding UTF8
    if ($p.ExitCode -ne 0) { throw "Read-only operation probe failed: $($p.ExitCode)" }
    if ($beforeJson -cne $afterJson) { throw 'Read-only source snapshot mismatch (compare before/after JSON)' }
    Write-Output "Read-only source snapshot: $($before.Count)/$($after.Count) entries exact PASS; SHA256, size, BMP headers, attributes, creation/last-write and directory inventory unchanged"
    if ($Acl) { Write-Output 'ACL qualification: 6/6 positive and 6/6 denied access requests, 3/3 named streams SHA256/size exact, security descriptors unchanged PASS' }
    if ($Jpeg) { Write-Output 'JPEG mixed-format read-only qualification PASS (full-file SHA256 includes JPEG metadata)' }
    if ($Progressive) { Write-Output 'SOF2 progressive mixed-format read-only qualification PASS' }
    if ($Multiscan) { Write-Output 'SOF0 multiscan and SOF1 wide-DQT mixed-format read-only qualification PASS' }
    if ($Cmyk) { Write-Output 'CMYK/YCCK mixed-format read-only qualification PASS' }
    if ($Png) { Write-Output 'Static PNG and Adam7 mixed BMP/JPEG read-only and alpha painting qualification PASS' }
    if ($Webp) { Write-Output 'WebP GUI animation and strict read-only qualification PASS' }
    if ($Heif) { Write-Output 'HEIF exact raster, mixed GUI and strict read-only qualification PASS' }
    if ($Avif) { Write-Output 'AVIF exact raster, mixed GUI, Properties, Checksums and strict read-only qualification PASS' }
    Write-Output 'LastAccessTime excluded by design.'
    $qualificationPassed=$true
} finally {
    # Restore original test ACLs, directory first. Never touch any user paths.
    $restoreErrors = @()
    for ($i=$savedAcls.Count-1; $i -ge 0; $i--) {
        try { Set-Acl -LiteralPath $savedAcls[$i].Path -AclObject $savedAcls[$i].Acl -ErrorAction Stop }
        catch { $restoreErrors += $_ }
    }
    if ($qualification.continuation) {
        $identityStatus=if ($qualificationPassed -and !$restoreErrors.Count) { 'PASS' } else { 'FAIL' }
        $identity=[ordered]@{schema_version=1;status=$identityStatus;revision=$qualification.subject_revision;
            scope='gui_read_only';mode=$mode;acl=[bool]$Acl}
        Add-CpvQualificationContextFields -Report $identity -Context $qualification
        $identity | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $reports 'qualification-identity.json') -Encoding UTF8
    }
    Copy-Item -Path (Join-Path $reports '*') -Destination $artifact -Force -ErrorAction SilentlyContinue
    if ($restoreErrors.Count) { throw "Failed to restore $($restoreErrors.Count) generated fixture ACLs" }
}
