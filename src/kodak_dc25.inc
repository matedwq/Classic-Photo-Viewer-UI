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
        if(!info.rgb_preview.empty())calibrate(out,info.rgb_preview);
        return out;
    }
    // Register the reference in fractional sensor coordinates. Assigning
    // all remainder pixels to the first cells shifts most edges by a cell
    // or more. Compare integrals, without importing any spatial detail.
    static void calibrate(Image& im,Bytes reference){
        struct Patch {std::array<double,4> input;std::array<double,3> target;};
        std::vector<Patch> patches;
        patches.reserve(4800);
        const unsigned w=im.width,h=im.height;
        for(unsigned j=0;j<60;++j)for(unsigned i=0;i<80;++i){
            unsigned sum[3]{};
            for(unsigned y=j*h/60;y*60<(j+1)*h;++y){
                unsigned dy=std::min(60*(y+1),(j+1)*h)-std::max(60*y,j*h);
                for(unsigned x=i*w/80;x*80<(i+1)*w;++x){
                    unsigned dx=std::min(80*(x+1),(i+1)*w)-std::max(80*x,i*w);
                    const auto p=im.pixels.data()+4*(y*w+x);
                    for(unsigned k=0;k<3;++k)sum[k]+=p[k]*dx*dy;
                }
            }
            Patch patch{};
            for(unsigned k=0;k<3;++k){
                patch.input[k]=double(sum[k])/(w*h);
                patch.target[k]=reference[(j*80+i)*3+2-k];
            }
            patch.input[3]=128;
            patches.push_back(patch);
        }
        using Matrix=std::array<std::array<double,4>,3>;
        auto residual=[](const Patch& p,const Matrix& m){
            double error=0;
            for(unsigned k=0;k<3;++k){
                double v=p.input[k];
                for(unsigned a=0;a<4;++a)v+=p.input[a]*m[k][a];
                error+=std::abs(std::clamp(v,0.,255.)-p.target[k]);
            }
            return error/3;
        };
        // Fit only a small global colour correction. Regularization keeps
        // nearly monochrome scenes close to the camera matrix. Reserve a
        // checkerboard of unseen patches to reject stale or damaged IFDs.
        Matrix correction{};
        auto held=[](unsigned i){return (i+i/80)&1;};
        for(unsigned pass=0;pass<3;++pass){
            double gram[4][7]{};
            for(unsigned k=0;k<4;++k)gram[k][k]=120000.;
            for(unsigned i=0;i<patches.size();++i)if(!held(i)){
                const auto& p=patches[i];
                const double wt=12./std::max(12.,residual(p,correction));
                for(unsigned a=0;a<4;++a){
                    const auto v=wt*p.input[a];
                    for(unsigned b=0;b<4;++b)gram[a][b]+=v*p.input[b];
                    for(unsigned b=0;b<3;++b)gram[a][4+b]+=v*(p.target[b]-p.input[b]);
                }
            }
            // The regularized normal matrix is positive definite.
            for(unsigned k=0;k<4;++k){
                double scale=1./gram[k][k];
                for(unsigned j=k;j<7;++j)gram[k][j]*=scale;
                for(unsigned a=0;a<4;++a)if(a!=k){
                    auto factor=gram[a][k];
                    for(unsigned j=k;j<7;++j)gram[a][j]-=factor*gram[k][j];
                }
            }
            for(unsigned k=0;k<3;++k)for(unsigned a=0;a<4;++a)
                correction[k][a]=gram[a][4+k];
        }
        double scale=1.;
        for(const auto& row:correction)for(unsigned k=0;k<4;++k){
            const auto bound=k==3?.14:.32;
            if(std::abs(row[k])>bound)scale=std::min(scale,bound/std::abs(row[k]));
        }
        for(auto& row:correction)for(auto& v:row)v*=scale;
        double before=0,after=0;
        for(unsigned i=0;i<patches.size();++i)if(held(i)){
            before+=residual(patches[i],{});
            after+=residual(patches[i],correction);
        }
        if(after>=before*.995||after>30*2400)return;
        camera_tone::Curves response;
        const bool refine=camera_tone::refine(response,[&](bool check,auto accept){
            for(unsigned i=0;i<patches.size();++i)if(held(i)==check){
                const auto& p=patches[i];
                for(unsigned k=0;k<3;++k){
                    double v=p.input[k];
                    for(unsigned a=0;a<4;++a)v+=p.input[a]*correction[k][a];
                    accept(k,std::clamp(v,0.,255.),p.target[k]);
                }
            }
        });
        std::uint8_t tone[3][256];
        for(unsigned k=0;k<3;++k)for(unsigned i=0;i<256;++i)
            tone[k][i]=std::uint8_t(refine?std::lround(response[k](i)):i);
        // Tabulate contributions once. No per-pixel matrix solve or
        // intermediate full-size image, and alpha remains untouched.
        int table[3][3][256];
        for(unsigned k=0;k<3;++k)for(unsigned a=0;a<3;++a)for(unsigned v=0;v<256;++v)
            table[k][a][v]=int(std::round(4096*v*correction[k][a]));
        int bias[3];
        for(unsigned k=0;k<3;++k)bias[k]=2048+int(std::round(4096*128*correction[k][3]));
        for(std::size_t i=0;i<im.pixels.size();i+=4){
            auto p=im.pixels.data()+i;
            const auto b=p[0],g=p[1],r=p[2];
            for(unsigned k=0;k<3;++k){
                const auto sum=bias[k]+table[k][0][b]+table[k][1][g]+table[k][2][r];
                p[k]=tone[k][std::clamp(p[k]+(sum>>12),0,255)];
            }
        }
    }
};
