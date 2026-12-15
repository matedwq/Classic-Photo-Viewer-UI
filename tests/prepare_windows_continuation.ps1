# Capture and verify the exact original EXE before continuing the unexecuted
# Windows qualification gates. This script never changes reserved GITHUB_* values.
[CmdletBinding()]
param([Parameter(Mandatory=$true)][ValidateSet('Capture','Restore','Verify','Finalize')][string]$Phase)
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
$repository='matedwq/Classic-Photo-Viewer-UI'
$subject='b8a8989d97452575c0f789f05d8ec92d5fe2b728d379b852f08a4a7401bc6888'
$originalRun='49601673456'
$originalAttempt='1'
$linuxJob='152746390477'
$windowsJob='152775547605'
$exeHash='d28a61d24a8f77394aab5941b76f0b205e24a72ea84e4cd11f196764c66caa87'
$exeBytes=1892864
$sourceFiles=267
$manifestHash='9320e8a85771692ed54f01f38348845ac666372e64ab9218196a2fe734c36720'
$candidateHash='85a186450187d1776bc1513000b1eafca851f432baed84a2493ceba2aa045582'
$releasePeHash='c010e2058c9185874e9731154010d54eb11354077a8b94b4132f0d019dcc25e2'
$inputRunId='49617906930'
$inputRevision='3756a7ec71b6c148bc131a5992c86ae73f110e1db5f39985e705ecaf5a6570a6'
$inputJobId='152804834425'
$inputArtifactId='16917221281'
$inputSha='8ebc2790722d925cc60b03a1b1fac19311844325851e969ab5c81041149cc41f'
$runnerName='windows10-builder-01-cpv'
$workflow='.github/workflows/release-0.0.5-windows-continuation.yml'
$originalHarness='fd9fdff28731560a3e00b0cb27725b998d907c32caaf385bb50a8e250a1c7c57'
$numericFix='c3ac72f4cabdc393ca695b4349d613b79f9e2df56dfe8ff6d740c9e1f0d9caa8'
$inspectionOriginalHash='53044b2f2de575129f4564e5fdc2d2ad428ddcc47c9974e17e0fc888fb99674b'
$inspectionGeneratedHash='5774eff4f7c34c4b37a6818f68d3f166a9bae9ec26bc0a3a70cd15c8853b3a61'
$inspectionCmakeHash='97e04cf3bdbdbc9643b91bb06f65ed4e1e92bf38b01d683b68bf1bf6159f40aa'
$inspectionAuditHash='2f14176bb88b2513c68999a9e17dcc000d9c3b2b90e21c5eff66139f718f4e35'
$inspectionPropertyNames=@(
    '1-baseline.jpg.wrong','1-progressive.jpg.wrong','apng.wrong','avif-direct.wrong','avif-grid.wrong',
    'bigtiff-b.wrong','bigtiff-l.wrong','bmp.wrong','canon-bad-offset.wrong','canon-foreign.wrong',
    'canon-precedence.wrong','canon-valid.wrong','gif-animation.wrong','heif-direct.wrong','heif-grid.wrong',
    'interlaced87a.wrong','png-exif.wrong','png-malformed-exif.wrong','png-rgba16.wrong','tiff-be.wrong',
    'tiff-le.wrong','transparent89a.wrong','webp-lossless-0.wrong','webp-lossless-1.wrong','webp-lossy.wrong'
)
$inspectionDigestNames=@(($inspectionPropertyNames+@('large-gui.bmp')) | Sort-Object)
$inspectionTsvs=@(
    [pscustomobject]@{corpus='expect.tsv';evidence='inspection-expect.tsv';sha256='bffd34d336f06936c554b61ecd12a97f38b602b830fa2424905404e14ce15d1e';bytes=9876;rows=264;fields=3},
    [pscustomobject]@{corpus='sha256.tsv';evidence='inspection-source-sha256.tsv';sha256='ac760622c89fa28d9e17560afcbacd4632989a073855c93575ef7e65eb8c6f21';bytes=2161;rows=26;fields=2},
    [pscustomobject]@{corpus='gui-digests.tsv';evidence='inspection-gui-digests.tsv';sha256='ae7ef7bc3261b86cb4404b2d9637a2811e31eedda6762da2cc33a88823d9a31b';bytes=12409;rows=182;fields=3}
)

$utf8=New-Object Text.UTF8Encoding($false)
$scriptPaths=@(
    'tests/prepare_windows_continuation.ps1',
    'tests/qualification_context.ps1',
    'tests/avif_performance_numeric_tests.ps1',
    'tests/avif_performance_windows.ps1',
    'tests/verify_checksums_windows.ps1',
    'tests/qualify_file_checksums.ps1',
    'tests/verify_heif_performance_windows.ps1',
    'tests/qualify_read_only.ps1'
)
$prefixGates=@(
    'Verify embedded graphics and independent WIC pixels',
    'Render visual qualification captures',
    'Strict read-only source qualification',
    'NTFS ACL and alternate-stream qualification',
    'Test native decoder',
    'Independent real AVIF same-run container qualification (Windows)',
    'Native AVIF production dispatch qualification (Windows)'
)
$tailGates=@(
    'Native AVIF 4K and 12MP performance qualification (Windows)',
    'Independent native file checksum oracle (Windows)',
    'Native file checksum large stream and ACL qualification',
    'Independent WIC JPEG oracle',
    'JPEG mixed-format read-only qualification',
    'JPEG NTFS ACL and ADS qualification',
    'Independent progressive JPEG WIC oracle',
    'Progressive JPEG mixed-format read-only qualification',
    'Progressive JPEG NTFS ACL and ADS qualification',
    'Independent sequential multiscan WIC oracle',
    'Independent extended sequential WIC oracle',
    'Multiscan and SOF1 mixed-format read-only qualification',
    'Multiscan and SOF1 NTFS ACL and ADS qualification',
    'Export CMYK YCCK analytical fixtures',
    'Independent CMYK YCCK pixel reference',
    'CMYK YCCK mixed-format read-only qualification',
    'CMYK YCCK NTFS ACL and ADS qualification',
    'Native IDCT parity and benchmark',
    'Native YCbCr color parity and benchmark',
    'Independent large JPEG WIC oracle',
    'Full JPEG decode scalar AVX2 parity and benchmark',
    'Independent static PNG Adam7 WIC oracle',
    'Static PNG mixed-format read-only and alpha qualification',
    'Static PNG NTFS ACL and ADS qualification',
    'APNG frame decoder fixture export',
    'APNG GUI timing and read-only qualification',
    'APNG GUI timing NTFS ACL and ADS qualification',
    'GIF GUI timing and read-only qualification',
    'GIF GUI timing NTFS ACL and ADS qualification',
    'TIFF baseline fixture export',
    'Independent WIC TIFF baseline decoder',
    'TIFF and BigTIFF GUI read-only qualification',
    'TIFF and BigTIFF GUI NTFS ACL and ADS qualification',
    'WebP GUI timing and read-only qualification',
    'WebP GUI NTFS ACL and ADS qualification',
    'Verify x64 PE architecture',
    'Release candidate PE version and native import qualification',
    'Verify original icon payload',
    'HEIF GUI strict read-only qualification',
    'HEIF GUI NTFS denied write ACL and ADS qualification',
    'AVIF GUI strict read-only qualification',
    'AVIF GUI NTFS denied write ACL and ADS qualification',
    'Windows HEIF production performance baseline',
    'Independent native properties same-run fixture qualification (Windows)'
)
$fixtures=@(
    [pscustomobject]@{id='16911607753';name='AVIF-performance-fixtures-0.0.5-RC';sha256='46d8e51ac21933f5c3b377931d130c4c6a0079bc61befe990f4752427c79fb73';directory='avif-performance-fixtures'},
    [pscustomobject]@{id='16910424668';name='Checksum-fixtures-0.0.5-RC';sha256='c13b5e3f19176c1b36da0fe7c2accc77e2327014270e6ce1e0a421400a011334';directory='checksum-fixtures'},
    [pscustomobject]@{id='16912191417';name='HEIF-windows-fixtures-0.0.5-RC';sha256='52b81021c631dae7dd8b42b7594b9e7d204282c0a9830c874c2e543830346d0a';directory='heif-windows-fixtures'},
    [pscustomobject]@{id='16911381536';name='AVIF-real-fixtures-P3.3a2.2';sha256='501414c093f78b7461db7284d43d9c17dff8fe3430dab9a0b56377c121332ea2';directory='avif-real-fixtures'},
    [pscustomobject]@{id='16914410320';name='HEIF-performance-fixtures-0.0.5-RC';sha256='7ae84eb421e56b6bfad25affd53c758519eab6011b0b0a2ce7966b13c14044bc';directory='heif-performance-fixtures'},
    [pscustomobject]@{id='16914015750';name='Properties-corpus-Linux-0.0.5-RC';sha256='962ebb5f7db2e0b879d455ec74caf735e01c96458070e354ba67a6d867f1fbd3';directory='properties-corpus'}
)
if ($env:GITHUB_REPOSITORY -cne $repository -or $env:GITHUB_SHA -cnotmatch '^[a-f0-9]{64}$' -or
    $env:GITHUB_RUN_ID -cnotmatch '^[1-9][0-9]*$' -or $env:GITHUB_RUN_ATTEMPT -cnotmatch '^[1-9][0-9]*$' -or
    $env:RUNNER_NAME -cne $runnerName -or [string]::IsNullOrEmpty($env:CPV_TOKEN) -or $env:CPV_TOKEN -match '[\r\n]') {
    throw 'Pinned repository, runner and actual workflow identity are required'
}
Write-Output "::add-mask::$env:CPV_TOKEN"
$workspace=(Resolve-Path -LiteralPath $env:GITHUB_WORKSPACE).Path
$control=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$suffix=$env:GITHUB_RUN_ID+'-'+$env:GITHUB_RUN_ATTEMPT
$source=Join-Path $workspace ('continuation-source-'+$suffix)
$capture=Join-Path $workspace ('continuation-capture-'+$suffix)
$evidence=Join-Path $workspace ('continuation-evidence-'+$suffix)
$ledgerPath=Join-Path $evidence 'qualification-continuation.json'
$contextPath=Join-Path $evidence 'qualification-context.json'
$apiRoot=[uri]$env:GITHUB_API_URL
$server=[uri]$env:GITHUB_SERVER_URL
if ($apiRoot.Scheme -cne 'https' -or $server.Scheme -cne 'https' -or $apiRoot.UserInfo -or $server.UserInfo) { throw 'HTTPS GitHub endpoints required' }
$api=$apiRoot.AbsoluteUri.TrimEnd('/')+'/repos/'+$repository
$remote=$server.AbsoluteUri.TrimEnd('/')+'/'+$repository+'.git'
$headers=@{Authorization="Bearer $env:CPV_TOKEN";Accept='application/vnd.github+json';'X-GitHub-Api-Version'='2022-11-28'}
function Digest([string]$path) { (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant() }
function Bytes-Hash([byte[]]$bytes) {
    $hash=[Security.Cryptography.SHA256]::Create()
    try { return ([BitConverter]::ToString($hash.ComputeHash($bytes))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
}
function Write-Json([string]$path,$value) {
    [IO.File]::WriteAllText($path,(ConvertTo-Json -InputObject $value -Depth 20)+[char]10,$utf8)
}
function Inspection-Cmake {
    $text=@'
# Diagnostic-only copy: the two Properties corpus cardinality checks use 25/26.
# The original production sources and ClassicPhotoViewer target are unchanged.
if(NOT PROJECT_NAME STREQUAL "ClassicPhotoViewer" OR
   NOT CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  return()
endif()
function(cpv_continuation_inspection_probe)
  if(NOT WIN32 OR NOT TARGET ClassicPhotoViewer OR NOT TARGET cpv_visual_probe)
    message(FATAL_ERROR "Expected Windows production and diagnostic targets")
  endif()
  set(cpv_copy "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/inspection-probe-main.cpp")
  set(cpv_audit "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/inspection-probe-targets.tsv")
  file(SHA256 "${CMAKE_SOURCE_DIR}/src/main.cpp" cpv_original_hash)
  file(SHA256 "${cpv_copy}" cpv_copy_hash)
  if(NOT cpv_original_hash STREQUAL "53044b2f2de575129f4564e5fdc2d2ad428ddcc47c9974e17e0fc888fb99674b" OR
     NOT cpv_copy_hash STREQUAL "5774eff4f7c34c4b37a6818f68d3f166a9bae9ec26bc0a3a70cd15c8853b3a61")
    message(FATAL_ERROR "Diagnostic source recipe hash mismatch")
  endif()
  get_target_property(cpv_classic_before ClassicPhotoViewer SOURCES)
  get_target_property(cpv_probe_before cpv_visual_probe SOURCES)
  get_target_property(cpv_classic_defs_before ClassicPhotoViewer COMPILE_DEFINITIONS)
  get_target_property(cpv_probe_defs_before cpv_visual_probe COMPILE_DEFINITIONS)
  get_target_property(cpv_probe_includes cpv_visual_probe INCLUDE_DIRECTORIES)
  set(cpv_classic_expected "src/main.cpp;${CMAKE_BINARY_DIR}/app_version.rc;${CMAKE_BINARY_DIR}/app_icon.rc;src/embedded_graphics.cpp")
  set(cpv_probe_expected "src/main.cpp;src/embedded_graphics.cpp;${CMAKE_BINARY_DIR}/app_icon.rc")
  set(cpv_classic_defs_expected "CPV_HAS_ORIGINAL_ICON=1;CPV_EMBEDDED_GRAPHICS=1;UNICODE;_UNICODE;WINVER=0x0601;_WIN32_WINNT=0x0601;NOMINMAX")
  set(cpv_probe_defs_expected "CPV_VISUAL_PROBE=1;CPV_EMBEDDED_GRAPHICS=1;CPV_HAS_ORIGINAL_ICON=1;UNICODE;_UNICODE;WINVER=0x0601;_WIN32_WINNT=0x0601;NOMINMAX")
  if(NOT cpv_classic_before STREQUAL cpv_classic_expected OR
     NOT cpv_probe_before STREQUAL cpv_probe_expected OR
     NOT cpv_classic_defs_before STREQUAL cpv_classic_defs_expected OR
     NOT cpv_probe_defs_before STREQUAL cpv_probe_defs_expected)
    message(FATAL_ERROR "Original target sources or definitions differ from b8a")
  endif()
  list(FIND cpv_probe_includes "${CMAKE_SOURCE_DIR}/src" cpv_src_include)
  if(cpv_src_include LESS 0)
    message(FATAL_ERROR "Generated diagnostic copy needs the original src include directory")
  endif()
  set(cpv_probe_after "${cpv_copy};src/embedded_graphics.cpp;${CMAKE_BINARY_DIR}/app_icon.rc")
  set_property(TARGET cpv_visual_probe PROPERTY SOURCES "${cpv_probe_after}")
  get_target_property(cpv_actual_probe_after cpv_visual_probe SOURCES)
  get_target_property(cpv_classic_after ClassicPhotoViewer SOURCES)
  get_target_property(cpv_classic_defs_after ClassicPhotoViewer COMPILE_DEFINITIONS)
  get_target_property(cpv_probe_defs_after cpv_visual_probe COMPILE_DEFINITIONS)
  if(NOT cpv_actual_probe_after STREQUAL cpv_probe_after OR
     NOT cpv_classic_after STREQUAL cpv_classic_before OR
     NOT cpv_classic_defs_after STREQUAL cpv_classic_defs_before OR
     NOT cpv_probe_defs_after STREQUAL cpv_probe_defs_before)
    message(FATAL_ERROR "Only the diagnostic main source entry may change")
  endif()
  set(cpv_rows "")
  foreach(cpv_phase before after)
    foreach(cpv_target ClassicPhotoViewer cpv_visual_probe)
      if(cpv_target STREQUAL "ClassicPhotoViewer")
        set(cpv_sources "${cpv_classic_${cpv_phase}}")
        set(cpv_definitions "${cpv_classic_defs_${cpv_phase}}")
      else()
        set(cpv_sources "${cpv_probe_${cpv_phase}}")
        set(cpv_definitions "${cpv_probe_defs_${cpv_phase}}")
      endif()
      foreach(cpv_value IN LISTS cpv_sources)
        if(cpv_value STREQUAL cpv_copy)
          set(cpv_value "inspection-probe-main.cpp")
        else()
          string(REPLACE "${CMAKE_BINARY_DIR}/" "build/" cpv_value "${cpv_value}")
        endif()
        string(APPEND cpv_rows "${cpv_phase}\t${cpv_target}\tsource\t${cpv_value}\n")
      endforeach()
      foreach(cpv_value IN LISTS cpv_definitions)
        string(APPEND cpv_rows "${cpv_phase}\t${cpv_target}\tdefinition\t${cpv_value}\n")
      endforeach()
    endforeach()
  endforeach()
  file(GENERATE OUTPUT "${cpv_audit}" CONTENT "${cpv_rows}" NEWLINE_STYLE UNIX)
  message(STATUS "Pinned diagnostic copy: 25 Properties cases and 26 checksum records; production target unchanged")
endfunction()
cmake_language(DEFER CALL cpv_continuation_inspection_probe)
'@
    return ($text.Replace([string][char]13,'').TrimEnd([char]10)+[char]10)
}
function Inspection-SourceBytes {
    $mainPath=Join-Path $source 'src/main.cpp'
    [void](Assert-Plain $mainPath)
    $original=[IO.File]::ReadAllBytes($mainPath)
    if ($original.Length -ne 139603 -or (Bytes-Hash $original) -cne $inspectionOriginalHash -or
        (Digest (Join-Path $capture 'source/src/main.cpp')) -cne $inspectionOriginalHash) { throw 'Original diagnostic source must remain exact b8a bytes' }
    $text=$utf8.GetString($original);$lines=$text.Split([char]10)
    if ($lines.Length -ne 2206 -or $lines[952] -cne '#ifdef CPV_VISUAL_PROBE' -or $lines[2024] -cne '#endif') { throw 'Pinned diagnostic-only source section mismatch' }
    $before=@('check(expected.size()==23&&digests.size()==24,"same-run matrix size incl large BMP");','check(cases==23,"23/23 actual-image GUI matrix");')
    $after=@('check(expected.size()==25&&digests.size()==26,"same-run matrix size incl large BMP");','check(cases==25,"25/25 actual-image GUI matrix");')
    for ($index=0;$index -lt 2;$index++) {
        if ($text.IndexOf($before[$index]) -lt 0 -or $text.IndexOf($before[$index]) -ne $text.LastIndexOf($before[$index])) { throw 'Exact diagnostic guard recipe mismatch' }
        $text=$text.Replace($before[$index],$after[$index])
    }
    $generated=$utf8.GetBytes($text)
    if ($generated.Length -ne 139603 -or $text.Split([char]10).Length -ne 2206 -or
        (Bytes-Hash $generated) -cne $inspectionGeneratedHash) { throw 'Only the two same-length diagnostic count guards may change' }
    return ,$generated
}
function Assert-InspectionCorpus {
    $corpus=Join-Path $source 'build/properties-corpus'
    foreach ($entry in $inspectionTsvs) {
        $path=Join-Path $corpus $entry.corpus
        [void](Assert-Plain $path)
        if ((Get-Item -LiteralPath $path).Length -ne $entry.bytes -or (Digest $path) -cne $entry.sha256) { throw "Pinned Properties TSV changed: $($entry.corpus)" }
        $rows=@(Get-Content -LiteralPath $path)
        if ($rows.Count -ne $entry.rows) { throw 'Properties TSV row count mismatch' }
        $names=@()
        foreach ($row in $rows) {
            $parts=$row.Split([char]9)
            if ($parts.Count -ne $entry.fields) { throw 'Properties TSV column count mismatch' }
            $names+=$parts[0]
            if ($entry.corpus -ceq 'sha256.tsv') {
                if ($parts[0] -cnotin $inspectionDigestNames -or $parts[1] -cnotmatch '^[a-f0-9]{64}$') { throw 'Unexpected Properties source hash record' }
                $fixture=Join-Path $corpus $parts[0];[void](Assert-Plain $fixture)
                if ((Digest $fixture) -cne $parts[1]) { throw "Properties source changed: $($parts[0])" }
            }
        }
        $names=@($names | Sort-Object -Unique)
        $expected=$inspectionDigestNames;if ($entry.corpus -ceq 'expect.tsv') { $expected=$inspectionPropertyNames }
        if (($names -join '|') -cne ($expected -join '|')) { throw 'Exact 25/26 Properties corpus membership required' }
    }
}
function Inspection-Descriptor {
    return [ordered]@{
        original_path='src/main.cpp';original_sha256=$inspectionOriginalHash;
        generated_file='inspection-probe-main.cpp';generated_sha256=$inspectionGeneratedHash;generated_bytes=139603;generated_lf=2205;
        cmake_file='inspection-probe.cmake';cmake_sha256=$inspectionCmakeHash;
        expect_file='inspection-expect.tsv';expect_sha256=$inspectionTsvs[0].sha256;
        source_hashes_file='inspection-source-sha256.tsv';source_hashes_sha256=$inspectionTsvs[1].sha256;
        digests_file='inspection-gui-digests.tsv';digests_sha256=$inspectionTsvs[2].sha256;
        property_files=$inspectionPropertyNames;digest_files=$inspectionDigestNames;expected_properties=25;expected_digests=26;
        targets_file='inspection-probe-targets.tsv';targets_sha256='';
        probe_file='inspection-probe.exe';probe_sha256='';probe_bytes=0
    }
}
function Prepare-InspectionProbe {
    if ($source -match '[;\r\n\t]' -or $evidence -match '[;\r\n\t]') { throw 'Unsupported CMake diagnostic path characters' }
    Assert-InspectionCorpus
    $generated=Inspection-SourceBytes
    $cmake=Inspection-Cmake
    if ((Bytes-Hash ($utf8.GetBytes($cmake))) -cne $inspectionCmakeHash) { throw 'Pinned diagnostic CMake template mismatch' }
    [IO.File]::WriteAllBytes((Join-Path $evidence 'inspection-probe-main.cpp'),$generated)
    [IO.File]::WriteAllText((Join-Path $evidence 'inspection-probe.cmake'),$cmake,$utf8)
    foreach ($entry in $inspectionTsvs) {
        Copy-Item -LiteralPath (Join-Path $source ('build/properties-corpus/'+$entry.corpus)) -Destination (Join-Path $evidence $entry.evidence)
    }
    return (Inspection-Descriptor)
}
function Assert-InspectionProbe($ledger,[bool]$compiled=$false) {
    $probe=$ledger.harness.inspection_probe
    if ($null -eq $probe) { throw 'Diagnostic-only probe provenance is required' }
    $expected=Inspection-Descriptor
    foreach ($key in $expected.Keys) {
        if ($key -in @('property_files','digest_files','targets_sha256','probe_sha256','probe_bytes')) { continue }
        if ($probe.$key -cne $expected[$key]) { throw "Diagnostic provenance field changed: $key" }
    }
    if (($probe.property_files -join '|') -cne ($inspectionPropertyNames -join '|') -or
        ($probe.digest_files -join '|') -cne ($inspectionDigestNames -join '|')) { throw 'Diagnostic corpus membership changed' }
    [void](Inspection-SourceBytes)
    Assert-InspectionCorpus
    foreach ($name in @($probe.generated_file,$probe.cmake_file)) { [void](Assert-Plain (Join-Path $evidence $name)) }
    if ((Digest (Join-Path $evidence $probe.generated_file)) -cne $inspectionGeneratedHash -or
        (Digest (Join-Path $evidence $probe.cmake_file)) -cne $inspectionCmakeHash -or
        (Bytes-Hash ($utf8.GetBytes((Inspection-Cmake)))) -cne $inspectionCmakeHash) { throw 'Generated diagnostic source/include changed' }
    foreach ($entry in $inspectionTsvs) {
        $path=Join-Path $evidence $entry.evidence;[void](Assert-Plain $path)
        if ((Get-Item -LiteralPath $path).Length -ne $entry.bytes -or (Digest $path) -cne $entry.sha256) { throw 'Copied diagnostic corpus TSV changed' }
    }
    if ($compiled) {
        $audit=Join-Path $evidence $probe.targets_file;[void](Assert-Plain $audit)
        if ($probe.targets_sha256 -cne $inspectionAuditHash -or (Get-Item -LiteralPath $audit).Length -ne 2259 -or
            (Digest $audit) -cne $inspectionAuditHash) { throw 'Only the diagnostic target source may change in the configure audit' }
        if ($probe.probe_sha256 -cnotmatch '^[a-f0-9]{64}$' -or $probe.probe_bytes -le 0) { throw 'Compiled diagnostic binary identity missing' }
        foreach ($path in @((Join-Path $source 'build/Release/cpv_visual_probe.exe'),(Join-Path $evidence $probe.probe_file))) {
            [void](Assert-Plain $path)
            if ((Get-Item -LiteralPath $path).Length -ne $probe.probe_bytes -or (Digest $path) -cne $probe.probe_sha256) { throw 'Compiled diagnostic probe bytes changed' }
        }
    } elseif ($probe.targets_sha256 -cne '' -or $probe.probe_sha256 -cne '' -or $probe.probe_bytes -ne 0) { throw 'Diagnostic build identity recorded before successful build' }
}
function Record-InspectionBuild($ledger) {
    $probe=$ledger.harness.inspection_probe
    $audit=Join-Path $evidence $probe.targets_file
    [void](Assert-Plain $audit)
    if ((Get-Item -LiteralPath $audit).Length -ne 2259 -or (Digest $audit) -cne $inspectionAuditHash) { throw 'Compiled target configuration differs from the pinned diagnostic-only override' }
    $binary=Join-Path $source 'build/Release/cpv_visual_probe.exe';[void](Assert-Plain $binary)
    $saved=Join-Path $evidence $probe.probe_file
    if (Test-Path -LiteralPath $saved) { throw 'Fresh diagnostic binary evidence required' }
    Copy-Item -LiteralPath $binary -Destination $saved
    $probe.targets_sha256=Digest $audit;$probe.probe_sha256=Digest $binary;$probe.probe_bytes=(Get-Item -LiteralPath $binary).Length
    Assert-InspectionProbe $ledger $true
}

function Api([string]$path,[Diagnostics.Stopwatch]$WaitClock=$null) {
    if (!$path.StartsWith('/') -or $path.Contains('://')) { throw 'Invalid API path' }
    $timeout=60
    if ($null -ne $WaitClock) {
        $timeout=[int][Math]::Floor(60-$WaitClock.Elapsed.TotalSeconds)
        if ($timeout -lt 1) { throw 'Actions predecessor metadata did not become successful within 60 seconds' }
    }
    try { $result=Invoke-RestMethod -Uri ($api+$path) -Headers $headers -TimeoutSec $timeout -ErrorAction Stop }
    catch {
        $code=0;if ($_.Exception.Response) { $code=[int]$_.Exception.Response.StatusCode }
        throw "GitHub read failed (HTTP $code): $path"
    }
    if ($null -ne $WaitClock -and $WaitClock.Elapsed.TotalSeconds -ge 60) { throw 'Actions predecessor metadata did not become successful within 60 seconds' }
    return $result
}
function Api-Pages([string]$path,[string]$field,[Diagnostics.Stopwatch]$WaitClock=$null) {
    $rows=New-Object 'System.Collections.Generic.List[object]'
    for ($page=1;$page -le 20;$page++) {
        $separator='?';if ($path.Contains('?')) { $separator='&' }
        $response=Api ($path+$separator+'per_page=100&page='+$page) $WaitClock
        $chunk=@($response.$field)
        foreach ($row in $chunk) { if ($null -ne $row) { $rows.Add($row) } }
        if ($chunk.Count -lt 100) { return $rows.ToArray() }
    }
    throw 'API pagination budget'
}
function Invoke-GitChecked {
    $result=@(& git @args)
    if ($LASTEXITCODE -ne 0) { throw "Git command failed (exit $LASTEXITCODE)" }
    return $result
}
function Assert-Plain([string]$path,[bool]$directory=$false) {
    $item=Get-Item -LiteralPath $path -Force
    if ([bool]$item.PSIsContainer -ne $directory -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) { throw "Indirect or unexpected path: $path" }
    return $item
}
function Tree-Files([string]$root) {
    [void](Assert-Plain $root $true)
    $stack=New-Object 'System.Collections.Generic.Stack[string]'
    $files=New-Object 'System.Collections.Generic.List[object]'
    $stack.Push($root);$directories=0
    while ($stack.Count -ne 0) {
        $directory=$stack.Pop();$directories++
        if ($directories -gt 2000) { throw 'Directory inventory budget' }
        foreach ($item in @(Get-ChildItem -LiteralPath $directory -Force)) {
            if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Reparse point: $($item.FullName)" }
            if ($item.PSIsContainer) { $stack.Push($item.FullName) }
            else { $files.Add($item);if ($files.Count -gt 10000) { throw 'File inventory budget' } }
        }
    }
    return $files.ToArray()
}
function Required-Step($job,[string]$name) {
    $matches=@($job.steps | Where-Object { $_.name -ceq $name })
    if ($matches.Count -ne 1 -or $matches[0].status -cne 'completed' -or $matches[0].conclusion -cne 'success') { throw "Required gate not successful: $name" }
    return $matches[0]
}
function Current-Job([Diagnostics.Stopwatch]$WaitClock=$null) {
    $run=Api ('/actions/runs/'+$env:GITHUB_RUN_ID) $WaitClock
    if ([string]$run.id -cne $env:GITHUB_RUN_ID -or [string]$run.run_attempt -cne $env:GITHUB_RUN_ATTEMPT -or
        $run.head_sha -cne $env:GITHUB_SHA -or $run.path -cne $workflow -or $run.repository.full_name -cne $repository) { throw 'Actual continuation run identity mismatch' }
    $jobs=@(Api-Pages ('/actions/runs/'+$env:GITHUB_RUN_ID+'/attempts/'+$env:GITHUB_RUN_ATTEMPT+'/jobs') 'jobs' $WaitClock |
        Where-Object { $_.name -ceq 'windows-continuation' })
    if ($jobs.Count -ne 1 -or $jobs[0].head_sha -cne $env:GITHUB_SHA -or
        $jobs[0].runner_id -ne 2 -or $jobs[0].runner_name -cne $runnerName) { throw 'Continuation runner/job identity mismatch' }
    return $jobs[0]
}
function Wait-CurrentSteps([string[]]$names,[string]$ExpectedJobId) {
    $clock=[Diagnostics.Stopwatch]::StartNew()
    while ($true) {
        $job=Current-Job $clock
        if ([string]$job.id -cne $ExpectedJobId) { throw 'Continuation job identity changed while waiting for predecessor metadata' }
        $pending=New-Object 'System.Collections.Generic.List[string]'
        foreach ($name in $names) {
            $matches=@($job.steps | Where-Object { $_.name -ceq $name })
            if ($matches.Count -gt 1) { throw "Duplicate required gate: $name" }
            if ($matches.Count -eq 0) { $pending.Add($name+' (missing)');continue }
            $step=$matches[0]
            if ($step.status -ceq 'completed') {
                if ($step.conclusion -cne 'success') { throw "Required gate has terminal non-success: $name ($($step.conclusion))" }
            } elseif ($step.status -cin @('pending','queued','in_progress') -and [string]::IsNullOrEmpty([string]$step.conclusion)) {
                $pending.Add($name+' ('+$step.status+')')
            } else { throw "Unexpected required gate state: $name ($($step.status)/$($step.conclusion))" }
        }
        $remaining=60000-$clock.Elapsed.TotalMilliseconds
        if ($remaining -le 0) { throw 'Actions predecessor metadata did not become successful within 60 seconds' }
        if ($pending.Count -eq 0) { return $job }
        Write-Host ('Waiting for Actions predecessor metadata: '+($pending.ToArray() -join '; '))
        Start-Sleep -Milliseconds ([int][Math]::Min(2000,$remaining))
    }
}
function Original-Evidence {
    $run=Api ('/actions/runs/'+$originalRun)
    if ([string]$run.id -cne $originalRun -or [string]$run.run_attempt -cne $originalAttempt -or
        $run.head_sha -cne $subject -or $run.status -cne 'completed' -or $run.conclusion -cne 'failure' -or
        $run.path -cne '.github/workflows/build.yml' -or $run.repository.full_name -cne $repository) { throw 'Original failed FULL run identity changed' }
    $jobs=@(Api-Pages ('/actions/runs/'+$originalRun+'/jobs?filter=all') 'jobs')
    if ($jobs.Count -ne 2) { throw 'Unexpected original execution attempts/jobs' }
    $linux=@($jobs | Where-Object { [string]$_.id -ceq $linuxJob })
    $windows=@($jobs | Where-Object { [string]$_.id -ceq $windowsJob })
    if ($linux.Count -ne 1 -or $windows.Count -ne 1) { throw 'Original jobs missing' }
    $l=$linux[0];$w=$windows[0]
    if ($l.name -cne 'portable-codec' -or $l.head_sha -cne $subject -or $l.status -cne 'completed' -or $l.conclusion -cne 'success' -or
        @($l.steps).Count -ne 213 -or @($l.steps | Where-Object { $_.conclusion -cne 'success' }).Count -ne 0) { throw 'Original FULL Linux gates are not all successful' }
    if ($w.name -cne 'windows' -or $w.head_sha -cne $subject -or $w.status -cne 'completed' -or $w.conclusion -cne 'failure' -or
        $w.runner_id -ne 2 -or $w.runner_name -cne $runnerName) { throw 'Original Windows producer mismatch' }
    $failed=@($w.steps | Where-Object { $_.conclusion -ceq 'failure' } | Sort-Object number)
    if ($failed.Count -ne 2 -or $failed[0].number -ne 19 -or $failed[0].name -cne $tailGates[0] -or
        $failed[1].number -ne 99 -or $failed[1].name -cne 'Run actions/upload-artifact@v4') { throw 'Unexpected original Windows failure set' }
    $first=@($w.steps | Where-Object { $_.number -ge 1 -and $_.number -le 18 })
    if ($first.Count -ne 18 -or @($first | Where-Object { $_.conclusion -cne 'success' }).Count -ne 0) { throw 'Original successful prefix changed' }
    foreach ($name in $prefixGates) { [void](Required-Step $w $name) }
    foreach ($name in @('Verify frozen source graphics identity','Build directly from self-contained C++ sources','Build exact release EXE from clean production sources')) { [void](Required-Step $w $name) }
    foreach ($name in $tailGates[1..43]) {
        $matches=@($w.steps | Where-Object { $_.name -ceq $name })
        if ($matches.Count -ne 1 -or $matches[0].conclusion -cne 'skipped') { throw "Original tail was not unexecuted: $name" }
    }
    return [pscustomobject]@{run=$run;linux=$l;windows=$w}
}
function Download-Artifact($metadata,[string]$target,[string]$expectedHash) {
    if ([string]$metadata.id -cnotmatch '^[1-9][0-9]*$' -or $metadata.expired -or
        $metadata.digest -cne ('sha256:'+$expectedHash) -or $metadata.size_in_bytes -lt 1 -or $metadata.size_in_bytes -gt 400MB) { throw 'Artifact metadata/digest/budget mismatch' }
    Add-Type -AssemblyName System.Net.Http
    $handler=New-Object System.Net.Http.HttpClientHandler
    $handler.AllowAutoRedirect=$false
    $client=New-Object System.Net.Http.HttpClient($handler)
    $client.Timeout=[TimeSpan]::FromMinutes(5)
    $request=New-Object System.Net.Http.HttpRequestMessage([Net.Http.HttpMethod]::Get,($api+'/actions/artifacts/'+$metadata.id+'/zip'))
    $request.Headers.Authorization=New-Object System.Net.Http.Headers.AuthenticationHeaderValue('Bearer',$env:CPV_TOKEN)
    $request.Headers.Accept.ParseAdd('application/vnd.github+json')
    $request.Headers.UserAgent.ParseAdd('ClassicPhotoViewer-Continuation')
    $request.Headers.Add('X-GitHub-Api-Version','2022-11-28')
    $response=$null;$downloadClient=$null;$downloadResponse=$null;$stream=$null
    try {
        $response=$client.SendAsync($request,[Net.Http.HttpCompletionOption]::ResponseHeadersRead).GetAwaiter().GetResult()
        $body=$response
        if ([int]$response.StatusCode -in @(301,302,303,307,308)) {
            $location=$response.Headers.Location
            if ($null -eq $location -or !$location.IsAbsoluteUri -or $location.Scheme -cne 'https' -or $location.UserInfo) { throw 'Invalid artifact redirect' }
            $downloadClient=New-Object System.Net.Http.HttpClient
            $downloadClient.Timeout=[TimeSpan]::FromMinutes(5)
            $downloadResponse=$downloadClient.GetAsync($location,[Net.Http.HttpCompletionOption]::ResponseHeadersRead).GetAwaiter().GetResult()
            $body=$downloadResponse
        }
        if ([int]$body.StatusCode -ne 200) { throw 'Artifact bytes unavailable' }
        $inputStream=$body.Content.ReadAsStreamAsync().GetAwaiter().GetResult()
        $stream=New-Object IO.FileStream($target,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
        $buffer=New-Object byte[] 1048576;$total=0L
        while (($count=$inputStream.Read($buffer,0,$buffer.Length)) -gt 0) {
            $total+=$count;if ($total -gt [long]$metadata.size_in_bytes -or $total -gt 400MB) { throw 'Artifact download size budget' }
            $stream.Write($buffer,0,$count)
        }
        $stream.Dispose();$stream=$null
        if ($total -ne [long]$metadata.size_in_bytes -or (Digest $target) -cne $expectedHash) { throw 'Downloaded artifact digest/length mismatch' }
    } catch { throw 'Pinned artifact download or digest verification failed' }
    finally {
        if ($stream) { $stream.Dispose() }
        if ($downloadResponse) { $downloadResponse.Dispose() }
        if ($downloadClient) { $downloadClient.Dispose() }
        if ($response) { $response.Dispose() }
        $request.Dispose();$client.Dispose();$handler.Dispose()
    }
}
function Expand-VerifiedZip([string]$zipPath,[string]$destination) {
    if (Test-Path -LiteralPath $destination) { throw 'Fresh extraction directory required' }
    New-Item -ItemType Directory -Path $destination | Out-Null
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip=[IO.Compression.ZipFile]::OpenRead($zipPath)
    $seen=New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    $total=0L
    try {
        if ($zip.Entries.Count -gt 10000) { throw 'ZIP entry budget' }
        foreach ($entry in $zip.Entries) {
            $name=$entry.FullName
            if (!$name -or $name.StartsWith('/') -or $name.Contains('\') -or $name.Contains(':') -or $name -match '[\x00-\x1f]') { throw 'Unsafe ZIP entry' }
            $relative=$name.TrimEnd('/')
            foreach ($part in $relative.Split('/')) {
                if (!$part -or $part -in @('.','..') -or $part.EndsWith('.') -or $part.EndsWith(' ')) { throw 'Unsafe ZIP path component' }
            }
            if (!$seen.Add($relative) -or (($entry.ExternalAttributes -shr 16) -band 0xf000) -eq 0xa000 -or ($entry.ExternalAttributes -band 0x400)) { throw 'Duplicate or indirect ZIP entry' }
            if ($entry.Length -lt 0 -or $entry.Length -gt 512MB) { throw 'ZIP member budget' }
            $total+=$entry.Length;if ($total -gt 2GB) { throw 'ZIP expanded byte budget' }
            $target=Join-Path $destination $relative.Replace('/',[IO.Path]::DirectorySeparatorChar)
            if ($name.EndsWith('/')) {
                if ($entry.Length -ne 0) { throw 'Directory ZIP payload' }
                New-Item -ItemType Directory -Path $target -Force | Out-Null
                continue
            }
            New-Item -ItemType Directory -Path (Split-Path -Parent $target) -Force | Out-Null
            $entryStream=$entry.Open();$output=$null
            try {
                $output=New-Object IO.FileStream($target,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
                $entryStream.CopyTo($output)
            } finally { if ($output) { $output.Dispose() };$entryStream.Dispose() }
            if ((Get-Item -LiteralPath $target).Length -ne $entry.Length) { throw 'Extracted ZIP size mismatch' }
        }
    } finally { $zip.Dispose() }
    [void](Tree-Files $destination)
}
function Git-Blob([byte[]]$bytes) {
    $head=[Text.Encoding]::ASCII.GetBytes('blob '+$bytes.Length+[char]0)
    $data=New-Object IO.MemoryStream
    try { $data.Write($head,0,$head.Length);$data.Write($bytes,0,$bytes.Length);return Bytes-Hash ($data.ToArray()) }
    finally { $data.Dispose() }
}
function Match-SourceBlob([string]$file,[string]$gitPath) {
    $expected=Invoke-GitChecked -C $source rev-parse ('HEAD:'+$gitPath)
    if ($expected -cnotmatch '^[a-f0-9]{64}$') { throw 'Expected SHA256 Git source blob' }
    $bytes=[IO.File]::ReadAllBytes($file)
    if ((Git-Blob $bytes) -ceq $expected) { return }
    $latin=[Text.Encoding]::GetEncoding(28591)
    $text=$latin.GetString($bytes);$crlf=[string][char]13+[char]10
    if ($text.IndexOf([char]0) -ge 0 -or !$text.Contains($crlf) -or
        (Git-Blob ($latin.GetBytes($text.Replace($crlf,[string][char]10)))) -cne $expected) { throw "Source provenance mismatch: $gitPath" }
}
function Assert-Bundle {
    $root=@(Get-ChildItem -LiteralPath $capture -Force)
    if ((($root.Name | Sort-Object) -join '|') -cne 'candidate.json|ClassicPhotoViewer.exe|release-pe.json|source|source-manifest.json') { throw 'Captured source root inventory mismatch' }
    foreach ($item in $root) { [void](Assert-Plain $item.FullName ($item.Name -ceq 'source')) }
    if ((Digest (Join-Path $capture 'source-manifest.json')) -cne $manifestHash -or
        (Digest (Join-Path $capture 'candidate.json')) -cne $candidateHash -or
        (Digest (Join-Path $capture 'release-pe.json')) -cne $releasePeHash) { throw 'Pinned original manifest/candidate/PE bytes changed' }
    $candidate=Get-Content -LiteralPath (Join-Path $capture 'candidate.json') -Raw | ConvertFrom-Json
    $pe=Get-Content -LiteralPath (Join-Path $capture 'release-pe.json') -Raw | ConvertFrom-Json
    $exe=Join-Path $capture 'ClassicPhotoViewer.exe'
    if ($candidate.revision -cne $subject -or [string]$candidate.run_id -cne $originalRun -or [string]$candidate.run_attempt -cne $originalAttempt -or
        $candidate.version -cne '0.0.5' -or $candidate.status -cne 'BUILT_FOR_FULL_QUALIFICATION' -or $candidate.source_files -ne $sourceFiles -or
        $candidate.exe_sha256 -cne $exeHash -or $candidate.exe_bytes -ne $exeBytes -or (Get-Item -LiteralPath $exe).Length -ne $exeBytes -or
        (Digest $exe) -cne $exeHash -or $pe.status -cne 'PASS' -or $pe.sha256.ToLowerInvariant() -cne $exeHash -or
        $pe.bytes -ne $exeBytes -or $pe.version -cne '0.0.5' -or $pe.delay_imports -ne 0) { throw 'Original captured candidate/EXE/PE identity mismatch' }
    $rootSource=Join-Path $capture 'source'
    $rows=Get-Content -LiteralPath (Join-Path $capture 'source-manifest.json') -Raw | ConvertFrom-Json
    if ($rows -isnot [array]) { throw 'Source manifest JSON array required' }
    $files=@(Tree-Files $rootSource)
    if ($rows.Count -ne $sourceFiles -or $files.Count -ne $sourceFiles) { throw 'Expected 267 exact source files' }
    $expected=New-Object 'System.Collections.Generic.Dictionary[string,object]' ([StringComparer]::OrdinalIgnoreCase)
    foreach ($row in $rows) {
        if ($row.path -cnotmatch '^(src/[^/]+|CMakeLists\.txt|README\.md|LICENSE|\.gitignore)$' -or
            $row.path.Contains('..') -or $row.path.Contains('\') -or $row.path.Contains(':') -or
            $row.sha256 -cnotmatch '^[a-f0-9]{64}$' -or ($row.bytes -isnot [int] -and $row.bytes -isnot [long]) -or $row.bytes -lt 0 -or $expected.ContainsKey($row.path)) { throw 'Source manifest row/path mismatch' }
        $expected.Add($row.path,$row)
    }
    foreach ($file in $files) {
        $relative=$file.FullName.Substring($rootSource.Length+1).Replace('\','/')
        if (!$expected.ContainsKey($relative) -or $file.Length -ne $expected[$relative].bytes -or (Digest $file.FullName) -cne $expected[$relative].sha256) { throw "Captured source bytes mismatch: $relative" }
        if ($relative -ceq 'CMakeLists.txt') { continue }
        $gitPath=$relative;if ($relative -ceq 'README.md') { $gitPath='docs/RELEASE_0.0.5_README.md' }
        Match-SourceBlob $file.FullName $gitPath
    }
    $cmake=[IO.File]::ReadAllText((Join-Path $source 'CMakeLists.txt')).Replace([string][char]13,'')
    $end=$cmake.IndexOf('enable_testing()');if ($end -lt 0) { throw 'Original CMake test boundary' }
    $cmake=$cmake.Substring(0,$end)
    $start=$cmake.IndexOf('    add_executable(cpv_visual_probe WIN32')
    $anchor='    if(MSVC)'+[char]10+'      target_compile_options(ClassicPhotoViewer PRIVATE /Gy /Gw)'
    $stop=$cmake.IndexOf($anchor)
    if ($start -lt 0 -or $stop -le $start) { throw 'Original clean CMake transformation boundary' }
    $cmake=$cmake.Remove($start,$stop-$start)
    if ($cmake -match 'cpv_visual_probe|cpv_verify_png_pixels|cpv_verify_icon|tests/|tools/|add_test\(' -or
        (Bytes-Hash ($utf8.GetBytes($cmake))) -cne (Digest (Join-Path $rootSource 'CMakeLists.txt'))) { throw 'Exact clean-source CMake transformation mismatch' }
    return [ordered]@{candidate_sha256=Digest (Join-Path $capture 'candidate.json');source_manifest_sha256=Digest (Join-Path $capture 'source-manifest.json');
        release_pe_sha256=Digest (Join-Path $capture 'release-pe.json');source_files=$sourceFiles;exe_sha256=$exeHash;exe_bytes=$exeBytes}
}
function Fresh-SubjectCheckout {
    if (Test-Path -LiteralPath $source) { throw 'Fresh exact-subject checkout required' }
    [void](Invoke-GitChecked init --object-format=sha256 $source)
    [void](Invoke-GitChecked -C $source config core.autocrlf false)
    $auth=[Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes("x-access-token:$env:CPV_TOKEN"))
    Write-Output "::add-mask::$auth"
    try {
        foreach ($name in @('GIT_TRACE','GIT_TRACE_CURL','GIT_CURL_VERBOSE','GIT_TRACE_PACKET','GIT_TRACE2','GIT_TRACE2_EVENT','GIT_TRACE2_PERF')) { Remove-Item -LiteralPath ('Env:'+$name) -ErrorAction SilentlyContinue }
        $env:GIT_TERMINAL_PROMPT='0'
        $env:GIT_CONFIG_COUNT='1';$env:GIT_CONFIG_KEY_0='http.extraheader';$env:GIT_CONFIG_VALUE_0="AUTHORIZATION: basic $auth"
        [void](Invoke-GitChecked -C $source fetch --no-tags --depth=1 $remote $subject)
    } finally {
        Remove-Item Env:GIT_CONFIG_COUNT,Env:GIT_CONFIG_KEY_0,Env:GIT_CONFIG_VALUE_0 -ErrorAction SilentlyContinue
        Remove-Variable auth -ErrorAction SilentlyContinue
    }
    [void](Invoke-GitChecked -C $source checkout --detach FETCH_HEAD)
    if ((Invoke-GitChecked -C $source rev-parse HEAD) -cne $subject -or (Invoke-GitChecked -C $source rev-parse --show-object-format) -cne 'sha256') { throw 'Fresh subject revision mismatch' }
}
function Assert-ControlAndSource {
    if ((Invoke-GitChecked -C $control rev-parse HEAD) -cne $env:GITHUB_SHA -or (Invoke-GitChecked -C $source rev-parse HEAD) -cne $subject) { throw 'Control/subject checkout identity mismatch' }
    [void](Invoke-GitChecked -C $control diff --exit-code HEAD)
    [void](Invoke-GitChecked -C $source diff --exit-code HEAD -- src tools CMakeLists.txt docs/RELEASE_0.0.5_README.md)
    foreach ($path in @('src','tools','CMakeLists.txt','docs/RELEASE_0.0.5_README.md')) {
        if ((Invoke-GitChecked -C $control rev-parse ('HEAD:'+$path)) -cne (Invoke-GitChecked -C $source rev-parse ('HEAD:'+$path))) { throw "Recovery changed production/build/release source: $path" }
    }
}
function Assert-ScriptIdentities($ledger) {
    foreach ($row in $ledger.harness.files) {
        if ((Digest (Join-Path $control $row.path)) -cne $row.sha256) { throw "Continuation control helper changed: $($row.path)" }
        if ($row.path -cne 'tests/prepare_windows_continuation.ps1' -and (Digest (Join-Path $source $row.path)) -cne $row.sha256) { throw "Executed helper changed: $($row.path)" }
    }
}
function Read-Ledger {
    $value=Get-Content -LiteralPath $ledgerPath -Raw | ConvertFrom-Json
    if ($value.kind -cne 'cpv-0.0.5-composite-full' -or $value.subject_revision -cne $subject -or
        [string]$value.execution.run_id -cne $env:GITHUB_RUN_ID -or [string]$value.execution.run_attempt -cne $env:GITHUB_RUN_ATTEMPT -or
        $value.execution.revision -cne $env:GITHUB_SHA) { throw 'Continuation ledger identity mismatch' }
    return $value
}
function Assert-BinaryInventory($ledger) {
    $path=Join-Path $evidence 'tool-binaries.json'
    if ((Digest $path) -cne $ledger.tool_build.binary_inventory_sha256) { throw 'Tool binary inventory changed' }
    $rows=Get-Content -LiteralPath $path -Raw | ConvertFrom-Json
    if ($rows -isnot [array]) { throw 'Tool binary inventory JSON array required' }
    $files=@(Get-ChildItem -LiteralPath (Join-Path $source 'build/Release') -File -Filter '*.exe')
    if ($rows.Count -ne $files.Count) { throw 'Tool binary inventory count changed' }
    foreach ($row in $rows) {
        $file=Join-Path $source ('build/Release/'+$row.file)
        [void](Assert-Plain $file)
        if ((Get-Item -LiteralPath $file).Length -ne $row.bytes -or (Digest $file) -cne $row.sha256) { throw "Qualified tool bytes changed: $($row.file)" }
    }
    $probes=@($rows | Where-Object { $_.file -ceq 'cpv_visual_probe.exe' })
    if ($probes.Count -ne 1 -or $probes[0].sha256 -cne $ledger.harness.inspection_probe.probe_sha256 -or
        $probes[0].bytes -ne $ledger.harness.inspection_probe.probe_bytes) { throw 'Diagnostic probe does not match the qualified tool inventory' }
}
[void](Assert-Plain $workspace $true)
[void](Assert-Plain $control $true)
$current=Current-Job
if ($Phase -ceq 'Capture') {
    foreach ($path in @($capture,$evidence,$source)) { if (Test-Path -LiteralPath $path) { throw 'Unique continuation directories required' } }
    New-Item -ItemType Directory -Path $evidence | Out-Null
    New-Item -ItemType Directory -Path (Join-Path $evidence 'artifacts') | Out-Null
    $original=Original-Evidence
    Write-Json (Join-Path $evidence 'original-run.json') $original.run
    Write-Json (Join-Path $evidence 'original-linux-job.json') $original.linux
    Write-Json (Join-Path $evidence 'original-windows-job.json') $original.windows
    # The separately reviewed capture-only run supplies immutable input; this
    # artifact is not qualification evidence until Git provenance is verified.
    $inputRun=Api ('/actions/runs/'+$inputRunId)
    if ($inputRun.status -cne 'completed' -or $inputRun.conclusion -cne 'success' -or
        $inputRun.head_sha -cne $inputRevision -or [string]$inputRun.run_attempt -cne '1' -or
        $inputRun.path -cne '.github/workflows/release-0.0.5-capture.yml' -or $inputRun.repository.full_name -cne $repository) { throw 'Successful capture-only producer required' }
    $inputMetadata=Api ('/actions/artifacts/'+$inputArtifactId)
    if ($inputMetadata.name -cne 'ClassicPhotoViewer-0.0.5-retained-input' -or [string]$inputMetadata.workflow_run.id -cne $inputRunId -or
        $inputMetadata.workflow_run.head_sha -cne $inputRevision -or $inputMetadata.size_in_bytes -ne 2322034) { throw 'Input capture artifact producer mismatch' }
    $inputJobs=@(Api-Pages ('/actions/runs/'+$inputRunId+'/jobs') 'jobs')
    if ($inputJobs.Count -ne 1 -or [string]$inputJobs[0].id -cne $inputJobId -or $inputJobs[0].name -cne 'capture' -or
        $inputJobs[0].conclusion -cne 'success' -or $inputJobs[0].runner_id -ne 2 -or $inputJobs[0].runner_name -cne $runnerName) { throw 'Input capture runner/job mismatch' }
    foreach ($name in @('Verify and capture the retained original candidate','Archive original source and EXE bytes','Archive capture identity')) { [void](Required-Step $inputJobs[0] $name) }
    $inputZip=Join-Path $evidence 'captured-input.zip'
    Download-Artifact $inputMetadata $inputZip $inputSha
    Expand-VerifiedZip $inputZip $capture
    Fresh-SubjectCheckout
    Assert-ControlAndSource
    $sourceIdentity=Assert-Bundle
    $originalPath=Join-Path $source 'tests/avif_performance_windows.ps1'
    if ((Digest $originalPath) -cne $originalHarness) { throw 'Original failed harness byte identity mismatch' }
    $old=[IO.File]::ReadAllText($originalPath)
    $find='$value -isnot [int] -and $value -isnot [long] -and $value -isnot [double]) { throw ''Nonnumeric decode timing'' }'
    $replacement='$value -isnot [int] -and $value -isnot [long] -and $value -isnot [double] -and $value -isnot [decimal]) { throw ''Nonnumeric decode timing'' }'
    if ($old.IndexOf($find) -lt 0 -or $old.IndexOf($find) -ne $old.LastIndexOf($find) -or
        (Bytes-Hash ($utf8.GetBytes($old.Replace($find,$replacement)))) -cne $numericFix) { throw 'Isolated Decimal-only correction identity mismatch' }
    $scriptRows=@()
    foreach ($path in $scriptPaths) {
        [void](Assert-Plain (Join-Path $control $path))
        $scriptRows+=[ordered]@{path=$path;sha256=Digest (Join-Path $control $path)}
        if ($path -cne 'tests/prepare_windows_continuation.ps1') {
            Copy-Item -LiteralPath (Join-Path $control $path) -Destination (Join-Path $source $path)
        }
    }
    New-Item -ItemType Directory -Path (Join-Path $source 'build') | Out-Null
    $fixtureRows=@();$contextArtifacts=@()
    foreach ($fixture in $fixtures) {
        $metadata=Api ('/actions/artifacts/'+$fixture.id)
        if ($metadata.name -cne $fixture.name -or [string]$metadata.workflow_run.id -cne $originalRun -or $metadata.workflow_run.head_sha -cne $subject) { throw 'Pinned fixture producer/name mismatch' }
        $zipPath=Join-Path $evidence ('artifacts/'+$fixture.id+'.zip')
        Download-Artifact $metadata $zipPath $fixture.sha256
        Expand-VerifiedZip $zipPath (Join-Path $source ('build/'+$fixture.directory))
        $fixtureRows+=[ordered]@{id=$fixture.id;name=$fixture.name;digest='sha256:'+$fixture.sha256;run_id=$originalRun;revision=$subject}
        $contextArtifacts+=[ordered]@{name=$fixture.name;id=$fixture.id;sha256=$fixture.sha256}
    }
    $inspectionProbe=Prepare-InspectionProbe
    $context=[ordered]@{schema_version=1;mode='windows_continuation';subject_revision=$subject;producer_run_id=$originalRun;producer_run_attempt=$originalAttempt;
        producer_linux_job_id=$linuxJob;producer_windows_job_id=$windowsJob;execution_run_id=$env:GITHUB_RUN_ID;execution_run_attempt=$env:GITHUB_RUN_ATTEMPT;
        execution_revision=$env:GITHUB_SHA;source_exe_sha256=$exeHash;artifacts=$contextArtifacts}
    Write-Json $contextPath $context
    $contextHash=Digest $contextPath
    . (Join-Path $source 'tests/qualification_context.ps1')
    [void](Get-CpvQualificationContext -Path $contextPath -ExpectedSha256 $contextHash)
    $ledger=[ordered]@{schema_version=1;kind='cpv-0.0.5-composite-full';status='CAPTURED';subject_revision=$subject;
        original=[ordered]@{run_id=$originalRun;run_attempt=$originalAttempt;linux_job_id=$linuxJob;windows_job_id=$windowsJob;conclusion='failure';windows_failed_steps=@(19,99)};
        execution=[ordered]@{run_id=$env:GITHUB_RUN_ID;run_attempt=$env:GITHUB_RUN_ATTEMPT;revision=$env:GITHUB_SHA;job_id=[string]$current.id;job_name='windows-continuation';workflow=$workflow};
        source=$sourceIdentity;identity=[ordered]@{captured_exe_sha256=$exeHash;installed_exe_sha256='';final_exe_sha256='';
            captured_manifest_sha256=$sourceIdentity.source_manifest_sha256;final_manifest_sha256=''};
        harness=[ordered]@{original_sha256=$originalHarness;numeric_fix_sha256=$numericFix;fixed_sha256=Digest (Join-Path $control 'tests/avif_performance_windows.ps1');
            provenance_mode='explicit_producer_context';files=$scriptRows;inspection_probe=$inspectionProbe};
        tool_build=[ordered]@{revision=$subject;ctest_tests=0;ctest_passed=0;ctest_failed=0;ctest_skipped=0;ctest_disabled=0;binary_inventory_sha256=''};
        fixture_artifacts=$fixtureRows;gate_counts=[ordered]@{linux=102;windows_prefix=7;windows_tail=44};
        audit=[ordered]@{context_sha256=$contextHash;runner_id=2;runner_name=$runnerName;
            input_capture=[ordered]@{run_id=$inputRunId;revision=$inputRevision;job_id=$inputJobId;
                artifact_id=$inputArtifactId;name=$inputMetadata.name;digest='sha256:'+$inputSha};
            original_linux_workflow_steps=213;prefix_gate_names=$prefixGates;tail_gate_names=$tailGates}}
    Assert-InspectionProbe $ledger
    Write-Json $ledgerPath $ledger
    "CPV_QUALIFICATION_CONTEXT_PATH=$contextPath" | Out-File -FilePath $env:GITHUB_ENV -Encoding utf8 -Append
    "CPV_QUALIFICATION_CONTEXT_SHA256=$contextHash" | Out-File -FilePath $env:GITHUB_ENV -Encoding utf8 -Append
    Write-Output "CAPTURED: exact original 267-file source bundle and EXE $exeHash; six pinned fixture ZIP digests verified; original FULL remains failed."
    exit 0
}
$ledger=Read-Ledger
Assert-ControlAndSource
Assert-ScriptIdentities $ledger
Assert-InspectionProbe $ledger ($Phase -cne 'Restore')
$identity=Assert-Bundle
foreach ($key in @('candidate_sha256','source_manifest_sha256','release_pe_sha256','exe_sha256','exe_bytes','source_files')) {
    if ($ledger.source.$key -cne $identity[$key]) { throw "Captured bundle identity changed: $key" }
}
if ((Digest $contextPath) -cne $ledger.audit.context_sha256) { throw 'Qualification context changed' }
$installed=Join-Path $source 'build/Release/ClassicPhotoViewer.exe'
if ($Phase -ceq 'Restore') {
    if ($ledger.status -cne 'CAPTURED') { throw 'Candidate restoration ordering mismatch' }
    $current=Wait-CurrentSteps @('Build exact qualified revision tools') $ledger.execution.job_id
    [void](Required-Step $current 'Build exact qualified revision tools')
    [void](Assert-Plain $installed)
    Copy-Item -LiteralPath (Join-Path $capture 'ClassicPhotoViewer.exe') -Destination $installed -Force
    if ((Digest $installed) -cne $exeHash -or (Get-Item -LiteralPath $installed).Length -ne $exeBytes) { throw 'Original EXE restoration mismatch' }
    Record-InspectionBuild $ledger
    $binaries=@()
    foreach ($file in @(Get-ChildItem -LiteralPath (Join-Path $source 'build/Release') -File -Filter '*.exe' | Sort-Object Name)) {
        [void](Assert-Plain $file.FullName)
        $binaries+=[ordered]@{file=$file.Name;bytes=$file.Length;sha256=Digest $file.FullName}
    }
    if ($binaries.Count -lt 100) { throw 'Incomplete fresh tools build' }
    $binaryPath=Join-Path $evidence 'tool-binaries.json'
    Write-Json $binaryPath $binaries
    $ledger.tool_build.binary_inventory_sha256=Digest $binaryPath
    $ledger.identity.installed_exe_sha256=$exeHash;$ledger.status='RESTORED'
    Write-Json $ledgerPath $ledger
    Write-Output "RESTORED: original EXE $exeHash installed after fresh b8a tools build; no rebuilt candidate will be qualified."
    exit 0
}
if ((Digest $installed) -cne $exeHash -or (Get-Item -LiteralPath $installed).Length -ne $exeBytes) { throw 'Qualified original EXE changed' }
Assert-BinaryInventory $ledger
if ($Phase -ceq 'Verify') {
    if ($ledger.status -cne 'RESTORED') { throw 'Final EXE verification ordering mismatch' }
    $current=Wait-CurrentSteps $tailGates $ledger.execution.job_id
    foreach ($name in $tailGates) { [void](Required-Step $current $name) }
    $pe=Get-Content -LiteralPath (Join-Path $source 'build/release-pe.json') -Raw | ConvertFrom-Json
    if ($pe.status -cne 'PASS' -or $pe.version -cne '0.0.5' -or $pe.bytes -ne $exeBytes -or
        $pe.sha256.ToLowerInvariant() -cne $exeHash -or $pe.delay_imports -ne 0) { throw 'Final production PE identity mismatch' }
    $ledger.identity.final_exe_sha256=$exeHash
    $ledger.identity.final_manifest_sha256=$identity.source_manifest_sha256
    $ledger.status='IDENTITY_VERIFIED'
    Write-Json $ledgerPath $ledger
    Write-Output "Exact original clean-source release binary retained through all continuation gates: $exeHash"
    exit 0
}
if ($ledger.status -cne 'IDENTITY_VERIFIED') { throw 'Composite finalization ordering mismatch' }
[void](Original-Evidence)
$current=Wait-CurrentSteps (@('Capture original clean-source candidate','Upload captured clean-source candidate',
    'Build exact qualified revision tools','Restore exact qualified production EXE','Prepare continuation visual fixtures','Test native decoder',
    'Validate AVIF performance numeric parsing','Verify qualified production EXE identity')+$tailGates) $ledger.execution.job_id
$captureStep=Required-Step $current 'Capture original clean-source candidate'
$inputUpload=Required-Step $current 'Upload captured clean-source candidate'
$buildStep=Required-Step $current 'Build exact qualified revision tools'
$restoreStep=Required-Step $current 'Restore exact qualified production EXE'
$visualStep=Required-Step $current 'Prepare continuation visual fixtures'
$testStep=Required-Step $current 'Test native decoder'
$numericStep=Required-Step $current 'Validate AVIF performance numeric parsing'
$identityStep=Required-Step $current 'Verify qualified production EXE identity'
if (!($captureStep.number -lt $inputUpload.number -and $inputUpload.number -lt $buildStep.number -and
    $buildStep.number -lt $restoreStep.number -and $restoreStep.number -lt $visualStep.number -and $visualStep.number -lt $testStep.number -and
    $testStep.number -lt $numericStep.number -and $numericStep.number -lt $identityStep.number)) { throw 'Continuation qualification step ordering mismatch' }
foreach ($name in $tailGates) {
    $step=Required-Step $current $name
    if ($step.number -le $numericStep.number -or $step.number -ge $identityStep.number) { throw "Tail gate ordering mismatch: $name" }
}
[xml]$junit=Get-Content -LiteralPath (Join-Path $evidence 'ctest-results.xml') -Raw
$suite=$junit.testsuite
if ($null -eq $suite -or [int]$suite.tests -ne 136 -or [int]$suite.failures -ne 0 -or [int]$suite.disabled -ne 0 -or
    [int]$suite.skipped -ne 0 -or @($suite.testcase).Count -ne 136) { throw 'Fresh CTest must be exactly 136 passing cases without skips' }
$numericPath=Join-Path $source 'build/avif-performance-numeric/report.json'
$numeric=Get-Content -LiteralPath $numericPath -Raw | ConvertFrom-Json
if ($numeric.status -cne 'PASS' -or $numeric.expected_positive -ne 4 -or $numeric.positive -ne 4 -or
    $numeric.expected_negative -ne 10 -or $numeric.negative -ne 10 -or
    $numeric.measurement_script_sha256 -cne $ledger.harness.fixed_sha256) { throw 'Actual-helper Decimal regression evidence mismatch' }
Copy-Item -LiteralPath $numericPath -Destination (Join-Path $evidence 'avif-performance-numeric.json')
$ledger.tool_build.ctest_tests=136;$ledger.tool_build.ctest_passed=136
$ledger.tool_build.ctest_failed=0;$ledger.tool_build.ctest_skipped=0;$ledger.tool_build.ctest_disabled=0
$ledger.status='PASS'
Write-Json $ledgerPath $ledger
Write-Output "COMPOSITE FULL PASS: original successful Linux plus seven original Windows prefix gates and 44 successful continuation tail gates; exact original EXE $exeHash. Original run remains failed."

