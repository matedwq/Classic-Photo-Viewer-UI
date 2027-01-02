// Single-file Pixelmator Pro. Parse only local, visible vector paint layers.
// The catalog is read through the same bounded, read-only page walker as CLIP.
namespace {
struct ProVector {
    using J=json::Json;
    using Kind=J::Kind;
    static const J& field(const J& j,Str key){return json::member(j,key,Kind::object);}
    static const J& item(const J& a,unsigned i){
        require(a.kind==Kind::array&&i<a.array.size());
        return a.array[i];
    }
    static double real(const J& v){
        require(v.kind==Kind::number);
        double x{};
        auto end=v.text.data()+v.text.size();
        auto result=read_number(v.text.data(),end,x);
        require(result.ec==std::errc{}&&result.ptr==end);
        require(std::abs(x)<=1000000);
        return x;
    }
    static double scalar(const J& j,Str key){return real(json::member(j,key,Kind::number));}
    static const J& container(const J& v){return field(v,"versionSpecifiContainer");}
    static double coordinate(Reader& r){
        auto x=std::bit_cast<double>(std::uint64_t(r.u64()));
        require(std::isfinite(x)&&std::abs(x)<=1000000);
        return x;
    }
    static std::string path(Str data){
        // Version 3.2.0 serializes a command byte then big endian doubles.
        require(data.size()<=512*1024&&data.size()%4==0);
        constexpr Str letters="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        Bytes b;
        unsigned n=0,bits=0;
        while(!data.empty()&&data.back()=='=')data.remove_suffix(1);
        for(auto c:data){
            auto v=letters.find(c);
            require(v!=Str::npos);
            bits=(bits<<6)|unsigned(v);
            if((n+=6)>=8){n-=8;b.push_back(Byte(bits>>n));}
        }
        Reader r{b};
        require(text(r.take(10))==Str("3\0.\0""2\0.\0""0\0",10));
        std::string result;
        bool start=true;
        while(!r.data.empty()){
            auto c=r.byte();
            require((start&&c=='M')||(!start&&(c=='L'||c=='C'||c=='Q'||c=='E')));
            start=c=='E';
            result+=start?'Z':char(c);
            for(int i=0;i<(start?0:c=='C'?6:c=='Q'?4:2);++i)
                result+=std::to_string(coordinate(r))+" ";
            require(result.size()<=512*1024);
        }
        require(start&&!result.empty());
        return result;
    }
    int order{},type{};
    std::map<std::string,Bytes,std::less<>> properties;
    B get(Str name,Str type,unsigned n)const{
        auto it=properties.find(name);
        require(it!=properties.end());
        B b=it->second;
        require(b.size()==12+n&&match(b,"4-tP")&&match(b.subspan(4),type)&&le(b,8)==n);
        return b.subspan(12);
    }
    J object(const char* key)const{
        auto it=properties.find(key);
        require(it!=properties.end());
        return json::Parser(text(it->second),1u<<20,32768,48).parse();
    }
    std::string draw(unsigned height)const{
        auto flags=get("flags","46IU",8);
        if(!(flags[0]&1))return {};
        auto opacity=word(get("opacity","cpOL",2),0,true);
        if(!opacity)return {};
        require(type==3&&opacity<=100&&text(get("blendMode","dnlB",4))=="mron");
        Reader origin{get("position","tPTP",16)},scale{get("backingScale","lFTP",8)};
        Reader anchor{get("anchorPoint","tPTP",16)},size{get("size","zSTP",16)};
        Reader matrix{get("transform","snrT",48)};
        for(double v:{1.,0.,0.,1.,0.,0.})require(coordinate(matrix)==v);
        auto factor=coordinate(scale);
        require(factor>0&&factor<=16);
        double x=(coordinate(origin)-coordinate(anchor)*coordinate(size))*factor;
        double y=height-(coordinate(origin)+(1-coordinate(anchor))*coordinate(size))*factor;
        auto styles=object("styles-data");
        auto& style=item(styles,1);
        for(auto key:{"s","i","S"})
            for(auto& v:json::member(style,key,Kind::array).array)require(!scalar(item(v,1),"E"));
        auto& fills=json::member(style,"f",Kind::array);
        require(fills.array.size()==1);
        auto& fill=item(fills.array[0],1);
        require(scalar(fill,"E")==1&&scalar(fill,"fT")==0&&json::member(fill,"B",Kind::string).text=="sourceOver");
        auto& color=item(json::member(fill,"c",Kind::array),1);
        auto& rgba=json::member(color,"c",Kind::array);
        require(scalar(color,"m")==2&&rgba.array.size()==4);
        std::string hex="#";
        for(unsigned i=0;i<3;++i){
            auto v=unit(float(real(item(rgba,i))));
            hex+="0123456789abcdef"[v/16];
            hex+="0123456789abcdef"[v%16];
        }
        double alpha=opacity*.01*scalar(fill,"o")*real(item(rgba,3));
        require(alpha>=0&&alpha<=1);
        auto shape=object("shape-shapeData");
        auto& paths=json::member(container(shape),"pathCodableWrappers",Kind::array);
        require(paths.array.size()==1);
        auto& shapes=json::member(container(paths.array.front()),"shapePathUnkeyedContainer",Kind::array);
        require(shapes.array.size()==1);
        auto base=&container(shapes.array.front());
        for(unsigned i=0;i<5&&base->object.contains("super");++i)base=&container(field(*base,"super"));
        require(scalar(*base,"compositingMode")==0&&scalar(*base,"isVisible")==1);
        auto& store=container(field(*base,"backingStorage"));
        require(scalar(store,"bezierPathBackingScale")==1);
        auto& curve=container(field(store,"bezierPath"));
        auto d=path(json::member(curve,"dataFromCGPath",Kind::string).text);
        return "<path transform='translate("+std::to_string(x)+" "+std::to_string(y)+")' fill='"+hex+
            "' opacity='"+std::to_string(alpha)+"' d='"+d+"'/>";
    }
};
}
Scene pixelmator_pro(Archive& a){
    unsigned width=0,height=0;
    std::map<int,ProVector> layers;
    auto catalog=a.get("metadata.info",16u<<20);
    ClipStack::tables(catalog,[&](auto& table){
        table("document_info",[&](const ClipStack::Row& r){
            if(text(r("key").bytes)!="size")return;
            auto b=r("value").bytes;
            require(!width&&b.size()==28&&match(b,"4-tPzSDB")&&le(b,8)==16&&!le(b,16)&&!le(b,24));
            width=le(b,12);height=le(b,20);geometry(width,height);
        });
        table("document_layers",[&](const ClipStack::Row& r){
            require(r.rowid&&r.rowid<=2147483647&&layers.size()<512&&!r("parent_identifier").type);
            require(layers.emplace(int(r.rowid),ProVector{r("index_at_parent").number(),r("type").number()}).second);
        });
        table("layer_info",[&](const ClipStack::Row& r){
            auto it=layers.find(r("layer_id").number());
            auto key=text(r("key").bytes);
            auto v=r("value").bytes;
            require(it!=layers.end()&&key.size()<=128&&v.size()<=1u<<20);
            require(it->second.properties.emplace(std::string(key),Bytes(v.begin(),v.end())).second);
        });
    });
    require(width&&height);
    std::map<int,std::string> ordered;
    Size budget=4u<<20;
    for(auto& [id,layer]:layers){
        auto v=layer.draw(height);
        require(v.size()<=budget);
        budget-=v.size();
        require(ordered.emplace(layer.order,std::move(v)).second);
    }
    require(budget<(4u<<20));
    auto svg="<svg width='"+std::to_string(width)+"' height='"+std::to_string(height)+"'>";
    for(auto i=ordered.rbegin();i!=ordered.rend();++i)svg+=i->second;
    svg+="</svg>";
    Scene s{{"PXD",width,height}};
    s.draw=[svg=std::move(svg)](unsigned,unsigned edge){
        Image image;
        read_svg(B{reinterpret_cast<const Byte*>(svg.data()),svg.size()},&image,edge);
        return image;
    };
    return s;
}
