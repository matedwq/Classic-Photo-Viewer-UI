#include "update_network.hpp"
#include "install_payload.hpp"
#include "version.hpp"
#include <iostream>
#include <string>
#include <vector>
int main(){try{
    const std::wstring_view wide(cpv::version_text);const std::string current(wide.begin(),wide.end());
    auto transport=cpv::update::native_transport();
    const auto json=cpv::update::fetch_metadata(*transport);
    const auto release=cpv::update::parse_latest_release(json,cpv::update::parse_version(current));
    // A fixed already-published control exercises the real release CDN before
    // the first native Setup is published. Bytes stay in memory and are never
    // executed or installed. The production transport/redirect policy is used.
    constexpr std::uint64_t expected_bytes=1892864;
    constexpr std::string_view expected_hash="d28a61d24a8f77394aab5941b76f0b205e24a72ea84e4cd11f196764c66caa87";
    const auto url=std::string(cpv::update::repository_url)+"/releases/download/0.0.5/ClassicPhotoViewer-0.0.5-windows-x64.exe";
    std::vector<std::uint8_t> control;control.reserve(expected_bytes);
    const auto received=cpv::update::transfer(*transport,url,cpv::update::RequestKind::asset,expected_bytes,expected_bytes,{},
        [&](std::span<const std::uint8_t> bytes){control.insert(control.end(),bytes.begin(),bytes.end());});
    if(received!=expected_bytes||cpv::install::sha256(control)!=expected_hash)throw std::runtime_error("Published CDN control identity mismatch.");
    const auto identity=cpv::install::inspect_pe(control);
    if(identity.machine!=0x8664||identity.is_dll||identity.subsystem!=2||identity.file_version!=cpv::install::Version{0,0,5,0}||
        identity.original_filename!=cpv::install::viewer_filename||identity.product_name!=L"Classic Photo Viewer UI")throw std::runtime_error("Published CDN control PE mismatch.");
    std::cout<<"{\"status\":\"PASS\",\"endpoint\":\""<<cpv::update::latest_url<<"\",\"metadata_bytes\":"<<json.size()
        <<",\"current_version\":\""<<current<<"\",\"newer_stable_available\":"<<(release?"true":"false")
        <<",\"downloaded_control_bytes\":"<<received<<",\"control_sha256\":\""<<expected_hash
        <<"\",\"downloaded_assets\":1,\"executed_installers\":0}\n";return 0;
}catch(const std::exception& error){std::cerr<<"Native HTTPS update check failed: "<<error.what()<<'\n';return 1;}}
