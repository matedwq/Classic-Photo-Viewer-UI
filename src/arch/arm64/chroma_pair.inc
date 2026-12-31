        auto vertical=[&](unsigned x){
            return vmlal_u8(vmovl_u8(vld1_u8(b+x)),vld1_u8(a+x),vdup_n_u8(3));
        };
#if defined(__APPLE__)
        // Three overlapping horizontal windows share the same vertical
        // taps. Reuse the next vector, reading only complete source rows.
        if(j+16<=count&&k+15<=width){
            auto lo=vertical(k-1);
            do{
                const auto hi=vertical(k+7);
                const auto middle=vmulq_n_u16(vextq_u16(lo,hi,1),3);
                uint8x8x2_t p;
                p.val[0]=vrshrn_n_u16(vaddq_u16(middle,lo),4);
                p.val[1]=vrshrn_n_u16(vaddq_u16(middle,vextq_u16(lo,hi,2)),4);
                vst2_u8(out+j,p);
                lo=hi;
                k+=8;j+=16;
            }while(j+16<=count&&k+15<=width);
        }
#endif
        for(;j+16<=count&&k+8<width;k+=8,j+=16){
            const auto middle=vmulq_n_u16(vertical(k),3);
            uint8x8x2_t p;
            p.val[0]=vrshrn_n_u16(vaddq_u16(middle,vertical(k-1)),4);
            p.val[1]=vrshrn_n_u16(vaddq_u16(middle,vertical(k+1)),4);
            vst2_u8(out+j,p);
        }
