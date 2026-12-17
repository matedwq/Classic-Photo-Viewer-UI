#pragma once
#ifdef _WIN32
#include "install_payload.hpp"
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace cpv::install {
struct Package {
    Payload viewer;
    std::span<const std::uint8_t> setup;
    std::optional<Payload> thumbnail;
    std::optional<Payload> uninstaller;
};
enum class Checkpoint { staged, first_file, registry_write, before_state, before_launch, launched };
class Environment {
    std::filesystem::path directory_;
    std::wstring registry_prefix_;
    bool machine_=false;
#ifdef CPV_INSTALL_TESTING
    std::function<void(Checkpoint)> checkpoint_;
#endif
    Environment(std::filesystem::path directory,std::wstring registry_prefix);
public:
    static Environment legacy_user();
    static Environment machine(const std::filesystem::path& requested={});
    bool machine_scope() const noexcept {return machine_;}
    const std::filesystem::path& directory() const noexcept {return directory_;}
    const std::wstring& registry_prefix() const noexcept {return registry_prefix_;}
    void checkpoint(Checkpoint point) const;
#ifdef CPV_INSTALL_TESTING
    // Compiled exclusively into install_windows_tests. No production CLI,
    // environment variable or registry value can enable this namespace.
    static Environment isolated(const std::filesystem::path& directory,std::wstring_view nonce);
    void inject(std::function<void(Checkpoint)> function){checkpoint_=std::move(function);}
#endif
};
struct Result {
    bool installed{},changed{},recovered{};
    bool cleanup_deferred{},provider_pending{};
    std::filesystem::path target;
    std::uint32_t relaunched_pid{};
    std::vector<std::wstring> preserved;
    std::vector<std::wstring> skipped_thumbnails;
};
struct InstalledOptions {bool associations{},thumbnails{}; AssociationSet selected_formats;};
// A bound update/uninstall already received proceed and the original process
// exited. Only these failures need a separate setup error dialog; earlier
// failures are reported by the still-running caller and must not linger.
struct AfterShutdownError:std::runtime_error {using std::runtime_error::runtime_error;};
std::filesystem::path executable_path();
std::vector<std::uint8_t> read_regular_file(const std::filesystem::path& path,std::size_t limit=payload_limit);
bool has_installation(const Environment& environment);
std::optional<InstalledOptions> installed_options(const Environment& environment);
Result execute(const Environment& environment,const Package& package,const Request& request);
Result execute_uninstall_worker(const Environment&,const Request&);
void open_default_apps();
bool elevated() noexcept;
std::filesystem::path validate_destination(const std::filesystem::path& path);
bool run_elevated(const Environment&,const Request&);
Result apply_installed_update(const Environment&,const Environment&,const Package&,const Request&);
void retire_legacy_install(const Environment&,const Package&);
bool targets_installation(const Environment&,const Request&);
// If invoked from an installed removal image, hand uninstall to an exact
// verified temporary copy and close only after its two-event handshake.
bool handoff_uninstall(const Environment& environment,const Request& request);
// Remove only the verified worker. Busy compact workers in protected machine
// storage can be scheduled for deletion on restart.
bool cleanup_uninstall_worker(const Request& request) noexcept;
// Deletes only a matching private update-staging package/marker. Manual
// downloads and arbitrary executable directories never satisfy this contract.
bool cleanup_update_staging(const Request& request) noexcept;
}
#endif
