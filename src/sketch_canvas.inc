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
        double radius{},angle{};
        bool motion{};
        double corner{},stroke{},outside{};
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
        for(auto key:{"shadows","innerShadows"})
            for(auto& v:field(style,key).array)require(!flag(v,"isEnabled",true));
        const auto& blur=field(style,"blur");
        const bool filtered=flag(blur,"isEnabled");
        require(!filtered||type=="bitmap");
        const auto& borders=field(style,"borders").array;
        if(type=="bitmap"||type=="group")
            for(auto& border:borders)require(!flag(border,"isEnabled",true));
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
            if(filtered){
                auto kind=scalar(blur,"type");
                require((kind==0||kind==1)&&scalar(blur,"saturation",1)==1);
                m.motion=kind==1;
                m.radius=scalar(blur,"radius");
                m.angle=scalar(blur,"motionAngle");
                require(m.radius>=0&&m.radius<=64);
            }
            for(auto& v:field(style,"fills").array)require(!flag(v,"isEnabled",true));
            marks.push_back(std::move(m));
        }else{
            m.oval=type=="oval";
            require(m.oval||type=="rectangle");
            if(!m.oval){
                m.corner=scalar(j,"fixedRadius");
                auto& points=field(j,"points").array;
                if(!points.empty()){
                    auto r=scalar(points.front(),"cornerRadius");
                    for(auto& p:points)require(scalar(p,"cornerRadius")==r);
                    if(r)m.corner=r;
                }
                require(m.corner>=0);
                m.corner=std::min(m.corner,std::min(m.w,m.h)*.5);
            }
            for(auto& fill:field(style,"fills").array){
                if(!flag(fill,"isEnabled",true))continue;
                require(!scalar(fill,"fillType")&&marks.size()<1024);
                m.fill=color(field(fill,"color"));
                marks.push_back(m);
            }
            for(auto& v:borders){
                if(!flag(v,"isEnabled",true))continue;
                require(!scalar(v,"fillType")&&marks.size()<1024&&
                        field(field(style,"borderOptions"),"dashPattern").array.empty());
                auto pos=scalar(v,"position");
                require(pos==0||pos==1||pos==2);
                m.stroke=scalar(v,"thickness");
                require(m.stroke>0&&m.stroke<=4096);
                m.outside=pos==1?0:pos==2?m.stroke:m.stroke*.5;
                m.fill=color(field(v,"color"));
                marks.push_back(m);
            }
        }
    }
    explicit SketchBoard(const J& board,bool freePage=false){
        if(freePage){
            for(auto& j:json::member(board,"layers",K::array).array)add(j,0,0,0);
            require(!marks.empty());
            double l=1e8,t=1e8,r=-1e8,b=-1e8;
            for(auto& m:marks){
                l=std::min(l,std::floor(m.x-m.outside));t=std::min(t,std::floor(m.y-m.outside));
                r=std::max(r,std::ceil(m.x+m.w+m.outside));b=std::max(b,std::ceil(m.y+m.h+m.outside));
            }
            require(r>l&&b>t&&r-l<=100000&&b-t<=100000);
            for(auto& m:marks){m.x-=l;m.y-=t;}
            width=unsigned(r-l);height=unsigned(b-t);geometry(width,height);
            return;
        }
        auto& f=json::member(board,"frame",K::object);
        auto w=scalar(f,"width"),h=scalar(f,"height");
        require(w>=1&&h>=1&&w==int(w)&&h==int(h));
        width=unsigned(w);height=unsigned(h);geometry(width,height);
        if(flag(board,"hasBackgroundColor"))
            marks.push_back({0,0,w,h,color(field(board,"backgroundColor"))});
        for(auto& j:json::member(board,"layers",K::array).array)add(j,0,0,0);
        require(!marks.empty());
    }
    // Blur transparent pixels in premultiplied space. Keep the halo
    // outside the source rectangle and clip only against the artboard.
    static int filter(Image& image,const Mark& m,Size& budget){
        if(!m.radius)return 0;
        require(m.w==image.width&&m.h==image.height);
        using Color=std::array<double,4>;
        int radius=int(std::ceil(m.motion?m.radius:1.5*m.radius));
        auto w=image.width+2*radius,h=image.height+2*radius;
        Size cost=Size(w)*h*(2*radius+1);
        require(Size(w)*h<=(3u<<20)&&cost<=budget);
        budget-=cost;
        std::vector<Color> pixels(Size(w)*h);
        for(unsigned y=0;y<image.height;++y)for(unsigned x=0;x<image.width;++x){
            auto src=image.pixels.data()+4*(Size(y)*image.width+x);
            auto& pixel=pixels[Size(y+radius)*w+x+radius];
            for(unsigned k=0;k<3;++k)pixel[k]=src[k]*src[3];
            pixel[3]=src[3];
        }
        auto pass=[&](double dx,double dy){
            std::vector<Color> out(pixels.size());
            double total=0;
            for(int step=-radius;step<=radius;++step){
                double weight=m.motion||!step?1.:std::exp(-2.*step*step/(m.radius*m.radius));
                total+=weight;
                double x=step*dx,y=step*dy;
                int u=int(std::floor(x)),v=int(std::floor(y));
                for(int i=0;i<=1;++i)for(int j=0;j<=1;++j){
                    double a=weight*(1-std::abs(x-u-i))*(1-std::abs(y-v-j));
                    if(a<=0)continue;
                    int ox=u+i,oy=v+j;
                    for(int row=std::max(0,-oy);row<std::min(int(h),int(h)-oy);++row){
                        auto src=pixels.data()+Size(row+oy)*w;
                        auto dst=out.data()+Size(row)*w;
                        for(int col=std::max(0,-ox);col<std::min(int(w),int(w)-ox);++col)
                            for(unsigned k=0;k<4;++k)dst[col][k]+=a*src[col+ox][k];
                    }
                }
            }
            for(auto& p:out)for(auto& c:p)c/=total;
            pixels.swap(out);
        };
        if(m.motion){
            double angle=m.angle*3.141592653589793/180;
            pass(std::cos(angle),std::sin(angle));
        }else{pass(1,0);pass(0,1);}
        image={w,h,Bytes(Size(w)*h*4)};
        for(Size i=0;i<pixels.size();++i){
            auto& p=pixels[i];
            auto d=image.pixels.data()+4*i;
            d[3]=Byte(std::clamp(p[3]+.5,0.,255.));
            if(d[3])for(unsigned k=0;k<3;++k)d[k]=Byte(std::clamp(p[k]/p[3]+.5,0.,255.));
        }
        return radius;
    }
    Image draw(Archive& a,unsigned edge)const{
        Canvas dst(width,height,edge);
        Budget cost;
        Size filterBudget=64u<<20;
        for(auto m:marks){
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
                auto extra=filter(bitmap,m,filterBudget);
                m.x-=extra;m.y-=extra;m.w+=2*extra;m.h+=2*extra;
            }
            int left=int(std::floor(m.x-m.outside)),top=int(std::floor(m.y-m.outside));
            unsigned w=unsigned(std::ceil(m.x+m.w+m.outside)-left),h=unsigned(std::ceil(m.y+m.h+m.outside)-top);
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
                if(m.oval||m.corner||m.stroke){
                    auto contains=[&](double u,double v,double expand){
                        double dx=std::abs(u-m.w*.5),dy=std::abs(v-m.h*.5);
                        double a=m.w*.5+expand,b=m.h*.5+expand;
                        if(dx>a||dy>b||a<=0||b<=0)return false;
                        if(m.oval)return dx*dx/(a*a)+dy*dy/(b*b)<=1;
                        auto radius=m.corner?std::max(0.,m.corner+expand):0.;
                        dx=std::max(0.,dx-a+radius);dy=std::max(0.,dy-b+radius);
                        return dx*dx+dy*dy<=radius*radius;
                    };
                    unsigned inside=0;
                    for(unsigned j=0;j<4;++j)for(unsigned i=0;i<4;++i){
                        auto px=x+(i+.5)/4,py=y+(j+.5)/4;
                        inside+=contains(px,py,m.outside)&&(!m.stroke||!contains(px,py,m.outside-m.stroke));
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
        return json::Parser(text(data),2u<<20,98304,48).parse();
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
    if(boards.empty())boards.emplace_back(page,true);
    Scene s{{"Sketch",boards.front().width,boards.front().height}};
    s.pages=unsigned(boards.size());
    s.draw=[a,boards=std::move(boards)](unsigned pageIndex,unsigned edge){
        require(pageIndex<boards.size());
        auto local=*a;
        return boards[pageIndex].draw(local,edge);
    };
    return s;
}
