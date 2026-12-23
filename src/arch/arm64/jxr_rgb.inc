            auto write=[&]<bool scale>(){
                auto bytes=[](int32x4_t a){
                    if constexpr(scale)a=vshrq_n_s32(vaddq_s32(a,vdupq_n_s32(3)),3);
                    return vqmovn_s32(vaddq_s32(a,vdupq_n_s32(128)));
                };
                for(unsigned j=0;j<16;++j){
                    auto dst=out.pixels.data()+4*((y+j-top)*out.width+x-left);
                    for(unsigned b=0;b<4;b+=2){
                        int16x4_t pair[2][3];
                        for(unsigned i=0;i<2;++i){
                            auto channel=[&](unsigned k){
                                return vld1q_s32(grid[k][4*(j>>2)+b+i].data()+4*(j&3));
                            };
                            auto l=channel(0),u=channel(1),v=channel(2);
                            auto g=vsubq_s32(l,vshrq_n_s32(vnegq_s32(u),1));
                            auto r=vsubq_s32(vsubq_s32(g,u),vshrq_n_s32(vaddq_s32(v,vdupq_n_s32(1)),1));
                            pair[i][0]=bytes(vaddq_s32(r,v));
                            pair[i][1]=bytes(g);
                            pair[i][2]=bytes(r);
                        }
                        uint8x8x4_t pixels;
                        for(int k=0;k<3;++k)pixels.val[k]=vqmovun_s16(vcombine_s16(pair[0][k],pair[1][k]));
                        pixels.val[3]=vdup_n_u8(255);
                        vst4_u8(dst+16*b,pixels);
                    }
                }
            };
