#pragma once
#include <cstdint>
#include <cstring>
#include <span>
#include <stdexcept>
namespace cpv {
inline std::span<const std::uint8_t> lz4_block(std::span<const std::uint8_t> src, std::span<std::uint8_t> out) {
    auto check=[](bool ok){if(!ok)throw std::runtime_error("Invalid LZ4 block");};
    size_t p=0, n=0;
    auto length=[&](unsigned nibble) {
        size_t k=nibble;
        if (k==15) {
            unsigned more;
            do {
                check(p<src.size());
                more=src[p++];
                k+=more;
            } while (more==255);
        }
        return k;
    };
    while (p<src.size()) {
        auto token=src[p++];
        size_t count=length(token>>4);
        check(count<=out.size()-n && count<=src.size()-p);
        std::memcpy(out.data()+n,src.data()+p,count);
        p+=count;
        n+=count;
        if (p==src.size()) break;
        check(src.size()-p>=2);
        auto distance=unsigned(src[p])+256u*src[p+1];
        p+=2;
        count=length(token&15)+4;
        check(distance && distance<=n && count<=out.size()-n);
        for (size_t i=0;i<count;++i,++n) out[n]=out[n-distance];
    }
    return out.first(n);
}
}
