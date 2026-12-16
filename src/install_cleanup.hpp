#pragma once
#include "install_protocol.hpp"
#ifdef _WIN32
#include <memory>

namespace cpv::install {
// Retain this session through the normal viewer message loop. Work runs on its
// own thread; destruction joins its single bounded setup-exit/cleanup task.
class ViewerCleanupSession {
    struct Impl;
    std::unique_ptr<Impl> impl_;
public:
    explicit ViewerCleanupSession(ViewerCleanupRequest request);
    ~ViewerCleanupSession();
    ViewerCleanupSession(const ViewerCleanupSession&)=delete;
    ViewerCleanupSession& operator=(const ViewerCleanupSession&)=delete;
};
std::unique_ptr<ViewerCleanupSession> begin_viewer_cleanup(const ViewerCleanupRequest& request);

// Setup side. Construct only after the existing private staging proof. The
// ordinary new viewer must acknowledge validation before the transaction is
// committed. Only a successful commit arms deletion after this Setup exits.
class UpdateCleanupHandoff {
    struct Impl;
    std::unique_ptr<Impl> impl_;
public:
    explicit UpdateCleanupHandoff(const Request& update);
    ~UpdateCleanupHandoff();
    UpdateCleanupHandoff(const UpdateCleanupHandoff&)=delete;
    UpdateCleanupHandoff& operator=(const UpdateCleanupHandoff&)=delete;
    std::vector<std::wstring> arguments(const std::wstring& photo) const;
    bool ready() const noexcept;
    bool commit() noexcept;
};
}
#endif
