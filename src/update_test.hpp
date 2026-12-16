#pragma once
#if !defined(CPV_UPDATE_TESTING)
#error Update test hooks must never be enabled in the production viewer.
#endif
#include "update_transfer.hpp"
#include <windows.h>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace cpv::update::test {
inline constexpr int icon=2200,name=2201,version=2202,url=2203,copyright=2204,
    check=2205,status=2206,new_version=2207,indicator=2208,action=2209,copy=2211;
struct Hooks {
    std::shared_ptr<Transport> transport;
    // All pump calls run on the UI thread. The launch hook runs on the worker
    // and represents an already-validated ready handshake; no process is run.
    std::function<void(HWND,const State&)> pump;
    std::function<bool(const std::wstring&)> launch;
    std::function<void()> proceeded;
};
bool show(HWND owner,const std::wstring& current_image,Hooks hooks);
bool worker_active() noexcept;
// Diagnostic-only observations of the real cleanup calls. These hooks do not
// change production file sharing, cancellation, deletion or ownership.
struct CleanupEvent {
    std::string operation;
    std::wstring path;
    std::uintptr_t handle{};
    DWORD error{};
    unsigned flags{};
    bool success{};
    std::uintptr_t object{};
    long owners{};
};
struct CleanupTrace {
    std::vector<CleanupEvent> events;
    bool overflow{};
};
CleanupTrace take_cleanup_trace();
}
