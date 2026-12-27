#pragma once
#include "thumbnail_test_fixtures.hpp"
#include "deflate.hpp"
#include <string>
#include <utility>
namespace {
using namespace thumbnail_fixture;
Bytes bytes(std::string_view s) {
    return {s.begin(), s.end()};
}
void add(Bytes &dest, const Bytes &src) {
    dest.insert(dest.end(), src.begin(), src.end());
}
void word(Bytes &dest, unsigned x, unsigned n = 4) {
    auto i = dest.size();
    dest.resize(i + n);
    le(dest, i, x, n);
}
Bytes zip(const std::vector<std::pair<std::string,Bytes>>& items,bool compress=false) {
    unsigned count = 0;
    Bytes b, central;
    auto file = [&](std::string path, const Bytes &payload) {
        ++count;
        auto offset = b.size();
        Bytes h(26);
        le(h, 0, 20, 2);
        Bytes packed;
        if(compress){
            auto z=cpv::deflate::encode_zlib(payload);
            packed.assign(z.begin()+2,z.end()-4);
            le(h,4,8,2);
        }
        const auto& content=compress?packed:payload;
        le(h, 10, crc(payload));
        le(h, 14, unsigned(content.size()));
        le(h, 18, unsigned(payload.size()));
        le(h, 22, unsigned(path.size()), 2);
        word(b, 0x04034b50);
        add(b, h);
        add(b, bytes(path));
        add(b, content);
        word(central, 0x02014b50);
        word(central, 20, 2);
        add(central, h);
        central.resize(central.size() + 10);
        word(central, unsigned(offset));
        add(central, bytes(path));
    };
    for(const auto& item:items)file(item.first,item.second);
    unsigned pos = unsigned(b.size());
    add(b, central);
    word(b, 0x06054b50);
    word(b, 0);
    word(b, count * 65537);
    word(b, unsigned(central.size()));
    word(b, pos);
    word(b, 0, 2);
    return b;
}
}
