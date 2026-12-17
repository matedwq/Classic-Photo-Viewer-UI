#pragma once
#include "install_associations.hpp"
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace cpv::install {
inline constexpr std::wstring_view viewer_filename=L"ClassicPhotoViewer.exe";
inline constexpr std::wstring_view setup_filename=L"ClassicPhotoViewerSetup.exe";
inline constexpr std::wstring_view uninstall_filename=L"ClassicPhotoViewerUninstall.exe";
inline constexpr std::wstring_view thumbnail_filename=L"ClassicPhotoThumbnail.dll";
inline constexpr std::wstring_view thumbnail_clsid=L"{FD222548-4EDF-4680-8A28-354F72EFD8AD}";
inline constexpr std::wstring_view thumbnail_slot=L"{E357FCCD-A995-4576-B01F-234630154E96}";
inline constexpr std::wstring_view state_filename=L"install-state.cpv";
inline constexpr std::wstring_view ready_event_prefix=L"Local\\CPV.Update.";
inline constexpr std::wstring_view update_staging_prefix=L"ClassicPhotoViewer.Update.";
inline constexpr std::wstring_view update_staging_marker=L"update-staging.cpv";
inline constexpr std::uint32_t parent_wait_ms=60000;
using Version=std::array<std::uint16_t,4>;

enum class Action { interactive, install, uninstall, apply_update, default_apps, verify_package, uninstall_worker };
struct Request {
    Action action=Action::interactive;
    std::wstring directory,install_session;
    std::wstring target,ready_event,proceed_event,reopen;
    std::uint32_t parent_pid{};
    std::uint64_t parent_created{};
    std::string expected_sha256;
    std::string setup_sha256,staging_token;
    bool quiet{},associations=true,choose_defaults{},associations_selected{};
    // No selection means preserve an existing installation. A fresh setup
    // defaults to the embedded component; portable updates ignore components.
    std::optional<bool> thumbnails;
    std::optional<AssociationSet> selected_formats;
};
inline constexpr std::wstring_view viewer_cleanup_switch=L"--cpv-cleanup-update";
struct ViewerCleanupRequest {
    std::uint32_t setup_pid{};
    std::uint64_t setup_created{};
    std::string setup_sha256,staging_token;
    std::wstring ready_event,committed_event,reopen;
};
// Only the exact reserved first argument is interpreted. All ordinary viewer
// command lines return nullopt without additional checks or normalization.
std::optional<ViewerCleanupRequest> parse_viewer_cleanup_arguments(std::span<const std::wstring> arguments);
std::vector<std::wstring> viewer_cleanup_arguments(const ViewerCleanupRequest& request);
// argv excludes argv[0]. No environment variables or test-mode arguments are
// interpreted. Unknown, duplicate and action-inapplicable options fail closed.
Request parse_arguments(std::span<const std::wstring> arguments);
std::wstring quote_argument(std::wstring_view argument);
Version parse_version(std::string_view text);
std::string version_string(const Version& version);
bool valid_sha256(std::string_view value) noexcept;
bool valid_ready_event(std::wstring_view value) noexcept;
std::string staging_marker(std::string_view token,std::string_view setup_sha256);
}
