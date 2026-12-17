# Verify the already completed native installer report. This script neither
# installs a baseline nor executes either Setup or viewer a second time.
param(
    [Parameter(Mandatory=$true)][string]$BaselineDirectory,
    [Parameter(Mandatory=$true)][string]$InstallerReport,
    [Parameter(Mandatory=$true)][string]$ReportPath
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
. (Join-Path $PSScriptRoot 'fetch_p6_baseline.ps1')
$configuration=Read-CpvP6Pins;$pins=$configuration.pins;$execution=Get-CpvP6Execution $pins
$directory=(Assert-CpvP6Plain $BaselineDirectory $true).FullName
$inventory=@(Get-ChildItem -LiteralPath $directory -Force)
Assert-CpvP6 ((($inventory.Name | Sort-Object) -join '|') -ceq 'baseline-report.json|ClassicPhotoViewer.exe|ClassicPhotoViewerSetup.exe') 'Exact downloaded P6 baseline directory inventory'
foreach ($entry in $inventory) { [void](Assert-CpvP6Plain $entry.FullName) }
$baselinePath=Join-Path $directory 'baseline-report.json';$baselineHash=Get-CpvP6Hash $baselinePath
$baseline=Read-CpvP6Json $baselinePath
Assert-CpvP6Keys $baseline @('schema','status','scope','repository','version','tag','server_url','api_url','release_id','release_url','source_commit','target_commitish','published_at','pins_sha256','pe_verifier_sha256','execution_revision','execution_run_id','execution_run_attempt','api_release_rechecked','executables_executed','assets') 'Baseline download report'
Assert-CpvP6 ($baseline.schema -eq 1 -and $baseline.status -ceq 'PASS' -and $baseline.scope -ceq 'published_p6_baseline' -and $baseline.pins_sha256 -ceq $configuration.sha256) 'Verified published P6 baseline report/pin identity'
foreach ($name in @('repository','version','tag','server_url','api_url','release_id','release_url','source_commit','target_commitish')) {
    Assert-CpvP6 ($baseline.$name -ceq $pins.$name) "Baseline report does not match its published pin: $name"
}
Assert-CpvP6 ($baseline.execution_revision -ceq $execution.revision -and $baseline.execution_run_id -ceq $execution.run_id -and $baseline.execution_run_attempt -ceq $execution.run_attempt) 'Baseline download belongs to another execution'
Assert-CpvP6 ($baseline.api_release_rechecked -is [bool] -and $baseline.api_release_rechecked -and $baseline.executables_executed -is [bool] -and -not $baseline.executables_executed) 'Read-only public baseline acquisition proof'
Assert-CpvP6 ($baseline.pe_verifier_sha256 -ceq (Get-CpvP6Hash (Join-Path $PSScriptRoot 'verify_release_pe.ps1'))) 'Baseline PE verifier changed within this execution'
Assert-CpvP6 ($baseline.assets -is [array] -and $baseline.assets.Count -eq 2) 'Exact baseline asset evidence count'
$old=@()
for ($i=0; $i -lt 2; ++$i) {
    $expected=$pins.assets[$i];$row=$baseline.assets[$i]
    Assert-CpvP6Keys $row @('name','id','file','bytes','sha256','digest','browser_download_url','pe') 'Baseline executable evidence'
    foreach ($name in @('name','id','bytes','sha256','digest','browser_download_url')) { Assert-CpvP6 ($row.$name -ceq $expected.$name) "Baseline executable pin mismatch: $name" }
    $local=@('ClassicPhotoViewer.exe','ClassicPhotoViewerSetup.exe')[$i];$role=@('Viewer','Setup')[$i]
    Assert-CpvP6 ($row.file -ceq $local -and $row.pe.status -ceq 'PASS' -and $row.pe.role -ceq $role -and $row.pe.version -ceq '0.0.5.1' -and $row.pe.product_version -ceq '0.0.5.1' -and $row.pe.original_filename -ceq $local -and $row.pe.architecture -ceq 'AMD64' -and $row.pe.bytes -eq $expected.bytes -and ([string]$row.pe.sha256).ToLowerInvariant() -ceq $expected.sha256) 'Exact baseline PE/asset identity'
    $file=Assert-CpvP6Plain (Join-Path $directory $local)
    Assert-CpvP6 ($file.Length -eq $expected.bytes -and (Get-CpvP6Hash $file.FullName) -ceq $expected.sha256) 'Published baseline executable changed before upgrade verification'
    $old+=[pscustomobject]@{file=$local;path=$file.FullName;bytes=$expected.bytes;sha256=$expected.sha256;asset_id=$expected.id;digest=$expected.digest}
}
$installerPath=(Assert-CpvP6Plain $InstallerReport).FullName
Assert-CpvP6 ([IO.Path]::GetFileName($installerPath) -ceq 'report.json' -and [IO.Path]::GetFileName([IO.Path]::GetDirectoryName($installerPath)) -ceq 'install-qualification') 'Use the native installer test report from its build directory'
$installerHash=Get-CpvP6Hash $installerPath;$installer=Read-CpvP6Json $installerPath
Assert-CpvP6Keys $installer @('status','scope','checks','graceful_close_count','forced_cleanup_close_count','version','viewer_sha256','viewer_bytes','setup_sha256','setup_bytes','thumbnail_sha256','thumbnail_bytes','previous_release_assets','previous_version','previous_viewer_sha256','previous_viewer_bytes','previous_setup_sha256','previous_setup_bytes','upgrade_source','cases','window_station_interactive','readiness_policy','uninstall_temporary_worker') 'Native installer report'
$worker=$installer.uninstall_temporary_worker
Assert-CpvP6Keys $worker @('outcome','directory','sha256','bytes','process_exited','retained_fixture_removed') 'Temporary uninstaller report'
Assert-CpvP6 ($worker.process_exited -eq $true -and $worker.outcome -cin @('removed','retained_exact_worker')) 'Temporary worker exit and disposition'
if ($worker.outcome -ceq 'retained_exact_worker') {
    Assert-CpvP6 ($worker.retained_fixture_removed -eq $true -and $worker.sha256 -cmatch '^[0-9a-f]{64}$' -and $worker.bytes -gt 0) 'Retained worker identity and fixture cleanup'
}
Assert-CpvP6 ($installer.status -ceq 'PASS' -and $installer.scope -ceq 'isolated_windows_installer' -and $installer.version -ceq '0.0.7.4') 'Successful P4.1.9 native installer qualification is required'
Assert-CpvP6 ($installer.previous_release_assets -is [bool] -and $installer.previous_release_assets -and $installer.upgrade_source -ceq 'published_0.0.5.1_assets' -and $installer.previous_version -ceq '0.0.5.1') 'Synthetic version-edited copies cannot qualify the published P6 upgrade'
Assert-CpvP6 ($installer.previous_viewer_sha256 -ceq $old[0].sha256 -and $installer.previous_viewer_bytes -eq $old[0].bytes -and $installer.previous_setup_sha256 -ceq $old[1].sha256 -and $installer.previous_setup_bytes -eq $old[1].bytes) 'Installer did not use both exact published P6 executable assets'
Assert-CpvP6Integer $installer.checks 32 10000000 'Native installer check count'
Assert-CpvP6Integer $installer.graceful_close_count 1 1000000 'Native graceful close count'
Assert-CpvP6Integer $installer.forced_cleanup_close_count 0 0 'No forced cleanup is accepted as a successful viewer close'
Assert-CpvP6 ($installer.window_station_interactive -is [bool] -and $installer.readiness_policy -ceq 'Own WS_VISIBLE is required; interactive stations also require IsWindowVisible; station query failure rejects readiness') 'Explicit window-station identity and readiness policy are required'
$expectedCases=@(
    'production_package_identity_and_test_mode_rejection'
    'native_argument_quoting'
    'clean_install_capabilities_openwith_userchoice_preservation'
    'repair_missing_and_preserve_changed_file'
    'ownership_aware_uninstall'
    'published_p6_payload_and_package_identity'
    'rollback_partial_files_registration_and_state'
    'locked_file_rollback'
    'durable_crash_recovery'
    'upgrade_preserves_options_and_rejects_downgrade'
    'unowned_collision_rejected'
    'hardlink_target_rejected'
    'reparse_directory_rejected'
    'explicitly_hidden_window_rejected_by_readiness'
    'original_and_previous_source_window_identity'
    'parent_pid_creation_time_hash_binding'
    'pending_recovery_rejected_before_approval'
    'readiness_and_cancellation_without_delayed_apply'
    'portable_update_and_same_photo_relaunch'
    'real_launch_failure_rolls_back_and_reopens_previous_viewer'
    'installed_update_and_blank_relaunch'
    'viewer_cleanup_rejects_unbound_parent'
    'production_staging_identity_rejections'
    'production_setup_update_relaunch_and_staging_cleanup'
    'real_self_uninstall_handoff'
    'thumbnail_install_repair_foreign_coexistence_and_uninstall'
    'thumbnail_component_consent_and_optout_preservation'
    'per_extension_associations_repair_clear_all_and_select_all'
    'thumbnail_class_collision_rejected'
    'thumbnail_partial_registration_rollback'
    'schema1_atomic_migration_and_viewer_only_automatic_update'
    'thumbnail_forced_lock_upgrade_removal_uninstall_rollback'
)
Assert-CpvP6 ($installer.cases -is [array] -and $installer.cases.Count -eq 35) 'Exactly 35 native P6/P7 qualification cases are required'
for ($i=0; $i -lt $expectedCases.Count; ++$i) { Assert-CpvP6 ($installer.cases[$i] -ceq $expectedCases[$i]) "Missing/reordered upgrade or migration case: $($expectedCases[$i])" }
Assert-CpvP6 ($installer.cases[32] -cin @('thumbnail_real_mapped_upgrade_supported','thumbnail_real_mapped_upgrade_safe_rollback') -and $installer.cases[33] -cin @('thumbnail_real_mapped_uninstall_supported','thumbnail_real_mapped_uninstall_safe_rollback')) 'Actual mapped-DLL upgrade and uninstall cases are mandatory'
Assert-CpvP6 ($installer.cases[34] -ceq 'compact_uninstaller_migration_rollback_and_state_integrity') 'Compact installation and rollback case is mandatory'

# Bind the report's new bytes to the very binaries still present in that build.
# The surrounding FULL gates separately verify their clean-source PE identity.
$build=[IO.Path]::GetDirectoryName([IO.Path]::GetDirectoryName($installerPath));$current=@()
foreach ($entry in @(@('viewer','ClassicPhotoViewer.exe'),@('setup','ClassicPhotoViewerSetup.exe'),@('thumbnail','ClassicPhotoThumbnail.dll'))) {
    $kind=$entry[0];$name=$entry[1];$hashField=$kind+'_sha256';$sizeField=$kind+'_bytes'
    $hash=$installer.$hashField;$size=$installer.$sizeField
    Assert-CpvP6 ($hash -is [string] -and $hash -cmatch '^[0-9a-f]{64}$') 'Current installer report binary SHA256'
    Assert-CpvP6Integer $size 512 268435456 'Current installer report binary size'
    $file=Assert-CpvP6Plain (Join-Path (Join-Path $build 'Release') $name)
    Assert-CpvP6 ($file.Length -eq $size -and (Get-CpvP6Hash $file.FullName) -ceq $hash) 'Installer report is not bound to the actual current build binaries'
    $current+=[pscustomobject]@{file=$name;path=$file.FullName;bytes=$size;sha256=$hash}
}
$report=[ordered]@{schema=1;status='PASS';scope='published_p6_to_heic_native_upgrade';repository=$pins.repository;previous_version=$pins.version;version='0.0.7.4';release_id=$pins.release_id;release_url=$pins.release_url;source_commit=$pins.source_commit;target_commitish=$pins.target_commitish;pins_sha256=$configuration.sha256;baseline_report_sha256=$baselineHash;installer_report_sha256=$installerHash;execution_revision=$execution.revision;execution_run_id=$execution.run_id;execution_run_attempt=$execution.run_attempt;previous_release_assets=$true;upgrade_source=$installer.upgrade_source;baseline_assets=$old;current_binaries=$current;checks=$installer.checks;case_count=$installer.cases.Count;cases=$installer.cases;graceful_close_count=$installer.graceful_close_count;forced_cleanup_close_count=$installer.forced_cleanup_close_count;window_station_interactive=$installer.window_station_interactive;readiness_policy=$installer.readiness_policy;schema1_migration_preserved_viewer_only=$true;baseline_executables_reexecuted=$false}
$allBinaries=@($old)+@($current)
foreach ($row in $allBinaries) { Assert-CpvP6 ((Get-Item -LiteralPath $row.path).Length -eq $row.bytes -and (Get-CpvP6Hash $row.path) -ceq $row.sha256) 'Qualification executable changed during proof construction' }
Assert-CpvP6 ((Get-CpvP6Hash $configuration.path) -ceq $configuration.sha256 -and (Get-CpvP6Hash $baselinePath) -ceq $baselineHash -and (Get-CpvP6Hash $installerPath) -ceq $installerHash) 'Qualification pins/reports changed during proof construction'
$destination=[IO.Path]::GetFullPath($ReportPath)
Assert-CpvP6 ([IO.Path]::GetFileName($destination) -cmatch '^[A-Za-z0-9][A-Za-z0-9_.-]*\.json$' -and -not (Test-Path -LiteralPath $destination)) 'Fresh ordinary JSON proof path required; no existing file is overwritten'
$parent=[IO.Path]::GetDirectoryName($destination);[IO.Directory]::CreateDirectory($parent) | Out-Null
[void](Assert-CpvP6Plain $parent $true)
$temporary=Join-Path $parent ('.p6-upgrade-'+[Guid]::NewGuid().ToString('N')+'.json')
try { Write-CpvP6Json $temporary $report;[IO.File]::Move($temporary,$destination) }
finally { if (Test-Path -LiteralPath $temporary) { [void](Assert-CpvP6Plain $temporary);[IO.File]::Delete($temporary) } }
Write-Output 'Published P6 to P4.1.9 native upgrade: exact old assets, all 35 cases, viewer-only schema migration and current binary identities PASS; no installer rerun'
