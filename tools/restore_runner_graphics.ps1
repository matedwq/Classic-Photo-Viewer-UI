param(
    [Parameter(Mandatory=$true)][string]$CaptureTool,
    [Parameter(Mandatory=$true)][string]$Destination
)
$ErrorActionPreference = 'Stop'
if (-not $env:LOCALAPPDATA) { throw 'LOCALAPPDATA is required for runner-local asset store' }
$root = Join-Path $env:LOCALAPPDATA 'ClassicPhotoViewer\asset-store'
$store = Join-Path $root 'windows10-graphics-v1'
$manifestName = 'sha256-manifest.json'
New-Item -ItemType Directory -Path $root -Force | Out-Null
function Get-AssetRows([string]$dir) {
    $files = @(Get-ChildItem -LiteralPath $dir -File -Recurse -Force | Where-Object { $_.FullName -ne (Join-Path $dir $manifestName) } | Sort-Object FullName)
    foreach ($f in $files) {
        if ($f.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'Reparse point in asset store' }
        $rel = $f.FullName.Substring($dir.Length+1).Replace('\','/')
        [pscustomobject]@{ path=$rel; bytes=$f.Length; sha256=(Get-FileHash -LiteralPath $f.FullName -Algorithm SHA256).Hash.ToLowerInvariant() }
    }
}
function Assert-AssetStore([string]$dir) {
    if (-not (Test-Path -LiteralPath (Join-Path $dir $manifestName) -PathType Leaf)) { throw 'Asset manifest missing; do not silently regenerate' }
    if (@(Get-ChildItem -LiteralPath $dir -Recurse -Force | Where-Object { $_.Attributes -band [IO.FileAttributes]::ReparsePoint }).Count) { throw 'Reparse point in asset store' }
    $expected = @(Get-Content -LiteralPath (Join-Path $dir $manifestName) -Raw | ConvertFrom-Json)
    $actual = @(Get-AssetRows $dir)
    if ($expected.Count -ne $actual.Count -or $actual.Count -lt 120) { throw 'Asset inventory mismatch' }
    for ($i=0; $i -lt $actual.Count; ++$i) {
        if ($expected[$i].path -cne $actual[$i].path -or $expected[$i].bytes -ne $actual[$i].bytes -or $expected[$i].sha256 -cne $actual[$i].sha256) { throw ('Asset integrity mismatch: '+$actual[$i].path) }
    }
    foreach ($required in @('candidate.ico','catalog.tsv','inventory.txt','provenance.txt')) {
        if (-not (Test-Path -LiteralPath (Join-Path $dir $required) -PathType Leaf)) { throw "Required asset file missing: $required" }
    }
    $images = @(Get-ChildItem -LiteralPath $dir -File | Where-Object { $_.Name -match '^graphics_\d+\.(png|dib)$' })
    if ($images.Count -ne 119) { throw "Expected 119 original image resources, got $($images.Count)" }
    Write-Output "Runner-local asset manifest SHA256: $((Get-FileHash -LiteralPath (Join-Path $dir $manifestName) -Algorithm SHA256).Hash)"
    Write-Output "Runner-local asset integrity: $($actual.Count) files PASS"
}
$lock = $null
try {
    $until = [DateTime]::UtcNow.AddMinutes(5)
    while ($null -eq $lock) {
        try { $lock = [IO.File]::Open((Join-Path $root 'windows10-graphics-v1.lock'),[IO.FileMode]::OpenOrCreate,[IO.FileAccess]::ReadWrite,[IO.FileShare]::None) }
        catch [IO.IOException] {
            if ([DateTime]::UtcNow -ge $until) { throw }
            Start-Sleep -Milliseconds 250
        }
    }
    if (-not (Test-Path -LiteralPath $store)) {
        $stage = Join-Path $root ('bootstrap-'+[Guid]::NewGuid().ToString('N'))
        try {
            New-Item -ItemType Directory -Path $stage | Out-Null
            $dll = Join-Path $env:ProgramFiles 'Windows Photo Viewer\PhotoViewer.dll'
            if (-not (Test-Path -LiteralPath $dll -PathType Leaf)) { throw 'First bootstrap requires the qualified Windows 10 PhotoViewer.dll on this runner' }
            $os = Get-CimInstance Win32_OperatingSystem
            if ($os.Version -notlike '10.0.*' -or [int]$os.BuildNumber -ge 22000 -or $os.ProductType -ne 1) { throw 'Expected Windows 10 client as graphics reference' }
            $hash = (Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash
            $version = (Get-Item -LiteralPath $dll).VersionInfo.FileVersion
            & $CaptureTool $dll $stage
            if ($LASTEXITCODE -ne 0) { throw "Initial asset capture failed: $LASTEXITCODE" }
            "Source SHA256: $hash; version: $version; OS: $($os.Caption) $($os.Version)" | Out-File -LiteralPath (Join-Path $stage 'provenance.txt') -Encoding utf8
            Remove-Item -LiteralPath (Join-Path $stage 'atlas.html'),(Join-Path $stage 'original_graphics.hpp') -Force
            @(Get-AssetRows $stage) | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $stage $manifestName) -Encoding utf8
            Assert-AssetStore $stage
            [IO.Directory]::Move($stage,$store)
            Write-Output 'Runner-local asset cache: BOOTSTRAP (one extraction)'
        } finally {
            if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
        }
    } else {
        Write-Output 'Runner-local asset cache: HIT (no PhotoViewer.dll access)'
    }
    Assert-AssetStore $store
    if (Test-Path -LiteralPath $Destination) { throw 'Destination must be a fresh build directory' }
    Copy-Item -LiteralPath $store -Destination $Destination -Recurse
    Assert-AssetStore $Destination
} finally {
    if ($null -ne $lock) { $lock.Dispose() }
}
