#pragma once
#include <windows.h>
#include <string>

namespace cpv {
// Native modal Update dialog. Opening it performs no network request.
// After explicit Reload and the installer's ready/proceed handshake, it posts
// WM_CLOSE to owner; it never replaces the running executable itself.
bool show_update(HWND owner,const std::wstring& current_image);
}
