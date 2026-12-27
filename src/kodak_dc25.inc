// DC25. IFD0 is an 80 x 60 RGB thumbnail. The SubIFD records the
// intended display geometry, not the stride or height of the CCD strip.
struct DC25 {
    CameraInfo info;
    Bytes strip;
    bool high;
    explicit DC25(Bytes bytes) {
        auto file=tiff(bytes);
        unsigned budget=0;
        Ifd root(file,file.get(4),budget);
        Ifd frame(file,root.num(330),budget);
        high=frame.num(256)==493;
        auto w=high?493u:320u,h=high?373u:240u;
        require(root.str(272)=="KODAK DC25 DIGITAL CAMERA" && frame.num(256)==w &&
                frame.num(257)==h && frame.num(258)==8 && frame.num(259)==1 &&
                frame.num(262)==32803 && frame.num(277)==1 && frame.num(278)==h &&
                frame.num(279)==244*(high?512u:256u));
        strip=part(bytes,frame.num(273),frame.num(279));
        require(strip[0]==1 && strip[1]==37 && strip[4]==unsigned(!high));
        info.model=root.str(272);
        info.format="K25";
        info.width=info.crop_width=w;
        info.height=info.crop_height=h;
        info.depth=8;
        info.channels=info.compression=info.orientation=1;
        info.work_pixels=std::uint64_t(w)*h;
        if (root.num(256)==80 && root.num(257)==60 && root.num(259)==1 &&
            root.num(262)==2 && root.num(277)==3 && root.num(279)==14400) {
            info.rgb_preview=part(bytes,root.num(273),14400);
            info.rgb_width=80;info.rgb_height=60;info.rgb_stride=240;info.rgb_orientation=1;
        }
    }
    Image render() const {
        const unsigned w=info.width,h=info.height,stride=high?512:256;
        Image out{w,h,std::vector<std::uint8_t>(4*w*h,255)};
        // The four complementary filter responses are not Bayer RGB.
        // Approximate tone and colour fits against the RGB reference IFDs
        // of four H and two S captures. No preview pixels enter the render.
        constexpr float large[3][5]={{-.473f,.271f,3.193f,-1.566f,-53.262f},
            {.588f,-.459f,.309f,1.14f,-63.05f},{-1.899f,1.853f,.572f,.735f,-58.706f}};
        constexpr float small[3][5]={{-1.456f,1.087f,1.46f,.365f,-65.074f},
            {1.502f,-1.313f,-.201f,1.909f,-63.448f},{-1.339f,.393f,4.001f,-1.571f,-57.882f}};
        const auto matrix=high?large:small;
        struct Tap {unsigned a,b;float f;};
        auto tap=[](float v,unsigned phase,unsigned low,unsigned limit) {
            auto t=std::clamp((v-float(phase))*.5f,float(low),float(limit));
            unsigned i=unsigned(t);
            return Tap{2*i+phase,2*std::min(i+1,limit)+phase,t-float(i)};
        };
        std::array<Tap,986> cols;
        for (unsigned x=0;x<w;++x) for (unsigned p=0;p<2;++p)
            cols[2*x+p]=tap((float(x)+.5f)*(high?500.f:248.f)/float(w)+(high?.5f:2.5f),
                            p,high?1:2,high?250:124);
        float curve[256];
        for (unsigned i=0;i<256;++i) curve[i]=std::sqrt(255.f*float(i));
        // Cache horizontally interpolated sensor lines. The two adjacent
        // rows for either filter phase always fit in four consecutive slots.
        std::array<std::array<float,986>,4> cache;
        unsigned tags[4]={};
        auto line=[&](unsigned j){
            auto dst=cache[j%4].data();
            if(tags[j%4]!=j){
                const auto row=strip.data()+stride*j;
                for(unsigned i=0;i<2*w;++i){
                    auto t=cols[i];
                    float a=curve[row[t.a]];
                    dst[i]=a+t.f*(curve[row[t.b]]-a);
                }
                tags[j%4]=j;
            }
            return dst;
        };
        auto lines=[&](unsigned y){
            float sy=2.5f+(float(y)+.5f)*240.f/float(h);
            return std::array{tap(sy,0,1,121),tap(sy,1,1,120)};
        };
        auto interpolate=[&](unsigned x,const auto& taps,const auto& rows,float *samples){
            for(unsigned i=0;i<4;++i){
                unsigned col=2*x+(i&1),j=i&2;
                float a=rows[j][col];
                samples[i]=a+taps[j/2].f*(rows[j+1][col]-a);
            }
        };
        auto transform=[&](unsigned k,const float *samples){
            float v=matrix[k][4];
            for(unsigned i=0;i<4;++i)v+=samples[i]*matrix[k][i];
            return v;
        };
        for(unsigned y=0;y<h;++y){
            auto t=lines(y);
            std::array rows{line(t[0].a),line(t[0].b),line(t[1].a),line(t[1].b)};
            for(unsigned x=0;x<w;++x){
                float samples[4];
                interpolate(x,t,rows,samples);
                auto dst=out.pixels.data()+4*(y*w+x);
                for(unsigned k=0;k<3;++k){
                    float v=transform(k,samples);
                    dst[k]=std::uint8_t(std::clamp(v+.5f,0.f,255.f));
                }
            }
        }
        // Compare area means, not individual high-frequency sensor sites,
        // with the 80 x 60 camera reference. Only three global offsets are
        // applied. The median suppresses misregistered edges and outliers.
        if(!info.rgb_preview.empty()){
            unsigned histogram[3][33]{};
            for(unsigned y=0,top=0;y<60;++y){
                unsigned bottom=top+h/60+(y<h%60);
                for(unsigned x=0,left=0;x<80;++x){
                    unsigned right=left+w/80+(x<w%80),n=(bottom-top)*(right-left);
                    unsigned sum[3]{};
                    for(unsigned j=top;j<bottom;++j){
                        auto q=out.pixels.data()+4*(j*w+left);
                        for(unsigned i=left;i<right;++i,q+=4)
                            for(unsigned k=0;k<3;++k)sum[k]+=q[k];
                    }
                    for(unsigned k=0;k<3;++k){
                        int diff=info.rgb_preview[3*(80*y+x)+2-k]-int((sum[k]+n/2)/n);
                        ++histogram[k][16+std::clamp(diff,-16,16)];
                    }
                    left=right;
                }
                top=bottom;
            }
            int offset[3]{};
            for(unsigned k=0;k<3;++k){
                unsigned count=0;
                for(int j=0;j<=32;++j){
                    count+=histogram[k][j];
                    if(count>=2400){offset[k]=j-16;break;}
                }
            }
            for(size_t i=0;i<out.pixels.size();i+=4)
                for(unsigned k=0;k<3;++k)
                    out.pixels[i+k]=std::uint8_t(std::clamp(out.pixels[i+k]+offset[k],0,255));
        }
        return out;
    }
};
