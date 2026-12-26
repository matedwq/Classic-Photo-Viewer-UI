// mdipack stores a small XML directory followed by named PAC records.
// All views refer to the immutable file. Tile positions are local to a layer.
struct MdiPack {
    unsigned width{},height{};
    Str xml,root;
    std::map<Str,B> packets;
    Str element(Str token) const {
        auto p=xml.find(token);
        require(p!=Str::npos);
        auto end=xml.find('>',p);
        require(end!=Str::npos);
        return xml.substr(p,end-p);
    }
    static int integer(Str tag,Str key,Str fallback="0"){
        return number<int>(attr(tag,key,fallback));
    }
    explicit MdiPack(B bytes,bool prefix=false){
        require(match(bytes,Str("mdipack\0",8)) && bytes.size()>=20 && le(bytes,8)==0);
        auto length=le(bytes,12);
        require(length<=(8u<<20));
        xml=text(part(bytes,20,length));
        root=element("<Mdiapp ");
        width=integer(root,"width");
        height=integer(root,"height");
        geometry(width,height);
        Reader records{bytes.subspan(20+length)};
        require(prefix||records.data.size()==le(bytes,16));
        while(!records.data.empty()){
            auto header=part(records.data,0,132);
            auto n=le(header,4);
            require(packets.size()<8192 && match(header,"PAC ") && n>=132 && n-132==le(header,12));
            auto name=text(header.subspan(68));
            name=name.substr(0,name.find(char(0)));
            require(!name.empty() && packets.emplace(name,records.take(n)).second);
            if(prefix)break;
        }
    }
    B packet(Str name)const{
        auto it=packets.find(name);
        require(it!=packets.end());
        return it->second;
    }
    Image thumb()const{
        auto tag=element("<Thumb ");
        unsigned w=integer(tag,"width"),h=integer(tag,"height");
        geometry(w,h);
        auto b=packet(attr(tag,"bin"));
        require(w<=2048 && h<=2048 && le(b,8)==1 && (!le(b,16)||le(b,16)==4*w*h));
        return {w,h,deflate::inflate_zlib(b.subspan(132),4*w*h)};
    }
    static Blend operation(Str op){
        if(op=="mul")return Blend::multiply;
        if(op=="light")return Blend::lighten;
        if(op=="add")return Blend::add;
        if(op=="div")return Blend::divide;
        if(op=="softlight")return Blend::soft;
        if(op=="hardlight")return Blend::hard;
        if(op=="through")return Blend::normal;
        return blend(op);
    }
    void raster(Canvas& dst,Str tag,Blend mode,unsigned alpha,Budget& budget,bool clipped=false)const{
        auto type=attr(tag,"type");
        const bool ink=type=="8bpp",textLayer=type=="text";
        require((type=="32bpp"||ink||textLayer) && integer(tag,"binType")==2);
        unsigned color=0;
        if(ink){
            require(attr(tag,"halftoneType","none")=="none");
            auto token=attr(tag,"color","FF000000");
            auto end=token.data()+token.size();
            require(token.size()==8 && std::from_chars(token.data(),end,color,16).ptr==end);
        }
        auto b=packet(attr(tag,"bin"));
        // Newer writers leave the optional expanded size at zero. The
        // record size and exact tile output lengths remain mandatory.
        require(le(b,8)==0 && (!le(b,16)||le(b,16)==b.size()-132));
        Reader r{b.subspan(132)};
        // An empty paint layer can contain only the zero tile count.
        if(r.data.size()==4 && !le(r.data,0))return;
        auto header=r.take(8);
        const auto count=le(header,0),tile=le(header,4);
        require(tile>0 && tile<=512 && count<=65536 && count<=r.data.size()/16);
        unsigned w=integer(tag,"width"),h=integer(tag,"height");
        geometry(w,h);
        int left=integer(tag,"ofsx"),top=integer(tag,"ofsy");
        if(textLayer){
            // The saved glyph pixels already include antialiasing and font
            // styling. They have a text origin independent of the layer.
            require(number<double>(attr(tag,"rotRad","0"))==0);
            left+=integer(tag,"tofsx");
            top+=integer(tag,"tofsy");
        }
        for(unsigned i=0;i<count;++i){
            auto block=r.take(16);
            const auto tx=le(block,0),ty=le(block,4),n=le(block,12);
            require(tx<=(w-1)/tile && ty<=(h-1)/tile && le(block,8)==0);
            auto compressed=r.take(n);
            r.take((0u-n)&3);
            budget.use(tile,tile);
            auto data=deflate::inflate_zlib(compressed,tile*tile*(ink?1:4));
            auto x=tx*tile,y=ty*tile;
            dst.visit(left+int(x),top+int(y),std::min(tile,w-x),std::min(tile,h-y),
                [&](Byte* p,unsigned u,unsigned v){
                    auto pos=v*tile+u;
                    Byte tinted[4]{Byte(color),Byte(color>>8),Byte(color>>16),0};
                    if(ink)tinted[3]=Byte(mul(data[pos],color>>24));
                    const Byte* sample=ink?tinted:data.data()+4*pos;
                    if(!clipped){dst.paint(p,sample,alpha,mode);return;}
                    if(!p[3]||!sample[3])return;
                    // Preserve the base alpha once, independent of the
                    // number of paint layers clipped to the same object.
                    const auto coverage=p[3];
                    p[3]=255;
                    pixel(p,sample,alpha,mode);
                    p[3]=coverage;
                    dst.reset_pixel(p);
                });
        }
    }
    Image render(unsigned edge) const {
        std::map<int,std::vector<Str>> children;
        std::map<int,bool> ids;
        auto cursor=xml.find("<Layers");
        auto limit=xml.find("</Layers>",cursor);
        require(limit!=Str::npos);
        while((cursor=xml.find("<Layer ",cursor))<limit){
            auto end=xml.find('>',cursor);
            require(end<limit && ids.size()<4096);
            auto tag=xml.substr(cursor,end-cursor);
            int id=integer(tag,"id","-1"),parent=integer(tag,"parentId","-1");
            require(id>=0 && ids.emplace(id,attr(tag,"type")=="folder").second);
            children[parent].push_back(tag);
            cursor=end;
        }
        require(children.contains(-1));
        for(const auto& entry:children)
            require(entry.first==-1 || (ids.contains(entry.first)&&ids.at(entry.first)));
        Canvas canvas(width,height,edge);
        Budget budget;
        unsigned seen=0,liveCanvases=1;
        auto draw=[&](auto&& self,int parent,Canvas& target,unsigned depth,bool visible)->void{
            require(depth<=24);
            auto it=children.find(parent);
            if(it==children.end())return;
            const auto& siblings=it->second;
            for(Size i=0;i<siblings.size();){
                auto tag=siblings[i++];
                ++seen;
                auto id=integer(tag,"id");
                unsigned alpha=integer(tag,"alpha","255");
                require(alpha<=255);
                bool active=visible && alpha && attr(tag,"visible")!="false" && attr(tag,"draft")!="true";
                const auto op=attr(tag,"mode","normal");
                auto end=i;
                while(end<siblings.size() && attr(siblings[end],"clipping")=="true")++end;
                if(!active || (i==end && ids.at(id)&&op=="through"&&alpha==255)){
                    self(self,id,target,depth+1,active);
                    seen+=unsigned(end-i);
                    i=end;
                    continue;
                }
                require(attr(tag,"clipping")!="true" && attr(tag,"masking")!="true");
                auto mode=operation(op);
                if(!ids.at(id) && i==end){
                    raster(target,tag,mode,alpha,budget);
                    continue;
                }
                budget.use(width,height);
                // Pass-through folders borrow the parent. Only count actual
                // offscreen canvases against the simultaneous memory limit.
                require(Size(target.image.width)*target.image.height*(++liveCanvases)<=(80ull<<20));
                Canvas group(width,height,edge);
                if(ids.at(id))self(self,id,group,depth+1,true);
                else raster(group,tag,Blend::normal,255,budget);
                for(;i<end;++i){
                    auto paint=siblings[i];
                    ++seen;
                    if(attr(paint,"visible")=="false"||attr(paint,"draft")=="true")continue;
                    unsigned opacity=integer(paint,"alpha","255");
                    require(opacity<=255 && attr(paint,"masking")!="true");
                    raster(group,paint,operation(attr(paint,"mode","normal")),opacity,budget,true);
                }
                for(Size k=0;k<group.image.pixels.size();k+=4){
                    if(!group.image.pixels[k+3] && group.fraction.empty())continue;
                    target.merge(target.image.pixels.data()+k,group,k,alpha,mode);
                }
                --liveCanvases;
            }
        };
        draw(draw,-1,canvas,0,true);
        require(seen==ids.size());
        return std::move(canvas.image);
    }
};
