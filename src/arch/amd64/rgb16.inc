    auto pair=[](const std::uint8_t* p){
        auto a=_mm_loadl_epi64(reinterpret_cast<const __m128i*>(p));
        auto b=_mm_loadl_epi64(reinterpret_cast<const __m128i*>(p+6));
        auto words=_mm_unpacklo_epi64(a,b);
        auto lo=_mm_and_si128(words,_mm_set1_epi16(255));
        auto hi=_mm_srli_epi16(words,8);
        if constexpr(!little)std::swap(lo,hi);
        auto delta=_mm_sub_epi16(lo,hi);
        auto corrected=_mm_add_epi16(hi,_mm_cmpgt_epi16(_mm_set1_epi16(-128),delta));
        corrected=_mm_sub_epi16(corrected,_mm_cmpgt_epi16(delta,_mm_set1_epi16(128)));
        constexpr int order=_MM_SHUFFLE(3,0,1,2);
        return _mm_shufflehi_epi16(_mm_shufflelo_epi16(corrected,order),order);
    };
    while(count>4){
        auto values=_mm_packus_epi16(pair(src),pair(src+12));
        _mm_storeu_si128(reinterpret_cast<__m128i*>(dst),_mm_or_si128(values,_mm_set1_epi32(-16777216)));
        src+=24;dst+=16;count-=4;
    }
