            const auto zero=_mm_setzero_si128();
            const auto lo=_mm_setr_epi16(16,15,14,13,12,11,10,9);
            const auto hi=_mm_setr_epi16(8,7,6,5,4,3,2,1);
            auto sum=zero,weighted=zero;
            while(chunk.size()>=16){
                auto x=_mm_loadu_si128(reinterpret_cast<const __m128i*>(chunk.data()));
                weighted=_mm_add_epi32(weighted,_mm_slli_epi32(sum,4));
                weighted=_mm_add_epi32(weighted,_mm_madd_epi16(_mm_unpacklo_epi8(x,zero),lo));
                weighted=_mm_add_epi32(weighted,_mm_madd_epi16(_mm_unpackhi_epi8(x,zero),hi));
                sum=_mm_add_epi32(sum,_mm_sad_epu8(x,zero));
                b+=16*a;
                chunk=chunk.subspan(16);
            }
            auto total=[](__m128i x){
                x=_mm_add_epi32(x,_mm_srli_si128(x,8));
                return unsigned(_mm_cvtsi128_si32(_mm_add_epi32(x,_mm_srli_si128(x,4))));
            };
            b+=total(weighted);
            a+=total(sum);
