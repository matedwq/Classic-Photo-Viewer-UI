    // The high byte of every little-endian BGRA word must be FF.
    // Combine four loads before reducing, without a deinterleave.
    while(n>=64){
        auto a=vandq_u8(vld1q_u8(p),vld1q_u8(p+16));
        auto b=vandq_u8(vld1q_u8(p+32),vld1q_u8(p+48));
        if(vminvq_u32(vreinterpretq_u32_u8(vandq_u8(a,b)))<0xff000000u)return true;
        p+=64;n-=64;
    }
