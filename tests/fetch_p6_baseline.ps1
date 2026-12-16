# Read-only public release download. Dot-sourcing defines helpers only: no
# network access, output, file mutation, or execution of either baseline EXE.
param([string]$OutputDirectory)

function Assert-CpvP6([bool]$Value,[string]$Message) {
    if (-not $Value) { throw $Message }
}
function Get-CpvP6Hash([string]$Path) {
    return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
}
function Assert-CpvP6Keys($Value,[string[]]$Keys,[string]$Label) {
    Assert-CpvP6 ($Value -is [pscustomobject] -and ((@($Value.PSObject.Properties.Name | Sort-Object) -join '|') -ceq (@($Keys | Sort-Object) -join '|'))) "$Label schema"
}
function Assert-CpvP6Integer($Value,[long]$Minimum,[long]$Maximum,[string]$Label) {
    Assert-CpvP6 (($Value -is [int] -or $Value -is [long]) -and $Value -ge $Minimum -and $Value -le $Maximum) "$Label integer/range"
}
function Assert-CpvP6Plain([string]$Path,[bool]$Directory=$false) {
    $item=Get-Item -LiteralPath $Path -Force
    Assert-CpvP6 (($item -is [IO.DirectoryInfo]) -eq $Directory) 'Expected regular file/directory'
    $current=$item
    while ($null -ne $current) {
        Assert-CpvP6 (($current.Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0) 'Baseline/evidence paths must not traverse reparse points'
        if ($current -is [IO.DirectoryInfo]) { $current=$current.Parent } else { $current=$current.Directory }
    }
    return $item
}
function Read-CpvP6Json([string]$Path,[long]$Maximum=1048576) {
    $item=Assert-CpvP6Plain $Path
    Assert-CpvP6 ($item.Length -gt 0 -and $item.Length -le $Maximum) 'Bounded JSON input'
    $encoding=New-Object Text.UTF8Encoding($false,$true)
    $text=[IO.File]::ReadAllText($item.FullName,$encoding)
    $parsed=ConvertFrom-Json -InputObject $text
    return ,$parsed
}
function Read-CpvP6Pins {
    $path=Join-Path $PSScriptRoot 'p6_release_baseline.json'
    Assert-CpvP6 (Test-Path -LiteralPath $path -PathType Leaf) 'Published 0.0.5.1 pins are missing: tests/p6_release_baseline.json must be filled from the actual stable publication'
    $pins=Read-CpvP6Json $path
    Assert-CpvP6Keys $pins @('schema','repository','version','tag','server_url','api_url','release_id','release_url','source_commit','target_commitish','assets') 'Published P6 pins'
    Assert-CpvP6Integer $pins.schema 1 1 'Pin schema'
    Assert-CpvP6 ($pins.repository -ceq 'matedwq/Classic-Photo-Viewer-UI' -and $pins.version -ceq '0.0.5.1' -and $pins.tag -ceq '0.0.5.1') 'Pinned P6 repository/version/tag'
    foreach ($name in @('server_url','api_url')) {
        Assert-CpvP6 ($pins.$name -is [string] -and $pins.$name -cmatch '^https://[!-~]+$') 'Pinned HTTPS endpoint'
        $uri=[uri]$pins.$name
        Assert-CpvP6 ($uri.IsAbsoluteUri -and $uri.Scheme -ceq 'https' -and -not $uri.UserInfo -and -not $uri.Query -and -not $uri.Fragment -and $uri.AbsoluteUri.TrimEnd('/') -ceq $pins.$name) 'Canonical pinned GitHub endpoint'
    }
    Assert-CpvP6 ($pins.release_id -is [string] -and $pins.release_id -cmatch '^[1-9][0-9]{0,18}$') 'Pinned release ID'
    Assert-CpvP6 ($pins.source_commit -is [string] -and $pins.source_commit -cmatch '^[0-9a-f]{64}$' -and $pins.target_commitish -ceq $pins.source_commit) 'Exact published clean source commit'
    Assert-CpvP6 ($pins.release_url -ceq ($pins.server_url+'/'+$pins.repository+'/releases/tag/0.0.5.1')) 'Exact public stable release URL'
    Assert-CpvP6 ($pins.assets -is [array] -and $pins.assets.Count -eq 2) 'Exactly two pinned baseline executable assets'
    $names=@('ClassicPhotoViewer-0.0.5.1-windows-x64.exe','ClassicPhotoViewerSetup.exe')
    $ids=New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::Ordinal)
    for ($i=0; $i -lt 2; ++$i) {
        $asset=$pins.assets[$i]
        Assert-CpvP6Keys $asset @('name','id','bytes','sha256','digest','browser_download_url') 'Pinned executable asset'
        Assert-CpvP6 ($asset.name -ceq $names[$i] -and $asset.id -is [string] -and $asset.id -cmatch '^[1-9][0-9]{0,18}$' -and $ids.Add($asset.id)) 'Exact asset name/ID/order'
        Assert-CpvP6Integer $asset.bytes 512 268435456 'Pinned executable size'
        Assert-CpvP6 ($asset.sha256 -is [string] -and $asset.sha256 -cmatch '^[0-9a-f]{64}$' -and $asset.digest -ceq ('sha256:'+$asset.sha256)) 'Pinned executable SHA256 and API digest'
        Assert-CpvP6 ($asset.browser_download_url -ceq ($pins.server_url+'/'+$pins.repository+'/releases/download/0.0.5.1/'+$asset.name)) 'Exact public executable download URL'
    }
    # All admitted strings are whitespace-free ASCII. This round trip also
    # rejects duplicate JSON members and ambiguous numeric/escaped encodings.
    $raw=[IO.File]::ReadAllText($path)
    Assert-CpvP6 ([regex]::Replace($raw,'\s','') -ceq ($pins | ConvertTo-Json -Depth 8 -Compress)) 'Unambiguous release pin JSON'
    return [pscustomobject]@{path=$path;sha256=(Get-CpvP6Hash $path);pins=$pins}
}
function Get-CpvP6Execution($Pins) {
    Assert-CpvP6 ($PSVersionTable.PSEdition -ceq 'Desktop' -and $PSVersionTable.PSVersion.Major -eq 5 -and [IntPtr]::Size -eq 8) 'Windows PowerShell 5.1 AMD64 is required'
    Assert-CpvP6 ($env:GITHUB_ACTIONS -ceq 'true' -and $env:GITHUB_REPOSITORY -ceq $Pins.repository -and $env:GITHUB_SHA -cmatch '^[0-9a-f]{64}$' -and $env:GITHUB_RUN_ID -cmatch '^[1-9][0-9]*$' -and $env:GITHUB_RUN_ATTEMPT -cmatch '^[1-9][0-9]*$') 'Actual repository/SHA256-Git Actions identity is required'
    Assert-CpvP6 ($env:GITHUB_SERVER_URL.TrimEnd('/') -ceq $Pins.server_url -and $env:GITHUB_API_URL.TrimEnd('/') -ceq $Pins.api_url) 'Pinned release endpoints must match the actual GitHub execution'
    return [pscustomobject]@{revision=$env:GITHUB_SHA;run_id=$env:GITHUB_RUN_ID;run_attempt=$env:GITHUB_RUN_ATTEMPT}
}
function Write-CpvP6Json([string]$Path,$Value) {
    $bytes=(New-Object Text.UTF8Encoding($false)).GetBytes(($Value | ConvertTo-Json -Depth 12)+"`n")
    $file=New-Object IO.FileStream($Path,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
    try { $file.Write($bytes,0,$bytes.Length);$file.Flush($true) } finally { $file.Dispose() }
}
function Invoke-CpvP6Api($Client,[string]$Url) {
    $request=New-Object Net.Http.HttpRequestMessage([Net.Http.HttpMethod]::Get,$Url)
    $request.Headers.Accept.ParseAdd('application/vnd.github+json')
    $request.Headers.Add('X-GitHub-Api-Version','2022-11-28')
    $response=$null;$stream=$null;$memory=$null
    $cancel=New-Object Threading.CancellationTokenSource;$cancel.CancelAfter(60000)
    try {
        $response=$Client.SendAsync($request,[Net.Http.HttpCompletionOption]::ResponseHeadersRead,$cancel.Token).GetAwaiter().GetResult()
        Assert-CpvP6 ([int]$response.StatusCode -eq 200) "Public pinned release API failed (HTTP $([int]$response.StatusCode))"
        $length=$response.Content.Headers.ContentLength
        Assert-CpvP6 ($null -eq $length -or $length -le 4194304) 'Release API response exceeds metadata budget'
        $stream=$response.Content.ReadAsStreamAsync().GetAwaiter().GetResult();$memory=New-Object IO.MemoryStream
        $buffer=New-Object byte[] 65536
        while (($count=$stream.ReadAsync($buffer,0,$buffer.Length,$cancel.Token).GetAwaiter().GetResult()) -gt 0) {
            Assert-CpvP6 ($memory.Length+$count -le 4194304) 'Release API response exceeds metadata budget'
            $memory.Write($buffer,0,$count)
        }
        $text=(New-Object Text.UTF8Encoding($false,$true)).GetString($memory.ToArray())
        $parsed=ConvertFrom-Json -InputObject $text
        return ,$parsed
    } catch { throw 'Could not read the exact public P6 release API metadata within its HTTPS/size/time bounds' }
    finally {
        if ($null -ne $memory) { $memory.Dispose() };if ($null -ne $stream) { $stream.Dispose() }
        if ($null -ne $response) { $response.Dispose() };$request.Dispose();$cancel.Dispose()
    }
}
function Get-CpvP6PublicRelease($Client,$Pins) {
    $api=$Pins.api_url+'/repos/'+$Pins.repository
    $release=Invoke-CpvP6Api $Client ($api+'/releases/'+$Pins.release_id)
    $tagged=Invoke-CpvP6Api $Client ($api+'/releases/tags/'+$Pins.tag)
    $expectedNames=@('ClassicPhotoViewer-0.0.5.1-windows-x64.exe','ClassicPhotoViewerSetup.exe','ClassicPhotoViewer-0.0.5.1-source.zip','SHA256SUMS.txt')
    foreach ($entry in @($release,$tagged)) {
        Assert-CpvP6 ([string]$entry.id -ceq $Pins.release_id -and $entry.tag_name -ceq $Pins.tag -and $entry.target_commitish -ceq $Pins.target_commitish -and $entry.html_url -ceq $Pins.release_url -and $entry.url -ceq ($api+'/releases/'+$Pins.release_id)) 'Published release ID/tag/target/URL mismatch'
        Assert-CpvP6 ($entry.name -ceq 'Classic Photo Viewer UI 0.0.5.1 Stable - Windows x64 (AMD64)' -and $entry.draft -is [bool] -and -not $entry.draft -and $entry.prerelease -is [bool] -and -not $entry.prerelease -and $entry.published_at -is [string] -and $entry.published_at -cmatch '^\d{4}-\d\d-\d\dT\d\d:\d\d:\d\dZ$') 'The pinned P6 release is not a published stable release'
        Assert-CpvP6 ($entry.assets -is [array] -and $entry.assets.Count -eq 4 -and ((@($entry.assets | ForEach-Object { $_.name } | Sort-Object) -join '|') -ceq (@($expectedNames | Sort-Object) -join '|'))) 'Exact four-asset published P6 inventory'
        foreach ($expected in $Pins.assets) {
            $found=@($entry.assets | Where-Object { $_.name -ceq $expected.name })
            Assert-CpvP6 ($found.Count -eq 1) 'Unique pinned executable asset'
            $asset=$found[0]
            Assert-CpvP6 ([string]$asset.id -ceq $expected.id -and $asset.state -ceq 'uploaded' -and $asset.size -eq $expected.bytes -and $asset.digest -ceq $expected.digest -and $asset.browser_download_url -ceq $expected.browser_download_url -and $asset.url -ceq ($api+'/releases/assets/'+$expected.id)) 'Published executable ID/size/digest/URL mismatch'
        }
    }
    $tag=Invoke-CpvP6Api $Client ($api+'/git/ref/tags/'+$Pins.tag)
    Assert-CpvP6 ($tag.ref -ceq ('refs/tags/'+$Pins.tag) -and $tag.object.type -ceq 'commit' -and $tag.object.sha -ceq $Pins.source_commit) 'Stable tag does not resolve directly to the pinned clean source commit'
    $commit=Invoke-CpvP6Api $Client ($api+'/git/commits/'+$Pins.source_commit)
    Assert-CpvP6 ($commit.sha -ceq $Pins.source_commit) 'Published source commit is unavailable or mismatched'
    return [pscustomobject]@{published_at=$release.published_at;release_id=$Pins.release_id;source_commit=$Pins.source_commit}
}
function Save-CpvP6Asset($Client,$Asset,[string]$Target) {
    $uri=[uri]$Asset.browser_download_url
    $cancel=New-Object Threading.CancellationTokenSource;$cancel.CancelAfter(300000)
    try {
        for ($redirect=0; $redirect -le 5; ++$redirect) {
            Assert-CpvP6 ($uri.IsAbsoluteUri -and $uri.Scheme -ceq 'https' -and -not $uri.UserInfo -and -not $uri.Fragment) 'Asset redirects must remain HTTPS without embedded credentials'
            $request=New-Object Net.Http.HttpRequestMessage([Net.Http.HttpMethod]::Get,$uri)
            $request.Headers.Accept.ParseAdd('application/octet-stream')
            $response=$null;$stream=$null;$file=$null
            try {
                $response=$Client.SendAsync($request,[Net.Http.HttpCompletionOption]::ResponseHeadersRead,$cancel.Token).GetAwaiter().GetResult()
                $status=[int]$response.StatusCode
                if ($status -in @(301,302,303,307,308)) {
                    Assert-CpvP6 ($redirect -lt 5 -and $null -ne $response.Headers.Location) 'Bounded asset redirect chain'
                    $uri=New-Object Uri($uri,$response.Headers.Location)
                    continue
                }
                Assert-CpvP6 ($status -eq 200) 'Pinned public executable download did not return HTTP 200'
                $length=$response.Content.Headers.ContentLength
                Assert-CpvP6 ($null -eq $length -or $length -eq $Asset.bytes) 'Executable Content-Length differs from the published pin'
                $stream=$response.Content.ReadAsStreamAsync().GetAwaiter().GetResult()
                $file=New-Object IO.FileStream($Target,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
                $buffer=New-Object byte[] 65536;[long]$total=0
                while (($count=$stream.ReadAsync($buffer,0,$buffer.Length,$cancel.Token).GetAwaiter().GetResult()) -gt 0) {
                    Assert-CpvP6 ($total+$count -le $Asset.bytes) 'Executable download exceeds its exact published size'
                    $file.Write($buffer,0,$count);$total+=$count
                }
                Assert-CpvP6 ($total -eq $Asset.bytes) 'Executable download is truncated'
                $file.Flush($true);$file.Dispose();$file=$null
                Assert-CpvP6 ((Get-CpvP6Hash $Target) -ceq $Asset.sha256) 'Downloaded executable SHA256 differs from its published pin'
                return
            } finally {
                if ($null -ne $file) { $file.Dispose() };if ($null -ne $stream) { $stream.Dispose() }
                if ($null -ne $response) { $response.Dispose() };$request.Dispose()
            }
        }
        throw 'Executable redirect chain did not finish'
    } catch { throw 'Could not download and verify the exact published P6 executable within its HTTPS/size/time bounds' }
    finally { $cancel.Dispose() }
}
function Invoke-CpvP6Fetch([string]$OutputDirectory) {
    $ErrorActionPreference='Stop';Set-StrictMode -Version Latest
    Assert-CpvP6 (-not [string]::IsNullOrWhiteSpace($OutputDirectory)) '-OutputDirectory is required'
    $configuration=Read-CpvP6Pins;$pins=$configuration.pins;$execution=Get-CpvP6Execution $pins
    $output=[IO.Path]::GetFullPath($OutputDirectory)
    Assert-CpvP6 (-not (Test-Path -LiteralPath $output)) 'Baseline output must be absent; existing files are never overwritten'
    $parent=[IO.Path]::GetDirectoryName($output);[IO.Directory]::CreateDirectory($parent) | Out-Null
    [void](Assert-CpvP6Plain $parent $true)
    $stage=Join-Path $parent ('.p6-baseline-'+[Guid]::NewGuid().ToString('N'))
    Assert-CpvP6 (-not (Test-Path -LiteralPath $stage)) 'Fresh baseline staging directory required'
    [IO.Directory]::CreateDirectory($stage) | Out-Null
    $known=@('ClassicPhotoViewer.exe','ClassicPhotoViewerSetup.exe','viewer-pe.json','setup-pe.json','baseline-report.json')
    $committed=$false;$client=$null;$handler=$null
    try {
        Add-Type -AssemblyName System.Net.Http
        $handler=New-Object Net.Http.HttpClientHandler;$handler.AllowAutoRedirect=$false;$handler.UseCookies=$false
        $client=New-Object Net.Http.HttpClient($handler);$client.Timeout=[TimeSpan]::FromSeconds(60)
        $client.DefaultRequestHeaders.UserAgent.ParseAdd('ClassicPhotoViewer-P6-Baseline')
        # Public metadata and assets: no Authorization header or persisted token.
        $release=Get-CpvP6PublicRelease $client $pins
        $verifier=Join-Path $PSScriptRoot 'verify_release_pe.ps1';[void](Assert-CpvP6Plain $verifier)
        $verifierHash=Get-CpvP6Hash $verifier;$rows=@()
        for ($i=0; $i -lt 2; ++$i) {
            $asset=$pins.assets[$i];$local=@('ClassicPhotoViewer.exe','ClassicPhotoViewerSetup.exe')[$i]
            $target=Join-Path $stage $local;Save-CpvP6Asset $client $asset $target
            $peName=@('viewer-pe.json','setup-pe.json')[$i];$peFile=Join-Path $stage $peName
            $role=@('Viewer','Setup')[$i]
            & $verifier -Exe $target -Report $peFile -ExpectedVersion '0.0.5.1' -Role $role | Out-Host
            Assert-CpvP6 $? 'Pinned baseline PE inspection failed'
            $pe=Read-CpvP6Json $peFile
            Assert-CpvP6 ($pe.status -ceq 'PASS' -and $pe.role -ceq $role -and $pe.version -ceq '0.0.5.1' -and $pe.product_version -ceq '0.0.5.1' -and $pe.original_filename -ceq $local -and $pe.architecture -ceq 'AMD64' -and $pe.bytes -eq $asset.bytes -and ([string]$pe.sha256).ToLowerInvariant() -ceq $asset.sha256) 'Pinned baseline PE identity mismatch'
            $rows+=[pscustomobject]@{name=$asset.name;id=$asset.id;file=$local;bytes=$asset.bytes;sha256=$asset.sha256;digest=$asset.digest;browser_download_url=$asset.browser_download_url;pe=$pe}
            [IO.File]::Delete($peFile)
        }
        $again=Get-CpvP6PublicRelease $client $pins
        Assert-CpvP6 (($again | ConvertTo-Json -Compress) -ceq ($release | ConvertTo-Json -Compress)) 'Public release changed during the baseline download'
        Assert-CpvP6 ((Get-CpvP6Hash $configuration.path) -ceq $configuration.sha256 -and (Get-CpvP6Hash $verifier) -ceq $verifierHash) 'Baseline pins or PE verifier changed during download'
        foreach ($row in $rows) {
            $file=Assert-CpvP6Plain (Join-Path $stage $row.file)
            Assert-CpvP6 ($file.Length -eq $row.bytes -and (Get-CpvP6Hash $file.FullName) -ceq $row.sha256) 'Verified baseline bytes changed before publication to the build directory'
        }
        $report=[ordered]@{schema=1;status='PASS';scope='published_p6_baseline';repository=$pins.repository;version=$pins.version;tag=$pins.tag;server_url=$pins.server_url;api_url=$pins.api_url;release_id=$pins.release_id;release_url=$pins.release_url;source_commit=$pins.source_commit;target_commitish=$pins.target_commitish;published_at=$release.published_at;pins_sha256=$configuration.sha256;pe_verifier_sha256=$verifierHash;execution_revision=$execution.revision;execution_run_id=$execution.run_id;execution_run_attempt=$execution.run_attempt;api_release_rechecked=$true;executables_executed=$false;assets=$rows}
        Write-CpvP6Json (Join-Path $stage 'baseline-report.json') $report
        Assert-CpvP6 (((@(Get-ChildItem -LiteralPath $stage -Force | ForEach-Object { $_.Name } | Sort-Object)) -join '|') -ceq 'baseline-report.json|ClassicPhotoViewer.exe|ClassicPhotoViewerSetup.exe') 'Staged baseline inventory'
        [IO.Directory]::Move($stage,$output);$committed=$true
        Write-Output ('Published P6 baseline verified: '+$pins.release_url+'; exact viewer and Setup saved without execution')
    } finally {
        if ($null -ne $client) { $client.Dispose() };if ($null -ne $handler) { $handler.Dispose() }
        if (-not $committed -and (Test-Path -LiteralPath $stage)) {
            try {
                [void](Assert-CpvP6Plain $stage $true)
                $files=@(Get-ChildItem -LiteralPath $stage -Force)
                foreach ($file in $files) { Assert-CpvP6 ($file.Name -cin $known -and -not $file.PSIsContainer -and ($file.Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0) 'Unexpected staging data is preserved' }
                foreach ($file in $files) { [IO.File]::Delete($file.FullName) }
                [IO.Directory]::Delete($stage)
            } catch { Write-Warning 'Unrecognized or changed P6 staging content was preserved; no unrelated files were removed' }
        }
    }
}

if ($MyInvocation.InvocationName -ne '.') { Invoke-CpvP6Fetch -OutputDirectory $OutputDirectory }
