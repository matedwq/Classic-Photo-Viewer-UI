#pragma once
#include "update_transfer.hpp"

namespace cpv::update {
// Construction performs no network operations. The dialog creates requests
// only in response to Check for updates or Download & Install.
std::shared_ptr<Transport> native_transport();
}
