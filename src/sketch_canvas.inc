// Sketch JSON files use absolute artboard positions and relative child
// frames. Resolve only page and bitmap members in the same ZIP directory.
// Unknown visible constructs invalidate a board, never omit a text layer.
struct SketchBoard {
    using J=json::Json;
    using K=J::Kind;
    static const J& field(const J& j,Str key){
        static const J empty{};
        auto it=j.object.find(key);
        return it==j.object.end()?empty:it->second;
    }
    static bool flag(const J& j,Str key,bool fallback=false){
        auto& f=field(j,key);
        if(f.kind==K::null_value)return fallback;
        require(f.kind==K::boolean);
        return f.boolean;
    }
    static double scalar(const J& j,Str key,double fallback=0){
        auto& f=field(j,key);
        if(f.kind==K::null_value)return fallback;
        require(f.kind==K::number);
        return number<double>(f.text);
    }
    static double fraction(const J& j,Str key,double fallback=1){
        auto v=scalar(j,key,fallback);
        require(v>=0&&v<=1);
        return v;
    }
    static std::array<Byte,4> color(const J& v){
        require(v.kind==K::object);
        return {unit(float(fraction(v,"blue",0))),unit(float(fraction(v,"green",0))),
                unit(float(fraction(v,"red",0))),unit(float(fraction(v,"alpha")))};
    }
    static std::string reference(const J& item,Str dir){
        auto ref=json::member(item,"_ref",K::string).text;
        require(ref.size()<=512&&ref.starts_with(dir)&&ref.find("..")==Str::npos&&
                ref.find_first_of("\\:")==Str::npos);
        return ref;
    }
    struct Mark {
        double x,y,w,h;
        std::array<Byte,4> fill{};
        unsigned opacity=255;
        bool oval{};
        Blend mode=Blend::normal;
        std::string bitmap;
    };
    unsigned width{},height{};
    std::vector<Mark> marks;
    void add(const J& j,double x,double y,unsigned depth){
        if(!flag(j,"isVisible",true))return;
        auto& type=json::member(j,"_class",K::string).text;
        if(type=="slice")return;
        require(depth<=12&&!flag(j,"hasClippingMask")&&!flag(j,"isFlippedHorizontal")&&
                !flag(j,"isFlippedVertical")&&!scalar(j,"rotation"));
        auto& frame=json::member(j,"frame",K::object);
        x+=scalar(frame,"x");y+=scalar(frame,"y");
        const auto& style=field(j,"style");
        const auto& context=field(style,"contextSettings");
        double opacity=fraction(context,"opacity");
        if(!opacity)return;
        for(auto key:{"shadows","innerShadows","borders"})
            for(auto& v:field(style,key).array)require(!flag(v,"isEnabled",true));
        require(!flag(field(style,"blur"),"isEnabled"));
        if(type=="group"){
            require(opacity==1&&!scalar(context,"blendMode"));
            for(auto& c:json::member(j,"layers",K::array).array)add(c,x,y,depth+1);
            return;
        }
        Mark m{x,y,scalar(frame,"width"),scalar(frame,"height")};
        require(m.w>0&&m.h>0&&marks.size()<1024);
        m.opacity=unit(float(opacity));
        const auto blendMode=scalar(context,"blendMode");
        constexpr Blend modes[]{Blend::normal,Blend::darken,Blend::multiply,Blend::burn,
            Blend::lighten,Blend::screen,Blend::dodge,Blend::overlay,Blend::soft,
            Blend::hard,Blend::difference,Blend::exclusion,Blend::hue,Blend::saturation,
            Blend::color,Blend::luminosity};
        require(blendMode>=0&&blendMode<std::size(modes)&&blendMode==int(blendMode));
        m.mode=modes[unsigned(blendMode)];
        if(type=="bitmap"){
            m.bitmap=reference(field(j,"image"),"images/");
            for(auto& v:field(style,"fills").array)require(!flag(v,"isEnabled",true));
            marks.push_back(std::move(m));
        }else{
            m.oval=type=="oval";
            require(m.oval||(type=="rectangle"&&!scalar(j,"fixedRadius")));
            if(!m.oval)for(auto& p:field(j,"points").array)require(!scalar(p,"cornerRadius"));
            for(auto& fill:field(style,"fills").array){
                if(!flag(fill,"isEnabled",true))continue;
                require(!scalar(fill,"fillType")&&marks.size()<1024);
                m.fill=color(field(fill,"color"));
                marks.push_back(m);
            }
        }
    }
    explicit SketchBoard(const J& board){
        auto& f=json::member(board,"frame",K::object);
        auto w=scalar(f,"width"),h=scalar(f,"height");
        require(w>=1&&h>=1&&w==int(w)&&h==int(h));
        width=unsigned(w);height=unsigned(h);geometry(width,height);
        if(flag(board,"hasBackgroundColor"))
            marks.push_back({0,0,w,h,color(field(board,"backgroundColor"))});
        for(auto& j:json::member(board,"layers",K::array).array)add(j,0,0,0);
        require(!marks.empty());
    }
    Image draw(Archive& a,unsigned edge)const{
        Canvas dst(width,height,edge);
        Budget cost;
        for(const auto& m:marks){
            Image bitmap;
            if(!m.bitmap.empty()){
                auto b=a.get(m.bitmap,32u<<20);
                if(has_png_signature(b)){
                    cost.use(dword(b,16),dword(b,20));
                    bitmap=png(b,0);
                }else{
                    require(match(b,Str("\xff\xd8\xff",3)));
                    bitmap=decode_jpeg(b);
                    cost.use(bitmap.width,bitmap.height);
                }
            }
            int left=int(std::floor(m.x)),top=int(std::floor(m.y));
            unsigned w=unsigned(std::ceil(m.x+m.w)-left),h=unsigned(std::ceil(m.y+m.h)-top);
            cost.use(w,h);
            dst.visit(left,top,w,h,[&](Byte* out,unsigned u,unsigned v){
                double x=left+int(u)-m.x,y=top+int(v)-m.y;
                auto c=m.fill;
                if(!m.bitmap.empty()){
                    auto i=unsigned(std::clamp((x+.5)/m.w,0.,1.)*(bitmap.width));
                    auto j=unsigned(std::clamp((y+.5)/m.h,0.,1.)*(bitmap.height));
                    auto pos=Size(std::min(j,bitmap.height-1))*bitmap.width+std::min(i,bitmap.width-1);
                    std::copy_n(bitmap.pixels.data()+4*pos,4,c.data());
                }
                double aa=1;
                if(m.oval){
                    unsigned inside=0;
                    for(unsigned j=0;j<4;++j)for(unsigned i=0;i<4;++i){
                        auto dx=2*(x+(i+.5)/4)/m.w-1,dy=2*(y+(j+.5)/4)/m.h-1;
                        inside+=dx*dx+dy*dy<=1;
                    }
                    aa=inside/16.;
                }else{
                    auto cover=[](double a,double size){return std::max(0.,std::min(a+1,size)-std::max(0.,a));};
                    aa=cover(x,m.w)*cover(y,m.h);
                }
                dst.paint(out,c.data(),unsigned(m.opacity*aa+.5),m.mode);
            });
        }
        return std::move(dst.image);
    }
};
Scene sketch_canvas(std::shared_ptr<Archive> a){
    auto parse=[&](Str key){
        auto data=a->get(key,2u<<20);
        return json::Parser(text(data),2u<<20).parse();
    };
    using K=json::Json::Kind;
    auto doc=parse("document.json");
    auto& pages=json::member(doc,"pages",K::array).array;
    auto index=SketchBoard::scalar(doc,"currentPageIndex");
    require(index>=0&&index==int(index)&&index<double(pages.size()));
    auto name=SketchBoard::reference(pages[unsigned(index)],"pages/");
    auto page=parse(name.ends_with(".json")?name:name+".json");
    require(json::member(page,"_class",K::string).text=="page");
    std::vector<SketchBoard> boards;
    for(auto& j:json::member(page,"layers",K::array).array){
        if(!SketchBoard::flag(j,"isVisible",true))continue;
        if(json::member(j,"_class",K::string).text!="artboard")continue;
        require(boards.size()<256);
        boards.emplace_back(j);
    }
    require(!boards.empty());
    Scene s{{"Sketch",boards.front().width,boards.front().height}};
    s.pages=unsigned(boards.size());
    s.draw=[a,boards=std::move(boards)](unsigned pageIndex,unsigned edge){
        require(pageIndex<boards.size());
        auto local=*a;
        return boards[pageIndex].draw(local,edge);
    };
    return s;
}
