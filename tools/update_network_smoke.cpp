#include "update_network.hpp"
#include "version.hpp"
#include <iostream>
#include <string>
int main(){try{
    const std::wstring_view wide(cpv::version_text);const std::string current(wide.begin(),wide.end());
    auto transport=cpv::update::native_transport();
    const auto json=cpv::update::fetch_metadata(*transport);
    const auto release=cpv::update::parse_latest_release(json,cpv::update::parse_version(current));
    std::cout<<"{\"status\":\"PASS\",\"endpoint\":\""<<cpv::update::latest_url<<"\",\"metadata_bytes\":"<<json.size()
        <<",\"current_version\":\""<<current<<"\",\"newer_stable_available\":"<<(release?"true":"false")
        <<",\"downloaded_assets\":0,\"executed_installers\":0}\n";return 0;
}catch(const std::exception& error){std::cerr<<"Native HTTPS update check failed: "<<error.what()<<'\n';return 1;}}
