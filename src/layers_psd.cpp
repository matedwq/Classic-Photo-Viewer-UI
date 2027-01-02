#include "deflate.hpp"
#include "layers.hpp"
#include "svg.hpp"
#include <charconv>
#include "tiff_packbits.hpp"
namespace cpv::layers {
namespace {
struct Rect {
    int x{}, y{};
    unsigned w{}, h{};
    void read(Reader &r) {
        y = coord(r.u32());
        x = coord(r.u32());
        h = coord(r.u32()) - y;
        w = coord(r.u32()) - x;
        if (w && h)
            geometry(w, h);
    }
};
struct Plane {
    int id;
    Size size;
    B bytes;
};
struct Layer {
    Rect box, mask;
    std::vector<Plane> planes;
    Str mode;
    unsigned opacity{}, fillOpacity=255, kind{}, background = 255, flags{};
    bool visible{}, clip{};
    unsigned density=255,vectorDensity=255;
    B path;
    std::array<Byte,4> overlay{};
    Blend overlayMode{};
    std::array<Byte,4> shadow{};
    Blend shadowMode{};
    int dx{},dy{};
    double feather{},vectorFeather{},blur{};
    std::unique_ptr<std::array<std::array<Byte,256>,3>> channels;
    bool pass=false;
    Str adjustment;
    B coefficients;
    // Photoshop mixer rows contain one percentage per source channel
    // followed by a signed constant. Keep black separate until display.
    std::array<double,4> mixer(const std::array<double,4>& src,unsigned count)const{
        auto get=[&](unsigned at){return double(std::int16_t(word(coefficients,4+at*2)))/100.;};
        std::array<double,4> out{};
        for(unsigned k=0;k<count;++k){
            unsigned base=word(coefficients,2)?0:k*5;
            double value=get(base+4);
            for(unsigned c=0;c<count;++c)value+=src[c]*get(base+c);
            out[k]=std::clamp(value,0.,1.);
        }
        return out;
    }
    void correct(std::array<double,4>& ink,unsigned opacity,Byte* dst)const{
        auto result=ink;
        if(adjustment=="mixr")result=mixer(ink,4);
        else{
            double r=dst[2]/255.,g=dst[1]/255.,b=dst[0]/255.;
            auto hi=std::max({r,g,b}),lo=std::min({r,g,b});
            double mid=r+g+b-hi-lo;
            // Red, yellow, green, cyan, blue, magenta, whites, neutrals, blacks.
            double weights[]{r==hi?hi-mid:0,b==lo?mid-lo:0,g==hi?hi-mid:0,
                             r==lo?mid-lo:0,b==hi?hi-mid:0,g==lo?mid-lo:0,
                             std::max(0.,2*lo-1),1-std::abs(hi-.5)-std::abs(lo-.5),
                             std::max(0.,1-2*hi)};
            for(unsigned j=0;j<9;++j)if(weights[j]>0){
                for(unsigned k=0;k<4;++k){
                    double v=std::int16_t(word(coefficients,12+8*j+2*k))*.01;
                    if(!word(coefficients,2))v*=v>0?1-ink[k]:ink[k];
                    result[k]+=weights[j]*v;
                }
            }
        }
        for(unsigned k=0;k<4;++k)
            ink[k]+=opacity/255.*(std::clamp(result[k],0.,1.)-ink[k]);
        for(unsigned k=0;k<3;++k)dst[2-k]=unit((1-ink[k])*(1-ink[3]));
    }
    unsigned amount{};
    std::array<Byte,256> curve{};
    void adjust(Byte* dst, unsigned opacity, Blend blendMode)const{
        if(!dst[3]||!opacity)return;
        std::array<Byte,4> result{};
        result[3]=255;
        if(adjustment=="mixr"){
            auto value=mixer({dst[2]/255.,dst[1]/255.,dst[0]/255.,0},3);
            for(unsigned k=0;k<3;++k)result[2-k]=unit(value[k]);
        }else if(adjustment=="hue2"){
            // Version 2 master control. Hue is in degrees, saturation and
            // lightness move toward their endpoints by signed percentages.
            auto control=[&](unsigned i){return int(std::int16_t(word(coefficients,10+2*i)));};
            double r=dst[2]/255.,g=dst[1]/255.,b=dst[0]/255.;
            double top=std::max({r,g,b}),bottom=std::min({r,g,b}),chroma=top-bottom;
            double light=(top+bottom)*.5;
            if(chroma){
                double hue=top==r?(g-b)/chroma:top==g?2+(b-r)/chroma:4+(r-g)/chroma;
                hue=std::fmod(hue+control(0)/60.+12.,6.);
                double change=control(1)/100.;
                chroma+=change*(change<0?chroma:1-std::abs(2*light-1)-chroma);
                auto component=[&](double offset){
                    double k=std::fmod(hue+offset,6.);
                    return light+chroma*(std::clamp(std::abs(k-3)-1.,0.,1.)-.5);
                };
                r=component(0);g=component(4);b=component(2);
            }
            double change=control(2)/100.;
            auto tone=[&](double v){return unit(float(v+change*(change<0?v:1-v)));};
            result={tone(b),tone(g),tone(r),255};
        }else if(adjustment=="thrs"){
            unsigned luma=(299*dst[2]+587*dst[1]+114*dst[0]+500)/1000;
            result[0]=result[1]=result[2]=luma>=amount?255:0;
        }else for(unsigned k=0;k<3;++k)result[k]=curve[channels?(*channels)[k][dst[k]]:dst[k]];
        // An adjustment modifies existing colour without painting into holes.
        auto alpha=dst[3];
        dst[3]=255;
        pixel(dst,result.data(),opacity,blendMode);
        dst[3]=alpha;
    }
    unsigned weight(unsigned alpha)const{
        return 255-mul(density,(flags&4)?alpha:255-alpha);
    }
    void effect(Byte* s)const{
        if(!overlay[3])return;
        auto a=s[3];
        s[3]=255;
        pixel(s,overlay.data(),255,overlayMode);
        s[3]=a;
    }
    std::optional<std::array<Byte, 4>> solid;
};
#include "psd_effects.inc"
Bytes plane(B b, const Rect &r, unsigned depth, bool large, bool raw=false, bool alpha=false) {
    Reader input{b};
    auto method = input.u16();
    require(method <= 3);
    Size row = Size(r.w) * (depth / 8), n = row * r.h;
    Bytes data;
    if (method == 1) {
        Reader lengths{input.take((large ? 4 : 2) * r.h)};
        data.reserve(n);
        Bytes line;
        line.reserve(row);
        for (unsigned y = 0; y < r.h; ++y) {
            decode_packbits_into(input.take(large ? lengths.u32() : lengths.u16()), row, 1, line);
            data.insert(data.end(), line.begin(), line.end());
        }
    } else if (method >= 2) {
        data = deflate::inflate_zlib(input.data, n);
        require(data.size()==n);
        if (method == 3)
            for (Size p = 0; p < n; p += row) {
                if (depth != 16)
                    for (Size i = p + 1; i < p + row; ++i)
                        data[i] += data[i - 1];
                else {
                    unsigned sum = 0;
                    for (Size i = p; i < p + row; i += 2) {
                        sum += word(data, i);
                        data[i] = Byte(sum >> 8);
                        data[i + 1] = Byte(sum);
                    }
                }
            }
    } else {
        auto bytes = input.take(n);
        data.assign(bytes.begin(), bytes.end());
    }
    if (depth == 32) {
        // ZIP prediction differentiates byte planes within each row.
        // Consume a complete row before replacing it by display samples.
        Bytes samples(n/4);
        for (Size y=0;y<r.h;++y) for (Size x=0;x<r.w;++x) {
            unsigned v=0;
            if (method==3) for (unsigned k=0;k<4;++k)
                v=(v<<8)|data[y*row+k*r.w+x];
            else v=dword(data,y*row+x*4);
            float value=std::bit_cast<float>(v);
            samples[y*r.w+x]=alpha||!raw ? unit(value) : srgb(value);
        }
        return samples;
    }
    if (depth == 16 && !raw) {
        for (Size i = 0; i < n / 2; ++i)
            data[i] = Byte((word(data, 2 * i) + 128) / 257);
        data.resize(n / 2);
    }
    return data;
}
Layer record(Reader &r, bool large) {
    Layer l;
    l.box.read(r);
    auto count = r.u16();
    require(count <= 56);
    for (unsigned i = 0; i < count; ++i) {
        int id = std::int16_t(r.u16());
        Size n = large ? r.u64() : r.u32();
        l.planes.push_back({id, n, {}});
    }
    require(match(r.take(4), "8BIM"));
    l.mode = text(r.take(4));
    l.opacity = r.byte();
    l.clip = r.byte() != 0;
    l.visible = !(r.byte() & 2);
    r.byte();
    Reader extra{r.take(r.u32())}, mask{extra.take(extra.u32())};
    if (!mask.data.empty()) {
        l.mask.read(mask);
        l.background = mask.byte();
        l.flags = mask.byte();
        if((l.flags&16) && !mask.data.empty()){
            auto parameters=mask.byte();
            if(parameters&1)l.density=mask.byte();
            auto radius=[&]{
                auto v=std::bit_cast<double>(mask.u64());
                require(v>=0&&v<=4096);
                return v;
            };
            if(parameters&2)l.feather=radius();
            if(parameters&4)l.vectorDensity=mask.byte();
            if(parameters&8)l.vectorFeather=radius();
        }
        if (l.flags & 1) {
            l.mask.x += l.box.x;
            l.mask.y += l.box.y;
        }
    }
    extra.take(extra.u32());
    extra.take(((extra.byte() + 4u) & ~3u) - 1);
    while (extra.data.size() >= 12) {
        auto magic = text(extra.take(4));
        if (magic != "8BIM" && magic != "8B64")
            break;
        auto key = text(extra.take(4));
        bool wide =
            magic == "8B64" || (large && (key == "LMsk" || key == "Lr16" || key == "Lr32" || key == "Layr" ||
                                          key == "lnk2" || key == "FEid" || key == "FXid" || key == "PxSD"));
        auto block = extra.take(wide ? extra.u64() : extra.u32());
        if (key == "lsct" || key == "lsdk") {
            l.kind = dword(block, 0);
            if (block.size() >= 12)
                l.mode = text(block.subspan(8, 4));
        }
        // A solid fill can have empty planes. Accept the version 16 RGB
        // descriptor only, keeping the layer mask and opacity in the stack.
        if (key == "SoCo" && block.size() == 112 && dword(block, 0) == 16 &&
            text(block.subspan(26, 8)) == "Clr Objc" && text(block.subspan(44, 4)) == "RGBC" &&
            dword(block, 48) == 3) {
            constexpr Str names[]{"Rd  doub", "Grn doub", "Bl  doub"};
            std::array<Byte, 4> fill{0, 0, 0, 255};
            for (unsigned k = 0; k < 3; ++k) {
                Reader entry{block.subspan(52 + 20 * k)};
                require(entry.u32() == 0 && text(entry.take(8)) == names[k]);
                double value = std::bit_cast<double>(entry.u64());
                require(value >= 0 && value <= 255);
                fill[2 - k] = Byte(value + .5);
            }
            l.solid = fill;
        }
        if((key=="vmsk" || key=="vsms") && block.size()>=8 && dword(block,0)==3 && !(dword(block,4)&4))
            l.path=block;
        if(key=="curv")curves(l,block);
        if(key=="hue2"&&block.size()>=100&&word(block,0)==2&&!block[2]){
            bool global=true;
            for(unsigned p=16;p<100;p+=14)
                for(unsigned i=8;i<=12;i+=2)global&=word(block,p+i)==0;
            if(global){
                for(unsigned i=0;i<3;++i)
                    require(std::abs(int(std::int16_t(word(block,10+2*i))))<=(i?100:180));
                l.coefficients=block;
                l.adjustment=key;
            }
        }
        if(key=="expA"){
            require(block.size()>=14&&word(block,0)==1);
            double exposure=std::bit_cast<float>(dword(block,2));
            double offset=std::bit_cast<float>(dword(block,6));
            double gamma=std::bit_cast<float>(dword(block,10));
            require(std::abs(exposure)<=20&&std::abs(offset)<=.5&&gamma>=.009&&gamma<=10);
            l.adjustment=key;
            double gain=std::exp2(exposure);
            for(unsigned i=0;i<256;++i){
                double s=i/255.;
                double v=s<=.04045?s/12.92:std::pow((s+.055)/1.055,2.4);
                l.curve[i]=srgb(float(std::pow(std::clamp(v*gain+offset,0.,1.),1./gamma)));
            }
        }
        if((key=="mixr"||key=="selc")&&block.size()>=(key=="mixr"?44u:84u)&&
           word(block,0)==1&&word(block,2)<=1){
            l.coefficients=block;
            l.adjustment=key;
        }
        if(key=="lfx2"){
            try{PhotoshopStyle(block).apply(l);}
            catch(const std::runtime_error&){/* retain compatible legacy effects */}
        }
        if(key=="nvrt" || key=="thrs" || key=="post" || key=="levl"){
            l.adjustment=key;
            if(key=="post"||key=="thrs"){
                l.amount=word(block,0);
                require(l.amount>=(key=="post"?2u:1u) && l.amount<=(key=="post"?256u:255u));
            }
            if(key=="levl"){
                require(word(block,0)==2);
                unsigned low=word(block,2),high=word(block,4);
                unsigned black=word(block,6),white=word(block,8),gamma=word(block,10);
                require(low<high&&high<=255&&black<=255&&white<=255&&gamma>=10&&gamma<=999);
                for(unsigned i=0;i<256;++i){
                    double u=std::clamp((double(i)-low)/(high-low),0.,1.);
                    l.curve[i]=Byte(black+(double(white)-black)*std::pow(u,100./gamma)+.5);
                }
                if(block.size()>=42){
                    l.channels=std::make_unique<std::array<Table,3>>();
                    for(unsigned c=0;c<3;++c){
                        auto at=12+10*(2-c);
                        auto lo=word(block,at),hi=word(block,at+2),a=word(block,at+4),b=word(block,at+6),g=word(block,at+8);
                        for(unsigned i=0;i<256;++i){
                            auto& v=(*l.channels)[c][i];
                            v=Byte(i);
                            if(lo<hi&&hi<=255&&a<=255&&b<=255&&g>=10&&g<=999)
                                v=Byte(a+(double(b)-a)*std::pow(std::clamp((double(i)-lo)/(hi-lo),0.,1.),100./g)+.5);
                        }
                    }
                }
            }else if(key!="thrs"){
                for(unsigned i=0;i<256;++i)
                    l.curve[i]=key=="nvrt"?Byte(255-i):Byte(((i*(l.amount-1)+127)/255*255+(l.amount-1)/2)/(l.amount-1));
            }
        }
        if(key=="lrFX" && block.size()>=4 && !word(block,0)){
            // Legacy solid colour overlay, RGB colour space. Native colour
            // follows the RGB fallback, which is independent of document mode.
            Reader effects{block.subspan(2)};
            auto count=effects.u16();
            require(count<=64);
            while(count--){
                if(text(effects.take(4))!="8BIM")break;
                auto name=text(effects.take(4));
                auto item=effects.take(effects.u32());
                // Legacy RGB drop shadow with a local light angle.
                if(name=="dsdw" && item.size()>=41 && dword(item,4)<=4096 && !dword(item,8) &&
                   !word(item,20) && match(item.subspan(30),"8BIM") && item[38] && !item[39]){
                    const auto angle=coord(dword(item,12))*3.141592653589793/180.;
                    const auto distance=coord(dword(item,16));
                    l.dx=-int(std::round(distance*std::cos(angle)));
                    l.dy=int(std::round(distance*std::sin(angle)));
                    l.blur=dword(item,4);
                    l.shadow={item[26],item[24],item[22],item[40]};
                    l.shadowMode=blend(text(item.subspan(34,4)));
                }
                if(name=="sofi" && item.size()>=24 && item[23] && !word(item,12)
                    && text(item.subspan(4,4))=="8BIM"){
                    l.overlayMode=blend(text(item.subspan(8,4)));
                    l.overlay={item[18],item[16],item[14],item[22]};
                }
            }
        }
        if (key == "iOpa" && !block.empty())
            l.fillOpacity = block[0];
        if (block.size() % 2 && !extra.data.empty())
            extra.take(1);
    }
    // Fill opacity attenuates paint, not the layer's drop shadow.
    if(l.kind||!l.shadow[3]){
        l.opacity=mul(l.opacity,l.fillOpacity);
        l.fillOpacity=255;
    }
    return l;
}
// Closed 8.24 Bezier contours use document-normalised vertical/horizontal
// coordinates. Reuse the native antialiased path rasteriser at output scale.
Bytes vector_mask(const Layer& layer,const Canvas& canvas,Budget& budget){
    if(layer.path.empty()||!layer.vectorDensity)return {};
    auto w=canvas.image.width,h=canvas.image.height;
    budget.use(w,h);
    Reader r{layer.path.subspan(8)};
    // Adobe writers may include word padding in the block's declared
    // length to end on a 32-bit boundary. It is not an eighth path record.
    if(r.data.size()%26==2 && !word(r.data,r.data.size()-2))
        r.data=r.data.first(r.data.size()-2);
    require(r.data.size()%26==0 && r.data.size()/26<=32768);
    std::string markup="<svg width='"+std::to_string(w)+"' height='"+std::to_string(h)+
        "'><path fill-rule='evenodd' d='";
    bool inverse=(dword(layer.path,4)&1)!=0,have=false;
    auto point=[&](B data){
        auto value=[&](unsigned offset,unsigned axis){
            double n=std::bit_cast<std::int32_t>(dword(data,offset))*(axis/16777216.);
            char buf[48];
            auto result=std::to_chars(buf,buf+48,n,std::chars_format::general,15);
            require(result.ec==std::errc{});
            markup.append(buf,result.ptr);
            markup+=' ';
        };
        value(4,w);value(0,h);
    };
    while(!r.data.empty()){
        auto rec=r.take(26);
        unsigned kind=word(rec,0);
        if(kind==8){inverse^=word(rec,2)!=0;continue;}
        if(kind==6||kind==7)continue;
        require(kind==0,"Unsupported open Photoshop mask contour");
        unsigned n=word(rec,2);
        if(!n)continue;
        auto first=r.data,prev=first;
        for(unsigned i=0;i<n;++i){
            auto knot=r.take(26);
            require(word(knot,0)==1||word(knot,0)==2);
            if(!i)markup+='M';
            else{markup+='C';point(prev.subspan(18));point(knot.subspan(2));}
            point(knot.subspan(10));
            prev=knot;
        }
        markup+='C';point(prev.subspan(18));point(first.subspan(2));point(first.subspan(10));
        markup+='Z';have=true;
    }
    if(!have)return {};
    markup+="'/></svg>";
    Image mask;
    read_svg(B{reinterpret_cast<const Byte*>(markup.data()),markup.size()},&mask,0);
    require(mask.width==w && mask.height==h);
    Bytes coverage(Size(w)*h);
    for(Size i=0;i<coverage.size();++i){
        unsigned a=mask.pixels[i*4+3];
        coverage[i]=Byte(255-mul(layer.vectorDensity,inverse?a:255-a));
    }
    soften(coverage,w,h,layer.vectorFeather*w/canvas.width,inverse?255:0,budget);
    return coverage;
}
} // namespace
Image photoshop_layers(B b, unsigned w, unsigned h, unsigned depth, unsigned mode, bool large,
                       unsigned edge) {
    // Match the grayscale proof used by the merged duotone reader.
    if(mode==8)mode=1;
    require(((mode == 1 || mode == 3 || mode == 4 || mode == 9) && (depth == 8 || depth == 16)) ||
            ((mode == 1 || mode == 3) && depth == 32), "Unsupported Photoshop layer model");
    Reader section{b};
    auto bytes = section.take(large ? section.u64() : section.u32());
    if (bytes.empty() && section.data.size() >= 4) {
        section.take(section.u32());
        while (section.data.size() >= 12) {
            auto tag = text(section.take(4)), key = text(section.take(4));
            bool wide = tag == "8B64" ||
                        (large && (key == "Lr16" || key == "Layr" || key == "Lr32" || key == "LMsk"));
            auto block = section.take(wide ? section.u64() : section.u32());
            if (key == "Layr" || (depth == 16 && key == "Lr16") || (depth == 32 && key == "Lr32")) {
                bytes = block;
                break;
            }
            section.take((4 - block.size() % 4) % 4);
        }
    }
    Reader r{bytes};
    auto count = std::abs(int(std::int16_t(r.u16())));
    require(count > 0 && count <= 4096, "No Photoshop layer data");
    std::vector<Layer> list;
    for (int i = 0; i < count; ++i)
        list.push_back(record(r, large));
    bool needsInk=false;
    for(auto& l:list){
        if(l.adjustment=="selc"&&mode!=4)l.adjustment={};
        if(l.adjustment=="mixr"&&mode!=4&&mode!=3)l.adjustment={};
        if(l.visible&&mode==4&&(l.adjustment=="selc"||l.adjustment=="mixr"))needsInk=true;
    }
    for (auto &l : list)
        for (auto &p : l.planes)
            p.bytes = r.take(p.size);
    // The first record is the bottom layer. Group dividers precede their
    // children and the folder record carries visibility and opacity.
    // Full-strength pass-through folders share their parent's backdrop.
    // Pair markers before painting, so a hidden or masked folder stays isolated.
    std::vector<Layer*> dividers;
    for(auto& l:list){
        if(l.kind==3)dividers.push_back(&l);
        if(l.kind==1||l.kind==2){
            require(!dividers.empty());
            if(l.mode=="pass" && l.visible && l.opacity==255 && !l.clip && !l.overlay[3] &&
               l.path.empty() && (!l.mask.w||!l.mask.h||(l.flags&2)))
                l.pass=dividers.back()->pass=true;
            dividers.pop_back();
        }
    }
    require(dividers.empty());
    Budget budget;
    struct Group {
        Canvas canvas;
        Bytes clip;
        // A compact inverse black plate suffices to recover C/M/Y from
        // the displayed colour of a normal raster stack.
        Bytes black;
    };
    std::vector<Group> stack;
    auto push = [&]() {
        require(stack.size() < 24 && Size(w) * h * (stack.size() + 1) <= 80ull * 1024 * 1024);
        stack.push_back({Canvas(w, h, edge), {}, {}});
        if(needsInk)stack.back().black.resize(stack.back().canvas.image.pixels.size()/4,255);
    };
    push();
    bool raster = false;
    for (auto &l : list) {
        if(l.pass)continue;
        if (l.kind == 3) {
            push();
            continue;
        }
        if (l.kind == 1 || l.kind == 2) {
            require(stack.size() > 1);
            auto layer = std::move(stack.back().canvas);
            auto &im=layer.image;
            stack.pop_back();
            if (l.visible) {
                budget.use(im.width, im.height);
                auto &dst = stack.back().canvas.image;
                auto m = blend(l.mode);
                Bytes mask;
                if (!(l.flags & 2) && l.mask.w && l.mask.h)
                    for (auto &p : l.planes) if (p.id == -2) {
                        budget.use(l.mask.w, l.mask.h);
                        mask = plane(p.bytes, l.mask, depth, large);
                        soften(mask,l.mask.w,l.mask.h,l.feather,l.background,budget);
                    }
                auto &parent = stack.back().canvas;
                auto shape=mask.empty()?vector_mask(l,parent,budget):Bytes{};
                for (Size i = 0; i < im.pixels.size(); i += 4) {
                    unsigned opacity = l.opacity;
                    if (!mask.empty()) {
                        unsigned u = parent.x(unsigned(i / 4 % im.width)) - l.mask.x;
                        unsigned v = parent.y(unsigned(i / 4 / im.width)) - l.mask.y;
                        unsigned a = u < l.mask.w && v < l.mask.h ? mask[Size(v) * l.mask.w + u] : l.background;
                        opacity = mul(opacity, l.weight(a));
                    }
                    if(!shape.empty())opacity=mul(opacity,shape[i/4]);
                    if(l.overlay[3]){
                        l.effect(&im.pixels[i]);
                        layer.reset_pixel(&im.pixels[i]);
                    }
                    parent.merge(&dst.pixels[i],layer,i,opacity,m);
                }
            }
            continue;
        }
        auto &g = stack.back();
        if (!l.clip)
            g.clip.clear();
        auto box = l.box;
        bool fill = l.solid && !box.w && !box.h;
        const bool adjustment=!l.adjustment.empty();
        if (fill || adjustment)
            box = {0, 0, w, h};
        if (!box.w || !box.h || !l.visible || !l.opacity)
            continue;
        if (l.clip && g.clip.empty())
            continue;
        budget.use(box.w, box.h);
        auto m = blend(l.mode);
        Bytes channels[4], mask, black;
        for (auto &p : l.planes) {
            if (p.id == -2 && !(l.flags & 2) && l.mask.w && l.mask.h) {
                budget.use(l.mask.w, l.mask.h);
                mask = plane(p.bytes, l.mask, depth, large);
                soften(mask,l.mask.w,l.mask.h,l.feather,l.background,budget);
            } else if (!fill && !adjustment && (p.id == -1 || (p.id >= 0 && p.id < (mode == 1 ? 1 : mode == 4 ? 4 : 3)))) {
                auto &c = p.id == 3 ? black : channels[p.id == -1 ? 3 : p.id];
                require(c.empty());
                c = plane(p.bytes, box, depth, large, true, p.id == -1);
            }
        }
        if (!fill && !adjustment)
            require(!channels[0].empty() && (mode == 1 || (!channels[1].empty() && !channels[2].empty())) &&
                    (mode != 4 || !black.empty()));
        // A rendered -2 channel already includes the vector coverage.
        auto shape=mask.empty()?vector_mask(l,g.canvas,budget):Bytes{};
        if(!adjustment)raster=true;
        if (!l.clip && &l != &list.back() && std::next(&l)->clip)
            g.clip.resize(g.canvas.image.pixels.size() / 4);
        auto coverage=[&](Byte* dst,unsigned x,unsigned y,unsigned alpha){
            if(!mask.empty()){
                unsigned u=x+box.x-l.mask.x,v=y+box.y-l.mask.y;
                unsigned a=u<l.mask.w&&v<l.mask.h?mask[Size(v)*l.mask.w+u]:l.background;
                alpha=mul(alpha,l.weight(a));
            }
            if(!shape.empty())alpha=mul(alpha,shape[(dst-g.canvas.image.pixels.data())/4]);
            return alpha;
        };
        const auto layerOpacity=l.opacity;
        l.opacity=mul(l.opacity,l.fillOpacity);
        if(l.shadow[3] && !adjustment && !l.clip){
            auto& dst=g.canvas;
            auto width=dst.image.width,height=dst.image.height;
            auto alpha=[&](Byte* pixel,unsigned x,unsigned y){
                const auto pos=Size(y)*box.w+x;
                auto a=channels[3].empty()?255u:depth==16?(word(channels[3],pos*2)+128)/257:channels[3][pos];
                return Byte(coverage(pixel,x,y,a));
            };
            if(!l.blur&&shape.empty()){
                budget.use(box.w,box.h);
                dst.visit(box.x+l.dx,box.y+l.dy,box.w,box.h,[&](Byte* d,unsigned x,unsigned y){
                    dst.paint(d,l.shadow.data(),mul(layerOpacity,alpha(d,x,y)),l.shadowMode);
                });
            }else{
                budget.use(width,height);
                Bytes matte(Size(width)*height);
                dst.visit(box.x,box.y,box.w,box.h,[&](Byte* d,unsigned x,unsigned y){
                    matte[(d-dst.image.pixels.data())/4]=alpha(d,x,y);
                });
                soften(matte,width,height,l.blur*.5*width/w,0,budget);
                auto dx=int(std::round(double(l.dx)*width/w)),dy=int(std::round(double(l.dy)*height/h));
                for(unsigned y=0;y<height;++y)if(y+dy<height)
                    for(unsigned x=0;x<width;++x)if(x+dx<width){
                        auto a=matte[Size(y)*width+x];
                        if(a)dst.paint(dst.at(x+dx,y+dy),l.shadow.data(),mul(layerOpacity,a),l.shadowMode);
                    }
            }
        }
        g.canvas.visit(box.x, box.y, box.w, box.h, [&](Byte *dst, unsigned x, unsigned y) {
            if(adjustment){
                auto alpha=coverage(dst,x,y,l.opacity);
                if(!g.clip.empty()){
                    auto& clip=g.clip[(dst-g.canvas.image.pixels.data())/4];
                    if(l.clip)alpha=mul(alpha,clip);
                    else clip=Byte(alpha);
                }
                if(alpha && dst[3]){
                    if(mode==4&&(l.adjustment=="selc"||l.adjustment=="mixr")){
                        auto& k=g.black[Size(dst-g.canvas.image.pixels.data())/4];
                        std::array<double,4> ink{};
                        ink[3]=1-k/255.;
                        if(k)for(unsigned c=0;c<3;++c)ink[c]=1-std::min(1.,double(dst[2-c])/k);
                        l.correct(ink,alpha,dst);
                        k=unit(1-ink[3]);
                    }else l.adjust(dst,alpha,m);
                    g.canvas.reset_pixel(dst);
                }
                return;
            }
            auto pos = Size(y) * box.w + x;
            std::array<Byte, 4> color =
                fill ? *l.solid
                     : std::array<Byte, 4>{channels[mode == 1 ? 0 : 2][pos], channels[mode == 1 ? 0 : 1][pos],
                                           channels[0][pos],
                                           channels[3].empty() ? Byte(255) : channels[3][pos]};
            auto s = color.data();
            double precise[4]{};
            if(!fill&&depth==16){
                for(unsigned k=0;k<4;++k){
                    auto& line=channels[k==3?3:mode==1?0:2-k];
                    precise[k]=line.empty()?255.:word(line,pos*2)/257.;
                    s[k]=Byte(precise[k]+.5);
                }
            }
            if(!fill&&mode==4){
                // Photoshop saves inverse CMYK. Combine K before rounding.
                if(depth==16){
                    double k=word(black,2*pos)/65535.;
                    for(unsigned i=0;i<3;++i)s[i]=Byte((precise[i]*=k)+.5);
                }else for(unsigned i=0;i<3;++i)s[i]=Byte(mul(s[i],black[pos]));
            }else if(!fill&&mode==9){
                photoshop_lab(s);
                for(unsigned i=0;i<3;++i)precise[i]=s[i];
            }
            s[3]=Byte(coverage(dst,x,y,s[3]));
            l.effect(s);
            if (!g.clip.empty()) {
                auto &a = g.clip[(dst - g.canvas.image.pixels.data()) / 4];
                if (l.clip)
                    s[3] = Byte(mul(s[3], a));
                else
                    a = Byte(mul(s[3], l.opacity));
            }
            if(needsInk&&s[3]){
                auto& k=g.black[Size(dst-g.canvas.image.pixels.data())/4];
                unsigned value=fill?255:depth==16?(word(black,2*pos)+128)/257:black[pos];
                auto a=mul(s[3],l.opacity);
                if(!dst[3])k=Byte(value);
                else k=Byte((a*value+(255-a)*k+127)/255);
            }
            if(!fill&&depth==16){
                if(!mask.empty()||!g.clip.empty()||!shape.empty())precise[3]=s[3];
                if(l.overlay[3])for(unsigned k=0;k<3;++k)precise[k]=s[k];
                g.canvas.paint(dst,s,l.opacity,m,precise);
            }else g.canvas.paint(dst,s,l.opacity,m);
        });
    }
    require(stack.size() == 1 && raster, "No visible Photoshop raster layers");
    return std::move(stack.back().canvas.image);
}
} // namespace cpv::layers
