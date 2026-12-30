            // Accumulate sixteen positions in parallel, reducing only at
            // the end of each bounded group. Weights descend from 16 to 1.
            static constexpr std::uint8_t weights[]={16,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1};
            const auto w=vld1q_u8(weights);
#if defined(CPV_DOT_CHECKSUM) || defined(__ARM_FEATURE_DOTPROD)
            const auto one=vdupq_n_u8(1);
            // Accumulate four independent dot products per 64 bytes.
            // Each update covers <=4096 bytes. All sums fit in uint32.
            const auto w0=vaddq_u8(w,vdupq_n_u8(48));
            const auto w1=vaddq_u8(w,vdupq_n_u8(32));
            const auto w2=vaddq_u8(w,vdupq_n_u8(16));
            auto s0=vdupq_n_u32(0),s1=s0,s2=s0,s3=s0;
            auto b0=s0,b1=s0,b2=s0,b3=s0,preceding=s0;
            const unsigned whole=unsigned(chunk.size()/64)*64;
            while(chunk.size()>=64){
                const auto* p=chunk.data();
                auto x0=vld1q_u8(p),x1=vld1q_u8(p+16),x2=vld1q_u8(p+32),x3=vld1q_u8(p+48);
                preceding=vaddq_u32(preceding,vaddq_u32(vaddq_u32(s0,s1),vaddq_u32(s2,s3)));
                s0=vdotq_u32(s0,x0,one);b0=vdotq_u32(b0,x0,w0);
                s1=vdotq_u32(s1,x1,one);b1=vdotq_u32(b1,x1,w1);
                s2=vdotq_u32(s2,x2,one);b2=vdotq_u32(b2,x2,w2);
                s3=vdotq_u32(s3,x3,one);b3=vdotq_u32(b3,x3,w);
                chunk=chunk.subspan(64);
            }
            auto across=vaddq_u32(vaddq_u32(b0,b1),vaddq_u32(b2,b3));
            b+=whole*a+vaddvq_u32(vaddq_u32(across,vshlq_n_u32(preceding,6)));
            a+=vaddvq_u32(vaddq_u32(vaddq_u32(s0,s1),vaddq_u32(s2,s3)));
#endif
            auto sum=vdupq_n_u32(0),prior=sum,weighted=sum;
            const unsigned consumed=unsigned(chunk.size()/16)*16;
            while(chunk.size()>=16){
                const auto x=vld1q_u8(chunk.data());
                prior=vaddq_u32(prior,sum);
#if defined(CPV_DOT_CHECKSUM) || defined(__ARM_FEATURE_DOTPROD)
                sum=vdotq_u32(sum,x,one);
                weighted=vdotq_u32(weighted,x,w);
#else
                sum=vpadalq_u16(sum,vpaddlq_u8(x));
                auto products=vmull_u8(vget_low_u8(x),vget_low_u8(w));
                products=vmlal_u8(products,vget_high_u8(x),vget_high_u8(w));
                weighted=vpadalq_u16(weighted,products);
#endif
                chunk=chunk.subspan(16);
            }
            b+=consumed*a+vaddvq_u32(vaddq_u32(weighted,vshlq_n_u32(prior,4)));
            a+=vaddvq_u32(sum);
