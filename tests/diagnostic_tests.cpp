#include "diagnostic.hpp"
#include "format_registry.hpp"
#include "thumbnail_jpeg_fixtures.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace cpv::diagnostic;
namespace fs=std::filesystem;
namespace {
void check(bool ok) {if(!ok)throw std::runtime_error("diagnostic check failed");}
std::string unpack(std::string_view b64) {
    constexpr std::string_view alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string result;
    unsigned v=0,bits=0;
    for(auto c:b64) {
        if(c=='=')break;
        auto digit=alphabet.find(c);
        check(digit!=std::string_view::npos);
        v=v*64+unsigned(digit);
        bits+=6;
        if(bits>=8) {bits-=8; result+=char(v>>bits);}
    }
    return result;
}
void put(const fs::path& p,const std::string& data) {
    std::ofstream out(p,std::ios::binary);
    out.write(data.data(),data.size());
    check(bool(out));
}
Report run(const fs::path& p) {
    Progress progress;
    auto result=scan({p},progress);
    check(progress.processed==result.files);
    check(result.text.find("PRIVATE")==std::string::npos);
    check(result.text.find("PRIVATE_DIR")==std::string::npos);
    check(result.text.find("91.82736")==std::string::npos);
    for (unsigned char c:result.text) check((c>=32&&c<=126) || c=='\r' || c=='\n');
    return result;
}
}
int main() try {
    auto root=fs::temp_directory_path()/("PRIVATE_DIR"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    check(fs::create_directory(root));
    struct Cleanup {fs::path p;~Cleanup(){std::error_code ec;fs::remove_all(p,ec);}} cleanup{root};
    auto sub=root/"PRIVATE_nested";
    check(fs::create_directory(sub));
    auto jpg=sub/"PRIVATE_one.JPG";
    auto data=unpack(thumbnail_jpeg_fixture::pairs[0].baseline);
    put(jpg,data);
    auto first=run(jpg);
    check(first.opened==1 && first.thumbnail_failures==0 && first.text.contains("BASELINE"));
    std::string note="PRIVATE_91.82736\r\nViewer: SOMETHING";
    std::string marker("\xff\xfe\0",3);
    marker+=char(note.size()+2);
    data.insert(2,marker+note);
    put(jpg,data);
    check(run(jpg).text==first.text);
    auto other=sub/"PRIVATE_two.unknown";
    put(other,data);
    check(run(other).opened==1 && run(other).text.contains("Detected: JPEG"));
    put(sub/"PRIVATE_three.jpeg",unpack(thumbnail_jpeg_fixture::pairs[0].progressive));
    put(root/"PRIVATE_bad.jpg",std::string("\xff\xd8\xff\xe1\xff\xfe",6)+note);
    put(root/"PRIVATE_zero.png","");
    auto combined=run(root);
    check(combined.files==4 && combined.opened==2 && combined.failed==2 && combined.thumbnail_failures==2);
    check(combined.text.contains("PROGRESSIVE") && combined.text.contains("BAD_SEGMENT_LENGTH"));
    put(jpg,data.substr(0,data.size()-2));
    check(run(jpg).text.contains("EOI: 0"));
    auto reg=root/"PRIVATE_registry";
    check(fs::create_directory(reg));
    for(auto f:cpv::registered_formats)
        put(reg/(std::wstring(L"PRIVATE")+std::wstring(f.extension)),data);
    auto all=run(reg);
    check(all.files==cpv::registered_formats.size() && all.opened==all.files && !all.thumbnail_failures);
    Progress cancel;
    cancel.cancel=true;
    auto aborted=scan({root},cancel);
    check(aborted.stopped && !aborted.files);
    std::cout<<"Diagnostic privacy, routing, JPEG and folder tests passed\n";
    return 0;
} catch (...) {
    std::cerr<<"Diagnostic test failure\n";
    return 1;
}
