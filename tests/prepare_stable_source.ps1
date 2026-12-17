# Build the release application from a clean, self-contained source tree.
# The exact resulting viewer, Setup and thumbnail DLL replace the development
# binaries before full Windows production/GUI/COM/read-only qualification.
param([Parameter(Mandatory=$true)][string]$BuildDirectory)
$ErrorActionPreference = 'Stop'
$repo = (Get-Location).Path
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$out = Join-Path $build 'stable-source'
$source = Join-Path $out 'source'
if (Test-Path -LiteralPath $out) { throw 'Clean release source directory already exists' }
New-Item -ItemType Directory -Path $source | Out-Null
Copy-Item -LiteralPath (Join-Path $repo 'src') -Destination (Join-Path $source 'src') -Recurse
# Legacy comparison fixtures are only used in development benchmarks.
foreach ($name in @('packed_graphics.hpp','embedded_graphics.cpp','embedded_graphics.hpp')) {
    Remove-Item -LiteralPath (Join-Path $source "src/$name")
}
foreach ($name in @('LICENSE','.gitignore')) {
    Copy-Item -LiteralPath (Join-Path $repo $name) -Destination (Join-Path $source $name)
}
$cmake = [IO.File]::ReadAllText((Join-Path $repo 'CMakeLists.txt')).Replace([string][char]13,'')
if ($cmake -notmatch 'project\(ClassicPhotoViewer VERSION ([0-9]+\.[0-9]+\.[0-9]+(?:\.[0-9]+)?) LANGUAGES CXX\)') { throw 'Expected release version' }
$version=$Matches[1]
Copy-Item -LiteralPath (Join-Path $repo "docs/RELEASE_${version}_README.md") -Destination (Join-Path $source 'README.md')
New-Item -ItemType Directory -Path (Join-Path $source 'tools') | Out-Null
Copy-Item -LiteralPath (Join-Path $repo 'tools/embed_install_payload.cpp') -Destination (Join-Path $source 'tools/embed_install_payload.cpp')
$end = $cmake.IndexOf('enable_testing()')
if ($end -lt 0) { throw 'Missing test boundary in development CMake' }
$cmake = $cmake.Substring(0,$end)
$start = $cmake.IndexOf('    add_executable(cpv_visual_probe WIN32')
$anchor = "    if(MSVC)"+[char]10+"      target_compile_options(ClassicPhotoViewer PRIVATE /Gy /Gw)"
$stop = $cmake.IndexOf($anchor)
if ($start -lt 0 -or $stop -le $start) { throw 'Unexpected production/test CMake structure' }
$cmake = $cmake.Remove($start,$stop-$start)
if ($cmake.Replace('tools/embed_install_payload.cpp','') -match 'cpv_visual_probe|cpv_verify_png_pixels|cpv_verify_icon|tests/|tools/|add_test\(') { throw 'Test dependency in clean production CMake' }
[IO.File]::WriteAllText((Join-Path $source 'CMakeLists.txt'),$cmake,(New-Object Text.UTF8Encoding($false)))
$files = @(Get-ChildItem -LiteralPath $source -Recurse -File -Force | Sort-Object FullName)
if ($files.Count -lt 200) { throw 'Incomplete native AVIF production source' }
$manifest = @()
foreach ($file in $files) {
    $relative = $file.FullName.Substring($source.Length+1).Replace('\','/')
    if ($file.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Source reparse point: $relative" }
    if ($relative -notmatch '^(src/[^/]+|tools/embed_install_payload\.cpp|CMakeLists\.txt|README\.md|LICENSE|\.gitignore)$') { throw "Unexpected clean source path: $relative" }
    if ($relative.StartsWith('src/') -or $relative.StartsWith('tools/')) {
        $original = Join-Path $repo $relative
        if ((Get-FileHash -LiteralPath $original -Algorithm SHA256).Hash -cne (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash) { throw "Source copy mismatch: $relative" }
    }
    $manifest += [ordered]@{path=$relative; bytes=$file.Length; sha256=(Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash.ToLowerInvariant()}
}
[IO.File]::WriteAllText((Join-Path $out 'source-manifest.json'),(ConvertTo-Json -InputObject $manifest -Depth 4),(New-Object Text.UTF8Encoding($false)))
$cleanBuild = Join-Path $out 'build'
& $env:CPV_CMAKE -S $source -B $cleanBuild -G 'Visual Studio 17 2022' -A x64
if ($LASTEXITCODE -ne 0) { throw 'Clean source configure failed' }
& $env:CPV_CMAKE --build $cleanBuild --config Release --parallel --target ClassicPhotoViewerSetup
if ($LASTEXITCODE -ne 0) { throw 'Clean source standalone build failed' }
$exe = Join-Path $cleanBuild 'Release/ClassicPhotoViewer.exe'
$setup = Join-Path $cleanBuild 'Release/ClassicPhotoViewerSetup.exe'
$uninstall = Join-Path $cleanBuild 'Release/ClassicPhotoViewerUninstall.exe'
& (Join-Path $repo 'tests/verify_release_pe.ps1') -Exe $uninstall -Report (Join-Path $build 'uninstall-pe.json') -ExpectedVersion $version -Role Uninstall
if (!$?) { throw 'Clean uninstaller PE failed' }
Copy-Item -LiteralPath $uninstall -Destination (Join-Path $build 'Release/ClassicPhotoViewerUninstall.exe') -Force
$thumbnail = Join-Path $cleanBuild 'Release/ClassicPhotoThumbnail.dll'
$pe = Join-Path $out 'release-pe.json'
& (Join-Path $repo 'tests/verify_release_pe.ps1') -Exe $exe -Report $pe -ExpectedVersion $version
if (!$?) { throw 'Clean source release PE failed' }
& (Join-Path $repo 'tests/verify_release_pe.ps1') -Exe $setup -Report (Join-Path $out 'setup-pe.json') -ExpectedVersion $version -Role Setup
if (!$?) { throw 'Clean setup PE failed' }
& (Join-Path $repo 'tests/verify_release_pe.ps1') -Exe $thumbnail -Report (Join-Path $out 'thumbnail-pe.json') -ExpectedVersion $version -Role Thumbnail
if (!$?) { throw 'Clean thumbnail DLL PE failed' }
Copy-Item -LiteralPath $thumbnail -Destination (Join-Path $out 'ClassicPhotoThumbnail.dll')
Copy-Item -LiteralPath $thumbnail -Destination (Join-Path $build 'Release/ClassicPhotoThumbnail.dll') -Force
Copy-Item -LiteralPath $setup -Destination (Join-Path $out 'ClassicPhotoViewerSetup.exe')
Copy-Item -LiteralPath $setup -Destination (Join-Path $build 'Release/ClassicPhotoViewerSetup.exe') -Force
Copy-Item -LiteralPath $exe -Destination (Join-Path $out 'ClassicPhotoViewer.exe')
Copy-Item -LiteralPath $exe -Destination (Join-Path $build 'Release/ClassicPhotoViewer.exe') -Force
$hash = (Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash.ToLowerInvariant()
$result = [ordered]@{revision=$env:GITHUB_SHA; run_id=$env:GITHUB_RUN_ID; run_attempt=$env:GITHUB_RUN_ATTEMPT; version=$version; source_files=$files.Count; setup_sha256=(Get-FileHash -LiteralPath $setup -Algorithm SHA256).Hash.ToLowerInvariant(); setup_bytes=(Get-Item -LiteralPath $setup).Length; thumbnail_sha256=(Get-FileHash -LiteralPath $thumbnail -Algorithm SHA256).Hash.ToLowerInvariant(); thumbnail_bytes=(Get-Item -LiteralPath $thumbnail).Length; exe_sha256=$hash; exe_bytes=(Get-Item -LiteralPath $exe).Length; status='BUILT_FOR_FULL_QUALIFICATION'}
[IO.File]::WriteAllText((Join-Path $out 'candidate.json'),(ConvertTo-Json -InputObject $result -Depth 4),(New-Object Text.UTF8Encoding($false)))
Write-Output "Clean source build: $($files.Count) exact source files; production EXE SHA256=$hash; selected for all following production qualification"
