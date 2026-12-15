# Test-only qualification of actual native Windows file streaming API.
param([Parameter(Mandatory=$true)][string]$BuildDirectory,
    [string]$QualificationContextPath,[string]$QualificationContextSha256)
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'qualification_context.ps1')
$qualification=Get-CpvQualificationContext -Path $QualificationContextPath -ExpectedSha256 $QualificationContextSha256 -RequiredArtifact 'Checksum-fixtures-0.0.5-RC'
$build=(Resolve-Path -LiteralPath $BuildDirectory).Path
$fixtures=Join-Path $build 'checksum-fixtures'
$out=Join-Path $build 'checksum-file-qualification'
New-Item -ItemType Directory -Path $out -Force | Out-Null
$exe=Join-Path $build 'Release\file_checksum_probe.exe'
$m=Get-Content -LiteralPath (Join-Path $fixtures 'manifest.json') -Raw | ConvertFrom-Json
$large=Get-Content -LiteralPath (Join-Path $fixtures 'large.json') -Raw | ConvertFrom-Json
if ($m.revision -cne $qualification.subject_revision -or $large.revision -cne $qualification.subject_revision -or @($m.files).Count -ne 33 -or $large.expected[0] -ne '4294967313') { throw 'Oracle manifest' }
$rows=@()
function Test-File([string]$path,$expected,[string]$label) {
    $line=& $exe $path
    if ($LASTEXITCODE -ne 0) { throw "Native file checksum probe failed: $label" }
    $q=("$line").Trim() -split '\s+'
    if ($q.Count -ne 11 -or ($q[0..5] -join ' ') -cne ($expected -join ' ')) { throw "Digest mismatch: $label" }
    $ms=[double]::Parse($q[6],[Globalization.CultureInfo]::InvariantCulture)
    $rss=[long]$q[7];$calls=[long]$q[8];$maxChunk=[long]$q[9];$polls=[long]$q[10]
    $bytes=[long]$q[0]
    if ($ms -le 0 -or $rss -le 0 -or $rss -gt 65536 -or $maxChunk -gt 262144 -or $calls -lt 1) { throw "Resource contract: $label" }
    if ($bytes -gt 4294967296 -and ($calls -lt 16386 -or $polls -lt 1)) { throw 'Large-file progress/worker contract' }
    $row=[ordered]@{case=$label;bytes=$bytes;elapsed_ms=$ms;peak_working_set_kib=$rss;progress_calls=$calls;max_chunk=$maxChunk;worker_poll_count=$polls;status='PASS'}
    Write-Host ("Native file checksum: " + (ConvertTo-Json -InputObject $row -Compress))
    return $row
}
function Snapshot([string]$p) {
    $f=Get-Item -LiteralPath $p
    $streams=@(Get-Item -LiteralPath $p -Stream * | Where-Object { $_.Stream -ne ':$DATA' -and $_.Stream -ne '$DATA' } | Sort-Object Stream | ForEach-Object {
        [byte[]]$data=Get-Content -LiteralPath $p -Stream $_.Stream -Encoding Byte -ReadCount 0
        $sha=[Security.Cryptography.SHA256]::Create()
        try { $hash=[BitConverter]::ToString($sha.ComputeHash($data)) } finally { $sha.Dispose() }
        [ordered]@{name=$_.Stream;length=$_.Length;sha256=$hash}
    })
    return [ordered]@{size=$f.Length;modified=$f.LastWriteTimeUtc.Ticks;created=$f.CreationTimeUtc.Ticks;attributes=[int]$f.Attributes;sha256=(Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash;acl=(Get-Acl -LiteralPath $p).Sddl;streams=$streams}
}
$status='FAIL'
$testDir=Join-Path $out ('fixtures-'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $testDir | Out-Null
$aclFile=Join-Path $testDir 'protected.bin'
$largeFile=Join-Path $testDir 'large.bin'
$originalAcl=$null
try {
    foreach ($e in $m.files) {
        if ($e.name -cnotmatch '^[0-9]+\.bin$') { throw 'Fixture name' }
        $p=Join-Path $fixtures $e.name
        $before=(Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash
        if ($before -ine $e.expected[4]) { throw 'Fixture input hash' }
        $rows+=Test-File $p $e.expected ('file-'+$e.name)
        if ((Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash -ine $before) { throw 'Source modified' }
    }
    $e=@($m.files | Where-Object {$_.name -eq '16777233.bin'})[0]
    Copy-Item -LiteralPath (Join-Path $fixtures $e.name) -Destination $aclFile
    Set-Content -LiteralPath $aclFile -Stream 'cpv-checksum-test' -Value ([byte[]](0,1,2,255,128,7)) -Encoding Byte
    $originalAcl=Get-Acl -LiteralPath $aclFile
    $acl=Get-Acl -LiteralPath $aclFile
    $sid=[Security.Principal.WindowsIdentity]::GetCurrent().User
    $rights=[Security.AccessControl.FileSystemRights]::WriteData -bor [Security.AccessControl.FileSystemRights]::AppendData -bor [Security.AccessControl.FileSystemRights]::WriteAttributes -bor [Security.AccessControl.FileSystemRights]::WriteExtendedAttributes -bor [Security.AccessControl.FileSystemRights]::Delete
    $rule=New-Object Security.AccessControl.FileSystemAccessRule($sid,$rights,[Security.AccessControl.AccessControlType]::Deny)
    $acl.AddAccessRule($rule);Set-Acl -LiteralPath $aclFile -AclObject $acl
    $denied=$false
    try { $h=[IO.File]::Open($aclFile,[IO.FileMode]::Open,[IO.FileAccess]::Write,[IO.FileShare]::Read);$h.Dispose() } catch [UnauthorizedAccessException] { $denied=$true }
    if (!$denied) { throw 'Write denial not established' }
    $before=Snapshot $aclFile
    $listing=@(Get-ChildItem -LiteralPath $testDir -Force | Select-Object -ExpandProperty Name) -join '|'
    $rows+=Test-File $aclFile $e.expected 'denied-write-acl-ads'
    $after=Snapshot $aclFile
    if ((ConvertTo-Json -InputObject $before -Depth 8 -Compress) -cne (ConvertTo-Json -InputObject $after -Depth 8 -Compress) -or $listing -cne (@(Get-ChildItem -LiteralPath $testDir -Force | Select-Object -ExpandProperty Name) -join '|')) { throw 'ACL/ADS/source or directory changed' }
    if (@($after.streams).Count -ne 1) { throw 'ADS missing' }
    Set-Acl -LiteralPath $aclFile -AclObject $originalAcl;$originalAcl=$null
    & $exe $largeFile --make-sparse
    if ($LASTEXITCODE -ne 0) { throw 'Sparse fixture creation' }
    $file=Get-Item -LiteralPath $largeFile
    $modified=$file.LastWriteTimeUtc.Ticks
    if ($file.Length -ne 4294967313) { throw 'Sparse fixture length' }
    $rows+=Test-File $largeFile $large.expected 'full-stream-over-4GiB'
    $file=Get-Item -LiteralPath $largeFile
    if ($file.Length -ne 4294967313 -or $file.LastWriteTimeUtc.Ticks -ne $modified) { throw 'Large source modified' }
    if ($rows.Count -ne 35) { throw 'Qualification count' }
    $status='PASS'
} finally {
    if ($null -ne $originalAcl) { Set-Acl -LiteralPath $aclFile -AclObject $originalAcl }
    Remove-Item -LiteralPath $testDir -Recurse -Force
    $report=[ordered]@{revision=$qualification.subject_revision;status=$status;items=$rows}
    Add-CpvQualificationContextFields -Report $report -Context $qualification
    $report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $out 'report.json') -Encoding UTF8
}
Write-Output "Native file checksum qualification: $($rows.Count)/35 $status"
