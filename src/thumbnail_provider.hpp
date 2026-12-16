#pragma once
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <unknwn.h>
namespace cpv {
// Project-owned identity; installer owns all registration and rollback.
inline constexpr CLSID thumbnail_clsid{0xfd222548,0x4edf,0x4680,{0x8a,0x28,0x35,0x4f,0x72,0xef,0xd8,0xad}};
inline constexpr wchar_t thumbnail_clsid_text[]=L"{FD222548-4EDF-4680-8A28-354F72EFD8AD}";
inline constexpr wchar_t thumbnail_handler_slot[]=L"{E357FCCD-A995-4576-B01F-234630154E96}";
inline constexpr wchar_t thumbnail_dll_name[]=L"ClassicPhotoThumbnail.dll";
} // namespace cpv
#endif
