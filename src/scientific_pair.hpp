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
    if (path.root_name().wstring().starts_with(L"\\") || path.filename().wstring().find(L':') != std::wstring::npos)
        return;
    if (ext==L".ics" || ext==L".ids") {
        auto header=[](const auto& bytes){
            if(bytes.empty()||bytes.size()>(1u<<20))return false;
            const auto s=std::string_view(reinterpret_cast<const char*>(bytes.data()),bytes.size());
            return (s[0]=='\t'||s[0]==' ') && (s.substr(1).starts_with("\nics_version")||
                s.substr(1).starts_with("\r\nics_version")) && s.substr(0,40).find("1.0")!=s.npos;
        };
        const bool side=ext==L".ids";
        if(!side&&!header(data))return;
        auto path2=path;
        std::error_code ec;
        for(auto suffix:{side?L".ics":L".ids",side?L".ICS":L".IDS"}){
            path2.replace_extension(suffix);
            if(!fs::is_regular_file(fs::symlink_status(path2,ec))||ec)continue;
            if(fs::file_size(path2,ec)>(side?1u<<20:256u<<20)||ec)return;
            auto other=read(path2);
            if(side&&!header(other))return;
            auto& head=side?other:data;
            auto& payload=side?data:other;
            if(payload.size()>(256u<<20)-head.size()-6)return;
            std::string_view s(reinterpret_cast<const char*>(head.data()),head.size());
            const auto last=s.find_last_not_of(" \t\r\n");
            if(last==s.npos)return;
            if(!s.substr(0,last+1).ends_with("\nend"))head.insert(head.end(),{'\n','e','n','d'});
            if(head.back()!='\n')head.push_back('\n');
            head.insert(head.end(),payload.begin(),payload.end());
            if(side)data=std::move(other);
            return;
        }
        return;
    }
    const bool hdr = ext == L".hdr";
    if (hdr ? !paired(data) : ext != L".img" || signature(data))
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
