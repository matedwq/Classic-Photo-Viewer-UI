// Single-document Affinity archives. Only materialise a bounded doc.dat,
// never a linked resource or a stored history entry.
struct AffinityShapes {
    unsigned w,h;
    std::string svg;
    explicit AffinityShapes(B file){
        auto offset=le(file,16);
        require(!le(file,20));
        B table=file.subspan(std::min<Size>(offset,file.size()));
        require((match(table,"#FAT")||match(table,"#FT2")||match(table,"#FT4")) && table.size()>=102 &&
                le(table,44)>=1 && le(table,44)<=256 &&
                (match(table.subspan(95),"doc.dat")||
                 (match(table,"#FT2")&&table.size()>=106&&word(table,97,true)==7&&match(table.subspan(99),"doc.dat"))||
                 (table.size()>=110&&word(table,101,true)==7&&match(table.subspan(103),"doc.dat"))) && !le(table,68) && !le(table,76) && !le(table,84));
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
        // One spread, rectangles, ellipses and local cubic curves. A missing
        // reference, extra child type or active effect requires a preview.
        auto bounds=find(tree,"&BrpS");
        require(tree.find("&BrpS",bounds)==Str::npos);
        double width=real(tree,bounds+16),height=real(tree,bounds+24);
        require(!real(tree,bounds)&&!real(tree,bounds+8)&&width>0&&height>0&&width<=16384&&height<=16384);
        w=unsigned(std::ceil(width));h=unsigned(std::ceil(height));
        geometry(w,h);
        require(Size(w)*h<=16u*1024*1024);
        Str branch=tree.substr(0,bounds);
        auto children=[&](Str& node){
            auto p=find(node,"\xb1""dlhC");
            unsigned count=le(bytes(node),p);
            node.remove_prefix(p+4);
            return count;
        };
        require(children(branch)==1 && find(branch,"drpS")<=12);
        unsigned count=children(branch);
        require(count && count<=2048);
        auto opacity=[&](Str s){
            auto count=le(bytes(s),find(s,"\xb1""fEiF"));
            require(count<=64&&!le(bytes(s),find(s,"*TiLC")));
            // Disabled effect descriptors are common on exported icons.
            // Account for every descriptor before treating them as inert.
            if(count){
                auto effects=s.substr(find(s,"\xb1""fEiF")+4);
                effects=effects.substr(0,effects.find("*TiLC"));
                for(unsigned k=0;k<count;++k){
                    auto flag=find(effects,")banE");
                    require(flag<effects.size()&&!effects[flag]);
                    effects.remove_prefix(flag+1);
                }
            }
            auto visible=part(bytes(s),find(s,")isiV"),1)[0];
            return visible?unitValue(s,find(s,"\tcapO"))*unitValue(s,find(s,"\tcpOF")):0.f;
        };
        auto transform=[&](Str node){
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
            return matrix;
        };
        svg="<svg width='"+std::to_string(w)+"' height='"+std::to_string(h)+
            "'><rect width='"+std::to_string(w)+"' height='"+std::to_string(h)+"' fill='white'/>";
        std::map<unsigned,std::string> fills;
        std::map<unsigned,std::array<double,4>> colours;
        auto colourValue=[&](Str colour){
            auto rgba=find(colour,"Dloc_");
            auto desc=colour.substr(0,rgba);
            std::array<double,4> channels{};
            for(unsigned k=0;k<4;++k)channels[k]=unitValue(colour,rgba+4*k);
            if(desc.find("ALSH")!=Str::npos){
                const double hue=channels[0],sat=channels[1],light=channels[2];
                for(unsigned k=0;k<3;++k){
                    double t=std::fmod(hue*12+double((12-4*k)%12),12.);
                    channels[k]=light-sat*std::min(light,1-light)*std::clamp(std::min(t-3,9-t),-1.,1.);
                }
            }else require(desc.find("ABGR")!=Str::npos);
            return channels;
        };
        auto hex=[](const auto& channels){
            std::string value="#";
            for(double channel:channels){
                auto c=unit(channel);
                value+="0123456789abcdef"[c>>4];
                value+="0123456789abcdef"[c&15];
            }
            return value;
        };
        // Local gradient stops are embedded colours or references to a
        // colour earlier in the same document. Resolve no external swatches.
        auto gradient=[&](Str s,unsigned id){
            auto kind=le(bytes(s),find(s,"*epyT"));
            require(kind==1||kind==2);
            auto pos=find(s,"nsoP"),at=find(s,"sloC"),tr=find(s,"(XeDF");
            auto count=le(bytes(s),pos);
            require(count>=2&&count<=64&&count==le(bytes(s),at)&&pos+4+16*count<at&&at<tr);
            at+=4;
            std::string tag=kind==1?"linearGradient":"radialGradient",name="g"+std::to_string(id);
            std::string def="<defs><"+tag+" id='"+name+"' gradientUnits='userSpaceOnUse' "+
                (kind==1?"x1='0' y1='0' x2='1' y2='0'":"cx='0' cy='0' r='1'")+" gradientTransform='matrix(";
            for(unsigned offset:{0,24,8,32,16,40})def+=std::to_string(real(s,tr+offset))+" ";
            def+=")'>";
            auto emit=[&](double fraction,const std::array<double,4>& rgba){
                def+="<stop offset='"+std::to_string(fraction)+"' stop-color='"+hex(rgba)+"'/>";
            };
            double previous=0,mid=.5;
            std::array<double,4> last{};
            for(unsigned i=0;i<count;++i){
                double value=real(s,pos+4+16*i);
                require(value>=previous&&value<=1&&at+5<=tr-5);
                auto ref=le(bytes(s),at+1);
                auto type=part(bytes(s),at,1)[0];
                at+=5;
                if(type==1){
                    auto local=s.substr(at,tr-5-at);
                    auto end=find(local,"Dloc_")+16;
                    require(end<=local.size()&&colours.emplace(ref,colourValue(local.substr(0,end))).second);
                    at+=end;
                    if(at<tr-5&&s[at]==0)++at;
                }else require(type==2&&colours.contains(ref));
                auto c=colours.at(ref);
                if(i&&mid!=.5&&value>previous){
                    auto halfway=c;
                    for(unsigned k=0;k<4;++k)halfway[k]=(c[k]+last[k])*.5;
                    emit(previous+mid*(value-previous),halfway);
                }
                emit(value,c);
                mid=real(s,pos+12+16*i);
                require(mid>=0&&mid<=1);
                last=c;previous=value;
            }
            require(svg.size()+def.size()<=(4u<<20));
            svg+=def+"</"+tag+"></defs>";
            return "url(#"+name+")";
        };
        // A local path stores each knot and its two handles as three
        // ordered records. Consume complete contours only. Unknown point
        // layouts and unknown brush definitions still require a saved proof.
        unsigned points=65536;
        auto curve=[&](Str node,std::string& stroke){
            auto style=find(node,"ytSL");
            auto line=find(node.substr(style),",ataD")+style;
            auto weight=find(node,"\nthgW");
            double thickness=real(node,weight);
            require(le(bytes(node),line)==12&&!le(bytes(node),line+4)&&thickness>=0&&thickness<=4096);
            if(thickness){
                // Only use a local stroke colour in the line record. A
                // later sibling or a referenced brush cannot supply it.
                auto end=find(node,"svrC");
                require(weight<end);
                auto colour=node.substr(weight,end-weight);
                stroke=" stroke='"+hex(colourValue(colour))+"' stroke-width='"+std::to_string(thickness)+"'";
            }
            auto path=node.substr(find(node,"svrC"));
            require(path.starts_with(Str("\1DvCP\1\0""0ataD\1\0\3",15)));
            unsigned contours=le(bytes(path),15);
            require(contours&&contours<=1024);
            path.remove_prefix(19);
            std::string d;
            for(unsigned c=0;c<contours;++c){
                require(path.starts_with(Str(")\1\xac",3)));
                auto n=le(bytes(path),3);
                require(n>=4&&n<=points&&(n-1)%3==0&&word(bytes(path),7,true)==18);
                points-=n;
                path.remove_prefix(9);
                require(n<=path.size()/18);
                for(unsigned j=0;j<n;++j){
                    require(unsigned(Byte(path[17]))==j%3);
                    if(!j)d+="M";
                    else if(j%3==1)d+="C";
                    d+=std::to_string(real(path,0))+" "+std::to_string(real(path,8))+" ";
                    path.remove_prefix(18);
                }
                d+="Z";
            }
            return "<path fill-rule='evenodd' d='"+d;
        };
        unsigned budget=2048;
        auto layer=[&](auto&& self,unsigned depth)->std::string{
            require(depth<16&&budget--);
            auto shapePos=branch.find("NphS"),groupPos=branch.find("purG");
            auto curvePos=branch.find("vrCP");
            auto pos=std::min({shapePos,groupPos,curvePos});
            require(pos!=Str::npos&&pos<=(256u<<10));
            auto before=branch.substr(0,pos);
            require(before.find("vrCP")==Str::npos&&before.find("txeT")==Str::npos);
            branch.remove_prefix(pos+4);
            auto next=std::min({branch.find("NphS"),branch.find("purG"),branch.find("vrCP")});
            auto node=branch.substr(0,next);
            if(groupPos==pos){
                auto alpha=opacity(node);
                auto matrix=transform(node);
                auto n=children(branch);
                require(n&&n<=budget);
                std::vector<std::string> items;
                for(unsigned j=0;j<n;++j)items.push_back(self(self,depth+1));
                std::string out="<g"+matrix+" opacity='"+std::to_string(alpha)+"'>";
                for(auto it=items.rbegin();it!=items.rend();++it)out+=*it;
                return out+"</g>";
            }
            branch.remove_prefix(node.size());
            bool ellipse=node.find("EphS")!=Str::npos;
            bool path=curvePos==pos;
            require(path||ellipse||(node.find("RNhS")!=Str::npos && node.find("!RChS")!=Str::npos));
            require(node.find("vrCP")==Str::npos&&node.find("txeT")==Str::npos);
            auto child=node.find("\xb1""dlhC");
            auto clipped=child==Str::npos?0u:le(bytes(node),child+5);
            require(clipped<=budget);
            double x=0,y=0,dx=0,dy=0;
            if(!path){
                auto rect=find(node,"&BphS");
                x=real(node,rect);y=real(node,rect+8);
                dx=real(node,rect+16)-x;dy=real(node,rect+24)-y;
                require(dx>0&&dy>0);
            }
            auto matrix=transform(node);
            auto p=node.find("1liFB");
            if(p==Str::npos){
                p=find(node,"\xb1""lFFB");
                require(le(bytes(node),p)==1);
                p+=4;
            }else p+=5;
            unsigned id=le(bytes(node),p+1);
            auto kind=part(bytes(node),p,1)[0];
            if(kind==1){
                auto colour=node.substr(p+5);
                auto stop=colour.find("GliF");
                bool ramp=stop!=Str::npos&&stop<colour.find("Dloc_")&&stop<colour.find("rCIL");
                // A curve may have a referenced fill followed by a local
                // stroke colour. Do not use that stroke as its fill. Shape
                // nodes can carry nested paint records after the line list.
                if(path)colour=colour.substr(0,colour.find("rCIL"));
                auto fill=ramp?gradient(colour.substr(stop),id):hex(colourValue(colour));
                require(fills.emplace(id,std::move(fill)).second);
            }else require(kind==2 && fills.contains(id));
            std::string stroke;
            auto tag=path?curve(node,stroke):ellipse?("<ellipse cx='"+std::to_string(x+dx/2)+"' cy='"+std::to_string(y+dy/2)+
                "' rx='"+std::to_string(dx/2)+"' ry='"+std::to_string(dy/2)):
                ("<rect x='"+std::to_string(x)+"' y='"+std::to_string(y)+
                "' width='"+std::to_string(dx)+"' height='"+std::to_string(dy));
            if(!clipped)return tag+"'"+matrix+" fill='"+fills.at(id)+"' opacity='"+std::to_string(opacity(node))+"'"+stroke+"/>";
            // Clipped descendants use the parent geometry and transform.
            // Composite their pixels before applying the parent's opacity.
            auto key="clip"+std::to_string(budget);
            auto out="<g"+matrix+" opacity='"+std::to_string(opacity(node))+"'>"+
                tag+"' fill='"+fills.at(id)+"'"+stroke+"/><defs><clipPath id='"+key+"'>"+tag+"'/></clipPath></defs>"+
                "<g clip-path='url(#"+key+")'>";
            std::vector<std::string> nested;
            for(unsigned k=0;k<clipped;++k)nested.push_back(self(self,depth+1));
            for(auto it=nested.rbegin();it!=nested.rend();++it){
                require(it->size()+out.size()<=4u<<20);
                out+=*it;
            }
            return out+"</g></g>";
        };
        std::vector<std::string> shapes;
        for(unsigned i=0;i<count;++i)shapes.push_back(layer(layer,0));
        require(branch.find("NphS")==Str::npos&&branch.find("purG")==Str::npos&&branch.find("vrCP")==Str::npos);
        for(auto it=shapes.rbegin();it!=shapes.rend();++it)svg+=*it;
        svg+="</svg>";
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
