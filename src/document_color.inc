// Calibrated spaces in image XObjects and the base space of Indexed.
// Convert palettes once, before expanding the scan. Alpha is independent.
struct RasterColour {
    const File& file;
    S calibration;
    Bytes profile;
    CmykIcc ink;
    bool gray{};
    explicit RasterColour(const File& source): file(source) {}
    S components(S space,size_t& budget) {
        auto def=array(space);
        auto kind=token(def);
        if(kind=="/CalRGB" || kind=="/CalGray"){
            gray=kind=="/CalGray";
            calibration=file.get(value(def));
            return gray?S("/DeviceGray"):S("/DeviceRGB");
        }
        if(kind!="/ICCBased")return space;
        auto id=ref(value(def));
        if(!id || !file.objects.contains(id))return space;
        const auto& object=file.objects.at(id);
        U n=integer(fieldOf(object.dict,"/N"));
        if(n!=1 && n!=3 && n!=4)return space;
        if(!object.stream.empty() && object.stream.size()<=(4u<<20)){
            try {
                auto data=File::data(object,budget);
                if(data.size()<=(4u<<20)){
                    if(n==4)ink=read_cmyk_icc(data);
                    else if(gray_icc(data)==(n==1))profile=std::move(data);
                }
            } catch(const std::runtime_error&){ /* Use the device alternate. */ }
        }
        return n==1?S("/DeviceGray"):n==3?S("/DeviceRGB"):S("/DeviceCMYK");
    }
    void apply(Image& im)const {
        if(!profile.empty()){
            HeifColor descriptor{};
            descriptor.profile.size=profile.size();
            try{heif_icc_to_srgb(im,profile,&descriptor,4,true);}
            catch(const std::runtime_error&){ /* Invalid optional profile. */ }
            return;
        }
        if(calibration.empty())return;
        auto param=[&](S key){return file.get(fieldOf(calibration,key));};
        auto white=values(array(param("/WhitePoint")));
        auto matrix=values(array(param("/Matrix")));
        auto gamma=gray?std::vector<double>{param("/Gamma").empty()?1:num(param("/Gamma"))}:
                        values(array(param("/Gamma")));
        if(white.size()!=3||white[1]!=1||!(white[0]>0&&white[2]>0))return;
        if(matrix.empty())matrix={1,0,0,0,1,0,0,0,1};
        if(gamma.empty())gamma.assign(3,1);
        if(matrix.size()!=9||gamma.size()!=(gray?1u:3u))return;
        for(auto g:gamma)if(!(g>0&&g<=32))return;
        // Bradford adaptation from the specified white to the display D65.
        using V=std::array<double,3>;
        using M=std::array<V,3>;
        constexpr M bradford{{{.8951,.2664,-.1614},{-.7502,1.7135,.0367},{.0389,-.0685,1.0296}}};
        constexpr M inverse{{{.9869929,-.1470543,.1599627},{.4323053,.5183603,.0492912},
                             {-.0085287,.0400428,.9684867}}};
        constexpr M rgb{{{3.2404542,-1.5371385,-.4985314},{-.969266,1.8760108,.041556},
                         {.0556434,-.2040259,1.0572252}}};
        auto map=[](const M& m,V x){
            V y{};
            for(U j=0;j<3;++j)for(U k=0;k<3;++k)y[j]+=m[j][k]*x[k];
            return y;
        };
        auto from=map(bradford,{white[0],1,white[2]}),to=map(bradford,{.95047,1,1.08883});
        for(auto v:from)if(!(v>1e-7))return;
        std::array<std::array<std::array<float,3>,256>,3> lut{};
        for(U i=0;i<(gray?1u:3u);++i){
            V c=gray?V{white[0],1,white[2]}:V{matrix[3*i],matrix[3*i+1],matrix[3*i+2]};
            c=map(bradford,c);
            for(U k=0;k<3;++k)c[k]*=to[k]/from[k];
            c=map(rgb,map(inverse,c));
            for(U v=0;v<256;++v){
                auto x=std::pow(v/255.,gamma[i]);
                for(U k=0;k<3;++k)lut[i][v][k]=float(x*c[k]);
            }
        }
        for(size_t i=0;i<im.pixels.size();i+=4){
            auto p=im.pixels.data()+i;
            const auto& a=lut[0][p[2]];
            const auto& b=lut[1][p[1]];
            const auto& c=lut[2][p[0]];
            for(U j=0;j<3;++j)p[2-j]=pro::srgb(a[j]+b[j]+c[j]);
        }
    }
};
