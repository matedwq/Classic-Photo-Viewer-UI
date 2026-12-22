# Publish an exact, fully qualified native-integration release. PowerShell 5.1.
# PlanOnly prepares the complete immutable plan without remote mutations.
param(
    [Parameter(Mandatory=$true)][ValidateSet('0.5.3')][string]$Version,
    [Parameter(Mandatory=$true)][ValidatePattern('^[1-9][0-9]*$')][string]$QualifiedRun,
    [Parameter(Mandatory=$true)][ValidatePattern('^[a-f0-9]{64}$')][string]$QualifiedRevision,
    [Parameter(Mandatory=$true)][ValidatePattern('^[a-f0-9]{64}$')][string]$PreviousMain,
    [Parameter(Mandatory=$true)][ValidatePattern('^[a-f0-9]{64}$')][string]$ExpectedExeSHA256,
    [Parameter(Mandatory=$true)][ValidatePattern('^[a-f0-9]{64}$')][string]$ExpectedSetupSHA256,
    [Parameter(Mandatory=$true)][ValidatePattern('^[a-f0-9]{64}$')][string]$ExpectedThumbnailSHA256,
    [Parameter(Mandatory=$true)][ValidatePattern('^[a-f0-9]{64}$')][string]$ExpectedSourceManifestSHA256,
    [Parameter(Mandatory=$true)][string]$ArtifactDirectory,
    [string]$ExpectedPlanPath,
    [switch]$PlanOnly
)
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
$artifactName='ClassicPhotoViewer-qualified-source'
$releaseName='Classic Photo Viewer UI '+$Version+' Stable - Windows x64 (AMD64)'
$repository='matedwq/Classic-Photo-Viewer-UI'
if ($env:GITHUB_REPOSITORY -cne $repository -or [string]::IsNullOrEmpty($env:CPV_TOKEN) -or
    $env:CPV_TOKEN -match '[\r\n]' -or [string]::IsNullOrEmpty($env:GITHUB_WORKSPACE)) { throw 'Repository, token and workflow workspace are required' }
Write-Output "::add-mask::$env:CPV_TOKEN"
$apiRoot=[uri]$env:GITHUB_API_URL
$server=[uri]$env:GITHUB_SERVER_URL
if ($apiRoot.Scheme -cne 'https' -or $server.Scheme -cne 'https' -or $apiRoot.UserInfo -or $server.UserInfo) { throw 'Expected HTTPS GitHub endpoints' }
$api=$apiRoot.AbsoluteUri.TrimEnd('/')+'/repos/'+$repository
$remote=$server.AbsoluteUri.TrimEnd('/')+'/'+$repository+'.git'
$headers=@{Authorization="Bearer $env:CPV_TOKEN";Accept='application/vnd.github+json';'X-GitHub-Api-Version'='2022-11-28'}
$utf8=New-Object System.Text.UTF8Encoding($false)
$reportPath=Join-Path $env:GITHUB_WORKSPACE 'publish-stable-result.json'
$report=[ordered]@{schema_version=1;status='VALIDATING';version=$version;qualified_run=$QualifiedRun;
    qualified_revision=$QualifiedRevision;previous_main=$PreviousMain;exe_sha256=$ExpectedExeSHA256;
    setup_sha256=$ExpectedSetupSHA256;thumbnail_sha256=$ExpectedThumbnailSHA256;source_manifest_sha256=$ExpectedSourceManifestSHA256;plan_only=[bool]$PlanOnly;assets=@()}
function Save-Publication {
    [IO.File]::WriteAllText($reportPath,(ConvertTo-Json -InputObject $report -Depth 12)+[char]10,$utf8)
}
function Digest([string]$path) { (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant() }
function Api([string]$path,[string]$method='Get',$body=$null,[switch]$Optional) {
    if (!$path.StartsWith('/') -or $path.Contains('://')) { throw 'Invalid API path' }
    $arguments=@{Uri=$api+$path;Method=$method;Headers=$headers;TimeoutSec=120;ErrorAction='Stop'}
    if ($null -ne $body) {
        $arguments.ContentType='application/json; charset=utf-8'
        $arguments.Body=ConvertTo-Json -InputObject $body -Depth 12 -Compress
    }
    try { return Invoke-RestMethod @arguments }
    catch {
        $status=0
        if ($_.Exception.Response) { $status=[int]$_.Exception.Response.StatusCode }
        if ($Optional -and $status -eq 404) { return $null }
        # Never echo request headers, bearer tokens, signed redirects or raw errors.
        throw "GitHub $method $path failed (HTTP $status)"
    }
}
function Api-Pages([string]$path,[string]$field='') {
    $values=New-Object 'System.Collections.Generic.List[object]'
    for ($page=1;$page -le 100;$page++) {
        $separator='?';if ($path.Contains('?')) { $separator='&' }
        $response=Api ($path+$separator+'per_page=100&page='+$page)
        # First assign the parsed response, then enumerate the value/property.
        # Windows PowerShell 5.1 may emit a root JSON array as one pipeline item;
        # @(Invoke-RestMethod ...) would preserve that unwanted outer wrapper.
        $chunk=@($response);if ($field) { $chunk=@($response.$field) }
        foreach ($value in $chunk) { if ($null -ne $value) { $values.Add($value) } }
        if ($chunk.Count -lt 100) { return $values.ToArray() }
    }
    throw "API pagination budget: $path"
}
function Required-Step($job,[string]$name) {
    $matches=@($job.steps | Where-Object { $_.name -ceq $name })
    if ($matches.Count -ne 1 -or $matches[0].status -cne 'completed' -or $matches[0].conclusion -cne 'success') {
        throw "Required FULL gate missing or unsuccessful: $($job.name) / $name"
    }
    return $matches[0]
}
function Hash-Bytes([byte[]]$bytes) {
    $hash=[Security.Cryptography.SHA256]::Create()
    try { return ([BitConverter]::ToString($hash.ComputeHash($bytes))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
}
function Commit-File-Hash([string]$revision,[string]$path) {
    if ($revision -cnotmatch '^[a-f0-9]{64}$' -or $path -cnotmatch '^tests/[A-Za-z0-9_.-]+\.ps1$') { throw 'Invalid pinned control file identity' }
    $file=Api ('/contents/'+$path+'?ref='+$revision)
    if ($file.type -cne 'file' -or $file.path -cne $path -or $file.encoding -cne 'base64' -or $file.sha -cnotmatch '^[a-f0-9]{64}$') { throw 'Pinned control Git file unavailable' }
    [byte[]]$bytes=[Convert]::FromBase64String([string]$file.content)
    if ($bytes.Length -ne $file.size) { throw 'Pinned control file size mismatch' }
    [byte[]]$header=[Text.Encoding]::ASCII.GetBytes('blob '+$bytes.Length+[char]0)
    if ((Hash-Bytes ([byte[]]($header+$bytes))) -cne $file.sha) { throw 'Pinned control Git blob SHA256 mismatch' }
    return (Hash-Bytes $bytes)
}
function Latest-Job($jobs,[string]$name) {
    $matching=@($jobs | Where-Object { $_.name -ceq $name } | Sort-Object @{Expression={[long]$_.id};Descending=$true})
    if ($matching.Count -eq 0) { throw "Missing required job: $name" }
    return $matching[0]
}
function Assert-Artifact($artifact,[string]$name,[string]$runId,[string]$revision) {
    if ($null -eq $artifact -or $artifact.name -cne $name -or $artifact.expired -or
        [string]$artifact.id -cnotmatch '^[1-9][0-9]*$' -or $artifact.size_in_bytes -le 0 -or
        $artifact.digest -cnotmatch '^sha256:[a-f0-9]{64}$' -or
        [string]$artifact.workflow_run.id -cne $runId -or $artifact.workflow_run.head_sha -cne $revision) { throw "Pinned artifact identity mismatch: $name" }
}
function Named-Artifact($artifacts,[string]$name,[string]$runId,[string]$revision) {
    $matches=@($artifacts | Where-Object { $_.name -ceq $name })
    if ($matches.Count -ne 1) { throw "Exactly one pinned artifact required: $name" }
    Assert-Artifact $matches[0] $name $runId $revision
    return $matches[0]
}
function Assert-Plain([string]$path,[bool]$directory=$false) {
    $item=Get-Item -LiteralPath $path -Force
    if ([bool]$item.PSIsContainer -ne $directory -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) { throw 'Indirect or unexpected artifact path' }
    return $item
}
function Invoke-GitChecked {
    $text=@(& git @args)
    if ($LASTEXITCODE -ne 0) { throw "Git command failed (exit $LASTEXITCODE)" }
    return $text
}
function Crlf-Only-Blob([string]$path) {
    # A qualified Windows checkout may have core.autocrlf enabled. Accept
    # that one reversible checkout representation only when its normalized
    # Git object is exactly the qualified blob; publish the artifact unchanged.
    $latin=[Text.Encoding]::GetEncoding(28591)
    $text=$latin.GetString([IO.File]::ReadAllBytes($path))
    if ($text.IndexOf([char]0) -ge 0 -or !$text.Contains("`r`n")) { throw 'Source provenance mismatch outside text checkout CRLF conversion' }
    $bytes=$latin.GetBytes($text.Replace("`r`n","`n"))
    $header=[Text.Encoding]::ASCII.GetBytes('blob '+$bytes.Length+[char]0)
    $stream=New-Object System.IO.MemoryStream
    $hash=[Security.Cryptography.SHA256]::Create()
    try {
        $stream.Write($header,0,$header.Length);$stream.Write($bytes,0,$bytes.Length);$stream.Position=0
        return ([BitConverter]::ToString($hash.ComputeHash($stream))).Replace('-','').ToLowerInvariant()
    } finally { $hash.Dispose();$stream.Dispose() }
}
function Release-For-Version {
    $matches=@(Api-Pages '/releases' | Where-Object { $_.tag_name -ceq $version })
    if ($matches.Count -gt 1) { throw 'Multiple releases/drafts use the stable tag' }
    if ($matches.Count -eq 1) { return $matches[0] }
    return $null
}
function Assert-Release($release,[string]$commit,[string]$body) {
    if ($release.tag_name -cne $version -or $release.target_commitish -cne $commit -or
        $release.name -cne $releaseName -or $release.body -cne $body -or $release.prerelease) {
        throw 'Existing release/draft does not match this exact qualification and commit'
    }
}
function Download-Asset($asset,[string]$target) {
    # Keep the bearer token on the API host. Follow a signed download redirect
    # with a separate unauthenticated request instead of forwarding credentials.
    Add-Type -AssemblyName System.Net.Http
    $handler=New-Object System.Net.Http.HttpClientHandler
    $handler.AllowAutoRedirect=$false
    $client=New-Object System.Net.Http.HttpClient($handler)
    $client.Timeout=[TimeSpan]::FromMinutes(5)
    $request=New-Object System.Net.Http.HttpRequestMessage([Net.Http.HttpMethod]::Get,($api+'/releases/assets/'+$asset.id))
    $request.Headers.Authorization=New-Object System.Net.Http.Headers.AuthenticationHeaderValue('Bearer',$env:CPV_TOKEN)
    $request.Headers.Accept.ParseAdd('application/octet-stream')
    $request.Headers.UserAgent.ParseAdd('ClassicPhotoViewer-Stable-Publisher')
    $request.Headers.Add('X-GitHub-Api-Version','2022-11-28')
    $response=$null
    try {
        $response=$client.SendAsync($request).GetAwaiter().GetResult()
        if ([int]$response.StatusCode -eq 200) {
            [IO.File]::WriteAllBytes($target,$response.Content.ReadAsByteArrayAsync().GetAwaiter().GetResult())
        } elseif ([int]$response.StatusCode -in @(301,302,303,307,308)) {
            $location=$response.Headers.Location
            if ($null -eq $location -or !$location.IsAbsoluteUri -or $location.Scheme -cne 'https' -or $location.UserInfo) { throw 'Invalid asset download redirect' }
            try { Invoke-WebRequest -UseBasicParsing -Uri $location.AbsoluteUri -OutFile $target -TimeoutSec 300 -ErrorAction Stop | Out-Null }
            catch { throw 'Asset byte verification download failed' }
        } else { throw "Asset download failed (HTTP $([int]$response.StatusCode))" }
    } finally {
        if ($null -ne $response) { $response.Dispose() }
        $request.Dispose();$client.Dispose();$handler.Dispose()
    }
}
function Verify-Asset($asset,$expected) {
    if ($asset.name -cne $expected.name -or $asset.state -cne 'uploaded' -or $asset.size -ne $expected.bytes) { throw "Release asset state/size mismatch: $($expected.name)" }
    if ($asset.name -ceq 'ClassicPhotoViewerSetup.exe' -and $asset.digest -cne ('sha256:'+$expected.sha256)) { throw 'Updater Setup asset requires the exact GitHub SHA256 digest' }
    if ($asset.digest) {
        if ($asset.digest -cne ('sha256:'+$expected.sha256)) { throw "Release asset digest mismatch: $($expected.name)" }
    } else {
        $download=Join-Path $work ('verify-'+$asset.id+'.bin')
        Download-Asset $asset $download
        if ((Get-Item -LiteralPath $download).Length -ne $expected.bytes -or (Digest $download) -cne $expected.sha256) { throw "Release asset downloaded bytes mismatch: $($expected.name)" }
        Remove-Item -LiteralPath $download -Force
    }
}
function Ensure-Asset($release,$expected) {
    $assets=@(Api-Pages ('/releases/'+$release.id+'/assets'))
    $existing=@($assets | Where-Object { $_.name -ceq $expected.name })
    if ($existing.Count -gt 1) { throw 'Duplicate release asset name' }
    if ($existing.Count -eq 1) {
        if ($existing[0].state -ceq 'starter' -and $existing[0].size -eq 0 -and $release.draft) {
            # Only an empty interrupted upload in our exact pinned draft is removed.
            [void](Api ('/releases/assets/'+$existing[0].id) 'Delete')
        } else { Verify-Asset $existing[0] $expected;return }
    }
    if (!$release.draft) { throw 'Published release is missing a required asset' }
    $url=($release.upload_url -split '\{')[0]+'?name='+[Uri]::EscapeDataString($expected.name)
    $upload=[uri]$url
    $trusted=$upload.Host -ceq $apiRoot.Host -or ($server.Host -ceq 'github.com' -and $upload.Host -ceq 'uploads.github.com')
    if (!$trusted -or $upload.Scheme -cne 'https' -or $upload.UserInfo) { throw 'Unexpected upload endpoint' }
    try { $asset=Invoke-RestMethod -Method Post -Uri $upload.AbsoluteUri -Headers $headers -ContentType $expected.content_type -InFile $expected.path -TimeoutSec 300 -ErrorAction Stop }
    catch { throw "Release upload failed: $($expected.name); retry will verify any completed upload" }
    Verify-Asset $asset $expected
}
function Recheck-Qualification {
    $latest=Api ('/actions/runs/'+$QualifiedRun)
    if ($latest.head_sha -cne $QualifiedRevision -or $latest.status -cne 'completed' -or
        $latest.conclusion -cne 'success' -or $latest.run_attempt -ne $run.run_attempt) { throw 'Qualification run changed during publication preparation' }
    $currentArtifacts=@(Api-Pages ('/actions/runs/'+$QualifiedRun+'/artifacts') 'artifacts')
    foreach ($snapshot in @($artifacts[0],$nativeEvidence)) {
        $now=Named-Artifact $currentArtifacts $snapshot.name $QualifiedRun $QualifiedRevision
        if ($now.id -ne $snapshot.id -or $now.digest -cne $snapshot.digest) { throw 'Pinned qualification artifact changed during publication' }
    }
    $current=@(Api-Pages ('/actions/runs/'+$QualifiedRun+'/jobs?filter=all') 'jobs')
    foreach ($name in @('portable-codec','windows')) {
        $job=@($current | Where-Object { $_.name -ceq $name } | Sort-Object @{Expression={[long]$_.id};Descending=$true})
        if ($job.Count -eq 0 -or $job[0].id -ne $selected[$name].id -or
            $job[0].status -cne 'completed' -or $job[0].conclusion -cne 'success') { throw 'Latest qualified job changed during publication preparation' }
    }
}
function Verify-RemoteTree([string]$commit,[string]$treeId) {
    $object=Api ('/git/commits/'+$commit)
    if ($object.sha -cne $commit -or @($object.parents).Count -ne 1 -or
        $object.parents[0].sha -cne $PreviousMain -or $object.tree.sha -cne $treeId) { throw 'Published commit parent/tree mismatch' }
    $tree=Api ('/git/trees/'+$treeId+'?recursive=1')
    $blobs=@($tree.tree | Where-Object { $_.type -ceq 'blob' })
    $directories=@($tree.tree | Where-Object { $_.type -ceq 'tree' })
    if ($tree.truncated -or $blobs.Count -ne $rows.Count -or $directories.Count -ne 2 -or
        (($directories.path | Sort-Object) -join '|') -cne 'src|tools' -or @($tree.tree).Count -ne $rows.Count+2) { throw 'Published clean-source tree inventory mismatch' }
    foreach ($blob in $blobs) {
        if (!$expected.ContainsKey($blob.path) -or $blob.mode -cne '100644' -or
            $blob.sha -cne $blobIds[$blob.path] -or $blob.size -ne $expected[$blob.path].bytes) { throw 'Published source blob identity mismatch' }
    }
}

# Explicit mandatory FULL gates; optional legacy Pillow lookup and artifact-only
# steps do not substitute for these production and independent checks.
$linuxGates=@(
    'Independent real AVIF container qualification',
    'Strict independent inverse vectors and targeted real coverage (dav1d)',
    'Native AVIF production dispatch qualification (Linux)',
    'Build fully instrumented native AV1 and AVIF',
    'ASan UBSan and leak qualification of native AV1 and AVIF',
    'Native AVIF 4K and 12MP performance qualification (Linux)',
    'Independent native file checksum oracle',
    'Independent zlib encoder interoperability',
    'Independent PNG color and depth zlib oracle',
    'Independent APNG rational canvas oracle',
    'Final independent PNG and APNG qualification',
    'Independent GIF Pillow stored oracle',
    'Independent animated GIF Pillow stored oracle',
    'Final GIF independent palette corpus, limits and long playback',
    'Independent classic TIFF uncompressed strip oracle',
    'Independent TIFF extended color oracle',
    'Independent TIFF alpha planar and libtiff oracle',
    'TIFF PackBits color and alpha planar qualification',
    'TIFF LZW color and independent encoder qualification',
    'TIFF DEFLATE and horizontal predictor qualification',
    'Native TIFF tiles and independent libtiff tile encoder',
    'Native BigTIFF and independent libtiff BigTIFF encoder',
    'TIFF baseline JPEG and independent libtiff JPEG oracle',
    'TIFF orientation and conventional CMYK qualification',
    'TIFF native CCITT fax qualification',
    'TIFF JPEG planar RGB and CMYK qualification',
    'TIFF FillOrder2 independent writer and sample qualification',
    'Final TIFF production dispatch corpus qualification',
    'Independent libwebp container qualification',
    'Independent libwebp VP8L entropy pixel qualification',
    'Independent libwebp VP8L spatial group qualification',
    'Independent libwebp VP8L inverse transform qualification',
    'Independent libwebp actual lossless encoder qualification',
    'VP8 boolean decoder and independent lossy control prefix qualification',
    'VP8 keyframe mode and coefficient probability qualification',
    'VP8 native coefficient entropy and dequantization qualification',
    'VP8 unfiltered YUV reconstruction qualification',
    'VP8 filtered YUV qualification',
    'VP8 default BGRA pixel qualification',
    'Final native VP8 lossy encoder and malformed qualification',
    'Independent raw and compressed WebP alpha qualification',
    'Final WebP alpha encoder profiles and unified frame qualification',
    'Independent WebP animated frame rectangle qualification',
    'Independent WebP animation full canvas qualification',
    'Independent WebP repeated playback qualification',
    'Independent production WebP signature dispatch',
    'Final WebP multi-partition and performance qualification',
    'Independent BMFF structure qualification',
    'Independent HEIF item identity and extent qualification',
    'Independent HEIF property association and reference qualification',
    'Independent HEIF typed property qualification',
    'Independent actual encoded HEIC container qualification',
    'Independent HEVC NAL and RBSP qualification',
    'Independent HEVC VPS SPS prefix qualification',
    'Independent HEVC VPS and SPS core qualification',
    'Independent HEVC SPS VUI and extension qualification',
    'Independent HEVC PPS qualification',
    'Independent HEVC IDR slice header qualification',
    'HEVC picture linkage qualification',
    'Independent HEVC substream mapping and scope qualification',
    'Independent HEVC CABAC integer interval qualification',
    'Independent HEVC first CTU syntax and real prefix smoke',
    'Independent HEVC CU quadtree and intra prediction syntax',
    'Independent HEVC transform tree CBF and QP delta syntax',
    'Independent HEVC last significant coefficient and grouped scan',
    'Independent HEVC significant group and coefficient flags',
    'Independent HEVC full residual syntax and signed levels',
    'Independent HEVC integrated first CTU and QP group traversal',
    'Independent HEVC full raster slice traversal',
    'Independent FFmpeg HEVC quantized coefficient trace',
    'Independent FFmpeg HEVC inverse quantization trace',
    'Independent FFmpeg HEVC integer inverse transform',
    'Independent FFmpeg HEVC inverse transform basis and stress vectors',
    'Independent FFmpeg HEVC prepared-edge intra prediction',
    'HEVC intra reference substitution and independent FFmpeg smoothing',
    'Independent FFmpeg HEVC pre-filter pixel reconstruction',
    'Independent FFmpeg HEVC deblocking kernels',
    'Independent HEVC deblocking QP thresholds',
    'Independent FFmpeg HEVC deblocked picture planes',
    'Generate independent direct Main10 and Main Still Picture fixtures',
    'Active lossy HEVC Deblocking qualification',
    'Independent FFmpeg HEVC SAO kernel qualification',
    'Generate independent SAO-enabled Main and Main10 fixtures',
    'Independent FFmpeg HEVC final deblock and SAO picture planes',
    'Generate independent cropped Main and Main10 fixtures',
    'Independent FFmpeg HEVC SPS conformance cropped planes',
    'Independent exact rational HEVC colour vectors',
    'Generate independent Main and Main10 VUI colour fixtures',
    'Independent HEVC final BGRA pictures and VUI qualification',
    'Independent HEIF raster composition and orientation',
    'HEIF direct selected item property and transformed raster qualification',
    'HEIF grid graph and independent composed YUV to BGRA qualification',
    'HEIF straight alpha graph and independent raw opacity qualification',
    'Independent HEVC raw sample triangulation and production Main10 Intra admission',
    'Independent complete HEIF graph and exact BGRA qualification',
    'Independent HEIF full-container differential reconciliation against exact graph evidence',
    'Real active DST4 and spatially variable QP qualification',
    'Independently authored HEIF orientation qualification',
    'Production HEIC HEIF signature dispatch exact qualification',
    'Prepare independently qualified same-run Windows HEIF fixtures',
    'Independent 4K and 12MP HEIF exact raster and performance baseline',
    'Independent actual image properties corpus'
)
$windowsGates=@(
    'Verify embedded installer payload matches the viewer',
    'Verify real native HTTPS update check',
    'Verify embedded graphics and independent WIC pixels',
    'Render visual qualification captures',
    'Strict read-only source qualification',
    'NTFS ACL and alternate-stream qualification',
    'Test native decoder',
    'Independent real AVIF same-run container qualification (Windows)',
    'Native AVIF production dispatch qualification (Windows)',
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
    'Verify generated icon payload',
    'HEIF GUI strict read-only qualification',
    'HEIF GUI NTFS denied write ACL and ADS qualification',
    'AVIF GUI strict read-only qualification',
    'AVIF GUI NTFS denied write ACL and ADS qualification',
    'Windows HEIF production performance baseline',
    'Independent native properties same-run fixture qualification (Windows)'
)

# P7 retains every P6 gate and adds the exact thumbnail and published-upgrade evidence.
$linuxGates += @(
    'Native thumbnail bounded decoder qualification (Linux)',
    'ASan UBSan and leak qualification of native thumbnails',
    'Verify thumbnail reference tool capabilities (Linux)',
    'Independent base thumbnail reference qualification (Linux)',
    'Independent HEIF thumbnail reference qualification (Linux)',
    'Independent AVIF thumbnail reference qualification (Linux)'
)
$linuxGates += @(
    'HEIC independent WPP and scaling reference pixels on Linux',
    'HEIC WPP and color ASan UBSan qualification',
    'Native DNG sensor and display qualification',
    'DNG ASan UBSan and leak qualification',
    'Generate independent JPEG XL references',
    'JPEG XL pixel and animation qualification on Linux',
    'JPEG XL ASan UBSan and leak qualification'
)
$windowsGates += @(
    'HEIC independent WPP and scaling reference pixels on Windows',
    'JPEG XL production pixels and animation qualification on Windows',
    'Native thumbnail DLL PE and export qualification',
    'Published P6 to P5 native upgrade qualification',
    'Machine installation and live P6 migration',
    'Professional formats and large PNG native COM pixels',
    'Native thumbnail COM and bounded decoder qualification (Windows)',
    'Native base thumbnail COM and source protection qualification (Windows)',
    'Native HEIF thumbnail COM and source protection qualification (Windows)',
    'Native AVIF thumbnail COM and source protection qualification (Windows)',
    'Native thumbnail isolated Shell and cache qualification (Windows)'
)

Save-Publication
$savedEnvironment=@{}
$environmentNames=@('GIT_CONFIG_COUNT','GIT_CONFIG_KEY_0','GIT_CONFIG_VALUE_0','GIT_CONFIG_NOSYSTEM','GIT_CONFIG_GLOBAL',
    'GIT_AUTHOR_NAME','GIT_AUTHOR_EMAIL','GIT_AUTHOR_DATE','GIT_COMMITTER_NAME','GIT_COMMITTER_EMAIL','GIT_COMMITTER_DATE',
    'GIT_TRACE','GIT_TRACE_CURL','GIT_CURL_VERBOSE','GIT_TRACE_PACKET','GIT_TRACE2','GIT_TRACE2_EVENT','GIT_TRACE2_PERF','GIT_TERMINAL_PROMPT')
$locationPushed=$false
try {
    $artifact=(Assert-Plain $ArtifactDirectory $true).FullName
    $source=Join-Path $artifact 'source'
    [void](Assert-Plain $source $true)
    $rootEntries=@(Get-ChildItem -LiteralPath $artifact -Force)
    if ((($rootEntries.Name | Sort-Object) -join '|') -cne 'candidate.json|ClassicPhotoThumbnail.dll|ClassicPhotoViewer.exe|ClassicPhotoViewerSetup.exe|release-pe.json|setup-pe.json|source|source-manifest.json|thumbnail-pe.json') { throw 'Qualified artifact root inventory mismatch' }
    foreach ($entry in $rootEntries) { [void](Assert-Plain $entry.FullName ($entry.Name -ceq 'source')) }
    $manifestPath=Join-Path $artifact 'source-manifest.json'
    if ((Digest $manifestPath) -cne $ExpectedSourceManifestSHA256) { throw 'Pinned source manifest SHA256 mismatch' }
    $candidate=Get-Content -LiteralPath (Join-Path $artifact 'candidate.json') -Raw | ConvertFrom-Json
    $pe=Get-Content -LiteralPath (Join-Path $artifact 'release-pe.json') -Raw | ConvertFrom-Json
    $exe=Join-Path $artifact 'ClassicPhotoViewer.exe'
    if ($candidate.revision -cne $QualifiedRevision -or [string]$candidate.run_id -cne $QualifiedRun -or
        [string]$candidate.run_attempt -cnotmatch '^[1-9][0-9]*$' -or $candidate.version -cne $version -or
        $candidate.status -cne 'BUILT_FOR_FULL_QUALIFICATION' -or $candidate.exe_sha256 -cne $ExpectedExeSHA256 -or
        $candidate.exe_bytes -ne (Get-Item -LiteralPath $exe).Length -or (Digest $exe) -cne $ExpectedExeSHA256 -or
        $pe.status -cne 'PASS' -or $pe.version -cne $version -or $pe.product_version -cne $version -or
        $pe.author -cne 'matedwq' -or $pe.architecture -cne 'AMD64' -or $pe.pe -cne 'PE32+' -or
        $pe.subsystem -cne 'Windows GUI' -or $pe.bytes -ne $candidate.exe_bytes -or
        $pe.sha256.ToLowerInvariant() -cne $ExpectedExeSHA256 -or $pe.delay_imports -ne 0) { throw 'Qualified candidate/PE/executable identity mismatch' }
    $setup=Join-Path $artifact 'ClassicPhotoViewerSetup.exe'
    $setupPe=Get-Content -LiteralPath (Join-Path $artifact 'setup-pe.json') -Raw | ConvertFrom-Json
    if ($candidate.setup_sha256 -cne $ExpectedSetupSHA256 -or (Digest $setup) -cne $ExpectedSetupSHA256 -or
        $candidate.setup_bytes -ne (Get-Item -LiteralPath $setup).Length -or $setupPe.role -cne 'Setup' -or
        $setupPe.status -cne 'PASS' -or $setupPe.version -cne $Version -or $setupPe.sha256 -ine $ExpectedSetupSHA256 -or
        $setupPe.original_filename -cne 'ClassicPhotoViewerSetup.exe' -or $setupPe.architecture -cne 'AMD64') { throw 'Qualified native Setup identity mismatch' }
    $thumbnail=Join-Path $artifact 'ClassicPhotoThumbnail.dll'
    $thumbnailPe=Get-Content -LiteralPath (Join-Path $artifact 'thumbnail-pe.json') -Raw | ConvertFrom-Json
    if ($candidate.thumbnail_sha256 -cne $ExpectedThumbnailSHA256 -or (Digest $thumbnail) -cne $ExpectedThumbnailSHA256 -or
        $candidate.thumbnail_bytes -ne (Get-Item -LiteralPath $thumbnail).Length -or $thumbnailPe.role -cne 'Thumbnail' -or
        $thumbnailPe.status -cne 'PASS' -or $thumbnailPe.version -cne $Version -or $thumbnailPe.sha256 -ine $ExpectedThumbnailSHA256 -or
        $thumbnailPe.original_filename -cne 'ClassicPhotoThumbnail.dll' -or $thumbnailPe.architecture -cne 'AMD64' -or
        ($thumbnailPe.exports -join ',') -cne 'DllCanUnloadNow,DllGetClassObject') { throw 'Qualified native thumbnail DLL identity mismatch' }
    $rows=Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
    if ($rows -isnot [array] -or $rows.Count -lt 200) { throw 'Source manifest must be a nonempty JSON array of source-file records' }
    $expected=New-Object 'System.Collections.Generic.Dictionary[string,object]' ([StringComparer]::Ordinal)
    $folded=New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    foreach ($row in $rows) {
        if ($null -eq $row -or (@($row.PSObject.Properties.Name | Sort-Object) -join ',') -cne 'bytes,path,sha256' -or
            $row.path -cnotmatch '^(src/[A-Za-z0-9][A-Za-z0-9_.-]*|tools/embed_install_payload\.cpp|CMakeLists\.txt|README\.md|LICENSE|\.gitignore)$' -or
            $row.sha256 -cnotmatch '^[a-f0-9]{64}$' -or ($row.bytes -isnot [int] -and $row.bytes -isnot [long]) -or
            $row.bytes -lt 0 -or !$folded.Add([string]$row.path)) { throw 'Source manifest path/hash/size or duplicate mismatch' }
        $expected.Add([string]$row.path,$row)
    }
    $entries=@(Get-ChildItem -LiteralPath $source -Recurse -Force)
    foreach ($entry in $entries) {
        $relative=$entry.FullName.Substring($source.Length+1).Replace('\','/')
        if ($entry.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'Source artifact reparse point' }
        if ($entry.PSIsContainer -and $relative -cnotin @('src','tools')) { throw 'Unexpected source directory' }
    }
    $files=@($entries | Where-Object { !$_.PSIsContainer })
    if ($rows.Count -lt 200 -or $rows.Count -ne $files.Count -or $rows.Count -ne $candidate.source_files) { throw 'Exact clean source inventory count mismatch' }
    foreach ($file in $files) {
        $relative=$file.FullName.Substring($source.Length+1).Replace('\','/')
        if (!$expected.ContainsKey($relative) -or $file.Length -ne $expected[$relative].bytes -or
            (Digest $file.FullName) -cne $expected[$relative].sha256) { throw "Source bytes/hash mismatch: $relative" }
    }
    foreach ($required in @('CMakeLists.txt','README.md','LICENSE','.gitignore','src/main.cpp','src/image_decode.cpp',
        'src/jpeg_arithmetic.inc','src/heif_icc.cpp','src/heif_icc.hpp','src/hevc_integrated.cpp','src/hevc_dequant.cpp','src/hevc_substreams.cpp',
        'src/camera_raw.cpp','src/camera_raw.hpp','src/camera_profiles.inc','src/camera_crx.cpp','src/camera_he.cpp','src/camera_raf.cpp',
        'src/camera_codec.cpp','src/camera_codec.hpp','src/cr2.cpp','src/cr2.hpp','src/cr2_profiles.inc',
        'src/raw_parallel.hpp','src/raw_info.hpp',
        'src/dng.cpp','src/dng.hpp','src/raw.cpp','src/raw.hpp','src/raw_jpeg.cpp','src/raw_jpeg.hpp',
        'src/jxl.hpp','src/jxl_internal.hpp','src/jxl.cpp','src/jxl_effects.cpp','src/jxl_icc.cpp','src/jxl_coding.cpp','src/jxl_modular.cpp',
        'src/jxl_vardct.cpp','src/jxl_transform.hpp','src/jxl_basis.hpp','src/jxl_transform.cpp','src/jxl_display.cpp',
        'src/avif_container.cpp','src/avif_direct.cpp','src/avif_raster.cpp','src/avif_transform.cpp',
        'src/app_icon_mesh.hpp','src/control_art.cpp','src/emit_controls.cpp','src/toolbar_shapes.hpp',
        'src/controls.cpp','src/ui_vector.cpp','src/ui_symbols.hpp','src/emit_app_icon.cpp','src/install_engine.cpp',
        'src/uninstall_main.cpp','src/uninstall_version.rc.in','src/dialog_style.hpp','src/toolbar_scale.hpp','src/about_dialog.hpp','src/setup_dialog.hpp','src/inspection_dialog.hpp',
        'src/update_dialog.cpp','src/thumbnail_core.cpp','src/thumbnail_admission.cpp','src/thumbnail_decode.cpp',
        'src/thumbnail_avif.cpp','src/thumbnail_provider.cpp','src/thumbnail_version.rc.in','tools/embed_install_payload.cpp')) {
        if (!$expected.ContainsKey($required)) { throw "Missing production source: $required" }
    }
    $run=Api ('/actions/runs/'+$QualifiedRun)
    if ([string]$run.id -cne $QualifiedRun -or $run.head_sha -cne $QualifiedRevision -or $run.status -cne 'completed' -or
        $run.conclusion -cne 'success' -or $run.path -cne '.github/workflows/build.yml' -or
        $run.repository.full_name -cne $repository -or [long]$run.run_attempt -lt [long]$candidate.run_attempt) { throw 'Pinned successful qualification run mismatch' }
    # A Windows-only retry reuses the successful Linux job. Select the latest
    # execution of each job from all attempts; never fall back past a failure.
    $jobs=@(Api-Pages ('/actions/runs/'+$QualifiedRun+'/jobs?filter=all') 'jobs')
    $selected=@{}
    foreach ($name in @('portable-codec','windows')) {
        $matching=@($jobs | Where-Object { $_.name -ceq $name } | Sort-Object @{Expression={[long]$_.id};Descending=$true})
        if ($matching.Count -eq 0) { throw "Missing required job: $name" }
        $job=$matching[0]
        if ($job.status -cne 'completed' -or $job.conclusion -cne 'success' -or
            [string]$job.run_id -cne $QualifiedRun -or $job.head_sha -cne $QualifiedRevision) { throw "Latest job execution unsuccessful: $name" }
        $selected[$name]=$job
    }
    $producer=@(Api-Pages ('/actions/runs/'+$QualifiedRun+'/attempts/'+$candidate.run_attempt+'/jobs') 'jobs' |
        Where-Object { $_.name -ceq 'windows' -and $_.status -ceq 'completed' -and $_.conclusion -ceq 'success' })
    if ($producer.Count -ne 1 -or $producer[0].id -ne $selected.windows.id) { throw 'Candidate attempt is not the successful Windows producer' }
    foreach ($name in $linuxGates) { [void](Required-Step $selected['portable-codec'] $name) }
    $buildStep=Required-Step $selected.windows 'Build exact release EXE from clean production sources'
    $identityStep=Required-Step $selected.windows 'Verify qualified production EXE identity'
    foreach ($name in $windowsGates) {
        $step=Required-Step $selected.windows $name
        if ($step.number -le $buildStep.number -or $step.number -ge $identityStep.number) { throw "Clean EXE qualification ordering mismatch: $name" }
    }
    foreach ($name in @('Verify frozen source graphics identity','Build directly from self-contained C++ sources')) { [void](Required-Step $selected.windows $name) }
    $artifacts=@(Api-Pages ('/actions/runs/'+$QualifiedRun+'/artifacts') 'artifacts' | Where-Object { $_.name -ceq $artifactName })
    if ($artifacts.Count -ne 1 -or $artifacts[0].expired -or
        [string]$artifacts[0].workflow_run.id -cne $QualifiedRun -or $artifacts[0].workflow_run.head_sha -cne $QualifiedRevision) { throw 'Qualified-source artifact producer/identity mismatch' }
    $qualifiedWindows=$selected.windows
    Assert-Artifact $artifacts[0] $artifactName $QualifiedRun $QualifiedRevision
    $nativeArtifacts=@(Api-Pages ('/actions/runs/'+$QualifiedRun+'/artifacts') 'artifacts')
    $nativeEvidence=Named-Artifact $nativeArtifacts 'Native-install-update-qualification' $QualifiedRun $QualifiedRevision
    $report.qualified_attempt=[string]$candidate.run_attempt
    $report.artifact_id=$artifacts[0].id
    $report.source_files=$rows.Count
    $report.exe_bytes=$candidate.exe_bytes
    $report.setup_bytes=$candidate.setup_bytes
    $report.thumbnail_bytes=$candidate.thumbnail_bytes
    $report.source_artifact_digest=$artifacts[0].digest
    $report.native_artifact_id=$nativeEvidence.id
    $report.native_artifact_digest=$nativeEvidence.digest
    $report.jobs=@($selected['portable-codec'].id,$selected.windows.id)
    $report.full_gates=[ordered]@{linux=$linuxGates.Count;windows=$windowsGates.Count}
    
    $work=Join-Path ([IO.Path]::GetTempPath()) ('cpv-publish-'+$version+'-'+$QualifiedRun+'-'+[guid]::NewGuid().ToString('N'))
    $treeDirectory=Join-Path $work 'repository';$assetDirectory=Join-Path $work 'assets'
    New-Item -ItemType Directory -Path $treeDirectory,$assetDirectory | Out-Null
    $report.work_directory=$work
    foreach ($name in $environmentNames) { $savedEnvironment[$name]=[Environment]::GetEnvironmentVariable($name,'Process') }
    $emptyConfig=Join-Path $work 'empty.gitconfig';[IO.File]::WriteAllText($emptyConfig,'',$utf8)
    $env:GIT_CONFIG_NOSYSTEM='1';$env:GIT_CONFIG_GLOBAL=$emptyConfig;$env:GIT_TERMINAL_PROMPT='0'
    foreach ($name in @('GIT_TRACE','GIT_TRACE_CURL','GIT_CURL_VERBOSE','GIT_TRACE_PACKET','GIT_TRACE2','GIT_TRACE2_EVENT','GIT_TRACE2_PERF')) {
        Remove-Item -LiteralPath ('Env:'+ $name) -ErrorAction SilentlyContinue
    }
    $auth=[Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes("x-access-token:$env:CPV_TOKEN"))
    Write-Output "::add-mask::$auth"
    $env:GIT_CONFIG_COUNT='1';$env:GIT_CONFIG_KEY_0='http.extraheader';$env:GIT_CONFIG_VALUE_0="AUTHORIZATION: basic $auth"
    Push-Location $treeDirectory;$locationPushed=$true
    [void](Invoke-GitChecked init --object-format=sha256)
    if ((Invoke-GitChecked rev-parse --show-object-format) -cne 'sha256') { throw 'Expected SHA256 Git repository' }
    [void](Invoke-GitChecked config core.autocrlf false)
    [void](Invoke-GitChecked config core.fileMode false)
    [void](Invoke-GitChecked config commit.gpgSign false)
    $fetchRevisions=@($PreviousMain,$QualifiedRevision)
    
    [void](Invoke-GitChecked fetch --no-tags --depth=1 $remote @fetchRevisions)
    foreach ($revision in $fetchRevisions) {
        if ((Invoke-GitChecked cat-file -t $revision) -cne 'commit') { throw 'Pinned Git commit unavailable' }
    }
    
    foreach ($dir in @('src','tools')) { New-Item -ItemType Directory -Path (Join-Path $treeDirectory $dir) | Out-Null }
    foreach ($row in $rows) {
        $destination=Join-Path $treeDirectory $row.path
        Copy-Item -LiteralPath (Join-Path $source $row.path) -Destination $destination
        if ((Get-Item -LiteralPath $destination).Length -ne $row.bytes -or (Digest $destination) -cne $row.sha256) { throw 'Prepared source copy identity mismatch' }
    }
    [void](Invoke-GitChecked add -f --all)
    $index=@(Invoke-GitChecked ls-files --stage)
    if ($index.Count -ne $rows.Count) { throw 'Clean Git index inventory mismatch' }
    $blobIds=@{}
    $report.checkout_crlf_paths=@()
    foreach ($line in $index) {
        if ($line -cnotmatch '^100644 ([a-f0-9]{64}) 0\t(.+)$') { throw 'Unexpected Git source mode/stage' }
        $blob=$Matches[1];$path=$Matches[2]
        if (!$expected.ContainsKey($path) -or $blob -cne (Invoke-GitChecked hash-object --no-filters (Join-Path $treeDirectory $path))) { throw 'Git index changed the qualified file bytes' }
        $blobIds[$path]=$blob
        if ($path -cne 'CMakeLists.txt') {
            $origin=$path;if ($path -ceq 'README.md') { $origin='docs/RELEASE_'+$Version+'_README.md' }
            $originalBlob=Invoke-GitChecked rev-parse ($QualifiedRevision+':'+$origin)
            if ($originalBlob -cne $blob) {
                if ((Crlf-Only-Blob (Join-Path $treeDirectory $path)) -cne $originalBlob) { throw "Source file does not originate in qualified revision: $path" }
                $report.checkout_crlf_paths+=$path
            }
        }
    }
    # Reproduce only the previously qualified production CMake extraction.
    $cmake=(@(Invoke-GitChecked show ($QualifiedRevision+':CMakeLists.txt')) -join "`n")+"`n"
    $cmake=$cmake.Replace([string][char]13,'')
    if ($cmake -notmatch ('project\(ClassicPhotoViewer VERSION '+[regex]::Escape($Version)+' LANGUAGES CXX\)')) { throw 'Qualified CMake version mismatch' }
    $end=$cmake.IndexOf('enable_testing()');if ($end -lt 0) { throw 'Qualified CMake test boundary missing' }
    $cmake=$cmake.Substring(0,$end)
    $start=$cmake.IndexOf('    add_executable(cpv_visual_probe WIN32')
    $stop=$cmake.IndexOf("    if(MSVC)"+[char]10+"      target_compile_options(ClassicPhotoViewer PRIVATE /Gy /Gw)")
    if ($start -lt 0 -or $stop -le $start) { throw 'Qualified production CMake extraction changed' }
    $cmake=$cmake.Remove($start,$stop-$start)
    $hash=[Security.Cryptography.SHA256]::Create()
    try { $cmakeHash=([BitConverter]::ToString($hash.ComputeHash($utf8.GetBytes($cmake)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($cmakeHash -cne $expected['CMakeLists.txt'].sha256 -or $cmake.Replace('tools/embed_install_payload.cpp','') -match 'cpv_visual_probe|cpv_verify_png_pixels|cpv_verify_icon|tests/|tools/|add_test\(') { throw 'Exact qualified standalone CMake mismatch' }
    $peScript=Join-Path $work 'qualified-verify-release-pe.ps1'
    [IO.File]::WriteAllText($peScript,((@(Invoke-GitChecked show ($QualifiedRevision+':tests/verify_release_pe.ps1')) -join "`n")+"`n"),$utf8)
    $freshPe=Join-Path $work 'verified-release-pe.json'
    & $peScript -Exe $exe -Report $freshPe -ExpectedVersion $Version
    if (!$?) { throw 'Fresh qualified PE inspection failed' }
    $checked=Get-Content -LiteralPath $freshPe -Raw | ConvertFrom-Json
    if ($checked.sha256.ToLowerInvariant() -cne $ExpectedExeSHA256 -or $checked.status -cne 'PASS' -or
        $checked.version -cne $version -or ($checked.imports -join ',') -cne ($pe.imports -join ',')) { throw 'Fresh PE inspection report mismatch' }
    $freshSetupPe=Join-Path $work 'verified-setup-pe.json'
    & $peScript -Exe $setup -Report $freshSetupPe -ExpectedVersion $Version -Role Setup
    if (!$?) { throw 'Fresh native Setup PE inspection failed' }
    $checkedSetup=Get-Content -LiteralPath $freshSetupPe -Raw | ConvertFrom-Json
    if ($checkedSetup.sha256 -ine $ExpectedSetupSHA256 -or $checkedSetup.status -cne 'PASS') { throw 'Fresh native Setup identity mismatch' }
    $freshThumbnailPe=Join-Path $work 'verified-thumbnail-pe.json'
    & $peScript -Exe $thumbnail -Report $freshThumbnailPe -ExpectedVersion $Version -Role Thumbnail
    if (!$?) { throw 'Fresh native thumbnail PE inspection failed' }
    $checkedThumbnail=Get-Content -LiteralPath $freshThumbnailPe -Raw | ConvertFrom-Json
    if ($checkedThumbnail.sha256 -ine $ExpectedThumbnailSHA256 -or $checkedThumbnail.status -cne 'PASS' -or
        ($checkedThumbnail.exports -join ',') -cne 'DllCanUnloadNow,DllGetClassObject') { throw 'Fresh native thumbnail identity mismatch' }
    $treeId=(Invoke-GitChecked write-tree).Trim()
    $when=[DateTimeOffset]::Parse([string]$qualifiedWindows.completed_at,[Globalization.CultureInfo]::InvariantCulture)
    $timestamp=$when.UtcDateTime.ToString("yyyy-MM-dd'T'HH:mm:ss'Z'",[Globalization.CultureInfo]::InvariantCulture)
    $env:GIT_AUTHOR_NAME='matedwq';$env:GIT_COMMITTER_NAME='matedwq'
    $env:GIT_AUTHOR_EMAIL='matedwq@users.noreply.github.com';$env:GIT_COMMITTER_EMAIL=$env:GIT_AUTHOR_EMAIL
    $env:GIT_AUTHOR_DATE=$timestamp;$env:GIT_COMMITTER_DATE=$timestamp
    $message=Join-Path $work 'commit-message.txt'
    $commitText=@(
        ('Classic Photo Viewer UI '+$Version+' Stable - native integration')
        ''
        ('Qualified-Revision: '+$QualifiedRevision)
        ('Qualified-Run: '+$QualifiedRun)
        ('Qualified-Windows-Attempt: '+$candidate.run_attempt)
        ('Source-Manifest-SHA256: '+$ExpectedSourceManifestSHA256)
        ('EXE-SHA256: '+$ExpectedExeSHA256)
        ('Setup-SHA256: '+$ExpectedSetupSHA256)
        ('Thumbnail-SHA256: '+$ExpectedThumbnailSHA256)
    ) -join "`n"
    
    [IO.File]::WriteAllText($message,$commitText+"`n",$utf8)
    $commit=(Invoke-GitChecked commit-tree $treeId -p $PreviousMain -F $message).Trim()
    if ($commit -cnotmatch '^[a-f0-9]{64}$' -or
        (Invoke-GitChecked rev-list --parents -n 1 $commit) -cne ($commit+' '+$PreviousMain)) { throw 'Stable commit must have exactly the existing main as its parent' }
    [void](Invoke-GitChecked merge-base --is-ancestor $PreviousMain $commit)
    $archive=Join-Path $assetDirectory ('ClassicPhotoViewer-'+$version+'-source.zip')
    [void](Invoke-GitChecked archive --format=zip ('--output='+$archive) $commit)
    $archiveHash=Digest $archive
    $exeAsset=Join-Path $assetDirectory ('ClassicPhotoViewer-'+$version+'-windows-x64.exe')
    Copy-Item -LiteralPath $exe -Destination $exeAsset
    if ((Digest $exeAsset) -cne $ExpectedExeSHA256) { throw 'Prepared executable asset identity mismatch' }
    $setupAsset=Join-Path $assetDirectory 'ClassicPhotoViewerSetup.exe'
    Copy-Item -LiteralPath $setup -Destination $setupAsset
    if ((Digest $setupAsset) -cne $ExpectedSetupSHA256) { throw 'Prepared Setup asset identity mismatch' }
    $thumbnailAsset=Join-Path $assetDirectory ('ClassicPhotoThumbnail-'+$version+'-windows-x64.dll')
    Copy-Item -LiteralPath $thumbnail -Destination $thumbnailAsset
    if ((Digest $thumbnailAsset) -cne $ExpectedThumbnailSHA256) { throw 'Prepared thumbnail asset identity mismatch' }
    $checksums=Join-Path $assetDirectory 'SHA256SUMS.txt'
    [IO.File]::WriteAllText($checksums,($ExpectedExeSHA256+'  '+[IO.Path]::GetFileName($exeAsset)+"`n"+
        $ExpectedSetupSHA256+'  ClassicPhotoViewerSetup.exe'+"`n"+
        $ExpectedThumbnailSHA256+'  '+[IO.Path]::GetFileName($thumbnailAsset)+"`n"+$archiveHash+'  '+[IO.Path]::GetFileName($archive)+"`n"),$utf8)
    $assets=@(
        [pscustomobject]@{name='ClassicPhotoViewerSetup.exe';path=$setupAsset;content_type='application/octet-stream';sha256=$ExpectedSetupSHA256;bytes=(Get-Item -LiteralPath $setupAsset).Length}
        [pscustomobject]@{name=[IO.Path]::GetFileName($exeAsset);path=$exeAsset;content_type='application/octet-stream';sha256=$ExpectedExeSHA256;bytes=(Get-Item -LiteralPath $exeAsset).Length}
        [pscustomobject]@{name=[IO.Path]::GetFileName($thumbnailAsset);path=$thumbnailAsset;content_type='application/octet-stream';sha256=$ExpectedThumbnailSHA256;bytes=(Get-Item -LiteralPath $thumbnailAsset).Length}
        [pscustomobject]@{name=[IO.Path]::GetFileName($archive);path=$archive;content_type='application/zip';sha256=$archiveHash;bytes=(Get-Item -LiteralPath $archive).Length}
        [pscustomobject]@{name='SHA256SUMS.txt';path=$checksums;content_type='text/plain';sha256=(Digest $checksums);bytes=(Get-Item -LiteralPath $checksums).Length}
    )
    $qualificationText='Regression tests cover progressive JPEG refinement, clipped HEIC grids, parallel decoding, thumbnail admission and byte-exact SDR output. Native HEVC row decoding and inverse quantization were checked against independent FFmpeg YUV samples on both platforms. DNG sensor data, Bayer rendering, native thumbnails and installer migration passed qualification. Independent JPEG XL images and frames were compared on Linux and Windows. The released viewer, Setup and thumbnail DLL are the exact clean-source binaries used by the successful Windows FULL qualification. It includes production GUI, installation/update, COM lifetime and independent pixels, isolated Windows thumbnail cache, source read-only/ACL/ADS and PE/import/export checks. Linux FULL regression, independent image and thumbnail fixtures, production dispatch, large-image performance and AVIF ASan/UBSan gates also passed.'
    $qualificationLinks='Qualification: '+$server.AbsoluteUri.TrimEnd('/')+'/'+$repository+'/actions/runs/'+$QualifiedRun
    
    $body=@(
        ('Classic Photo Viewer UI '+$Version+' Stable for Windows x64 (AMD64).')
        'Use Page Up and Page Down for pages. Previous, Next and the left and right arrows cycle through supported files, even from an unreadable page.'
        'Open more JPEG, BMP, PNG and TIFF images, including grayscale lossless JPEG. Large baseline JPEGs that exceed the full decode budget can show a labeled overview.'
        'Improve AVIF alpha, grids and presentation, HEIF and AVIF sequence tables, JPEG XL timing, JPEG XR headers and JPEG 2000 packet ordering.'
        'Reduce unnecessary work in GIF, APNG and animated WebP. Improve Explorer thumbnails. Some profiles, dependent sequences and damaged data still require a preview or remain unsupported.'
        'Runtime AMD64 SIMD dispatch with scalar fallback. All production image decoding is implemented in project C++23.'
        'For portable use, download the viewer EXE. For all-users installation with optional Explorer thumbnails, run ClassicPhotoViewerSetup.exe. Setup includes the thumbnail DLL. Existing folder, thumbnail and association choices are preserved on upgrade.'
        'Profile and memory limits apply. The viewer labels unsupported AVIF sequences that provide a poster or base layer. SVG filters and masks cover a subset. JPEG XR CMYK and arbitrary quantizer changes remain unsupported. Camera color rendering is approximate.'
        ('Full supported scope: [README]('+$server.AbsoluteUri.TrimEnd('/')+'/'+$repository+'/blob/'+$commit+'/README.md). Original project code is licensed under MIT; see the source README and LICENSE.')
        $qualificationText
        ('Source commit: '+$commit)
        ('Qualified development revision: '+$QualifiedRevision)
        $qualificationLinks
        ('Qualified source manifest SHA256: '+$ExpectedSourceManifestSHA256)
        ('Executable SHA256: '+$ExpectedExeSHA256)
        ('Setup SHA256: '+$ExpectedSetupSHA256)
        ('Thumbnail DLL SHA256: '+$ExpectedThumbnailSHA256)
        ('Source ZIP SHA256: '+$archiveHash)
    ) -join "`n`n"
    $report.commit=$commit;$report.tree=$treeId;$report.commit_time=$timestamp
    $report.release_name=$releaseName;$report.release_body=$body
    $report.assets=@($assets | Select-Object name,bytes,sha256)
    if ($ExpectedPlanPath) {
        if ($PlanOnly) { throw 'ExpectedPlanPath belongs to the publication step after PlanOnly' }
        [void](Assert-Plain $ExpectedPlanPath)
        $plan=Get-Content -LiteralPath $ExpectedPlanPath -Raw | ConvertFrom-Json
        if ($plan.schema_version -ne $report.schema_version -or !$plan.plan_only -or $plan.status -cnotin @('READY','PUBLISHED_VERIFIED') -or
            @($plan.assets).Count -ne 5) { throw 'A successful immutable publication plan is required' }
        foreach ($field in @('version','qualified_run','qualified_revision','previous_main','exe_sha256','setup_sha256','thumbnail_sha256',
            'source_manifest_sha256','qualified_attempt','artifact_id','source_files','exe_bytes','setup_bytes','thumbnail_bytes','source_artifact_digest',
            'commit','tree','commit_time','release_name','release_body','native_artifact_id','native_artifact_digest')) {
            if ([string]$plan.$field -cne [string]$report[$field]) { throw "Publication differs from verified plan: $field" }
        }
        if (($plan.jobs -join ',') -cne ($report.jobs -join ',')) { throw 'Publication job evidence differs from verified plan' }
        
        foreach ($asset in $assets) {
            $match=@($plan.assets | Where-Object { $_.name -ceq $asset.name })
            if ($match.Count -ne 1 -or $match[0].sha256 -cne $asset.sha256 -or $match[0].bytes -ne $asset.bytes) { throw 'Publication assets differ from verified plan' }
        }
        $report.verified_plan_sha256=Digest $ExpectedPlanPath
    }
    $release=Release-For-Version
    if ($null -ne $release) { Assert-Release $release $commit $body }
    $tag=Api ('/git/ref/tags/'+$version) -Optional
    if ($null -ne $tag -and ($tag.object.type -cne 'commit' -or $tag.object.sha -cne $commit)) { throw 'Existing stable tag belongs to a different commit' }
    $main=(Api '/git/ref/heads/main').object.sha
    if ($main -cne $PreviousMain -and $main -cne $commit) { throw 'Main moved outside the exact publication transition' }
    if ($null -ne $release) {
        $existingAssets=@(Api-Pages ('/releases/'+$release.id+'/assets'))
        foreach ($asset in $existingAssets) {
            $match=@($assets | Where-Object { $_.name -ceq $asset.name })
            if ($match.Count -ne 1) { throw 'Unexpected asset in the stable release/draft' }
            if (!($release.draft -and $asset.state -ceq 'starter' -and $asset.size -eq 0)) { Verify-Asset $asset $match[0] }
        }
        if (!$release.draft) {
            if ($main -cne $commit -or $null -eq $tag -or $existingAssets.Count -ne 5) { throw 'Published stable release is incomplete or main changed' }
            Verify-RemoteTree $commit $treeId
            Recheck-Qualification
            $report.release_id=$release.id;$report.release_url=$release.html_url;$report.status='PUBLISHED_VERIFIED'
            Save-Publication;Write-Output ('Existing exact Stable release verified: '+$release.html_url)
            return
        }
    }
    Recheck-Qualification
    $report.status='PREPARED';Save-Publication
    Write-Output "Prepared exact Stable commit $commit; $($rows.Count) production files; EXE SHA256=$ExpectedExeSHA256; source ZIP SHA256=$archiveHash"
    if ($PlanOnly) {
        $report.status='READY';Save-Publication
        Write-Output ('PlanOnly completed without remote mutations. Report: '+$reportPath)
        return
    }
    $main=(Api '/git/ref/heads/main').object.sha
    if ($main -ceq $PreviousMain) {
        # The commit has exactly PreviousMain as its parent, so this update is
        # necessarily a normal fast-forward. The explicit lease adds an atomic
        # expected-old-value check; it cannot authorize a history rewrite here.
        [void](Invoke-GitChecked push --porcelain ('--force-with-lease=refs/heads/main:'+$PreviousMain) $remote ($commit+':refs/heads/main'))
    } elseif ($main -cne $commit) { throw 'Main moved before the leased fast-forward' }
    if ((Api '/git/ref/heads/main').object.sha -cne $commit) { throw 'Main fast-forward verification failed' }
    Verify-RemoteTree $commit $treeId
    $tag=Api ('/git/ref/tags/'+$version) -Optional
    if ($null -eq $tag) { [void](Api '/git/refs' 'Post' @{ref=('refs/tags/'+$version);sha=$commit}) }
    $tag=Api ('/git/ref/tags/'+$version)
    if ($tag.object.type -cne 'commit' -or $tag.object.sha -cne $commit) { throw 'Stable tag verification failed' }
    if ($null -eq $release) {
        $release=Api '/releases' 'Post' @{tag_name=$version;target_commitish=$commit;name=$releaseName;body=$body;draft=$true;prerelease=$false}
    }
    Assert-Release $release $commit $body
    foreach ($asset in $assets) { Ensure-Asset $release $asset }
    $uploaded=@(Api-Pages ('/releases/'+$release.id+'/assets'))
    if ($uploaded.Count -ne 5) { throw 'Stable release requires exactly portable EXE, native Setup, native thumbnail DLL, source ZIP and SHA256SUMS' }
    foreach ($expectedAsset in $assets) {
        $match=@($uploaded | Where-Object { $_.name -ceq $expectedAsset.name })
        if ($match.Count -ne 1) { throw 'Stable asset inventory mismatch' }
        Verify-Asset $match[0] $expectedAsset
    }
    Recheck-Qualification
    if ((Api '/git/ref/heads/main').object.sha -cne $commit -or
        (Api ('/git/ref/tags/'+$version)).object.sha -cne $commit) { throw 'Main/tag moved before final publication' }
    $current=Api ('/releases/'+$release.id)
    Assert-Release $current $commit $body
    if (!$current.draft) { throw 'Draft was published concurrently; retry will verify the completed release' }
    $published=Api ('/releases/'+$release.id) 'Patch' @{draft=$false;prerelease=$false;make_latest='true'}
    Assert-Release $published $commit $body
    if ($published.draft -or $published.prerelease) { throw 'Stable publication did not finish' }
    if ((Api '/git/ref/heads/main').object.sha -cne $commit -or
        (Api ('/git/ref/tags/'+$version)).object.sha -cne $commit) { throw 'Published Stable main/tag verification failed' }
    $report.status='PUBLISHED';$report.release_id=$published.id;$report.release_url=$published.html_url
    Save-Publication
    Write-Output ('Published exact '+$Version+' Stable: '+$published.html_url)
} catch {
    $report.status='FAIL';$report.error=$_.Exception.Message;Save-Publication
    throw
} finally {
    if ($locationPushed) { Pop-Location }
    foreach ($name in $savedEnvironment.Keys) {
        if ($null -eq $savedEnvironment[$name]) { Remove-Item -LiteralPath ('Env:'+ $name) -ErrorAction SilentlyContinue }
        else { Set-Item -LiteralPath ('Env:'+ $name) -Value $savedEnvironment[$name] }
    }
    Remove-Variable auth -ErrorAction SilentlyContinue
}
