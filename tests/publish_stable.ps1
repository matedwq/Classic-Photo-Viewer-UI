# Publish only the exact clean-source binary with complete pinned qualification.
# The default contract is one successful FULL run. The explicit composite mode
# admits only the documented 0.0.5 qualification-harness continuation, preserving
# the failed original run and separately verifying every remaining Windows gate.
# PowerShell 5.1. -PlanOnly performs read-only remote checks and prepares the
# deterministic commit/archive locally; it never pushes or changes a release.
param(
    [Parameter(Mandatory=$true)][ValidatePattern('^[1-9][0-9]*$')][string]$QualifiedRun,
    [Parameter(Mandatory=$true)][ValidatePattern('^[a-f0-9]{64}$')][string]$QualifiedRevision,
    [Parameter(Mandatory=$true)][ValidatePattern('^[a-f0-9]{64}$')][string]$PreviousMain,
    [Parameter(Mandatory=$true)][ValidatePattern('^[a-f0-9]{64}$')][string]$ExpectedExeSHA256,
    [Parameter(Mandatory=$true)][ValidatePattern('^[a-f0-9]{64}$')][string]$ExpectedSourceManifestSHA256,
    [Parameter(Mandatory=$true)][string]$ArtifactDirectory,
    [string]$CompositeQualificationPath,
    [ValidatePattern('^[a-f0-9]{64}$')][string]$ExpectedCompositeQualificationSHA256,
    [ValidatePattern('^[1-9][0-9]*$')][string]$ContinuationRun,
    [ValidatePattern('^[a-f0-9]{64}$')][string]$ContinuationRevision,
    [string]$ExpectedPlanPath,
    [switch]$PlanOnly
)
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
$version='0.0.5'
$artifactName='ClassicPhotoViewer-0.0.5-qualified-source'
$evidenceArtifactName='ClassicPhotoViewer-0.0.5-continuation-evidence'
$capturedArtifactName='ClassicPhotoViewer-0.0.5-captured-source'
$continuationWorkflow='.github/workflows/release-0.0.5-windows-continuation.yml'
$compositeInputs=@($CompositeQualificationPath,$ExpectedCompositeQualificationSHA256,$ContinuationRun,$ContinuationRevision)
$compositeInputCount=@($compositeInputs | Where-Object { ![string]::IsNullOrEmpty($_) }).Count
if ($compositeInputCount -ne 0 -and $compositeInputCount -ne 4) { throw 'Composite qualification requires its path, SHA256, continuation run and revision together' }
$compositeMode=$compositeInputCount -eq 4
$releaseName='Classic Photo Viewer UI 0.0.5 Stable - Windows x64 (AMD64)'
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
    source_manifest_sha256=$ExpectedSourceManifestSHA256;plan_only=[bool]$PlanOnly;assets=@()}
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
    if ($compositeMode) {
        foreach ($snapshot in @($compositeState.original_run,$compositeState.continuation_run,$compositeState.capture_run)) {
            $current=Api ('/actions/runs/'+$snapshot.id)
            if ($current.head_sha -cne $snapshot.head_sha -or $current.path -cne $snapshot.path -or
                $current.status -cne 'completed' -or $current.conclusion -cne $snapshot.conclusion -or
                $current.run_attempt -ne $snapshot.run_attempt) { throw 'Composite qualification run changed during publication preparation' }
        }
        $originalJobs=@(Api-Pages ('/actions/runs/'+$QualifiedRun+'/jobs?filter=all') 'jobs')
        $continuedJobs=@(Api-Pages ('/actions/runs/'+$ContinuationRun+'/jobs?filter=all') 'jobs')
        foreach ($name in @('portable-codec','windows','windows-continuation')) {
            $currentJobs=$originalJobs;if ($name -ceq 'windows-continuation') { $currentJobs=$continuedJobs }
            $current=Latest-Job $currentJobs $name;$expectedJob=$compositeState.selected[$name]
            if ($current.id -ne $expectedJob.id -or $current.status -cne 'completed' -or
                $current.conclusion -cne $expectedJob.conclusion) { throw 'Pinned latest composite job changed during publication preparation' }
        }
        $captureJobs=@(Api-Pages ('/actions/runs/'+$compositeState.capture_run.id+'/jobs?filter=all') 'jobs')
        $current=Latest-Job $captureJobs 'capture'
        if ($current.id -ne $compositeState.capture_job.id -or $current.status -cne 'completed' -or $current.conclusion -cne 'success') { throw 'Pinned retained-input capture job changed' }
        $artifacts=@(Api-Pages ('/actions/runs/'+$QualifiedRun+'/artifacts') 'artifacts') +
            @(Api-Pages ('/actions/runs/'+$ContinuationRun+'/artifacts') 'artifacts') +
            @(Api-Pages ('/actions/runs/'+$compositeState.capture_run.id+'/artifacts') 'artifacts')
        foreach ($snapshot in $compositeState.bound_artifacts) {
            $current=@($artifacts | Where-Object { $_.id -eq $snapshot.id })
            if ($current.Count -ne 1) { throw 'Pinned composite artifact disappeared' }
            Assert-Artifact $current[0] $snapshot.name ([string]$snapshot.workflow_run.id) $snapshot.workflow_run.head_sha
            if ($current[0].digest -cne $snapshot.digest -or $current[0].size_in_bytes -ne $snapshot.size_in_bytes) { throw 'Pinned composite artifact changed' }
        }
        return
    }
    $latest=Api ('/actions/runs/'+$QualifiedRun)
    if ($latest.head_sha -cne $QualifiedRevision -or $latest.status -cne 'completed' -or
        $latest.conclusion -cne 'success' -or $latest.run_attempt -ne $run.run_attempt) { throw 'Qualification run changed during publication preparation' }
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
    if ($tree.truncated -or $blobs.Count -ne $rows.Count -or $directories.Count -ne 1 -or
        $directories[0].path -cne 'src' -or @($tree.tree).Count -ne $rows.Count+1) { throw 'Published clean-source tree inventory mismatch' }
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
    'Verify original icon payload',
    'HEIF GUI strict read-only qualification',
    'HEIF GUI NTFS denied write ACL and ADS qualification',
    'AVIF GUI strict read-only qualification',
    'AVIF GUI NTFS denied write ACL and ADS qualification',
    'Windows HEIF production performance baseline',
    'Independent native properties same-run fixture qualification (Windows)'
)

function Resolve-InspectionProbe($qualification,[string]$artifact) {
    # Independently reproduce the diagnostic-only copy from the retained original
    # source. The production source, clean archive and released EXE never use it.
    $proof=$qualification.harness.inspection_probe
    $originalHash='53044b2f2de575129f4564e5fdc2d2ad428ddcc47c9974e17e0fc888fb99674b'
    $generatedHash='5774eff4f7c34c4b37a6818f68d3f166a9bae9ec26bc0a3a70cd15c8853b3a61'
    $cmakeHash='97e04cf3bdbdbc9643b91bb06f65ed4e1e92bf38b01d683b68bf1bf6159f40aa'
    $targetsHash='2f14176bb88b2513c68999a9e17dcc000d9c3b2b90e21c5eff66139f718f4e35'
    $expectHash='bffd34d336f06936c554b61ecd12a97f38b602b830fa2424905404e14ce15d1e'
    $sourceHashesHash='ac760622c89fa28d9e17560afcbacd4632989a073855c93575ef7e65eb8c6f21'
    $digestsHash='ae7ef7bc3261b86cb4404b2d9637a2811e31eedda6762da2cc33a88823d9a31b'
    if ($null -eq $proof -or $proof.original_path -cne 'src/main.cpp' -or
        $proof.original_sha256 -cne $originalHash -or $proof.generated_sha256 -cne $generatedHash -or
        $proof.cmake_sha256 -cne $cmakeHash -or $proof.targets_sha256 -cne $targetsHash -or $proof.expect_sha256 -cne $expectHash -or
        $proof.source_hashes_sha256 -cne $sourceHashesHash -or $proof.digests_sha256 -cne $digestsHash) { throw 'Exact reviewed diagnostic source/hook/corpus identities are required' }
    foreach ($pair in @(@('generated_bytes',139603),@('generated_lf',2205),@('expected_properties',25),@('expected_digests',26))) {
        $value=$proof.($pair[0])
        if (($value -isnot [int] -and $value -isnot [long]) -or $value -ne $pair[1]) { throw 'Diagnostic source/corpus count mismatch' }
    }
    $ledgerItem=Assert-Plain $CompositeQualificationPath
    $evidenceDirectory=Split-Path -Parent $ledgerItem.FullName
    $evidence=(Assert-Plain $evidenceDirectory $true).FullName
    $fileBindings=@(
        @('generated','inspection-probe-main.cpp',139603),
        @('cmake','inspection-probe.cmake',65536),
        @('expect','inspection-expect.tsv',9876),
        @('source_hashes','inspection-source-sha256.tsv',2161),
        @('digests','inspection-gui-digests.tsv',12409),
        @('targets','inspection-probe-targets.tsv',16384),
        @('probe','inspection-probe.exe',16777216)
    )
    $paths=@{}
    foreach ($binding in $fileBindings) {
        $kind=$binding[0];$name=$binding[1];$hash=$proof.($kind+'_sha256')
        if ($proof.($kind+'_file') -cne $name -or $hash -isnot [string] -or $hash -cnotmatch '^[a-f0-9]{64}$') { throw 'Diagnostic evidence filename/hash mismatch' }
        $path=Join-Path $evidence $name;$item=Assert-Plain $path
        if ($item.Length -lt 1 -or $item.Length -gt $binding[2] -or (Digest $path) -cne $hash) { throw "Diagnostic evidence bytes mismatch: $name" }
        $paths[$kind]=$path
    }
    $originalPath=Join-Path $artifact 'source/src/main.cpp'
    [void](Assert-Plain $originalPath)
    $originalBytes=[IO.File]::ReadAllBytes($originalPath)
    if ($originalBytes.Length -ne 139603 -or (Hash-Bytes $originalBytes) -cne $originalHash) { throw 'Retained production main.cpp differs from the exact original diagnostic source' }
    $latin=[Text.Encoding]::GetEncoding(28591)
    $original=$latin.GetString($originalBytes);$generated=$original
    $replacements=@(
        @('check(expected.size()==23&&digests.size()==24,"same-run matrix size incl large BMP");',
          'check(expected.size()==25&&digests.size()==26,"same-run matrix size incl large BMP");'),
        @('check(cases==23,"23/23 actual-image GUI matrix");',
          'check(cases==25,"25/25 actual-image GUI matrix");')
    )
    foreach ($replacement in $replacements) {
        $before=$replacement[0];$after=$replacement[1];$position=$generated.IndexOf($before,[StringComparison]::Ordinal)
        if ($position -lt 0 -or $position -ne $generated.LastIndexOf($before,[StringComparison]::Ordinal) -or
            $before.Length -ne $after.Length -or $generated.Contains($after)) { throw 'Diagnostic assertion replacement is not exact and unique' }
        $generated=$generated.Replace($before,$after)
    }
    $generatedBytes=$latin.GetBytes($generated)
    if ($generatedBytes.Length -ne $originalBytes.Length -or (Hash-Bytes $generatedBytes) -cne $generatedHash -or
        $latin.GetString([IO.File]::ReadAllBytes($paths.generated)) -cne $generated -or
        ($original.Split([char]10).Count-1) -ne 2205 -or ($generated.Split([char]10).Count-1) -ne 2205) { throw 'Diagnostic main.cpp contains a change outside the two count assertions' }
    $properties=@('1-baseline.jpg.wrong','1-progressive.jpg.wrong','apng.wrong','avif-direct.wrong','avif-grid.wrong',
        'bigtiff-b.wrong','bigtiff-l.wrong','bmp.wrong','canon-bad-offset.wrong','canon-foreign.wrong','canon-precedence.wrong',
        'canon-valid.wrong','gif-animation.wrong','heif-direct.wrong','heif-grid.wrong','interlaced87a.wrong','png-exif.wrong',
        'png-malformed-exif.wrong','png-rgba16.wrong','tiff-be.wrong','tiff-le.wrong','transparent89a.wrong',
        'webp-lossless-0.wrong','webp-lossless-1.wrong','webp-lossy.wrong')
    $digests=@($properties+'large-gui.bmp' | Sort-Object)
    if ($proof.property_files -isnot [array] -or $proof.digest_files -isnot [array] -or
        $proof.property_files.Count -ne 25 -or $proof.digest_files.Count -ne 26 -or
        ($proof.property_files -join '|') -cne ($properties -join '|') -or
        ($proof.digest_files -join '|') -cne ($digests -join '|')) { throw 'Exact original 25-image/26-digest corpus inventory mismatch' }
    foreach ($kind in @('expect','source_hashes','digests')) {
        $names=New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::Ordinal)
        $keys=New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::Ordinal)
        $lines=[IO.File]::ReadAllLines($paths[$kind]);$columns=3;$expectedRows=264;$expectedNames=$properties
        if ($kind -ceq 'source_hashes') { $columns=2;$expectedRows=26;$expectedNames=$digests }
        if ($kind -ceq 'digests') { $expectedRows=182;$expectedNames=$digests }
        if ($lines.Count -ne $expectedRows) { throw 'Pinned diagnostic corpus TSV row count mismatch' }
        foreach ($line in $lines) {
            $parts=$line.Split([char]9)
            if ($parts.Count -ne $columns -or $parts[0] -cnotin $expectedNames -or
                ($kind -ceq 'source_hashes' -and $parts[1] -cnotmatch '^[a-f0-9]{64}$')) { throw 'Diagnostic corpus TSV schema/name mismatch' }
            $key=$parts[0];if ($columns -eq 3) { $key+="`t"+$parts[1] }
            if (!$keys.Add($key)) { throw 'Duplicate diagnostic corpus TSV key' }
            [void]$names.Add($parts[0])
        }
        if ((($names | Sort-Object) -join '|') -cne ($expectedNames -join '|')) { throw 'Diagnostic corpus TSV does not cover its exact original inventory' }
    }
    # The configure-time audit records every source and definition both before
    # and after the hook. Require the exact original lists and one replacement.
    $targetGroups=@{}
    foreach ($stage in @('before','after')) {
        foreach ($target in @('ClassicPhotoViewer','cpv_visual_probe')) {
            foreach ($kind in @('source','definition')) {
                $targetGroups[$stage+'|'+$target+'|'+$kind]=New-Object 'System.Collections.Generic.List[string]'
            }
        }
    }
    $targetRows=[IO.File]::ReadAllLines($paths.targets)
    if ($targetRows.Count -ne 44) { throw 'Diagnostic target audit must contain the complete 44 original/generated source and definition rows' }
    foreach ($line in $targetRows) {
        $parts=$line.Split([char]9)
        if ($parts.Count -ne 4) { throw 'Diagnostic target audit TSV schema mismatch' }
        $key=$parts[0]+'|'+$parts[1]+'|'+$parts[2]
        if (!$targetGroups.ContainsKey($key) -or [string]::IsNullOrEmpty($parts[3])) { throw 'Unexpected diagnostic target audit row' }
        $targetGroups[$key].Add($parts[3])
    }
    $classicSources=@('src/main.cpp','build/app_version.rc','build/app_icon.rc','src/embedded_graphics.cpp')
    $probeSources=@('src/main.cpp','src/embedded_graphics.cpp','build/app_icon.rc')
    $classicDefinitions=@('CPV_HAS_ORIGINAL_ICON=1','CPV_EMBEDDED_GRAPHICS=1','UNICODE','_UNICODE','WINVER=0x0601','_WIN32_WINNT=0x0601','NOMINMAX')
    $probeDefinitions=@('CPV_VISUAL_PROBE=1','CPV_EMBEDDED_GRAPHICS=1','CPV_HAS_ORIGINAL_ICON=1','UNICODE','_UNICODE','WINVER=0x0601','_WIN32_WINNT=0x0601','NOMINMAX')
    foreach ($stage in @('before','after')) {
        $expectedProbeSources=$probeSources
        if ($stage -ceq 'after') { $expectedProbeSources=@('inspection-probe-main.cpp','src/embedded_graphics.cpp','build/app_icon.rc') }
        foreach ($group in @(@('ClassicPhotoViewer','source',$classicSources),@('ClassicPhotoViewer','definition',$classicDefinitions),
            @('cpv_visual_probe','source',$expectedProbeSources),@('cpv_visual_probe','definition',$probeDefinitions))) {
            $key=$stage+'|'+$group[0]+'|'+$group[1]
            if (($targetGroups[$key] -join '|') -cne ($group[2] -join '|')) { throw "Diagnostic target sources/definitions differ outside the sole probe source replacement: $key" }
        }
    }
    $inventory=Join-Path $evidence 'tool-binaries.json';[void](Assert-Plain $inventory)
    if ($qualification.tool_build.binary_inventory_sha256 -cnotmatch '^[a-f0-9]{64}$' -or
        (Digest $inventory) -cne $qualification.tool_build.binary_inventory_sha256) { throw 'Fresh tool inventory is not bound to the diagnostic probe' }
    $binaries=Get-Content -LiteralPath $inventory -Raw | ConvertFrom-Json
    if ($binaries -isnot [array] -or $binaries.Count -lt 100) { throw 'Complete fresh tool inventory JSON array required' }
    $binaryNames=New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    foreach ($binary in $binaries) {
        if ($null -eq $binary -or (@($binary.PSObject.Properties.Name | Sort-Object) -join ',') -cne 'bytes,file,sha256' -or
            $binary.file -cnotmatch '^[A-Za-z0-9_][A-Za-z0-9_.-]*\.exe$' -or !$binaryNames.Add([string]$binary.file) -or
            ($binary.bytes -isnot [int] -and $binary.bytes -isnot [long]) -or $binary.bytes -lt 1 -or
            $binary.sha256 -cnotmatch '^[a-f0-9]{64}$') { throw 'Malformed or duplicate fresh tool inventory entry' }
    }
    $probeRow=@($binaries | Where-Object { $_.file -ceq 'cpv_visual_probe.exe' })
    $productionRow=@($binaries | Where-Object { $_.file -ceq 'ClassicPhotoViewer.exe' })
    if ($probeRow.Count -ne 1 -or $productionRow.Count -ne 1 -or
        ($proof.probe_bytes -isnot [int] -and $proof.probe_bytes -isnot [long]) -or
        $proof.probe_bytes -ne (Get-Item -LiteralPath $paths.probe).Length -or
        $probeRow[0].sha256 -cne $proof.probe_sha256 -or $probeRow[0].bytes -ne $proof.probe_bytes -or
        $productionRow[0].sha256 -cne $ExpectedExeSHA256 -or $productionRow[0].bytes -ne 1892864) { throw 'Actual diagnostic probe/unchanged production EXE inventory binding mismatch' }
    return [pscustomobject][ordered]@{mode='two_test_only_cardinality_assertions';original_sha256=$originalHash;
        generated_sha256=$generatedHash;generated_bytes=139603;generated_lf=2205;cmake_sha256=$cmakeHash;
        targets_sha256=$proof.targets_sha256;probe_sha256=$proof.probe_sha256;probe_bytes=$proof.probe_bytes;
        expect_sha256=$expectHash;source_hashes_sha256=$sourceHashesHash;digests_sha256=$digestsHash;
        expected_properties=25;expected_digests=26;binary_inventory_sha256=$qualification.tool_build.binary_inventory_sha256}
}

function Resolve-CompositeQualification($qualification,$candidate,[string]$artifact) {
    # This is a single documented exception, not a general success-union rule.
    if ($QualifiedRun -cne '49601673456' -or
        $QualifiedRevision -cne 'b8a8989d97452575c0f789f05d8ec92d5fe2b728d379b852f08a4a7401bc6888' -or
        $ExpectedExeSHA256 -cne 'd28a61d24a8f77394aab5941b76f0b205e24a72ea84e4cd11f196764c66caa87' -or
        $ExpectedSourceManifestSHA256 -cne '9320e8a85771692ed54f01f38348845ac666372e64ab9218196a2fe734c36720' -or
        $ContinuationRun -ceq $QualifiedRun -or $ContinuationRevision -ceq $QualifiedRevision -or
        $qualification.schema_version -ne 1 -or $qualification.kind -cne 'cpv-0.0.5-composite-full' -or
        $qualification.status -cne 'PASS' -or $qualification.subject_revision -cne $QualifiedRevision) { throw 'Composite qualification is restricted to the pinned 0.0.5 qualification-harness continuation' }
    $origin=$qualification.original;$execution=$qualification.execution;$source=$qualification.source
    if ($origin.run_id -cne $QualifiedRun -or $origin.run_attempt -cne '1' -or
        $origin.run_attempt -cne [string]$candidate.run_attempt -or $origin.conclusion -cne 'failure' -or
        $origin.linux_job_id -cne '152746390477' -or $origin.windows_job_id -cne '152775547605' -or
        (@($origin.windows_failed_steps) -join ',') -cne '19,99' -or
        $execution.run_id -cne $ContinuationRun -or $execution.revision -cne $ContinuationRevision -or
        $execution.run_attempt -isnot [string] -or $execution.run_attempt -cnotmatch '^[1-9][0-9]*$' -or
        $execution.job_id -isnot [string] -or $execution.job_id -cnotmatch '^[1-9][0-9]*$' -or
        $execution.job_name -cne 'windows-continuation' -or $execution.workflow -cne $continuationWorkflow) { throw 'Composite source producer and actual execution identities mismatch' }
    if ($source.source_files -ne 267 -or $rows.Count -ne 267 -or $candidate.source_files -ne 267 -or
        $source.source_manifest_sha256 -cne $ExpectedSourceManifestSHA256 -or
        $source.exe_sha256 -cne $ExpectedExeSHA256 -or $source.exe_bytes -ne 1892864 -or $source.exe_bytes -ne $candidate.exe_bytes -or
        $source.candidate_sha256 -cne '85a186450187d1776bc1513000b1eafca851f432baed84a2493ceba2aa045582' -or
        $source.release_pe_sha256 -cne 'c010e2058c9185874e9731154010d54eb11354077a8b94b4132f0d019dcc25e2' -or
        $source.candidate_sha256 -cne (Digest (Join-Path $artifact 'candidate.json')) -or
        $source.release_pe_sha256 -cne (Digest (Join-Path $artifact 'release-pe.json'))) { throw 'Retained source/candidate/EXE identity mismatch' }
    foreach ($key in @('captured_exe_sha256','installed_exe_sha256','final_exe_sha256')) {
        if ($qualification.identity.$key -cne $ExpectedExeSHA256) { throw "Composite EXE continuity mismatch: $key" }
    }
    foreach ($key in @('captured_manifest_sha256','final_manifest_sha256')) {
        if ($qualification.identity.$key -cne $ExpectedSourceManifestSHA256) { throw "Composite source continuity mismatch: $key" }
    }
    if ($qualification.tool_build.revision -cne $QualifiedRevision -or
        $qualification.gate_counts.linux -ne 102 -or $qualification.gate_counts.windows_prefix -ne 7 -or
        $qualification.gate_counts.windows_tail -ne 44 -or $linuxGates.Count -ne 102 -or $windowsGates.Count -ne 51) { throw 'Composite exact source/gate inventory mismatch' }
    $testCounts=@{ctest_tests=136;ctest_passed=136;ctest_failed=0;ctest_skipped=0;ctest_disabled=0}
    foreach ($key in $testCounts.Keys) {
        $value=$qualification.tool_build.$key
        if (($value -isnot [int] -and $value -isnot [long]) -or $value -ne $testCounts[$key]) { throw "Fresh native CTest qualification mismatch: $key" }
    }
    $harness=$qualification.harness
    if ($harness.original_sha256 -cne 'fd9fdff28731560a3e00b0cb27725b998d907c32caaf385bb50a8e250a1c7c57' -or
        $harness.numeric_fix_sha256 -cne 'c3ac72f4cabdc393ca695b4349d613b79f9e2df56dfe8ff6d740c9e1f0d9caa8' -or
        $harness.provenance_mode -cne 'explicit_producer_context' -or
        $harness.original_sha256 -cne (Commit-File-Hash $QualifiedRevision 'tests/avif_performance_windows.ps1') -or
        $harness.fixed_sha256 -cne (Commit-File-Hash $ContinuationRevision 'tests/avif_performance_windows.ps1')) { throw 'Reviewed numeric correction/control source mismatch' }
    $controls=New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::Ordinal)
    foreach ($file in @($harness.files)) {
        if ($file.path -isnot [string] -or !$controls.Add($file.path) -or
            $file.sha256 -cnotmatch '^[a-f0-9]{64}$' -or
            $file.sha256 -cne (Commit-File-Hash $ContinuationRevision $file.path)) { throw 'Executed continuation control file differs from pinned commit' }
    }
    $controlPaths=@('tests/prepare_windows_continuation.ps1','tests/qualification_context.ps1','tests/avif_performance_numeric_tests.ps1',
        'tests/avif_performance_windows.ps1','tests/verify_heif_performance_windows.ps1','tests/qualify_read_only.ps1','tests/verify_checksums_windows.ps1',
        'tests/qualify_file_checksums.ps1')
    if ($controls.Count -ne $controlPaths.Count) { throw 'Continuation control-file inventory mismatch' }
    foreach ($path in $controlPaths) { if (!$controls.Contains($path)) { throw "Missing continuation control file: $path" } }
    $inspection=Resolve-InspectionProbe $qualification $artifact
    $originalRun=Api ('/actions/runs/'+$QualifiedRun)
    $continuedRun=Api ('/actions/runs/'+$ContinuationRun)
    if ([string]$originalRun.id -cne $QualifiedRun -or $originalRun.head_sha -cne $QualifiedRevision -or
        $originalRun.repository.full_name -cne $repository -or $originalRun.path -cne '.github/workflows/build.yml' -or
        $originalRun.status -cne 'completed' -or $originalRun.conclusion -cne 'failure' -or
        [string]$originalRun.run_attempt -cne $origin.run_attempt) { throw 'Original run must remain the exact documented failed FULL run' }
    if ([string]$continuedRun.id -cne $ContinuationRun -or $continuedRun.head_sha -cne $ContinuationRevision -or
        $continuedRun.repository.full_name -cne $repository -or $continuedRun.path -cne $continuationWorkflow -or
        $continuedRun.status -cne 'completed' -or $continuedRun.conclusion -cne 'success' -or
        [string]$continuedRun.run_attempt -cne $execution.run_attempt) { throw 'Pinned successful Windows continuation run mismatch' }
    $capture=$qualification.audit.input_capture
    if ($capture.run_id -isnot [string] -or $capture.run_id -cne '49617906930' -or
        $capture.run_id -cin @($QualifiedRun,$ContinuationRun) -or
        $capture.revision -cne '3756a7ec71b6c148bc131a5992c86ae73f110e1db5f39985e705ecaf5a6570a6' -or
        $capture.job_id -isnot [string] -or $capture.job_id -cne '152804834425' -or
        $capture.artifact_id -isnot [string] -or $capture.artifact_id -cne '16917221281' -or
        $capture.name -cne 'ClassicPhotoViewer-0.0.5-retained-input' -or
        $capture.digest -cne 'sha256:8ebc2790722d925cc60b03a1b1fac19311844325851e969ab5c81041149cc41f') { throw 'Exact independently verified retained-input capture identity is required' }
    $captureRun=Api ('/actions/runs/'+$capture.run_id)
    if ([string]$captureRun.id -cne $capture.run_id -or $captureRun.head_sha -cne $capture.revision -or
        $captureRun.repository.full_name -cne $repository -or $captureRun.path -cne '.github/workflows/release-0.0.5-capture.yml' -or
        $captureRun.status -cne 'completed' -or $captureRun.conclusion -cne 'success' -or $captureRun.run_attempt -ne 1) { throw 'Retained-input capture workflow did not succeed' }
    $captureJob=Latest-Job @(Api-Pages ('/actions/runs/'+$capture.run_id+'/jobs?filter=all') 'jobs') 'capture'
    if ([string]$captureJob.id -cne $capture.job_id -or [string]$captureJob.run_id -cne $capture.run_id -or
        $captureJob.head_sha -cne $capture.revision -or $captureJob.status -cne 'completed' -or $captureJob.conclusion -cne 'success') { throw 'Latest retained-input capture job identity mismatch' }
    $captureStep=0
    foreach ($name in @('Verify and capture the retained original candidate','Archive original source and EXE bytes','Archive capture identity')) {
        $step=Required-Step $captureJob $name
        if ($step.number -le $captureStep) { throw 'Retained-input capture ordering mismatch' }
        $captureStep=$step.number
    }
    $originalJobs=@(Api-Pages ('/actions/runs/'+$QualifiedRun+'/jobs?filter=all') 'jobs')
    $continuedJobs=@(Api-Pages ('/actions/runs/'+$ContinuationRun+'/jobs?filter=all') 'jobs')
    $selected=@{'portable-codec'=(Latest-Job $originalJobs 'portable-codec');windows=(Latest-Job $originalJobs 'windows');
        'windows-continuation'=(Latest-Job $continuedJobs 'windows-continuation')}
    foreach ($name in @('portable-codec','windows','windows-continuation')) {
        $job=$selected[$name];$jobRun=$QualifiedRun;$jobRevision=$QualifiedRevision;$conclusion='success'
        $expectedId=$origin.linux_job_id
        if ($name -ceq 'windows') { $expectedId=$origin.windows_job_id;$conclusion='failure' }
        if ($name -ceq 'windows-continuation') { $expectedId=$execution.job_id;$jobRun=$ContinuationRun;$jobRevision=$ContinuationRevision }
        if ([string]$job.id -cne $expectedId -or [string]$job.run_id -cne $jobRun -or $job.head_sha -cne $jobRevision -or
            $job.status -cne 'completed' -or $job.conclusion -cne $conclusion) { throw "Pinned latest composite job mismatch: $name" }
    }
    foreach ($name in $linuxGates) { [void](Required-Step $selected['portable-codec'] $name) }
    foreach ($name in @('Verify frozen source graphics identity','Build directly from self-contained C++ sources')) { [void](Required-Step $selected.windows $name) }
    $buildStep=Required-Step $selected.windows 'Build exact release EXE from clean production sources'
    $failed=@($selected.windows.steps | Where-Object { $_.conclusion -ceq 'failure' } | Sort-Object number)
    if ($failed.Count -ne 2 -or $failed[0].number -ne 19 -or $failed[0].name -cne $windowsGates[7] -or
        $failed[1].number -ne 99 -or $failed[1].name -cne 'Run actions/upload-artifact@v4') { throw 'Original Windows failure differs from the reviewed numeric/absent-tail-artifact failure' }
    foreach ($name in $windowsGates[0..6]) {
        $step=Required-Step $selected.windows $name
        if ($step.number -le $buildStep.number -or $step.number -ge 19) { throw 'Original clean-EXE prefix ordering mismatch' }
    }
    foreach ($name in $windowsGates[8..50]) {
        $skipped=@($selected.windows.steps | Where-Object { $_.name -ceq $name })
        if ($skipped.Count -ne 1 -or $skipped[0].status -cne 'completed' -or $skipped[0].conclusion -cne 'skipped') { throw 'Original downstream Windows gate state differs from reviewed failure' }
    }
    $ordered=@('Capture original clean-source candidate','Upload captured clean-source candidate','Build exact qualified revision tools',
        'Restore exact qualified production EXE','Prepare continuation visual fixtures','Test native decoder','Validate AVIF performance numeric parsing') + $windowsGates[7..50] +
        @('Verify qualified production EXE identity','Finalize composite qualification evidence')
    $number=0
    foreach ($name in $ordered) {
        $step=Required-Step $selected['windows-continuation'] $name
        if ($step.number -le $number) { throw "Continuation EXE/gate ordering mismatch: $name" }
        $number=$step.number
    }
    foreach ($name in @('Upload composite qualification evidence','Upload qualified clean-source artifact')) {
        if ((Required-Step $selected['windows-continuation'] $name).number -le $number) { throw 'Final artifacts uploaded before qualification identity closure' }
    }
    $originalArtifacts=@(Api-Pages ('/actions/runs/'+$QualifiedRun+'/artifacts') 'artifacts')
    $continuedArtifacts=@(Api-Pages ('/actions/runs/'+$ContinuationRun+'/artifacts') 'artifacts')
    $captureArtifacts=@(Api-Pages ('/actions/runs/'+$capture.run_id+'/artifacts') 'artifacts')
    $fixtureNames=@('AVIF-real-fixtures-P3.3a2.2','AVIF-performance-fixtures-0.0.5-RC','Checksum-fixtures-0.0.5-RC',
        'HEIF-windows-fixtures-0.0.5-RC','HEIF-performance-fixtures-0.0.5-RC','Properties-corpus-Linux-0.0.5-RC')
    $bound=@();$fixtureRows=@($qualification.fixture_artifacts)
    if ($fixtureRows.Count -ne $fixtureNames.Count) { throw 'Composite fixture producer inventory mismatch' }
    foreach ($name in $fixtureNames) {
        $row=@($fixtureRows | Where-Object { $_.name -ceq $name })
        $actual=Named-Artifact $originalArtifacts $name $QualifiedRun $QualifiedRevision
        if ($row.Count -ne 1 -or [string]$row[0].id -cne [string]$actual.id -or
            $row[0].digest -cne $actual.digest -or $row[0].run_id -cne $QualifiedRun -or $row[0].revision -cne $QualifiedRevision) { throw "Pinned prior-run fixture artifact mismatch: $name" }
        $bound+=$actual
    }
    $evidence=Named-Artifact $continuedArtifacts $evidenceArtifactName $ContinuationRun $ContinuationRevision
    $captured=Named-Artifact $continuedArtifacts $capturedArtifactName $ContinuationRun $ContinuationRevision
    $final=Named-Artifact $continuedArtifacts $artifactName $ContinuationRun $ContinuationRevision
    $inputCapture=Named-Artifact $captureArtifacts $capture.name $capture.run_id $capture.revision
    if ([string]$inputCapture.id -cne $capture.artifact_id -or $inputCapture.digest -cne $capture.digest -or
        $inputCapture.size_in_bytes -ne 2322034) { throw 'Retained-input capture artifact digest/ID/size mismatch' }
    $captureReport=Named-Artifact $captureArtifacts 'ClassicPhotoViewer-0.0.5-capture-report' $capture.run_id $capture.revision
    if ([string]$captureReport.id -cne '16917226244' -or
        $captureReport.digest -cne 'sha256:c7740fe6ab5ded50074bad20c9f63353774b967dda06d631b5125d4df3e342a7') { throw 'Pinned retained-input capture report artifact mismatch' }
    $bound+=@($evidence,$captured,$final,$inputCapture,$captureReport)
    return [pscustomobject]@{original_run=$originalRun;continuation_run=$continuedRun;selected=$selected;bound_artifacts=$bound;
        evidence_artifact=$evidence;captured_artifact=$captured;source_artifact=$final;capture_run=$captureRun;capture_job=$captureJob;
        input_capture_artifact=$inputCapture;input_capture_report_artifact=$captureReport;inspection_probe=$inspection}
}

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
    if ((($rootEntries.Name | Sort-Object) -join '|') -cne 'candidate.json|ClassicPhotoViewer.exe|release-pe.json|source|source-manifest.json') { throw 'Qualified artifact root inventory mismatch' }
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
    $rows=Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
    if ($rows -isnot [array] -or $rows.Count -lt 200) { throw 'Source manifest must be a nonempty JSON array of source-file records' }
    $expected=New-Object 'System.Collections.Generic.Dictionary[string,object]' ([StringComparer]::Ordinal)
    $folded=New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    foreach ($row in $rows) {
        if ($null -eq $row -or (@($row.PSObject.Properties.Name | Sort-Object) -join ',') -cne 'bytes,path,sha256' -or
            $row.path -cnotmatch '^(src/[A-Za-z0-9][A-Za-z0-9_.-]*|CMakeLists\.txt|README\.md|LICENSE|\.gitignore)$' -or
            $row.sha256 -cnotmatch '^[a-f0-9]{64}$' -or ($row.bytes -isnot [int] -and $row.bytes -isnot [long]) -or
            $row.bytes -lt 0 -or !$folded.Add([string]$row.path)) { throw 'Source manifest path/hash/size or duplicate mismatch' }
        $expected.Add([string]$row.path,$row)
    }
    $entries=@(Get-ChildItem -LiteralPath $source -Recurse -Force)
    foreach ($entry in $entries) {
        $relative=$entry.FullName.Substring($source.Length+1).Replace('\','/')
        if ($entry.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'Source artifact reparse point' }
        if ($entry.PSIsContainer -and $relative -cne 'src') { throw 'Unexpected source directory' }
    }
    $files=@($entries | Where-Object { !$_.PSIsContainer })
    if ($rows.Count -lt 200 -or $rows.Count -ne $files.Count -or $rows.Count -ne $candidate.source_files) { throw 'Exact clean source inventory count mismatch' }
    foreach ($file in $files) {
        $relative=$file.FullName.Substring($source.Length+1).Replace('\','/')
        if (!$expected.ContainsKey($relative) -or $file.Length -ne $expected[$relative].bytes -or
            (Digest $file.FullName) -cne $expected[$relative].sha256) { throw "Source bytes/hash mismatch: $relative" }
    }
    foreach ($required in @('CMakeLists.txt','README.md','LICENSE','.gitignore','src/main.cpp','src/image_decode.cpp',
        'src/avif_container.cpp','src/avif_direct.cpp','src/avif_raster.cpp','src/avif_transform.cpp',
        'src/packed_graphics.hpp','src/packed_app_icon.hpp','src/emit_app_icon.cpp')) {
        if (!$expected.ContainsKey($required)) { throw "Missing production source: $required" }
    }
    if ($compositeMode) {
        [void](Assert-Plain $CompositeQualificationPath)
        if ((Digest $CompositeQualificationPath) -cne $ExpectedCompositeQualificationSHA256) { throw 'Pinned composite qualification evidence SHA256 mismatch' }
        $qualification=Get-Content -LiteralPath $CompositeQualificationPath -Raw | ConvertFrom-Json
        $compositeState=Resolve-CompositeQualification $qualification $candidate $artifact
        $run=$compositeState.original_run;$selected=$compositeState.selected
        $artifacts=@($compositeState.source_artifact)
        $qualifiedWindows=$selected['windows-continuation']
        $report.schema_version=2;$report.qualification_mode='composite_full'
        $report.composite_qualification_sha256=$ExpectedCompositeQualificationSHA256
        $report.original_conclusion='failure';$report.continuation_run=$ContinuationRun;$report.continuation_revision=$ContinuationRevision
        $report.continuation_attempt=[string]$qualification.execution.run_attempt
        $report.evidence_artifact_id=$compositeState.evidence_artifact.id;$report.evidence_artifact_digest=$compositeState.evidence_artifact.digest
        $report.captured_artifact_id=$compositeState.captured_artifact.id;$report.captured_artifact_digest=$compositeState.captured_artifact.digest
        $report.source_artifact_digest=$compositeState.source_artifact.digest
        $report.fixture_artifacts=@($qualification.fixture_artifacts)
        $report.input_capture_run=[string]$compositeState.capture_run.id;$report.input_capture_revision=$compositeState.capture_run.head_sha
        $report.input_capture_attempt=[string]$compositeState.capture_run.run_attempt;$report.input_capture_job=[string]$compositeState.capture_job.id
        $report.input_capture_artifact_id=$compositeState.input_capture_artifact.id;$report.input_capture_artifact_digest=$compositeState.input_capture_artifact.digest
        $report.input_capture_report_artifact_id=$compositeState.input_capture_report_artifact.id
        $report.input_capture_report_artifact_digest=$compositeState.input_capture_report_artifact.digest
        $report.inspection_probe=$compositeState.inspection_probe
    } else {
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
    }
    $report.qualified_attempt=[string]$candidate.run_attempt
    $report.artifact_id=$artifacts[0].id
    $report.source_files=$rows.Count
    $report.exe_bytes=$candidate.exe_bytes
    $report.jobs=@($selected['portable-codec'].id,$selected.windows.id)
    $report.full_gates=[ordered]@{linux=$linuxGates.Count;windows=$windowsGates.Count}
    if ($compositeMode) {
        $report.jobs+=@($selected['windows-continuation'].id)
        $report.full_gates.windows_prefix=7;$report.full_gates.windows_tail=44
    }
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
    if ($compositeMode) { $fetchRevisions+=@($ContinuationRevision) }
    [void](Invoke-GitChecked fetch --no-tags --depth=1 $remote @fetchRevisions)
    foreach ($revision in $fetchRevisions) {
        if ((Invoke-GitChecked cat-file -t $revision) -cne 'commit') { throw 'Pinned Git commit unavailable' }
    }
    if ($compositeMode) {
        foreach ($path in @('src','tools','CMakeLists.txt','LICENSE','.gitignore','docs/RELEASE_0.0.5_README.md')) {
            if ((Invoke-GitChecked rev-parse ($QualifiedRevision+':'+$path)) -cne
                (Invoke-GitChecked rev-parse ($ContinuationRevision+':'+$path))) { throw "Continuation changed qualified production/source content: $path" }
        }
    }
    New-Item -ItemType Directory -Path (Join-Path $treeDirectory 'src') | Out-Null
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
            $origin=$path;if ($path -ceq 'README.md') { $origin='docs/RELEASE_0.0.5_README.md' }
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
    if ($cmake -notmatch 'project\(ClassicPhotoViewer VERSION 0\.0\.5 LANGUAGES CXX\)') { throw 'Qualified CMake version mismatch' }
    $end=$cmake.IndexOf('enable_testing()');if ($end -lt 0) { throw 'Qualified CMake test boundary missing' }
    $cmake=$cmake.Substring(0,$end)
    $start=$cmake.IndexOf('    add_executable(cpv_visual_probe WIN32')
    $stop=$cmake.IndexOf("    if(MSVC)"+[char]10+"      target_compile_options(ClassicPhotoViewer PRIVATE /Gy /Gw)")
    if ($start -lt 0 -or $stop -le $start) { throw 'Qualified production CMake extraction changed' }
    $cmake=$cmake.Remove($start,$stop-$start)
    $hash=[Security.Cryptography.SHA256]::Create()
    try { $cmakeHash=([BitConverter]::ToString($hash.ComputeHash($utf8.GetBytes($cmake)))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
    if ($cmakeHash -cne $expected['CMakeLists.txt'].sha256 -or $cmake -match 'cpv_visual_probe|cpv_verify_png_pixels|cpv_verify_icon|tests/|tools/|add_test\(') { throw 'Exact qualified standalone CMake mismatch' }
    $peScript=Join-Path $work 'qualified-verify-release-pe.ps1'
    [IO.File]::WriteAllText($peScript,((@(Invoke-GitChecked show ($QualifiedRevision+':tests/verify_release_pe.ps1')) -join "`n")+"`n"),$utf8)
    $freshPe=Join-Path $work 'verified-release-pe.json'
    & $peScript -Exe $exe -Report $freshPe
    if (!$?) { throw 'Fresh qualified PE inspection failed' }
    $checked=Get-Content -LiteralPath $freshPe -Raw | ConvertFrom-Json
    if ($checked.sha256.ToLowerInvariant() -cne $ExpectedExeSHA256 -or $checked.status -cne 'PASS' -or
        $checked.version -cne $version -or ($checked.imports -join ',') -cne ($pe.imports -join ',')) { throw 'Fresh PE inspection report mismatch' }
    $treeId=(Invoke-GitChecked write-tree).Trim()
    $when=[DateTimeOffset]::Parse([string]$qualifiedWindows.completed_at,[Globalization.CultureInfo]::InvariantCulture)
    $timestamp=$when.UtcDateTime.ToString("yyyy-MM-dd'T'HH:mm:ss'Z'",[Globalization.CultureInfo]::InvariantCulture)
    $env:GIT_AUTHOR_NAME='matedwq';$env:GIT_COMMITTER_NAME='matedwq'
    $env:GIT_AUTHOR_EMAIL='matedwq@users.noreply.github.com';$env:GIT_COMMITTER_EMAIL=$env:GIT_AUTHOR_EMAIL
    $env:GIT_AUTHOR_DATE=$timestamp;$env:GIT_COMMITTER_DATE=$timestamp
    $message=Join-Path $work 'commit-message.txt'
    $commitText=@(
        'Classic Photo Viewer UI 0.0.5 Stable - native AVIF'
        ''
        ('Qualified-Revision: '+$QualifiedRevision)
        ('Qualified-Run: '+$QualifiedRun)
        ('Qualified-Windows-Attempt: '+$candidate.run_attempt)
        ('Source-Manifest-SHA256: '+$ExpectedSourceManifestSHA256)
        ('EXE-SHA256: '+$ExpectedExeSHA256)
    ) -join "`n"
    if ($compositeMode) {
        $commitText+="`n"+(@('Qualification-Mode: composite-full','Original-FULL-Conclusions: Linux-success Windows-failure',
            ('Windows-Continuation-Run: '+$ContinuationRun),('Windows-Continuation-Revision: '+$ContinuationRevision),
            ('Windows-Continuation-Attempt: '+$qualification.execution.run_attempt),
            ('Composite-Qualification-SHA256: '+$ExpectedCompositeQualificationSHA256)) -join "`n")
    }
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
    $checksums=Join-Path $assetDirectory 'SHA256SUMS.txt'
    [IO.File]::WriteAllText($checksums,($ExpectedExeSHA256+'  '+[IO.Path]::GetFileName($exeAsset)+"`n"+
        $archiveHash+'  '+[IO.Path]::GetFileName($archive)+"`n"),$utf8)
    $assets=@(
        [pscustomobject]@{name=[IO.Path]::GetFileName($exeAsset);path=$exeAsset;content_type='application/octet-stream';sha256=$ExpectedExeSHA256;bytes=(Get-Item -LiteralPath $exeAsset).Length}
        [pscustomobject]@{name=[IO.Path]::GetFileName($archive);path=$archive;content_type='application/zip';sha256=$archiveHash;bytes=(Get-Item -LiteralPath $archive).Length}
        [pscustomobject]@{name='SHA256SUMS.txt';path=$checksums;content_type='text/plain';sha256=(Digest $checksums);bytes=(Get-Item -LiteralPath $checksums).Length}
    )
    $qualificationText='The released executable is the exact clean-source binary used by the successful Windows FULL production, GUI, read-only, ACL, properties and PE qualification. Linux FULL regression, independent AVIF pixels, production dispatch, large-image performance and ASan/UBSan gates also passed.'
    $qualificationLinks='Qualification: '+$server.AbsoluteUri.TrimEnd('/')+'/'+$repository+'/actions/runs/'+$QualifiedRun
    if ($compositeMode) {
        $qualificationText='The released executable is the original clean-source binary, unchanged through complete qualification. The original FULL run passed all Linux gates and the Windows prefix, then failed because its PowerShell timing-array validator rejected Decimal JSON values. That run remains failed. A separately pinned successful Windows continuation corrected the validator and recorded explicit fixture provenance. It rebuilt the qualified test tools, with only two test-only corpus-count assertions updated in a generated cpv_visual_probe source copy for the existing 25-image/26-digest properties corpus. The production source, CMake and tools Git trees remained unchanged. The continuation repeated all 136 native tests and passed every remaining performance, production, GUI, read-only, ACL, properties and PE gate. The release retains the original source, binary and independent fixture identities across both runs.'
        $qualificationLinks=('Original FULL evidence (failed Windows harness stage): '+$server.AbsoluteUri.TrimEnd('/')+'/'+$repository+'/actions/runs/'+$QualifiedRun)+"`n`n"+
            ('Successful Windows continuation: '+$server.AbsoluteUri.TrimEnd('/')+'/'+$repository+'/actions/runs/'+$ContinuationRun)+"`n`n"+
            ('Composite qualification evidence SHA256: '+$ExpectedCompositeQualificationSHA256)
    }
    $body=@(
        'Classic Photo Viewer UI 0.0.5 Stable for Windows x64 (AMD64). Portable single EXE, native C++23, static C++ runtime, and no external production codec DLLs. Includes native still AVIF decoding, flat grids, straight alpha, cropping, rotation and mirroring in the qualified SDR scope.'
        'AVIS animation and interframes, multilayer or progressive selections, nested grids, premultiplied alpha, and full ICC/HDR color mapping are outside the qualified AVIF support.'
        ('Full supported scope: [README]('+$server.AbsoluteUri.TrimEnd('/')+'/'+$repository+'/blob/'+$commit+'/README.md). Original project code is licensed under MIT; see the source README and LICENSE.')
        $qualificationText
        ('Source commit: '+$commit)
        ('Qualified development revision: '+$QualifiedRevision)
        $qualificationLinks
        ('Qualified source manifest SHA256: '+$ExpectedSourceManifestSHA256)
        ('Executable SHA256: '+$ExpectedExeSHA256)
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
            @($plan.assets).Count -ne 3) { throw 'A successful immutable publication plan is required' }
        foreach ($field in @('version','qualified_run','qualified_revision','previous_main','exe_sha256',
            'source_manifest_sha256','qualified_attempt','artifact_id','source_files','exe_bytes','commit','tree','commit_time','release_name','release_body',
            'qualification_mode','composite_qualification_sha256','original_conclusion','continuation_run','continuation_revision','continuation_attempt',
            'evidence_artifact_id','evidence_artifact_digest','captured_artifact_id','captured_artifact_digest','source_artifact_digest',
            'input_capture_run','input_capture_revision','input_capture_attempt','input_capture_job','input_capture_artifact_id','input_capture_artifact_digest',
            'input_capture_report_artifact_id','input_capture_report_artifact_digest')) {
            if ([string]$plan.$field -cne [string]$report[$field]) { throw "Publication differs from verified plan: $field" }
        }
        if (($plan.jobs -join ',') -cne ($report.jobs -join ',')) { throw 'Publication job evidence differs from verified plan' }
        if ($compositeMode -and (ConvertTo-Json -InputObject $plan.inspection_probe -Depth 4 -Compress) -cne
            (ConvertTo-Json -InputObject $report.inspection_probe -Depth 4 -Compress)) { throw 'Diagnostic source/probe/corpus evidence differs from verified plan' }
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
            if ($main -cne $commit -or $null -eq $tag -or $existingAssets.Count -ne 3) { throw 'Published stable release is incomplete or main changed' }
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
    if ($uploaded.Count -ne 3) { throw 'Stable release requires exactly EXE, source ZIP and SHA256SUMS' }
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
    Write-Output ('Published exact 0.0.5 Stable: '+$published.html_url)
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
