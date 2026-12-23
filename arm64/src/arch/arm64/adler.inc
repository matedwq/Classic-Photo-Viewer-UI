            // Accumulate sixteen positions in parallel, reducing only at
            // the end of each bounded group. Weights descend from 16 to 1.
            static constexpr std::uint8_t weights[]={16,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1};
            const auto w=vld1q_u8(weights);
            auto sum=vdupq_n_u32(0),prior=sum,weighted=sum;
            const unsigned consumed=unsigned(chunk.size()/16)*16;
            while(chunk.size()>=16){
                const auto x=vld1q_u8(chunk.data());
                prior=vaddq_u32(prior,sum);
                sum=vpadalq_u16(sum,vpaddlq_u8(x));
                auto products=vmull_u8(vget_low_u8(x),vget_low_u8(w));
                products=vmlal_u8(products,vget_high_u8(x),vget_high_u8(w));
                weighted=vpadalq_u16(weighted,products);
                chunk=chunk.subspan(16);
            }
            b+=consumed*a+vaddvq_u32(vaddq_u32(weighted,vshlq_n_u32(prior,4)));
            a+=vaddvq_u32(sum);
