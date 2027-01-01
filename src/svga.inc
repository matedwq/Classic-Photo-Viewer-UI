// SVGA 1.x (archive) and 2.x (zlib MovieEntity). The two wire formats
// share one scene builder. No protobuf runtime, audio, file or URL lookups.
namespace svga {
struct Field {
    unsigned id{},wire{};
    std::uint64_t value{};
    B bytes{};
    static std::uint64_t varint(B& input){
        std::uint64_t v=0;
        for(unsigned i=0;i<=63;i+=7){
            require(!input.empty()&&(i!=63||input.front()<=1));
            auto c=input.front();
            input=input.subspan(1);
            v|=std::uint64_t(c&127)<<i;
            if(c<128)return v;
        }
        require(false);
        return 0;
    }
    explicit Field(B& input){
        const auto key=varint(input);
        require(key>=8&&key<=0xffffffff);
        id=unsigned(key>>3);wire=key&7;
        if(!wire)value=varint(input);
        else{
            require(wire==1||wire==2||wire==5);
            const auto n=wire==2?varint(input):wire==1?8u:4u;
            require(n<=input.size());
            bytes=input.first(size_t(n));
            input=input.subspan(size_t(n));
        }
    }
    B message()const{require(wire==2);return bytes;}
    unsigned integer()const{require(!wire&&value<=0x7fffffff);return unsigned(value);}
    double real()const{
        require(wire==5);
        auto x=std::bit_cast<float>(le(bytes,0));
        require(std::isfinite(x)&&std::abs(x)<=1e7);
        return x;
    }
};
Str key(B b){require(b.size()<=1024);return Str(text(b));}
Str path(S s){
    // Never copy markup or an entity from a movie into the renderer.
    require(s.size()<=512*1024&&s.find_first_not_of(
        "MmZzLlHhVvCcSsQqTtAaEe0123456789.+-, \r\n\t")==S::npos);
    return Str(s);
}
using Matrix=std::array<double,6>;
constexpr Matrix identity{1,0,0,1,0,0};
template<size_t N> std::array<double,N> tuple(B b){
    std::array<double,N> a{};
    while(!b.empty()){
        Field f(b);
        if(f.id<=N)a[f.id-1]=f.real();
    }
    return a;
}
Matrix matrix(const Value& m){
    return {m["a"].val(1),m["b"].n,m["c"].n,m["d"].val(1),m["tx"].n,m["ty"].n};
}
Str transform(const Matrix& m){
    if(m==identity)return {};
    return " transform='matrix("+pair(m[0],m[1])+" "+pair(m[2],m[3])+" "+pair(m[4],m[5])+")'";
}
struct Shape {
    unsigned kind{},cap{},join{};
    double width{},limit{},dash{},gap{},offset{};
    Str d,paint;
    std::array<double,5> args{};
    Matrix m=identity;
    void colour(S name,const std::array<double,4>& c){
        // Early exporters stored 0..255 colour components.
        double k=std::max({c[0],c[1],c[2]})>1?255.:1.;
        paint+=" "+Str(name)+"='"+hex(c[0]/k,c[1]/k,c[2]/k)+"' "+Str(name)+"-opacity='"+
            num(std::clamp(c[3]>1?c[3]/255.:c[3],0.,1.))+"'";
    }
    void style(B b){
        while(!b.empty()){
            Field f(b);
            switch(f.id){
            case 1:case 2:colour(f.id==1?"fill":"stroke",tuple<4>(f.message()));break;
            case 3:width=f.real();break;
            case 4:cap=f.integer();break;
            case 5:join=f.integer();break;
            case 6:limit=f.real();break;
            case 7:dash=f.real();break;
            case 8:gap=f.real();break;
            case 9:offset=f.real();break;
            }
        }
    }
    void read(B b){
        while(!b.empty()){
            Field f(b);
            if(f.id==1)kind=f.integer();
            if(f.id==2){
                auto a=f.message();
                while(!a.empty()){
                    Field c(a);
                    if(c.id==1)d=path(text(c.message()));
                }
            }
            if(f.id==3||f.id==4)args=tuple<5>(f.message());
            if(f.id==10)style(f.message());
            if(f.id==11)m=tuple<6>(f.message());
        }
    }
    void read(const Value& o){
        auto& type=o["type"].str;
        require(type=="keep"||type=="rect"||type=="ellipse"||type=="shape");
        kind=type=="keep"?3:type=="ellipse"?2:type=="rect"?1:0;
        auto& a=o["args"];
        d=path(a["d"].str);
        args={a["x"].n,a["y"].n,kind==2?a["radiusX"].n:a["width"].n,
              kind==2?a["radiusY"].n:a["height"].n,a["cornerRadius"].n};
        auto& s=o["styles"];
        for(auto name:{"fill","stroke"}){
            auto& c=s[name];
            if(c.list.size()>=3)colour(name,{c.at(0).n,c.at(1).n,c.at(2).n,c.at(3).val(1)});
        }
        width=s["strokeWidth"].n;limit=s["miterLimit"].n;
        cap=s["lineCap"].str=="round"?1:s["lineCap"].str=="square"?2:0;
        join=s["lineJoin"].str=="round"?1:s["lineJoin"].str=="bevel"?2:0;
        auto& aDash=s["lineDash"];
        dash=aDash.at(0).n;gap=aDash.at(1).n;offset=aDash.at(2).n;
        m=matrix(o["transform"]);
    }
    Str markup()const{
        require(kind<=2);
        auto [x,y,w,h,r]=args;
        Str v;
        if(kind==0){
            if(d.empty())return {};
            v="<path d='"+d+"'";
        }else if(w<=0||h<=0)return {};
        else if(kind==1)v="<rect x='"+num(x)+"' y='"+num(y)+"' width='"+num(w)+"' height='"+num(h)+"' rx='"+num(std::max(0.,r))+"'";
        else v="<ellipse cx='"+num(x)+"' cy='"+num(y)+"' rx='"+num(w)+"' ry='"+num(h)+"'";
        if(paint.find(" fill=")==Str::npos)v+=" fill='none'";
        if(width>0)v+=" stroke-width='"+num(width)+"'";
        if(cap)v+=cap==1?" stroke-linecap='round'":" stroke-linecap='square'";
        if(join)v+=join==1?" stroke-linejoin='round'":" stroke-linejoin='bevel'";
        if(limit>=1)v+=" stroke-miterlimit='"+num(limit)+"'";
        if(dash>0&&gap>0)v+=" stroke-dasharray='"+pair(dash,gap)+"' stroke-dashoffset='"+num(offset)+"'";
        return v+transform(m)+paint+"/>";
    }
};
struct Frame {
    Matrix m=identity;
    double alpha{},w{},h{};
    Str clip;
    std::shared_ptr<const Str> shapes;
    bool operator==(const Frame&) const=default;
};
struct Sprite {
    Str key,matte;
    std::vector<Frame> frames;
    Str image;
};
struct Movie {
    double w{},h{};
    unsigned frames{},fps{},left=300000,shapeCount=150000;
    size_t pool=32u<<20;
    std::vector<Sprite> sprites;
    SvgAssets assets;
    std::map<Str,unsigned,std::less<>> images;
    std::map<Str,size_t,std::less<>> masks;
    void charge(size_t bytes){require(bytes<=pool);pool-=bytes;}
    void resource(Str name,B b){
        if(name.empty()||b.empty())return;
        require(images.size()<2048&&name.size()<=1024&&b.size()<=16u<<20);
        auto uri=image_uri(b);
        if(uri.empty())return;
        charge(uri.size());
        unsigned id=unsigned(assets.encoded.size());
        images[name]=id;
        assets.encoded.emplace(id,std::move(uri));
    }
    void add(Sprite& layer,B data,const Value* json=nullptr){
        require(left>0);--left;
        Frame frame;
        Str drawing;
        auto append=[&](auto& entry){
            require(shapeCount>0);--shapeCount;
            Shape shape;shape.read(entry);
            if(shape.kind==3){
                if(!layer.frames.empty())frame.shapes=layer.frames.back().shapes;
            }else{
                auto out=shape.markup();
                charge(out.size());drawing+=out;
            }
        };
        if(json){
            auto& o=*json;
            frame.alpha=o["alpha"].val(1);
            frame.m=matrix(o["transform"]);
            frame.w=o["layout"]["width"].n;frame.h=o["layout"]["height"].n;
            frame.clip=path(o["clipPath"].str);
            for(auto& shape:o["shapes"].list)append(shape);
        }else while(!data.empty()){
            Field f(data);
            switch(f.id){
            case 1:frame.alpha=f.real();break;
            case 2:{
                auto a=tuple<4>(f.message());
                frame.w=a[2];frame.h=a[3];break;
            }
            case 3:frame.m=tuple<6>(f.message());break;
            case 4:frame.clip=path(text(f.message()));break;
            case 5:{auto b=f.message();append(b);break;}
            }
        }
        charge(frame.clip.size());
        if(!drawing.empty())frame.shapes=std::make_shared<Str>(std::move(drawing));
        if(!layer.frames.empty()&&frame.shapes&&layer.frames.back().shapes&&
           frame.shapes!=layer.frames.back().shapes&&*frame.shapes==*layer.frames.back().shapes)
            frame.shapes=layer.frames.back().shapes;
        layer.frames.push_back(std::move(frame));
    }
    void binary(B b,layers::Archive* zip=nullptr){
        while(!b.empty()){
            Field field(b);
            if(field.id==2){
                auto p=field.message();
                while(!p.empty()){
                    Field f(p);
                    if(f.id==1)w=f.real();
                    if(f.id==2)h=f.real();
                    if(f.id==3)fps=f.integer();
                    if(f.id==4)frames=f.integer();
                }
            }else if(field.id==3){
                Str name;
                B bytes;
                auto p=field.message();
                while(!p.empty()){
                    Field f(p);
                    if(f.id==1)name=key(f.message());
                    if(f.id==2)bytes=f.message();
                }
                if(zip&&bytes.size()<=1024&&package_path(text(bytes)))asset(*zip,name,Str(text(bytes)));
                else resource(name,bytes);
            }else if(field.id==4){
                require(sprites.size()<4096);
                Sprite layer;
                auto p=field.message();
                while(!p.empty()){
                    Field f(p);
                    if(f.id==1)layer.key=key(f.message());
                    if(f.id==2)add(layer,f.message());
                    if(f.id==3)layer.matte=key(f.message());
                }
                sprites.emplace_back(std::move(layer));
            }
        }
    }
    void asset(layers::Archive& zip,const Str& name,const Str& file){
        require(name.size()<=1024);
        if(file.starts_with("data:image/")){
            require(images.size()<2048&&file.size()<=8u<<20);
            charge(file.size());
            unsigned id=unsigned(assets.encoded.size());
            images[name]=id;
            assets.encoded.emplace(id,file);
            return;
        }
        if(!package_path(file))return;
        for(auto dir:{"","images/"})for(auto ext:{"",".png",".jpg",".jpeg",".webp"}){
            auto item=dir+file+ext;
            if(zip.entries.contains(item)){
                resource(name,zip.get(item,16u<<20));return;
            }
        }
    }
    void archive(layers::Archive& zip){
        if(!zip.entries.contains("movie.spec")){
            binary(zip.get("movie.binary",32u<<20),&zip);return;
        }
        auto data=zip.get("movie.spec",12u<<20);
        auto root=Parser{text(data)}.parse();
        auto& p=root["movie"];
        w=p["viewBox"]["width"].n;h=p["viewBox"]["height"].n;
        auto rate=p["fps"].n,count=p["frames"].n;
        require(rate>=1&&rate<=240&&count>=1&&count<=200000);
        fps=unsigned(rate);frames=unsigned(count);
        for(auto& [name,file]:root["images"].fields)asset(zip,name,file.str);
        for(auto& s:root["sprites"].list){
            require(sprites.size()<4096);
            Sprite layer;
            layer.key=s["imageKey"].str;layer.matte=s["matteKey"].str;
            for(auto& f:s["frames"].list)add(layer,{},&f);
            sprites.emplace_back(std::move(layer));
        }
    }
    void prepare(){
        require(w>=1&&h>=1&&w<=16384&&h<=16384&&w*h<=16777216&&
                frames>=1&&frames<=200000&&fps>=1&&fps<=240&&!sprites.empty());
        assets.lottie=true;
        bool visual=false;
        for(auto& layer:sprites){
            S name=layer.key;
            if(name.ends_with(".matte")){
                masks[layer.key]=size_t(&layer-sprites.data());
                if(!images.contains(name))name.remove_suffix(6);
            }
            if(auto it=images.find(name);it!=images.end()){
                layer.image="<image href='#raster"+std::to_string(it->second)+"' preserveAspectRatio='none'";
                visual=true;
            }
            for(auto& f:layer.frames)if(f.shapes)visual=true;
        }
        require(visual);
    }
    Str render(unsigned i)const{
        require(i<frames);
        Str xml="<svg width='"+num(w)+"' height='"+num(h)+"'>";
        auto draw=[&](size_t j){
            auto& layer=sprites[j];
            if(i>=layer.frames.size())return;
            auto& f=layer.frames[i];
            if(f.alpha<=0)return;
            auto id="c"+std::to_string(j);
            xml+="<g opacity='"+num(std::min(f.alpha,1.))+"'"+transform(f.m)+">";
            if(!f.clip.empty())xml+="<defs><clipPath id='"+id+"'><path d='"+f.clip+
                "'/></clipPath></defs><g clip-path='url(#"+id+")'>";
            if(!layer.image.empty()){
                xml+=layer.image;
                if(f.w>0&&f.h>0)xml+=" width='"+num(f.w)+"' height='"+num(f.h)+"'";
                xml+="/>";
            }
            if(f.shapes)xml+=*f.shapes;
            if(!f.clip.empty())xml+="</g>";
            xml+="</g>";
            require(xml.size()<=8u<<20);
        };
        for(auto& [name,j]:masks){
            xml+="<defs><mask id='m"+std::to_string(j)+"' mask-type='alpha'>";
            draw(j);xml+="</mask></defs>";
        }
        for(size_t j=0;j<sprites.size();++j){
            auto& layer=sprites[j];
            if(layer.key.ends_with(".matte"))continue;
            if(layer.matte.empty())draw(j);
            else if(auto it=masks.find(layer.matte);it!=masks.end()){
                xml+="<g mask='url(#m"+std::to_string(it->second)+")'>";
                draw(j);xml+="</g>";
            }
        }
        return xml+"</svg>";
    }
    Image raster(const Str& xml,unsigned edge){
        Image image;
        read_svg({reinterpret_cast<const uint8_t*>(xml.data()),xml.size()},&image,edge,0,nullptr,&assets);
        return image;
    }
};
} // namespace svga
bool svga_signature(B b) noexcept {
    if(b.size()<12||(b[0]&15)!=8||b[0]>120||b[1]&32||(256*b[0]+b[1])%31)return false;
    // A zlib header alone is not an image signature. Probe the first two
    // protobuf fields under a fixed input and output budget.
    try{
        // A stored DEFLATE block can announce up to 65535 bytes even
        // though the probe supplies just its first few hundred bytes.
        auto sample=deflate::inflate_zlib_prefix(b.first(std::min<size_t>(384,b.size())),65535);
        B data=sample;
        auto version=text(svga::Field(data).message());
        return version.size()>=3&&version.size()<=16&&(version.starts_with("2.")||version.starts_with("1."))&&
               version.find_first_not_of("0123456789.")==S::npos&&!data.empty()&&data[0]==18&&sample.front()==10;
    }catch(...){return false;}
}
Scene svga_movie(B b,layers::Archive* zip){
    auto movie=std::make_shared<svga::Movie>();
    if(zip)movie->archive(*zip);
    else movie->binary(deflate::inflate_zlib_bounded(b,48u<<20));
    movie->prepare();
    Scene scene{{"SVGA",unsigned(std::ceil(movie->w)),unsigned(std::ceil(movie->h))},movie->frames};
    scene.framesPerSecond=movie->fps;
    scene.delay=[fps=movie->fps](unsigned i){
        auto time=[&](unsigned n){return (1000u*n+fps/2)/fps;};
        return time(i+1)-time(i);
    };
    scene.draw=[movie](unsigned i,unsigned edge){return movie->raster(movie->render(i),edge);};
    // Precompute unchanged boundaries once, including matte sprites and
    // the transition after each shorter layer. No string hashing or raster
    // allocation is needed for adjacent holds, even in large drawings.
    std::vector<unsigned> run(movie->frames);
    for(const auto& sprite:movie->sprites){
        const auto& list=sprite.frames;
        for(size_t j=1;j<list.size()&&j<run.size();++j)if(list[j]!=list[j-1])run[j]=unsigned(j);
        if(list.size()<run.size())run[list.size()]=unsigned(list.size());
    }
    for(size_t j=1;j<run.size();++j)if(!run[j])run[j]=run[j-1];
    scene.present=[movie,last=Str{},run=std::move(run),shown=~0u](unsigned i,Image& out)mutable{
        if(!out.pixels.empty()&&shown==run.at(i))return false;
        auto commands=movie->render(i);
        if(!out.pixels.empty()&&commands==last){shown=run.at(i);return false;}
        out=movie->raster(commands,0);
        shown=run.at(i);
        if(commands.size()<=256u*1024)last=std::move(commands);
        else last.clear();
        return true;
    };
    return scene;
}
