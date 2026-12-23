    while(count>=8){
        // Byte-addressable TIFF rows may start at odd offsets.
        std::uint16_t rgb[24];
        std::memcpy(rgb,src,sizeof(rgb));
        auto channels=vld3q_u16(rgb);
        uint8x8x4_t out;
        for(int c=0;c<3;++c){
            auto word=vreinterpretq_u8_u16(channels.val[c]);
            if constexpr(!little)word=vrev16q_u8(word);
            auto v=vreinterpretq_u16_u8(word);
            auto hi=vshrq_n_u16(v,8);
            auto delta=vreinterpretq_s16_u16(vsubq_u16(vandq_u16(v,vdupq_n_u16(255)),hi));
            hi=vsubq_u16(hi,vcgtq_s16(delta,vdupq_n_s16(128)));
            hi=vaddq_u16(hi,vcltq_s16(delta,vdupq_n_s16(-128)));
            out.val[2-c]=vmovn_u16(hi);
        }
        out.val[3]=vdup_n_u8(255);
        vst4_u8(dst,out);
        src+=48;dst+=32;count-=8;
    }
