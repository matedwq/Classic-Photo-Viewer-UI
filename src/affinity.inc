// Single-document Affinity archives. Only materialise a bounded doc.dat,
// never a linked resource or a stored history entry.
struct AffinityShapes {
    unsigned w,h;
    std::string svg;
    explicit AffinityShapes(B file){
        auto offset=le(file,16);
        require(!le(file,20));
        B table=part(file,offset,102);
        require((match(table,"#FAT")||match(table,"#FT4")) && le(table,44)==1 &&
                match(table.subspan(95),"doc.dat") && !le(table,68) && !le(table,76) && !le(table,84));
        Size start=le(table,64),size=le(table,72),packed=le(table,80);
        require(start>=72 && size && size<=(8<<20) && packed>4 && packed<=(8<<20) && start+packed+4<=offset);
        auto entry=part(file,start,packed+4);
        require(match(entry,"#Fil"));
        auto data=entry.subspan(4);
        auto doc=match(data,"\x28\xb5\x2f\xfd")?decompress_zstd(data,unsigned(size)):deflate::inflate_zlib(data,size);
        require(doc.size()==size && image_crc32(doc)==le(table,88));
        Str tree=text(doc);
        require(tree.starts_with(Str("\0\xffKS",4)) && tree.find("sreP")==6);
        auto find=[](Str view,Str key){
            auto i=view.find(key);
            require(i!=Str::npos);
            return i+key.size();
        };
        auto bytes=[](Str s){return B{reinterpret_cast<const Byte*>(s.data()),s.size()};};
        auto real=[&](Str s,Size p){
            Reader r{part(bytes(s),p,8)};
            double x=std::bit_cast<double>(r.u64(true));
            require(std::isfinite(x)&&std::abs(x)<=1000000);
            return x;
        };
        auto unitValue=[&](Str s,Size p){
            float v=std::bit_cast<float>(le(bytes(s),p));
            require(v>=0&&v<=1);
            return v;
        };
        // One spread, one group, solid RGB rectangle shapes. A missing
        // reference, extra child type or active effect requires a preview.
        auto bounds=find(tree,"&BrpS");
        require(tree.find("&BrpS",bounds)==Str::npos);
        double width=real(tree,bounds+16),height=real(tree,bounds+24);
        require(!real(tree,bounds)&&!real(tree,bounds+8) && width>0 && height>0 &&
                width<=16384 && height<=16384 && std::floor(width)==width && std::floor(height)==height);
        w=unsigned(width);h=unsigned(height);
        geometry(w,h);
        require(Size(w)*h<=16u*1024*1024);
        Str branch=tree.substr(0,bounds);
        auto children=[&](Str& node){
            auto p=find(node,"\xb1""dlhC");
            unsigned count=le(bytes(node),p);
            node.remove_prefix(p+4);
            return count;
        };
        require(children(branch)==1 && find(branch,"drpS")<=12 && children(branch)==1 &&
                find(branch,"purG")<=12);
        auto opacity=[&](Str s){
            require(le(bytes(s),find(s,"\xb1""fEiF"))==0 && !le(bytes(s),find(s,"*TiLC")));
            auto visible=part(bytes(s),find(s,")isiV"),1)[0];
            return visible?unitValue(s,find(s,"\tcapO"))*unitValue(s,find(s,"\tcpOF")):0.f;
        };
        auto group=opacity(branch);
        unsigned count=children(branch);
        require(count && count<=2048);
        svg="<svg width='"+std::to_string(w)+"' height='"+std::to_string(h)+
            "'><rect width='"+std::to_string(w)+"' height='"+std::to_string(h)+"' fill='white'/><g opacity='"+std::to_string(group)+"'>";
        std::map<unsigned,std::string> fills;
        std::vector<std::string> shapes;
        auto startShape=find(branch,"NphS");
        for(unsigned i=0;i<count;++i){
            auto next=branch.find("NphS",startShape);
            auto node=branch.substr(startShape,next-startShape);
            require((i+1==count)==(next==Str::npos));
            startShape=next+4;
            require(node.find("RNhS")!=Str::npos && node.find("!RChS")!=Str::npos);
            auto rect=find(node,"&BphS");
            double x=real(node,rect),y=real(node,rect+8);
            double dx=real(node,rect+16)-x,dy=real(node,rect+24)-y;
            require(dx>0&&dy>0);
            std::string matrix;
            auto tr=node.find("(mrfX");
            if(tr!=Str::npos){
                tr+=5;
                // The two stored matrix rows map to SVG's column order.
                matrix=" transform='matrix(";
                for(auto offset:{0,24,8,32,16,40})
                    matrix+=std::to_string(real(node,tr+offset))+" ";
                matrix+=")'";
            }
            auto p=find(node,"1liFB");
            unsigned id=le(bytes(node),p+1);
            auto kind=part(bytes(node),p,1)[0];
            if(kind==1){
                auto colour=node.substr(p+5);
                auto rgba=find(colour,"ABGR");
                rgba+=find(colour.substr(rgba),"Dloc_");
                std::string hex="#";
                for(unsigned k=0;k<4;++k){
                    Byte c=unit(unitValue(colour,rgba+4*k));
                    hex+="0123456789abcdef"[c>>4];
                    hex+="0123456789abcdef"[c&15];
                }
                require(fills.emplace(id,hex).second);
            }else require(kind==2 && fills.contains(id));
            shapes.push_back("<rect x='"+std::to_string(x)+"' y='"+std::to_string(y)+
                "' width='"+std::to_string(dx)+"' height='"+std::to_string(dy)+
                "'"+matrix+" fill='"+fills.at(id)+"' opacity='"+std::to_string(opacity(node))+"'/>");
        }
        for(auto it=shapes.rbegin();it!=shapes.rend();++it)svg+=*it;
        svg+="</g></svg>";
    }
    Image draw(unsigned edge)const{
        Image image;
        read_svg(B{reinterpret_cast<const Byte*>(svg.data()),svg.size()},&image,edge);
        return image;
    }
    bool agrees(const Image& stored)const{
        if(std::abs(double(stored.width)*h-double(stored.height)*w)>2*std::max(h,w))return false;
        auto sample=draw(std::max(stored.width,stored.height));
        if(!sample.width||!sample.height)return false;
        // Require agreement of every interior region. Allow subpixel
        // differences along edges between the two antialiasing kernels.
        Size error=0,n=Size(stored.width)*stored.height;
        for(unsigned y=0;y<stored.height;++y)for(unsigned x=0;x<stored.width;++x){
            auto u=Grid::map(x,sample.width,stored.width),v=Grid::map(y,sample.height,stored.height);
            auto a=sample.pixels.data()+4*(Size(v)*sample.width+u);
            auto b=stored.pixels.data()+4*(Size(y)*stored.width+x);
            for(unsigned k=0;k<4;++k)error+=std::abs(int(a[k])-int(b[k]));
        }
        return error<=n*6;
    }
};
