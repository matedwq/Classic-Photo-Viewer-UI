struct Four {
    int32x4_t v;
    Four()=default;
    Four(int x):v(vdupq_n_s32(x)){}
    Four(int32x4_t x):v(x){}
    Four operator+(Four b)const{return vaddq_s32(v,b.v);}
    Four operator-(Four b)const{return vsubq_s32(v,b.v);}
    Four operator-()const{return vnegq_s32(v);}
    Four operator>>(int n)const{return vshlq_s32(v,vdupq_n_s32(-n));}
    Four& operator+=(Four b){return *this=*this+b;}
    Four& operator-=(Four b){return *this=*this-b;}
};
void transformFour(Block* blocks){
    std::array<Four,16> q;
    auto transpose=[](int32x4_t a,int32x4_t b,int32x4_t c,int32x4_t d,auto store){
        auto ab=vtrn1q_s32(a,b),cd=vtrn1q_s32(c,d);
        auto ef=vtrn2q_s32(a,b),gh=vtrn2q_s32(c,d);
        store(0,vcombine_s32(vget_low_s32(ab),vget_low_s32(cd)));
        store(1,vcombine_s32(vget_low_s32(ef),vget_low_s32(gh)));
        store(2,vcombine_s32(vget_high_s32(ab),vget_high_s32(cd)));
        store(3,vcombine_s32(vget_high_s32(ef),vget_high_s32(gh)));
    };
    for(unsigned j=0;j<16;j+=4){
        auto load=[&](unsigned k){return vld1q_s32(blocks[k].data()+j);};
        transpose(load(0),load(1),load(2),load(3),[&](unsigned i,int32x4_t v){q[j+i]=v;});
    }
    core(q);
    for(unsigned j=0;j<16;j+=4){
        transpose(q[j].v,q[j+1].v,q[j+2].v,q[j+3].v,[&](unsigned k,int32x4_t v){
            vst1q_s32(blocks[k].data()+j,v);
        });
    }
}
