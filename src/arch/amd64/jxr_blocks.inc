struct Four {
    __m128i v;
    Four()=default;
    Four(int x):v(_mm_set1_epi32(x)){}
    Four(__m128i x):v(x){}
    Four operator+(Four b) const {return _mm_add_epi32(v,b.v);}
    Four operator-(Four b) const {return _mm_sub_epi32(v,b.v);}
    Four operator-() const {return _mm_sub_epi32(_mm_setzero_si128(),v);}
    Four operator>>(int n)const{return _mm_sra_epi32(v,_mm_cvtsi32_si128(n));}
    Four& operator+=(Four b){return *this=*this+b;}
    Four& operator-=(Four b){return *this=*this-b;}
};
void transformFour(Block* blocks){
    std::array<Four,16> q;
    auto transpose=[](__m128i a,__m128i b,__m128i c,__m128i d,auto store){
        auto ab=_mm_unpacklo_epi32(a,b),cd=_mm_unpacklo_epi32(c,d);
        auto ef=_mm_unpackhi_epi32(a,b),gh=_mm_unpackhi_epi32(c,d);
        store(0,_mm_unpacklo_epi64(ab,cd));store(1,_mm_unpackhi_epi64(ab,cd));
        store(2,_mm_unpacklo_epi64(ef,gh));store(3,_mm_unpackhi_epi64(ef,gh));
    };
    for(unsigned j=0;j<16;j+=4){
        auto load=[&](unsigned k){return _mm_loadu_si128(reinterpret_cast<const __m128i*>(blocks[k].data()+j));};
        transpose(load(0),load(1),load(2),load(3),[&](unsigned i,__m128i v){q[j+i]=v;});
    }
    core(q);
    for(unsigned j=0;j<16;j+=4){
        transpose(q[j].v,q[j+1].v,q[j+2].v,q[j+3].v,[&](unsigned k,__m128i v){
            _mm_storeu_si128(reinterpret_cast<__m128i*>(blocks[k].data()+j),v);
        });
    }
}
