#include "checksums.hpp"
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>
using namespace cpv;
void verify(const FileChecksums& r,std::uint64_t n,std::string_view crc,std::string_view md5,
    std::string_view sha1,std::string_view sha256,std::string_view sha512){
    if(r.bytes!=n||r.crc32!=crc||r.md5!=md5||r.sha1!=sha1||r.sha256!=sha256||r.sha512!=sha512)
        throw std::runtime_error("checksum standard vector");
}
int main(){try{
    ChecksumStream s;
    verify(s.digest(),0,"00000000","d41d8cd98f00b204e9800998ecf8427e",
        "da39a3ee5e6b4b0d3255bfef95601890afd80709",
        "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
        "cf83e1357eefb8bdf1542850d66d8007d620e4050b5715dc83f4a921d36ce9ce47d0d13c5d85f2b0ff8318d2877eec2f63b931bd47417a81a538327af927da3e");
    const std::uint8_t a[]{'a'},bc[]{'b','c'};
    s.update(a);(void)s.digest();s.update({});s.update(bc);
    auto abc=s.digest();
    verify(abc,3,"352441c2","900150983cd24fb0d6963f7d28e17f72","a9993e364706816aba3e25717850c26c9cd0d89d",
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
        "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f");
    if(s.digest().sha512!=abc.sha512||s.size()!=3)throw std::runtime_error("digest mutation");
    ChecksumStream m;std::vector<std::uint8_t> block(1000,'a');
    for(unsigned i=0;i<1000;++i)m.update(block);
    verify(m.digest(),1000000,"dc25bfbc","7707d6ae4e027c70eea2a935c2296f21","34aa973cd4c4daa4f61eeb2bdbad27316534016f",
        "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0",
        "e718483d0ce769644e2e42c7bc15b4638e1f98b13b2044285632a803afa973ebde0ff244877ea60a4cb0432ce577c31beb009c5c2c49aa2e4eadb217ad8cc09b");
    std::cout<<"Native checksum standard vectors PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
