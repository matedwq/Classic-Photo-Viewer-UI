// The checksum's B sum includes A from every preceding block. Accumulate
// the block prefixes independently to keep that dependency off the hot path.
// Each pair of bytes contributes at most 255*(64+63) to maddubs, so the
// signed saturating intermediate is exact even for an all-white scan.
namespace {
alignas(64) constexpr std::uint8_t factors[]{
    64,63,62,61,60,59,58,57,56,55,54,53,52,51,50,49,
    48,47,46,45,44,43,42,41,40,39,38,37,36,35,34,33,
    32,31,30,29,28,27,26,25,24,23,22,21,20,19,18,17,
    16,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1
};
#if defined(_MSC_VER)
#define CPV_CHECKSUM_TARGET(isa) __declspec(noinline)
#else
#define CPV_CHECKSUM_TARGET(isa) __attribute__((target(isa),noinline))
#endif
CPV_CHECKSUM_TARGET("avx512f,avx512bw,avx512vnni")
void checksum512(const std::uint8_t* src,unsigned n,unsigned& a,unsigned& b) noexcept {
    const auto weights=_mm512_load_si512(factors);
    const auto one=_mm512_set1_epi8(1);
    auto sum=_mm512_setzero_si512(),weight=sum,previous=sum;
    for(unsigned k=0;k<n;k+=64){
        auto x=_mm512_loadu_si512(src+k);
        previous=_mm512_add_epi32(previous,sum);
        sum=_mm512_dpbusd_epi32(sum,x,one);
        weight=_mm512_dpbusd_epi32(weight,x,weights);
    }
    // Reduce unsigned lanes without signed overflow in a compiler intrinsic.
    alignas(64) unsigned lanes[16];
    _mm512_store_si512(lanes,_mm512_add_epi32(weight,_mm512_slli_epi32(previous,6)));
    b+=n*a;
    for(auto v:lanes)b+=v;
    _mm512_store_si512(lanes,sum);
    for(auto v:lanes)a+=v;
}
CPV_CHECKSUM_TARGET("avx2")
void checksum256(const std::uint8_t* src,unsigned n,unsigned& a,unsigned& b) noexcept {
    auto f=_mm256_load_si256(reinterpret_cast<const __m256i*>(factors+32));
    const auto ones=_mm256_set1_epi16(1),zero=_mm256_setzero_si256();
    auto sum=zero,weight=zero,previous=zero;
    for(unsigned k=0;k<n;k+=32){
        const auto x=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(src+k));
        previous=_mm256_add_epi32(previous,sum);
        sum=_mm256_add_epi32(sum,_mm256_sad_epu8(x,zero));
        weight=_mm256_add_epi32(weight,_mm256_madd_epi16(_mm256_maddubs_epi16(x,f),ones));
    }
    alignas(32) unsigned lanes[8];
    _mm256_store_si256(reinterpret_cast<__m256i*>(lanes),_mm256_add_epi32(weight,_mm256_slli_epi32(previous,5)));
    b+=n*a;
    for(auto v:lanes)b+=v;
    _mm256_store_si256(reinterpret_cast<__m256i*>(lanes),sum);
    for(auto v:lanes)a+=v;
}
CPV_CHECKSUM_TARGET("ssse3,sse4.1")
void checksum128(const std::uint8_t* src,unsigned n,unsigned& a,unsigned& b) noexcept {
    auto f=_mm_load_si128(reinterpret_cast<const __m128i*>(factors+48));
    const auto ones=_mm_set1_epi16(1),zero=_mm_setzero_si128();
    auto sum=zero,weight=zero,previous=zero;
    for(unsigned k=0;k<n;k+=16){
        const auto x=_mm_loadu_si128(reinterpret_cast<const __m128i*>(src+k));
        previous=_mm_add_epi32(previous,sum);
        sum=_mm_add_epi32(sum,_mm_sad_epu8(x,zero));
        weight=_mm_add_epi32(weight,_mm_madd_epi16(_mm_maddubs_epi16(x,f),ones));
    }
    weight=_mm_add_epi32(weight,_mm_slli_epi32(previous,4));
    weight=_mm_add_epi32(weight,_mm_srli_si128(weight,8));
    b+=n*a+unsigned(_mm_cvtsi128_si32(weight))+unsigned(_mm_extract_epi32(weight,1));
    a+=unsigned(_mm_cvtsi128_si32(sum))+unsigned(_mm_extract_epi32(sum,2));
}
#undef CPV_CHECKSUM_TARGET
}
void adler_blocks(const std::uint8_t* src,unsigned n,unsigned& a,unsigned& b) noexcept {
    const auto& f=features();
    if(f.vnni&&n>=512)return checksum512(src,n,a,b);
    if(f.avx2)return checksum256(src,n,a,b);
    if(f.sse41)return checksum128(src,n,a,b);
    for(unsigned i=0;i<n;++i){a+=src[i];b+=a;}
}
