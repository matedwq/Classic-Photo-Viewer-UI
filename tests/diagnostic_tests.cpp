#include "diagnostic.hpp"
#include "jpeg.hpp"
#include "thumbnail_decode.hpp"
#include <iterator>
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
void header_compatibility(const fs::path& path) {
    auto bytes=[](const std::string& s) {
        return std::span(reinterpret_cast<const std::uint8_t*>(s.data()),s.size());
    };
    for (const auto& pair:thumbnail_jpeg_fixture::pairs) {
        for (auto encoded:{pair.baseline,pair.progressive}) {
            const auto original=unpack(encoded);
            const auto pos=original.find("\xff\xdb");
            check(pos!=std::string::npos);
            const auto pixels=cpv::decode_jpeg(bytes(original)).pixels;
            const auto thumb=cpv::decode_thumbnail(bytes(original),5).bitmap.pixels;
            for (const std::string& gap:{std::string(3,'\0'),std::string("\xff\x00",2),
                                         std::string("\xff\xd0",2),std::string("PRIVATE_91.82736")}) {
                auto sample=original;
                sample.insert(pos,gap);
                auto d=cpv::decode_jpeg_for_display(bytes(sample));
                check(!d.partial && d.image.pixels==pixels);
                check(cpv::decode_thumbnail(bytes(sample),5).bitmap.pixels==thumb);
                bool rejected=false;
                try {(void)cpv::decode_jpeg(bytes(sample));}
                catch(const std::runtime_error&) {rejected=true;}
                check(rejected);
                put(path,sample);
                const auto r=run(path);
                check(r.opened==1 && !r.thumbnail_failures && r.text.contains("Header gaps: 1"));
                check(r.text.contains("Resumed at: DQT") && r.text.contains("After: APP"));
                check(r.text.contains("EOI: 1") && r.text.contains("Structure: EOI_FOUND"));
                std::ifstream unchanged(path,std::ios::binary);
                check(std::string(std::istreambuf_iterator<char>(unchanged),std::istreambuf_iterator<char>{})==sample);
            }
        }
    }
    auto original=unpack(thumbnail_jpeg_fixture::pairs[0].baseline);
    auto disguised=path.parent_path()/"PRIVATE_copy.bmp";
    put(disguised,original);
    auto mismatch=run(disguised);
    check(mismatch.opened==1&&mismatch.text.contains("Extension matches signature: NO")&&
          !mismatch.text.contains("PRIVATE"));
    fs::remove(disguised);
    const auto dqt=original.find("\xff\xdb");
    // Report 2 from the field: COM ends at offset 91, then two
    // non-marker bytes precede DQT. No customer bytes are used.
    check(dqt<87);
    auto comment=original;
    comment.insert(dqt,std::string("\xff\xfe\x00",3)+char(89-dqt)+std::string(87-dqt,'x')+"ab");
    put(path,comment);
    auto item=run(path);
    check(item.opened==1 && !item.thumbnail_failures && !item.recovered);
    check(item.text.contains("Offset: 91\r\nAfter: COM\r\nResumed at: DQT") &&
          item.text.contains("Bytes skipped: 2") && item.text.contains("EOI: 1"));
    check(cpv::decode_jpeg_for_display(bytes(comment)).image.pixels==cpv::decode_jpeg(bytes(original)).pixels);
    check(cpv::decode_thumbnail(bytes(comment),5).bitmap.pixels==cpv::decode_thumbnail(bytes(original),5).bitmap.pixels);
    auto shorter=original;
    --shorter.at(5);
    put(path,shorter);
    check(run(path).text.contains("Bytes skipped: 1"));
    auto two=original;
    two.insert(dqt,std::string(32768,'\0'));
    two.insert(2,std::string(32768,'\0'));
    put(path,two);
    auto r=run(path);
    check(r.opened==1 && r.text.contains("Header gaps: 2") && r.text.contains("Bytes skipped: 65536"));
    two.insert(2,1,'\0');
    for (const auto& bad:{two,original.substr(0,2)+original,
                          original.substr(0,dqt)+"PRIVATE\xff\xd8"+original.substr(dqt),
                          original.substr(0,dqt)+"PRIVATE\xff\xd9"+original.substr(dqt)}) {
        put(path,bad);
        auto rejected=run(path);
        check(rejected.failed==1 && rejected.thumbnail_failures==1);
        check(rejected.text.contains("EOI: NOT_REACHED") && rejected.text.contains("Ends with EOI: YES"));
    }
    put(path,original.substr(0,2)+"PRIVATE");
    check(run(path).text.contains("Ends with EOI: NO"));
}
}
int main() try {
    auto root=fs::temp_directory_path()/("PRIVATE_DIR"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    check(fs::create_directory(root));
    struct Cleanup {fs::path p;~Cleanup(){std::error_code ec;fs::remove_all(p,ec);}} cleanup{root};
    auto sub=root/"PRIVATE_nested";
    check(fs::create_directory(sub));
    auto jpg=sub/"PRIVATE_one.JPG";
    header_compatibility(jpg);
    auto book = sub/"PRIVATE.pdf";
    put(book,"%PDF-1.4\n1 0 obj <</Type/Catalog/Pages 2 0 R/Author(PRIVATE)>>endobj\n"
             "2 0 obj <</Type/Pages/Kids[3 0 R]/MediaBox[0 0 8 8]>>endobj\n"
             "3 0 obj <</Type/Page/Contents 4 0 R>>endobj\n"
             "4 0 obj <</Filter/FlateDecode>>stream\nPRIVATE\nendstream\nendobj\n%%EOF");
    auto pdf = run(book);
    check(pdf.failed==1 && pdf.text.contains("Detected: PDF") && pdf.text.contains("Scene stage: FIRST_PAGE")
          && pdf.text.contains("Indexed pages: 1") && pdf.text.contains("Viewer code: DEFLATE"));
    fs::remove(book);
    auto data=unpack(thumbnail_jpeg_fixture::pairs[0].baseline);
    put(jpg,data);
    auto first=run(jpg);
    check(first.opened==1 && first.thumbnail_failures==0 && first.text.contains("BASELINE"));
    check(first.text.contains("Thumbnail output: ")&&first.text.contains("Thumbnail source: "));
    std::string note="PRIVATE_91.82736\r\nViewer: SOMETHING";
    std::string marker("\xff\xfe\0",3);
    marker+=char(note.size()+2);
    data.insert(2,marker+note);
    put(jpg,data);
    auto stable=[](const std::string& text){return text.substr(0,text.find("Viewer decode us:"));};
    auto withNote=run(jpg);
    check(stable(withNote.text)==stable(first.text));
    check(withNote.text.contains("Profile: BASELINE")&&withNote.text.contains("Compression: HUFFMAN"));
    check(withNote.text.contains("Thumbnail us:")&&withNote.text.contains("Process peak KiB:"));
    check(!withNote.text.contains("Full check:"));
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
