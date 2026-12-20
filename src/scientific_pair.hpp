#pragma once
#include "scientific.hpp"
#include <filesystem>
namespace cpv::science {
// Pair only local, same-stem files selected by the user. No names in
// metadata and no lookup from untrusted shell thumbnail streams.
template <class Reader>
void resolve_pair(const std::filesystem::path &path, std::vector<std::uint8_t> &data, Reader read) {
    namespace fs = std::filesystem;
    auto ext = path.extension().wstring();
    for (auto &c : ext)
        if (c >= L'A' && c <= L'Z')
            c = wchar_t(c + 32);
    const bool hdr = ext == L".hdr";
    if (hdr ? !paired(data) : ext != L".img" || signature(data))
        return;
    if (path.root_name().wstring().starts_with(L"\\") || path.filename().wstring().find(L':') != std::wstring::npos)
        return;
    auto companion = path;
    companion.replace_extension(hdr ? ".img" : ".hdr");
    std::error_code ec;
    if (!fs::is_regular_file(fs::symlink_status(companion, ec)) || ec)
        return;
    auto size = fs::file_size(companion, ec);
    if (ec || size > (hdr ? 256u << 20 : 1u << 20))
        return;
    auto other = read(companion);
    if (hdr)
        data = join(std::move(data), std::move(other));
    else if (paired(other))
        data = join(std::move(other), std::move(data));
}
} // namespace cpv::science
