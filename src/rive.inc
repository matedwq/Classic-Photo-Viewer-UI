// RIVE 7 preview. The native rasterizer receives generated geometry, escaped
// text and numeric handles to local images. No asset name becomes a path.
namespace cpv::scene::rive {
struct Object {
    unsigned kind{};
    std::map<unsigned,double> fields;
    std::vector<unsigned> children;
    std::shared_ptr<const std::string> label;
    double get(unsigned key,double fallback=0) const {
        auto it=fields.find(key);
        return it==fields.end()?fallback:it->second;
    }
    unsigned id(unsigned key,unsigned fallback=0)const{
        double v=get(key,fallback);
        require(v>=0&&v<=4294967295.&&v==std::floor(v));
        return unsigned(v);
    }
};
struct Reader {
    B bytes;
    size_t pos=4,properties{};
    std::map<unsigned,unsigned> toc;
    struct Asset {unsigned kind; B blob;};
    std::vector<Asset> assets;
    bool contents{};
    unsigned characters{};
    unsigned var(){
        unsigned v=0;
        for(unsigned shift=0;shift<=28;shift+=7){
            require(pos<bytes.size());
            unsigned byte=bytes[pos++];
            require(shift<28||byte<16);
            v|=(byte&127)<<shift;
            if(byte<128)return v;
        }
        throw std::runtime_error("Invalid Rive integer");
    }
    unsigned word(){auto v=le(bytes,pos,4);pos+=4;return v;}
    void header(){
        require(bytes.size()<=64u<<20&&var()==7);
        var();var();
        std::vector<unsigned> ids;
        for(unsigned k;(k=var());){
            require(ids.size()<8192);
            ids.push_back(k);
        }
        unsigned bits{};
        for(unsigned i=0;i<ids.size();++i){
            if(i%4==0)bits=word();
            require(toc.emplace(ids[i],bits&3).second);
            bits>>=2;
        }
    }
    unsigned wire(unsigned k)const{
        if(auto it=toc.find(k);it!=toc.end())return it->second;
        switch(k){
        case 4:case 55:case 138:case 203:case 212:case 246:case 268:case 280:
        case 359:case 362:case 582:case 588:case 911:case 920:case 1126:case 1128:return 1;
        case 37:case 38:case 88:return 3;
        case 20:case 21:case 24:case 25:case 26:case 31:case 33:case 34:case 35:
        case 39:case 42:case 46:case 47:case 58:case 70:case 114:case 115:case 116:
        case 123:case 124:case 126:case 127:case 140:case 161:case 162:case 163:
        case 202:case 663:case 664:case 172:case 177:case 182:case 183:case 184:case 199:case 200:case 243:
        case 274:case 285:case 286:case 363:case 366:case 367:case 370:case 371:
        case 380:case 381:case 390:case 498:case 499:case 523:case 524:case 592:
        case 690:case 692:case 706:case 707:case 864:case 865:case 907:case 908:
        case 975:case 976:case 1040:case 1041:return 2;
        default:
            if((k>=7&&k<=18)||(k>=63&&k<=66)||(k>=79&&k<=87)||(k>=89&&k<=91)||
               (k>=96&&k<=101)||(k>=104&&k<=109)||(k>=337&&k<=340)||(k>=498&&k<=519)||(k>=1057&&k<=1058)||k==1066||k==1067||(k>=640&&k<=645)||
               (k>=806&&k<=811)||(k>=1103&&k<=1107))return 2;
            return 0;
        }
    }
    Object read(unsigned type){
        Object obj{type};
        // FileAssetContents belongs to the preceding file asset. Count
        // non-images as well so their ordinals cannot alias a bitmap.
        if(type==105||type==141||type==406||type==529){
            require(assets.size()<4096);
            assets.push_back({type,{}});
            contents=true;
        }else if(type!=106)contents=false;
        for(unsigned k;(k=var());){
            require(++properties<=500000&&obj.fields.size()<512);
            double v{};
            switch(wire(k)){
            case 0:v=var();break;
            case 1:{
                auto n=var();require(n<=bytes.size()-pos);
                if(type==106&&k==212&&contents)assets.back().blob=bytes.subspan(pos,n);
                if(type==135&&k==268&&n){
                    require(n<=8192&&characters+n<=65536);
                    characters+=n;
                    obj.label=std::make_shared<const std::string>(
                        reinterpret_cast<const char*>(bytes.data()+pos),n);
                }
                pos+=n;continue;
            }
            case 2:v=std::bit_cast<float>(word());require(std::isfinite(v));break;
            default:v=word();break;
            }
            obj.fields[k]=v;
        }
        if(type==106)contents=false;
        return obj;
    }
};
struct Key {unsigned frame,interp,curve;double value;};
struct Track {
    unsigned target,property;
    std::vector<Key> keys;
    bool color{};
    double value(const std::vector<Object>& objects,unsigned frame)const{
        auto it=std::upper_bound(keys.begin(),keys.end(),frame,
                                 [](unsigned t,const Key& k){return t<k.frame;});
        if(it==keys.begin())return it->value;
        const auto& a=it[-1];
        if(it==keys.end()||!a.interp||frame==a.frame)return a.value;
        double u=double(frame-a.frame)/(it->frame-a.frame);
        if(a.interp==2&&a.curve<objects.size()){
            auto& c=objects[a.curve];
            unsigned k=c.kind==163?337:63;
            auto cubic=[](double t,double x,double y){
                double r=1-t;
                return t*(3*r*(r*x+t*y)+t*t);
            };
            double lo=0,hi=1;
            for(unsigned j=0;j<20;++j){
                double m=(lo+hi)*.5;
                if(cubic(m,c.get(k),c.get(k+2,1))<u)lo=m;else hi=m;
            }
            u=cubic((lo+hi)*.5,c.get(k+1),c.get(k+3,1));
        }
        if(!color)return a.value+(it->value-a.value)*u;
        unsigned v=0;
        for(unsigned shift=0;shift<32;shift+=8){
            double x=(unsigned(a.value)>>shift)&255,y=(unsigned(it->value)>>shift)&255;
            v|=unsigned(std::clamp(x+(y-x)*u+.5,0.,255.))<<shift;
        }
        return v;
    }
};
using String=std::string;
static String num(double x){
    require(std::isfinite(x)&&std::abs(x)<=1e7);
    char buf[40];
    auto r=std::to_chars(buf,buf+sizeof(buf),x,std::chars_format::general,10);
    require(r.ec==std::errc{});
    return String(buf,r.ptr);
}
static String xy(double x,double y){return num(x)+" "+num(y);}
static String group(const Object& n){
    return "<g transform=\"translate("+xy(n.get(13),n.get(14))+") rotate("+num(n.get(15)*57.29577951308232)+
        ") scale("+xy(n.get(16,1),n.get(17,1))+")\" opacity=\""+num(std::clamp(n.get(18,1),0.,1.))+"\">";
}
static String paint(unsigned rgba,String name){
    String s(6, '0');
    for(unsigned i=0;i<6;++i)s[5-i]="0123456789abcdef"[(rgba>>(4*i))&15];
    return " "+name+"=\"#"+s+"\" "+name+"-opacity=\""+num((rgba>>24)/255.)+"\"";
}
// A keyframe changes a small subset of a board. Share all unchanged
// geometry and styles with the immutable movie, including during seeks.
struct Sample {
    const std::vector<Object>& base;
    std::vector<std::unique_ptr<Object>> changes;
    size_t size()const{return base.size();}
    const Object& operator[](size_t i)const{
        return !changes.empty()&&changes[i]?*changes[i]:base[i];
    }
};
struct Canvas {
    const Sample& objects;
    String xml;
    const std::map<unsigned,Image>& rasters;
    unsigned shapes{},gradients{},characters{};
    void label(const Object& n){
        double x=0,y=0;
        for(auto id:n.children){
            auto& run=objects[id];
            if(run.kind!=135||!run.label)continue;
            unsigned ref=run.id(272,~0u);
            if(ref>=objects.size()||objects[ref].kind!=137)continue;
            auto& face=objects[ref];
            auto attrs=style(face);
            if(attrs==" fill=\"none\"")continue;
            double size=face.get(274,12);
            require(size>0&&size<=2048&&characters+run.label->size()<=65536);
            characters+=unsigned(run.label->size());
            String line;
            auto emit=[&]{
                if(line.empty())return;
                xml+="<text x='"+
                    num(x)+"' y='"+num(y+size)+"' font-size='"+num(size)+"'"+attrs+">"+line+"</text>";
                line.clear();++shapes;
            };
            unsigned columns=0;
            for(unsigned char c:*run.label){
                if(c=='\n'){emit();x=0;columns=0;y+=size*1.2;continue;}
                if(c<32)continue;
                if(c=='&')line+="&amp;";
                else if(c=='<')line+="&lt;";
                else if(c=='>')line+="&gt;";
                else line+=char(c);
                if((c&192)!=128)++columns;
            }
            emit();x+=size*.6*columns;
            require(xml.size()<=(8u<<20));
        }
    }
    String path(const Object& p)const{
        struct Point {double x,y,ix,iy,ox,oy;};
        std::vector<Point> pts;
        for(unsigned i:p.children){
            const auto& v=objects[i];
            if(v.kind!=5&&v.kind!=6&&v.kind!=34&&v.kind!=35)continue;
            double x=v.get(24),y=v.get(25),a=0,b=0,l=0,r=0;
            if(v.kind==6){a=v.get(84);l=v.get(85);b=v.get(86);r=v.get(87);}
            if(v.kind==34||v.kind==35){
                b=v.get(v.kind==34?79:82);a=b+3.141592653589793;
                l=v.get(v.kind==34?80:83);r=v.get(v.kind==34?81:83);
            }
            pts.push_back({x,y,x+l*std::cos(a),y+l*std::sin(a),x+r*std::cos(b),y+r*std::sin(b)});
        }
        if(pts.size()<2)return {};
        String d="M"+xy(pts[0].x,pts[0].y);
        bool closed=p.get(32)!=0;
        for(size_t i=1;i<pts.size()+closed;++i){
            auto& a=pts[i-1];auto& b=pts[i%pts.size()];
            if(a.ox==a.x&&a.oy==a.y&&b.ix==b.x&&b.iy==b.y)d+="L";
            else d+="C"+xy(a.ox,a.oy)+" "+xy(b.ix,b.iy)+" ";
            d+=xy(b.x,b.y);
        }
        if(closed)d+="Z";
        return "<path d=\""+d+"\"/>";
    }
    String style(const Object& n){
        String fill=" fill=\"none\"",stroke;
        for(unsigned i:n.children){
            const auto& p=objects[i];bool line=p.kind==24;
            if((p.kind!=20&&!line)||!p.get(41,1))continue;
            for(unsigned j:p.children){
                auto& color=objects[j];
                String name=line?"stroke":"fill",attr;
                if(color.kind==18)attr=paint(color.id(37,0xff666666u),name);
                else if(color.kind==22||color.kind==17){
                    bool radial=color.kind==17;
                    String tag=radial?"radialGradient":"linearGradient",id="r"+std::to_string(++gradients);
                    double x=color.get(42),y=color.get(33),u=color.get(34),v=color.get(35);
                    xml+="<defs><"+tag+" id=\""+id+"\" gradientUnits=\"userSpaceOnUse\" ";
                    if(radial)xml+="cx=\""+num(x)+"\" cy=\""+num(y)+"\" r=\""+num(std::hypot(u-x,v-y))+"\">";
                    else xml+="x1=\""+num(x)+"\" y1=\""+num(y)+"\" x2=\""+num(u)+"\" y2=\""+num(v)+"\">";
                    for(unsigned s:color.children)if(auto& stop=objects[s];stop.kind==19){
                        auto attrs=paint(stop.id(38,0xff000000),"stop");
                        attrs.replace(1,4,"stop-color");
                        xml+="<stop offset=\""+num(stop.get(39))+"\""+attrs+"/>";
                    }
                    xml+="</"+tag+"></defs>";
                    attr=" "+name+"=\"url(#"+id+")\" "+name+"-opacity=\""+num(color.get(46,1))+"\"";
                }else continue;
                if(line){
                stroke=attr+" stroke-width=\""+num(p.get(47,1))+"\"";
                if(p.get(48)==1)stroke+=" stroke-linecap=\"round\"";
                else if(p.get(48)==2)stroke+=" stroke-linecap=\"square\"";
                if(p.get(49)==1)stroke+=" stroke-linejoin=\"round\"";
                else if(p.get(49)==2)stroke+=" stroke-linejoin=\"bevel\"";
            }
                else fill=attr+(p.get(40)?" fill-rule=\"evenodd\"":"");
            }
        }
        return fill+stroke;
    }
    void draw(unsigned index,unsigned depth){
        require(depth<64&&xml.size()<8u<<20);
        const auto& n=objects[index];
        if(index&&n.kind!=1)xml+=group(n);
        if(n.kind==134)label(n);
        if(n.kind==100){
            auto id=n.id(206,~0u);
            if(auto it=rasters.find(id);it!=rasters.end()){
                auto& im=it->second;
                xml+="<image href='#local"+std::to_string(id)+"' x='"+num(-double(im.width)*n.get(380,.5))+
                    "' y='"+num(-double(im.height)*n.get(381,.5))+"' width='"+num(im.width)+
                    "' height='"+num(im.height)+"'/>";
                ++shapes;
            }
        }
        if(n.kind==1||n.kind==3||n.kind==409){
            String attrs=style(n);
            if(n.kind!=3){
                double w=n.get(7),h=n.get(8);
                if(attrs!=" fill=\"none\""&&w>0&&h>0){
                    xml+="<rect width=\""+num(w)+"\" height=\""+num(h)+"\""+attrs+"/>";
                    if(index)++shapes; // a root background alone is not a poster
                }
                if(n.kind==1)xml+="<g transform=\"translate("+xy(n.get(11)*w,n.get(12)*h)+")\">";
            }else{
                xml+="<g"+attrs+">";
                for(unsigned i:n.children){
                    auto& p=objects[i];
                    String geom;
                    if(p.kind==16)geom=path(p);
                    else if(p.kind==4||p.kind==7||p.kind==8||p.kind==51||p.kind==52){
                        double w=p.get(20),h=p.get(21);
                        if(w<=0||h<=0)continue;
                        double x=-w*p.get(123,.5),y=-h*p.get(124,.5);
                        if(p.kind==7)geom="<rect x=\""+num(x)+"\" y=\""+num(y)+"\" width=\""+num(w)+
                            "\" height=\""+num(h)+"\" rx=\""+num(p.get(31))+"\"/>";
                        else if(p.kind==4)geom="<ellipse cx=\""+num(x+w*.5)+"\" cy=\""+num(y+h*.5)+
                            "\" rx=\""+num(w*.5)+"\" ry=\""+num(h*.5)+"\"/>";
                        else{
                            unsigned count=p.kind==8?3:p.id(125,5);require(count>=3&&count<=256);
                            if(p.kind==52)count*=2;
                            geom="<polygon points=\"";
                            for(unsigned j=0;j<count;++j){
                                double t=6.283185307179586*j/count,r=(p.kind==52&&j%2)?p.get(127,.5):1;
                                geom+=xy(x+w*.5*(1+r*std::sin(t)),y+h*.5*(1-r*std::cos(t)))+" ";
                            }
                            geom+="\"/>";
                        }
                    }
                    if(!geom.empty()&&attrs!=" fill=\"none\""){
                        xml+=group(p)+geom+"</g>";++shapes;
                        require(xml.size()<=8u<<20);
                    }
                }
                xml+="</g>";
            }
        }
        for(unsigned i:n.children){
            auto kind=objects[i].kind;
            if(n.kind==147&&n.id(296,~0u)!=i)continue;
            if(kind==1&&n.kind==452){
                double w=objects[i].get(7),h=objects[i].get(8);
                double sx=n.get(663,w)/w,sy=n.get(664,h)/h;
                xml+="<g transform=\"scale("+xy(sx,sy)+")\">";
                draw(i,depth+1);xml+="</g>";
            }else if(kind==1||kind==2||kind==3||kind==100||kind==134||kind==409||kind==147||kind==92||kind==451||kind==452)
                draw(i,depth+1);
        }
        xml+="</g>";
    }
};
struct Board {
    std::vector<Object> objects;
    std::vector<Track> tracks;
    unsigned width{},height{},start{},end{},loop{};
    double rate{};
    bool reverse{};
    void load(Reader& r){
        Object timeline;
        unsigned target=0,property=0;
        bool tail=false;
        for(unsigned count=0;r.pos<r.bytes.size();++count){
            require(count<100000);
            auto boundary=r.pos;
            unsigned type=r.var();
            if(!objects.empty()&&type==1){r.pos=boundary;break;}
            auto o=r.read(type);
            if(!objects.empty()&&(type==53||(type==31&&timeline.kind)))tail=true;
            if(tail)continue;
            if(objects.empty()&&type!=1)continue;
            if(type==447||type==446||type==643)continue; // attached bindings have no component ID
            if(type==31){timeline=std::move(o);continue;}
            if(!timeline.kind){
                require(objects.size()<50000);
                objects.push_back(std::move(o));continue;
            }
            if(type==25){target=o.id(51);property=0;}
            if(type==26){
                property=o.id(53);
                if(target<objects.size()&&property)tracks.push_back({target,property});
            }
            if((type==30||type==37||type==84||type==450||type==50)&&target<objects.size()&&property){
                auto& track=tracks.back();
                auto t=o.id(67);
                require(track.keys.empty()||(track.keys.back().frame<=t&&track.color==(type==37)));
                track.color=type==37;
                double v=track.color?o.id(88):o.get(type==84?181:type==450?631:type==50?122:70);
                const bool discrete=type==50||type==84;
                track.keys.push_back({t,discrete?0u:o.id(68,1),o.id(69,~0u),v});
            }
        }
        require(!objects.empty());
        double w=objects[0].get(7),h=objects[0].get(8);
        require(w>0&&h>0&&w<=65536&&h<=65536);
        width=unsigned(std::ceil(w));height=unsigned(std::ceil(h));
        dimensions(width,height);
        for(unsigned i=1;i<objects.size();++i){
            auto parent=objects[i].id(5);
            if(parent<objects.size())objects[parent].children.push_back(i);
        }
        std::erase_if(tracks,[](auto& a){return a.keys.empty();});
        unsigned fps=timeline.id(56,60),length=timeline.id(57,60);
        double speed=timeline.get(58,1);
        reverse=speed<0;
        rate=fps*std::abs(speed);loop=timeline.id(59);
        start=timeline.get(62)?timeline.id(60):0;
        end=timeline.get(62)?timeline.id(61,length):length;
        require(start<=end&&end<=length&&length<=200000&&loop<=2);
        if(tracks.empty()||!speed||start==end){end=start;loop=0;rate=0;}
        else require(rate>=.1&&rate<=1000);
    }
};
// Expand only referenced artboards. Each instance owns a distinct set of
// component IDs and samples its own clock, even for a repeated source.
struct Movie:Board {
    struct Clock {
        unsigned first,last,from,to,loop;
        bool reverse;
        double rate,position;
        unsigned remap;
    };
    std::vector<Clock> clocks;
    size_t allocated{};
    std::map<unsigned,Image> rasters;
    void images(const Reader& r){
        size_t budget=16u<<20,bytes=32u<<20;
        std::vector<bool> attempted(r.assets.size());
        for(auto& o:objects){
            if(o.kind!=100)continue;
            auto id=o.id(206,~0u);
            if(id>=r.assets.size()||attempted[id])continue;
            attempted[id]=true;
            auto [kind,b]=r.assets[id];
            if(kind!=105||b.empty()||b.size()>bytes)continue;
            bytes-=b.size();
            // Never dispatch local assets to a recursive document decoder.
            Image image;
            try{
                if(has_png_signature(b)){
                    auto w=pro::dword(b,16),h=pro::dword(b,20);
                    require(std::uint64_t(w)*h<=budget);
                    image=decode_png(b);
                }else if(has_webp_signature(b)){
                    auto info=parse_webp(b);
                    require(!info.animated&&info.frames.size()==1&&std::uint64_t(info.width)*info.height<=budget);
                    image=decode_webp_frame(b,info.frames.front());
                }else if(b.size()>4&&b[0]==255&&b[1]==216){
                    // Bound the dimensions before invoking the JPEG decoder.
                    pro::Reader header{b.subspan(2)};
                    for(;;){
                        require(header.byte()==255);
                        auto marker=header.byte();
                        while(marker==255)marker=header.byte();
                        auto v=header.u16();require(v>=2);
                        auto segment=header.take(v-2);
                        if(marker>=192&&marker<=194){
                            auto h=pro::word(segment,1),w=pro::word(segment,3);
                            require(w&&h&&std::uint64_t(w)*h<=budget);
                            break;
                        }
                        require(marker!=218&&marker!=217);
                    }
                    image=decode_jpeg(b);
                }else continue;
            }catch(const std::runtime_error&){continue;}
            auto area=size_t(image.width)*image.height;
            require(area&&area<=budget);
            budget-=area;
            rasters.emplace(id,std::move(image));
        }
    }
    void attach(const std::vector<Board>& boards,std::vector<bool>& active,unsigned which,
                unsigned parent,unsigned depth,double speed,unsigned remap,double position){
        require(which<boards.size()&&!active[which]&&depth<24);
        const Board& source=boards[which];
        unsigned base=unsigned(objects.size()),first=unsigned(tracks.size());
        require(base+source.objects.size()<=50000&&first+source.tracks.size()<=50000);
        active[which]=true;
        if(depth)objects[parent].children.push_back(base);
        for(auto& o:source.objects){
            allocated+=1+o.fields.size()+o.children.size();
            require(allocated<=1000000);
            auto& copy=objects.emplace_back(o);
            for(auto& i:copy.children)i+=base;
            if(o.kind==147&&o.fields.contains(296))copy.fields[296]+=base;
            if(o.kind==135&&o.fields.contains(272))copy.fields[272]+=base;
        }
        for(auto& a:source.tracks){
            allocated+=a.keys.size();
            require(allocated<=1000000);
            auto& copy=tracks.emplace_back(a);
            copy.target+=base;
            for(auto& k:copy.keys){
                if(k.curve<source.objects.size())k.curve+=base;
                else k.curve=~0u;
                if(a.property==296)k.value+=base;
            }
        }
        const auto last=unsigned(tracks.size());
        require(std::isfinite(speed)&&std::abs(speed)<=1000);
        clocks.push_back({first,last,source.start,source.end,source.loop,source.reverse!=(speed<0),
                          source.rate*std::abs(speed),position,remap});
        if(!rate&&source.rate&&speed){
            start=source.start;end=source.end;loop=source.loop;reverse=false;
            rate=std::clamp(source.rate*std::abs(speed),.1,1000.);
        }
        for(unsigned i=1;i<source.objects.size();++i){
            const auto& child=source.objects[i];
            if(child.kind!=92&&child.kind!=451&&child.kind!=452)continue;
            unsigned board=child.id(197,~0u);
            if(board==~0u)continue;
            unsigned control=~0u;
            double value=-1,scale=child.get(895)?0:child.get(907,1);
            for(auto j:child.children){
                const auto& driver=source.objects[j];
                if(driver.kind==96)scale*=driver.get(201,1)?driver.get(199,1):0;
                if(driver.kind==98){
                    value=std::clamp(driver.get(202),0.,1.);
                    for(unsigned a=first;a<last;++a){
                        require(++allocated<=1000000);
                        if(tracks[a].target==base+j&&tracks[a].property==202)control=a;
                    }
                }
            }
            attach(boards,active,board,base+i,depth+1,scale*speed,control,value);
        }
        active[which]=false;
    }
    void load(Reader& r){
        std::vector<Board> boards;
        while(r.pos<r.bytes.size()){
            require(boards.size()<256);
            boards.emplace_back().load(r);
            if(boards.size()==1&&std::none_of(boards[0].objects.begin(),boards[0].objects.end(),
                [](const Object& o){return o.kind==92||o.kind==451||o.kind==452;}))break;
        }
        require(!boards.empty());
        width=boards[0].width;height=boards[0].height;
        std::vector<bool> active(boards.size());
        attach(boards,active,0,0,0,1,~0u,-1);
        images(r);
    }
    std::vector<double> evaluate(unsigned frame)const{
        std::vector<double> values;
        values.reserve(tracks.size());
        for(auto& clock:clocks){
            auto span=clock.to-clock.from;
            unsigned cursor=0;
            if(span){
                if(clock.position>=0){
                    auto pos=clock.remap==~0u?clock.position:values[clock.remap];
                    cursor=unsigned(std::clamp(pos,0.,1.)*span+.5);
                }else if(rate>0){
                    const double tick=std::floor(frame*(clock.rate/rate)+1e-8);
                    if(clock.loop)cursor=unsigned(std::fmod(tick,span*(clock.loop==2?2.:1.)));
                    else cursor=unsigned(std::min(tick,double(span)));
                    if(cursor>span)cursor=2*span-cursor;
                }
            }
            unsigned t=clock.reverse?clock.to-cursor:clock.from+cursor;
            for(unsigned i=clock.first;i<clock.last;++i)values.push_back(tracks[i].value(objects,t));
        }
        return values;
    }
    Image render(const std::vector<double>& values,unsigned edge)const{
        Sample board{objects,{}};
        if(!tracks.empty()){
            board.changes.resize(objects.size());
            for(size_t i=0;i<tracks.size();++i){
                const auto& a=tracks[i];
                auto& changed=board.changes[a.target];
                if(!changed)changed=std::make_unique<Object>(objects[a.target]);
                changed->fields[a.property]=values[i];
            }
        }
        Canvas c{board,"<svg width=\""+num(width)+"\" height=\""+num(height)+"\" viewBox=\"0 0 "+
            xy(objects[0].get(7),objects[0].get(8))+"\">",rasters};
        c.draw(0,0);require(c.shapes>0);
        c.xml+="</svg>";
        Image im;
        SvgAssets local;
        local.rasterLibrary=&rasters;
        read_svg({reinterpret_cast<const std::uint8_t*>(c.xml.data()),c.xml.size()},&im,edge,0,nullptr,&local);
        return im;
    }
};
Scene parse(B b){
    auto movie=std::make_shared<Movie>();
    Reader reader{b};
    reader.header();movie->load(reader);
    unsigned length=movie->end-movie->start;
    unsigned frames=length?length*(movie->loop==2?2:1)+unsigned(movie->loop==0):1;
    Scene scene{{"Rive",movie->width,movie->height},frames,unsigned(!movie->loop)};
    scene.draw=[movie,frames](unsigned i,unsigned edge){
        require(i<frames);return movie->render(movie->evaluate(i),edge);
    };
    scene.preview=true; // first linear timeline per artboard, no application logic
    if(frames>1){
        if(!decode_policy.scalar){
            // Compare every sampled property before reusing a held frame.
            // ScenePlayback can also retain a whole short loop within its budget.
            scene.present=[movie,frames,previous=std::vector<double>{}](unsigned i,Image& out)mutable{
                require(i<frames);
                auto sample=movie->evaluate(i);
                if(!out.pixels.empty()&&previous==sample)return false;
                out=movie->render(sample,0);
                previous=std::move(sample);
                return true;
            };
        }
        double rate=scene.framesPerSecond=movie->rate;
        scene.delay=[rate](unsigned){return unsigned(1000/rate+.5);};
        scene.durationNS.reserve(frames);
        std::uint64_t previous=0;
        for(unsigned i=1;i<=frames;++i){
            auto ns=std::uint64_t(1e9*i/rate+.5);
            scene.durationNS.push_back(ns-previous);
            previous=ns;
        }
    }
    return scene;
}
} // namespace cpv::scene::rive
