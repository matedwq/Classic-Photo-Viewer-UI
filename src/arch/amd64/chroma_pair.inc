        auto load=[](const std::uint8_t* p){
            return _mm_unpacklo_epi8(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(p)),_mm_setzero_si128());
        };
        auto triple=[](__m128i v){return _mm_add_epi16(v,_mm_slli_epi16(v,1));};
        auto vertical=[&](unsigned x){return _mm_add_epi16(triple(load(a+x)),load(b+x));};
        for(;j+16<=count&&k+8<width;k+=8,j+=16){
            const auto middle=_mm_add_epi16(triple(vertical(k)),_mm_set1_epi16(8));
            const auto l=_mm_srli_epi16(_mm_add_epi16(middle,vertical(k-1)),4);
            const auto r=_mm_srli_epi16(_mm_add_epi16(middle,vertical(k+1)),4);
            _mm_storeu_si128(reinterpret_cast<__m128i*>(out+j),_mm_or_si128(l,_mm_slli_epi16(r,8)));
        }
