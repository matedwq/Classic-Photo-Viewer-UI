# Build the release application from a clean, self-contained source tree.
# The exact resulting EXE replaces the development-build EXE before the
# full Windows production/GUI/read-only/PE qualification steps execute.
param([Parameter(Mandatory=$true)][string]$BuildDirectory)
$ErrorActionPreference = 'Stop'
$repo = (Get-Location).Path
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$out = Join-Path $build 'stable-source'
$source = Join-Path $out 'source'
if (Test-Path -LiteralPath $out) { throw 'Clean release source directory already exists' }
New-Item -ItemType Directory -Path $source | Out-Null
Copy-Item -LiteralPath (Join-Path $repo 'src') -Destination (Join-Path $source 'src') -Recurse
foreach ($name in @('LICENSE','.gitignore')) {
    Copy-Item -LiteralPath (Join-Path $repo $name) -Destination (Join-Path $source $name)
}
Copy-Item -LiteralPath (Join-Path $repo 'docs/RELEASE_0.0.5_README.md') -Destination (Join-Path $source 'README.md')
$cmake = [IO.File]::ReadAllText((Join-Path $repo 'CMakeLists.txt')).Replace([string][char]13,'')
if ($cmake -notmatch 'project\(ClassicPhotoViewer VERSION 0\.0\.5 LANGUAGES CXX\)') { throw 'Expected dedicated 0.0.5 RC version' }
$end = $cmake.IndexOf('enable_testing()')
if ($end -lt 0) { throw 'Missing test boundary in development CMake' }
$cmake = $cmake.Substring(0,$end)
$start = $cmake.IndexOf('    add_executable(cpv_visual_probe WIN32')
$anchor = "    if(MSVC)"+[char]10+"      target_compile_options(ClassicPhotoViewer PRIVATE /Gy /Gw)"
$stop = $cmake.IndexOf($anchor)
if ($start -lt 0 -or $stop -le $start) { throw 'Unexpected production/test CMake structure' }
$cmake = $cmake.Remove($start,$stop-$start)
if ($cmake -match 'cpv_visual_probe|cpv_verify_png_pixels|cpv_verify_icon|tests/|tools/|add_test\(') { throw 'Test dependency in clean production CMake' }
[IO.File]::WriteAllText((Join-Path $source 'CMakeLists.txt'),$cmake,(New-Object Text.UTF8Encoding($false)))
$files = @(Get-ChildItem -LiteralPath $source -Recurse -File -Force | Sort-Object FullName)
if ($files.Count -lt 200) { throw 'Incomplete native AVIF production source' }
$manifest = @()
foreach ($file in $files) {
    $relative = $file.FullName.Substring($source.Length+1).Replace('\','/')
    if ($file.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Source reparse point: $relative" }
    if ($relative -notmatch '^(src/[^/]+|CMakeLists\.txt|README\.md|LICENSE|\.gitignore)$') { throw "Unexpected clean source path: $relative" }
    if ($relative.StartsWith('src/')) {
        $original = Join-Path $repo $relative
        if ((Get-FileHash -LiteralPath $original -Algorithm SHA256).Hash -cne (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash) { throw "Source copy mismatch: $relative" }
    }
    $manifest += [ordered]@{path=$relative; bytes=$file.Length; sha256=(Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash.ToLowerInvariant()}
}
[IO.File]::WriteAllText((Join-Path $out 'source-manifest.json'),(ConvertTo-Json -InputObject $manifest -Depth 4),(New-Object Text.UTF8Encoding($false)))
$cleanBuild = Join-Path $out 'build'
& $env:CPV_CMAKE -S $source -B $cleanBuild -G 'Visual Studio 17 2022' -A x64
if ($LASTEXITCODE -ne 0) { throw 'Clean source configure failed' }
& $env:CPV_CMAKE --build $cleanBuild --config Release --parallel --target ClassicPhotoViewer
if ($LASTEXITCODE -ne 0) { throw 'Clean source standalone build failed' }
$exe = Join-Path $cleanBuild 'Release/ClassicPhotoViewer.exe'
$pe = Join-Path $out 'release-pe.json'
& (Join-Path $repo 'tests/verify_release_pe.ps1') -Exe $exe -Report $pe
if (!$?) { throw 'Clean source release PE failed' }
Copy-Item -LiteralPath $exe -Destination (Join-Path $out 'ClassicPhotoViewer.exe')
Copy-Item -LiteralPath $exe -Destination (Join-Path $build 'Release/ClassicPhotoViewer.exe') -Force
$hash = (Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash.ToLowerInvariant()
$result = [ordered]@{revision=$env:GITHUB_SHA; run_id=$env:GITHUB_RUN_ID; run_attempt=$env:GITHUB_RUN_ATTEMPT; version='0.0.5'; source_files=$files.Count; exe_sha256=$hash; exe_bytes=(Get-Item -LiteralPath $exe).Length; status='BUILT_FOR_FULL_QUALIFICATION'}
[IO.File]::WriteAllText((Join-Path $out 'candidate.json'),(ConvertTo-Json -InputObject $result -Depth 4),(New-Object Text.UTF8Encoding($false)))
Write-Output "Clean source build: $($files.Count) exact source files; production EXE SHA256=$hash; selected for all following production qualification"
