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
        for (unsigned y=0;y<h;++y) {
            float sy=2.5f+(float(y)+.5f)*240.f/float(h);
            Tap lines[2]={tap(sy,0,1,121),tap(sy,1,1,120)};
            for (unsigned x=0;x<w;++x) {
                float samples[4];
                for (unsigned i=0;i<4;++i) {
                    auto a=cols[2*x+(i&1)],b=lines[i/2];
                    auto at=[&](unsigned j) {
                        auto row=strip.data()+stride*j;
                        float first=curve[row[a.a]];
                        return first+a.f*(curve[row[a.b]]-first);
                    };
                    float first=at(b.a);
                    samples[i]=first+b.f*(at(b.b)-first);
                }
                auto dst=out.pixels.data()+4*(y*w+x);
                for (unsigned k=0;k<3;++k) {
                    float v=matrix[k][4];
                    for (unsigned i=0;i<4;++i) v+=samples[i]*matrix[k][i];
                    dst[k]=std::uint8_t(std::clamp(v+.5f,0.f,255.f));
                }
            }
        }
        return out;
    }
};
