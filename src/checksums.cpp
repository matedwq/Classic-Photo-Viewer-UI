#include "checksums.hpp"
#include <algorithm>
#include <bit>
#include <limits>
#include <stdexcept>
namespace cpv {
namespace {
using U32=std::uint32_t;using U64=std::uint64_t;
constexpr auto crc_table(){
    std::array<U32,256> t{};
    for(U32 i=0;i<256;++i){U32 v=i;for(unsigned j=0;j<8;++j)v=(v>>1)^((v&1)?0xedb88320u:0u);t[i]=v;}
    return t;
}
constexpr auto crc=crc_table();
// RFC 1321: floor(2^32 * abs(sin(i+1))).
constexpr U32 md5_k[64]={
    0xd76aa478u, 0xe8c7b756u, 0x242070dbu, 0xc1bdceeeu,
    0xf57c0fafu, 0x4787c62au, 0xa8304613u, 0xfd469501u,
    0x698098d8u, 0x8b44f7afu, 0xffff5bb1u, 0x895cd7beu,
    0x6b901122u, 0xfd987193u, 0xa679438eu, 0x49b40821u,
    0xf61e2562u, 0xc040b340u, 0x265e5a51u, 0xe9b6c7aau,
    0xd62f105du, 0x02441453u, 0xd8a1e681u, 0xe7d3fbc8u,
    0x21e1cde6u, 0xc33707d6u, 0xf4d50d87u, 0x455a14edu,
    0xa9e3e905u, 0xfcefa3f8u, 0x676f02d9u, 0x8d2a4c8au,
    0xfffa3942u, 0x8771f681u, 0x6d9d6122u, 0xfde5380cu,
    0xa4beea44u, 0x4bdecfa9u, 0xf6bb4b60u, 0xbebfbc70u,
    0x289b7ec6u, 0xeaa127fau, 0xd4ef3085u, 0x04881d05u,
    0xd9d4d039u, 0xe6db99e5u, 0x1fa27cf8u, 0xc4ac5665u,
    0xf4292244u, 0x432aff97u, 0xab9423a7u, 0xfc93a039u,
    0x655b59c3u, 0x8f0ccc92u, 0xffeff47du, 0x85845dd1u,
    0x6fa87e4fu, 0xfe2ce6e0u, 0xa3014314u, 0x4e0811a1u,
    0xf7537e82u, 0xbd3af235u, 0x2ad7d2bbu, 0xeb86d391u
};
constexpr int shifts[4][4]={{7,12,17,22},{5,9,14,20},{4,11,16,23},{6,10,15,21}};
// FIPS 180-4: fractional cube roots of primes; SHA-256 uses high 32 bits.
constexpr U64 sha_k[80]={
    0x428a2f98d728ae22ull, 0x7137449123ef65cdull, 0xb5c0fbcfec4d3b2full, 0xe9b5dba58189dbbcull,
    0x3956c25bf348b538ull, 0x59f111f1b605d019ull, 0x923f82a4af194f9bull, 0xab1c5ed5da6d8118ull,
    0xd807aa98a3030242ull, 0x12835b0145706fbeull, 0x243185be4ee4b28cull, 0x550c7dc3d5ffb4e2ull,
    0x72be5d74f27b896full, 0x80deb1fe3b1696b1ull, 0x9bdc06a725c71235ull, 0xc19bf174cf692694ull,
    0xe49b69c19ef14ad2ull, 0xefbe4786384f25e3ull, 0x0fc19dc68b8cd5b5ull, 0x240ca1cc77ac9c65ull,
    0x2de92c6f592b0275ull, 0x4a7484aa6ea6e483ull, 0x5cb0a9dcbd41fbd4ull, 0x76f988da831153b5ull,
    0x983e5152ee66dfabull, 0xa831c66d2db43210ull, 0xb00327c898fb213full, 0xbf597fc7beef0ee4ull,
    0xc6e00bf33da88fc2ull, 0xd5a79147930aa725ull, 0x06ca6351e003826full, 0x142929670a0e6e70ull,
    0x27b70a8546d22ffcull, 0x2e1b21385c26c926ull, 0x4d2c6dfc5ac42aedull, 0x53380d139d95b3dfull,
    0x650a73548baf63deull, 0x766a0abb3c77b2a8ull, 0x81c2c92e47edaee6ull, 0x92722c851482353bull,
    0xa2bfe8a14cf10364ull, 0xa81a664bbc423001ull, 0xc24b8b70d0f89791ull, 0xc76c51a30654be30ull,
    0xd192e819d6ef5218ull, 0xd69906245565a910ull, 0xf40e35855771202aull, 0x106aa07032bbd1b8ull,
    0x19a4c116b8d2d0c8ull, 0x1e376c085141ab53ull, 0x2748774cdf8eeb99ull, 0x34b0bcb5e19b48a8ull,
    0x391c0cb3c5c95a63ull, 0x4ed8aa4ae3418acbull, 0x5b9cca4f7763e373ull, 0x682e6ff3d6b2b8a3ull,
    0x748f82ee5defb2fcull, 0x78a5636f43172f60ull, 0x84c87814a1f0ab72ull, 0x8cc702081a6439ecull,
    0x90befffa23631e28ull, 0xa4506cebde82bde9ull, 0xbef9a3f7b2c67915ull, 0xc67178f2e372532bull,
    0xca273eceea26619cull, 0xd186b8c721c0c207ull, 0xeada7dd6cde0eb1eull, 0xf57d4f7fee6ed178ull,
    0x06f067aa72176fbaull, 0x0a637dc5a2c898a6ull, 0x113f9804bef90daeull, 0x1b710b35131c471bull,
    0x28db77f523047d84ull, 0x32caab7b40c72493ull, 0x3c9ebe0a15c9bebcull, 0x431d67c49c100d4cull,
    0x4cc5d4becb3e42b6ull, 0x597f299cfc657e2aull, 0x5fcb6fab3ad6faecull, 0x6c44198c4a475817ull
};
template<class T> T load(const std::uint8_t* p,bool little=false){
    T v=0;for(unsigned i=0;i<sizeof(T);++i)v=T((v<<8)|p[little?sizeof(T)-1-i:i]);return v;
}
template<class T> void store(std::uint8_t* p,T v,bool little=false){
    for(unsigned i=0;i<sizeof(T);++i)p[little?i:sizeof(T)-1-i]=static_cast<std::uint8_t>(v>>(i*8));
}
template<class T,std::size_t N> std::string hex(const std::array<T,N>& v,bool little=false){
    constexpr char digits[]="0123456789abcdef";std::string out;out.reserve(N*sizeof(T)*2);
    for(T x:v){std::array<std::uint8_t,sizeof(T)> b{};store(b.data(),x,little);for(auto c:b){out.push_back(digits[c>>4]);out.push_back(digits[c&15]);}}
    return out;
}
void md5_block(std::array<U32,4>& h,const std::uint8_t* p){
    U32 w[16];for(unsigned i=0;i<16;++i)w[i]=load<U32>(p+4*i,true);
    U32 a=h[0],b=h[1],c=h[2],d=h[3];
    for(unsigned i=0;i<64;++i){
        unsigned r=i/16,g;U32 f;
        switch(r){
        case 0:f=(b&c)|(~b&d);g=i;break;
        case 1:f=(d&b)|(~d&c);g=(5*i+1)%16;break;
        case 2:f=b^c^d;g=(3*i+5)%16;break;
        default:f=c^(b|~d);g=(7*i)%16;break;
        }
        U32 t=d;d=c;c=b;b+=std::rotl(a+f+md5_k[i]+w[g],shifts[r][i%4]);a=t;
    }
    h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;
}
void sha1_block(std::array<U32,5>& h,const std::uint8_t* p){
    U32 w[80];for(unsigned i=0;i<16;++i)w[i]=load<U32>(p+4*i);
    for(unsigned i=16;i<80;++i)w[i]=std::rotl(w[i-3]^w[i-8]^w[i-14]^w[i-16],1);
    U32 a=h[0],b=h[1],c=h[2],d=h[3],e=h[4];
    for(unsigned i=0;i<80;++i){
        U32 f,k;
        if(i<20){f=(b&c)|(~b&d);k=0x5a827999u;}
        else if(i<40){f=b^c^d;k=0x6ed9eba1u;}
        else if(i<60){f=(b&c)|(b&d)|(c&d);k=0x8f1bbcdcu;}
        else{f=b^c^d;k=0xca62c1d6u;}
        U32 t=std::rotl(a,5)+f+e+k+w[i];e=d;d=c;c=std::rotl(b,30);b=a;a=t;
    }
    h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;h[4]+=e;
}
template<class T> void sha2_block(std::array<T,8>& h,const std::uint8_t* p){
    constexpr bool wide=sizeof(T)==8;constexpr unsigned rounds=wide?80:64;
    T w[rounds];for(unsigned i=0;i<16;++i)w[i]=load<T>(p+sizeof(T)*i);
    for(unsigned i=16;i<rounds;++i){
        T x=w[i-15],y=w[i-2];
        T s0=wide?(std::rotr(x,1)^std::rotr(x,8)^(x>>7)):(std::rotr(x,7)^std::rotr(x,18)^(x>>3));
        T s1=wide?(std::rotr(y,19)^std::rotr(y,61)^(y>>6)):(std::rotr(y,17)^std::rotr(y,19)^(y>>10));
        w[i]=w[i-16]+s0+w[i-7]+s1;
    }
    T a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],v=h[7];
    for(unsigned i=0;i<rounds;++i){
        T s1=wide?(std::rotr(e,14)^std::rotr(e,18)^std::rotr(e,41)):(std::rotr(e,6)^std::rotr(e,11)^std::rotr(e,25));
        T s0=wide?(std::rotr(a,28)^std::rotr(a,34)^std::rotr(a,39)):(std::rotr(a,2)^std::rotr(a,13)^std::rotr(a,22));
        T k=static_cast<T>(wide?sha_k[i]:sha_k[i]>>32);
        T t1=v+s1+((e&f)^(~e&g))+k+w[i],t2=s0+((a&b)^(a&c)^(b&c));
        v=g;g=f;f=e;e=d+t1;d=c;c=b;b=a;a=t1+t2;
    }
    h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;h[4]+=e;h[5]+=f;h[6]+=g;h[7]+=v;
}
}
std::size_t sha2_bytes(std::span<const std::uint8_t> input,unsigned bits,
                       std::span<std::uint8_t,64> output) {
    if (input.size()>std::numeric_limits<U64>::max()/8)
        throw std::length_error("SHA-2 input");
    auto finish = [&]<class Word>(std::array<Word,8> state) {
        constexpr size_t block=sizeof(Word)*16;
        auto remaining=input;
        while(remaining.size()>=block){
            sha2_block(state,remaining.data());
            remaining=remaining.subspan(block);
        }
        std::array<std::uint8_t,block*2> tail{};
        std::copy(remaining.begin(),remaining.end(),tail.begin());
        tail[remaining.size()]=0x80;
        const auto end=remaining.size()<block-2*sizeof(Word)?block:2*block;
        store(tail.data()+end-8,U64(input.size())*8);
        for(size_t i=0;i<end;i+=block)sha2_block(state,tail.data()+i);
        for(size_t i=0;i<bits/8/sizeof(Word);++i)store(output.data()+sizeof(Word)*i,state[i]);
    };
    if(bits==256)finish(std::array<U32,8>{0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
        0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19});
    else if(bits==384)finish(std::array<U64,8>{0xcbbb9d5dc1059ed8ULL,0x629a292a367cd507ULL,
        0x9159015a3070dd17ULL,0x152fecd8f70e5939ULL,0x67332667ffc00b31ULL,
        0x8eb44a8768581511ULL,0xdb0c2e0d64f98fa7ULL,0x47b5481dbefa4fa4ULL});
    else if(bits==512)finish(std::array<U64,8>{0x6a09e667f3bcc908ULL,0xbb67ae8584caa73bULL,
        0x3c6ef372fe94f82bULL,0xa54ff53a5f1d36f1ULL,0x510e527fade682d1ULL,
        0x9b05688c2b3e6c1fULL,0x1f83d9abfb41bd6bULL,0x5be0cd19137e2179ULL});
    else throw std::invalid_argument("SHA-2 digest size");
    return bits/8;
}
void ChecksumStream::block64(const std::uint8_t* p){md5_block(md5_,p);sha1_block(sha1_,p);sha2_block(sha256_,p);}
void ChecksumStream::block128(const std::uint8_t* p){block64(p);block64(p+64);sha2_block(sha512_,p);}
void ChecksumStream::update(std::span<const std::uint8_t> b){
    // Common bound for SHA-1/256's 64-bit bit-length field.
    if(b.size()>std::numeric_limits<U64>::max()/8-bytes_)throw std::length_error("checksum length");
    if(b.empty())return;
    bytes_+=b.size();
    for(auto c:b)crc_=(crc_>>8)^crc[(crc_^c)&255];
    if(used_){
        auto n=std::min(b.size(),tail_.size()-used_);
        std::copy_n(b.data(),n,tail_.data()+used_);used_+=n;b=b.subspan(n);
        if(used_==128){block128(tail_.data());used_=0;}
    }
    while(b.size()>=128){block128(b.data());b=b.subspan(128);}
    if(!b.empty()){std::copy(b.begin(),b.end(),tail_.begin());used_=b.size();}
}
FileChecksums ChecksumStream::digest() const{
    auto q=*this;const U64 bits=bytes_*8;
    // Upper SHA-512 length word is zero under common length bound.
    std::array<std::uint8_t,256> big{};
    std::copy_n(tail_.data(),used_,big.data());big[used_]=0x80;
    auto end=used_<112?128u:256u;store(big.data()+end-8,bits);
    for(unsigned i=0;i<end;i+=128)sha2_block(q.sha512_,big.data()+i);
    auto offset=used_>=64?64u:0u;if(offset)q.block64(tail_.data());
    auto rem=used_-offset;std::array<std::uint8_t,128> small{};
    std::copy_n(tail_.data()+offset,rem,small.data());small[rem]=0x80;
    end=rem<56?64u:128u;store(small.data()+end-8,bits);
    for(unsigned i=0;i<end;i+=64){sha1_block(q.sha1_,small.data()+i);sha2_block(q.sha256_,small.data()+i);}
    store(small.data()+end-8,bits,true);
    for(unsigned i=0;i<end;i+=64)md5_block(q.md5_,small.data()+i);
    return {bytes_,hex(std::array<U32,1>{crc_^0xffffffffu}),hex(q.md5_,true),hex(q.sha1_),hex(q.sha256_),hex(q.sha512_)};
}
}
