            auto zero=_mm_setzero_si128();
            auto bias=_mm_set1_epi32(128);
            auto one=_mm_set1_epi32(1);
            auto round=_mm_set1_epi32(3);
            auto write=[&]<bool scale>(){
                auto bytes=[&](__m128i a){
                    if constexpr(scale)a=_mm_srai_epi32(_mm_add_epi32(a,round),3);
                    auto v=_mm_packs_epi32(_mm_add_epi32(a,bias),zero);
                    return _mm_packus_epi16(v,zero);
                };
                for(unsigned j=0;j<16;j++){
                    auto dst=out.pixels.data()+4*((y+j-top)*out.width+x-left);
                    for(unsigned b=0;b<4;b++){
                        auto channel=[&](unsigned k){
                            auto src=grid[k][4*(j>>2)+b].data()+4*(j&3);
                            return _mm_loadu_si128(reinterpret_cast<const __m128i*>(src));
                        };
                        auto l=channel(0),u=channel(1),v=channel(2);
                        auto g=_mm_sub_epi32(l,_mm_srai_epi32(_mm_sub_epi32(zero,u),1));
                        auto r=_mm_sub_epi32(_mm_sub_epi32(g,u),_mm_srai_epi32(_mm_add_epi32(v,one),1));
                        auto bg=_mm_unpacklo_epi8(bytes(_mm_add_epi32(r,v)),bytes(g));
                        auto ra=_mm_unpacklo_epi8(bytes(r),_mm_set1_epi8(-1));
                        _mm_storeu_si128(reinterpret_cast<__m128i*>(dst+16*b),_mm_unpacklo_epi16(bg,ra));
                    }
                }
            };
