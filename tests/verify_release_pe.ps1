# Test-only: inspect production PE, not a probe or a test executable.
param([Parameter(Mandatory=$true)][string]$Exe,[Parameter(Mandatory=$true)][string]$Report,
    [string]$ExpectedVersion='', [ValidateSet('Viewer','Setup','Thumbnail','Uninstall')][string]$Role='Viewer')
if (!$ExpectedVersion) {
    $cmake=[IO.File]::ReadAllText((Join-Path (Split-Path -Parent $PSScriptRoot) 'CMakeLists.txt'))
    if ($cmake -notmatch 'project\(ClassicPhotoViewer VERSION ([0-9]+\.[0-9]+\.[0-9]+(?:\.[0-9]+)?) LANGUAGES CXX\)') { throw 'Project version not found' }
    $ExpectedVersion=$Matches[1]
}
if ($ExpectedVersion -notmatch '^[0-9]+\.[0-9]+\.[0-9]+(?:\.[0-9]+)?$') { throw 'Invalid expected version' }
$expected=[version]$ExpectedVersion
$expectedRevision=[Math]::Max(0,$expected.Revision)
$originalName=@{Viewer='ClassicPhotoViewer.exe';Setup='ClassicPhotoViewerSetup.exe';Uninstall='ClassicPhotoViewerUninstall.exe';Thumbnail='ClassicPhotoThumbnail.dll'}[$Role]
$ErrorActionPreference='Stop'
$path=(Resolve-Path -LiteralPath $Exe).Path
[byte[]]$b=[IO.File]::ReadAllBytes($path)
function U16([int]$p) { [BitConverter]::ToUInt16($b,$p) }
function U32([int]$p) { [BitConverter]::ToUInt32($b,$p) }
if ((U16 0) -ne 0x5a4d) { throw 'DOS signature' }
$pe=[int](U32 60)
if ((U32 $pe) -ne 0x4550 -or (U16 ($pe+4)) -ne 0x8664) { throw 'Not AMD64 PE' }
$opt=$pe+24
if ((U16 $opt) -ne 0x20b -or (U16 ($opt+68)) -ne 2) { throw 'Not PE32+ Windows GUI' }
$sections=U16 ($pe+6)
$sectionTable=$opt+(U16 ($pe+20))
function RvaToOffset([uint32]$rva) {
    for ($i=0;$i -lt $sections;$i++) {
        $p=$sectionTable+40*$i
        [uint64]$v=U32 ($p+12)
        [uint64]$n=U32 ($p+16)
        if ([uint64]$rva -ge $v -and [uint64]$rva -lt ($v+$n)) {
            $off=[uint64](U32 ($p+20))+[uint64]$rva-$v
            if ($off -ge $b.Length) { throw 'RVA outside file' }
            return [int]$off
        }
    }
    throw "Unmapped RVA $rva"
}
if ((U32 ($opt+108)) -lt 14) { throw 'Missing PE directories' }
$importRva=U32 ($opt+120);$importSize=U32 ($opt+124)
if (!$importRva -or $importSize -lt 20) { throw 'Missing import directory' }
if ((U32 ($opt+216)) -ne 0 -or (U32 ($opt+220)) -ne 0) { throw 'Unexpected delay-load imports' }
$imports=@();$terminated=$false
for ($i=0;$i -lt 256 -and (20*$i+20) -le $importSize;$i++) {
    $p=RvaToOffset ([uint32]($importRva+20*$i))
    $nameRva=U32 ($p+12)
    if (!$nameRva) {
        if ((U32 $p) -or (U32 ($p+4)) -or (U32 ($p+8)) -or (U32 ($p+16))) { throw 'Invalid import terminator' }
        $terminated=$true;break
    }
    $n=RvaToOffset $nameRva
    $end=$n
    while ($end -lt $b.Length -and ($end-$n) -lt 260 -and $b[$end] -ne 0) { $end++ }
    if ($end -eq $b.Length -or ($end-$n) -ge 260) { throw 'Unterminated DLL name' }
    $imports += [Text.Encoding]::ASCII.GetString($b,$n,$end-$n).ToUpperInvariant()
}
if (!$terminated -or !$imports.Count) { throw 'Import table not terminated' }
# Only Windows platform dependencies, never external codecs, WIC, GDI+ or dynamic CRT.
$allowed=@('KERNEL32.DLL','KERNELBASE.DLL','NTDLL.DLL','USER32.DLL','GDI32.DLL','SHELL32.DLL','COMDLG32.DLL','COMCTL32.DLL','ADVAPI32.DLL','OLE32.DLL','OLEAUT32.DLL','SHLWAPI.DLL','MSIMG32.DLL','UXTHEME.DLL','DWMAPI.DLL','VERSION.DLL','WINHTTP.DLL','BCRYPT.DLL')
foreach ($dll in $imports) {
    if ($dll -notin $allowed -and $dll -notmatch '^API-MS-WIN-CORE-[A-Z0-9-]+\.DLL$') { throw "Unexpected production DLL import: $dll" }
}
$exports=@()
if ($Role -eq 'Thumbnail') {
    $exportRva=U32 ($opt+112);$exportSize=U32 ($opt+116)
    if (!$exportRva -or $exportSize -lt 40) { throw 'Missing native COM exports' }
    $directory=RvaToOffset $exportRva
    $functionCount=U32 ($directory+20);$nameCount=U32 ($directory+24)
    if ($functionCount -ne 2 -or $nameCount -ne 2) { throw 'Thumbnail DLL must export exactly two COM entry points' }
    $functions=U32 ($directory+28);$names=U32 ($directory+32);$ordinals=U32 ($directory+36)
    $exportOrdinals=@()
    for ($i=0;$i -lt 2;$i++) {
        $n=RvaToOffset (U32 (RvaToOffset ([uint32]($names+4*$i))))
        $end=$n
        while ($end -lt $b.Length -and ($end-$n) -lt 80 -and $b[$end] -ne 0) { $end++ }
        if ($end -eq $b.Length -or ($end-$n) -ge 80) { throw 'Unterminated COM export name' }
        $exports += [Text.Encoding]::ASCII.GetString($b,$n,$end-$n)
        $ordinal=U16 (RvaToOffset ([uint32]($ordinals+2*$i)))
        if ($ordinal -ge $functionCount) { throw 'COM export ordinal outside function table' }
        if ($exportOrdinals -contains $ordinal) { throw 'COM exports alias the same ordinal and leave an unnamed entry' }
        $exportOrdinals += $ordinal
        $functionRva=U32 (RvaToOffset ([uint32]($functions+4*$ordinal)))
        if (!$functionRva -or ($functionRva -ge $exportRva -and [uint64]$functionRva -lt ([uint64]$exportRva+$exportSize))) { throw 'Missing or forwarded COM export' }
        [void](RvaToOffset $functionRva)
    }
    if ((($exports | Sort-Object) -join ',') -cne 'DllCanUnloadNow,DllGetClassObject') { throw 'Unexpected native COM export surface' }
}
$v=[Diagnostics.FileVersionInfo]::GetVersionInfo($path)
if ($v.FileVersion -ne $ExpectedVersion -or $v.ProductVersion -ne $ExpectedVersion -or $v.FileMajorPart -ne $expected.Major -or $v.FileMinorPart -ne $expected.Minor -or $v.FileBuildPart -ne $expected.Build -or $v.FilePrivatePart -ne $expectedRevision -or $v.ProductMajorPart -ne $expected.Major -or $v.ProductMinorPart -ne $expected.Minor -or $v.ProductBuildPart -ne $expected.Build -or $v.ProductPrivatePart -ne $expectedRevision -or $v.CompanyName -ne 'matedwq' -or $v.ProductName -ne 'Classic Photo Viewer UI' -or $v.OriginalFilename -cne $originalName) { throw "Version/role metadata mismatch: $($v.FileVersion), $($v.ProductVersion), $($v.CompanyName), $($v.ProductName), $($v.OriginalFilename)" }
$isDll=((U16 ($pe+22)) -band 0x2000) -ne 0
if ($isDll -ne ($Role -eq 'Thumbnail')) { throw 'PE application/DLL role mismatch' }
$result=[ordered]@{file=[IO.Path]::GetFileName($path);role=$Role;original_filename=$v.OriginalFilename;version=$v.FileVersion;product_version=$v.ProductVersion;author=$v.CompanyName;architecture='AMD64';pe='PE32+';subsystem='Windows GUI';bytes=$b.Length;sha256=(Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash;imports=@($imports|Sort-Object -Unique);exports=@($exports|Sort-Object);delay_imports=0;status='PASS'}
$result|ConvertTo-Json -Depth 4|Set-Content -LiteralPath $Report -Encoding UTF8
Write-Output ("Release candidate PE: version {0}; AMD64 PE32+ GUI; {1} bytes; imports {2}; PASS" -f $v.FileVersion,$b.Length,($imports -join ', '))
