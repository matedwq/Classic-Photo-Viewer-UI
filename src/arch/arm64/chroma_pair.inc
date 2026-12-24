        auto vertical=[&](unsigned x){
            return vmlal_u8(vmovl_u8(vld1_u8(b+x)),vld1_u8(a+x),vdup_n_u8(3));
        };
        for(;j+16<=count&&k+8<width;k+=8,j+=16){
            const auto middle=vmulq_n_u16(vertical(k),3);
            uint8x8x2_t p;
            p.val[0]=vrshrn_n_u16(vaddq_u16(middle,vertical(k-1)),4);
            p.val[1]=vrshrn_n_u16(vaddq_u16(middle,vertical(k+1)),4);
            vst2_u8(out+j,p);
        }
