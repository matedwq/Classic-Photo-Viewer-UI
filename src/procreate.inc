// Read just the fields required for the flattened canvas. Keyed-archive
// identities are indices, never classes to instantiate or paths to open.
struct ArtPlist {
    B b;
    Size count,table,root,objects;
    unsigned width,ref;
    static Size read(B data, Size offset, unsigned n) {
        require(n && n<=8);
        Size v=0;
        for(auto x:part(data,offset,n))v=v*256+x;
        return v;
    }
    explicit ArtPlist(B data):b(data){
        require(match(b,"bplist00")&&b.size()>=40);
        auto trailer=b.last(32);
        width=trailer[6];ref=trailer[7];
        count=read(trailer,8,8);root=read(trailer,16,8);table=read(trailer,24,8);
        require(width && width<=8 && ref && ref<=8 && count && count<=500000 &&
                table>=8 && table<=b.size()-32 && count*width<=b.size()-32-table);
        objects=key(root,"$objects");
        root=resolve(key(key(root,"$top"),"root"));
    }
    B object(Size id) const {
        require(id<count);
        Size p=read(b,table+id*width,width);
        require(p>=8 && p<table);
        return b.subspan(p,table-p);
    }
    B sequence(Size id,unsigned type)const{
        auto v=object(id);
        require((v[0]>>4)==type);
        Size n=v[0]&15;
        v=v.subspan(1);
        if(n==15){
            require(!v.empty()&&v[0]>=16&&v[0]<=19);
            unsigned len=1u<<(v[0]&3);
            n=read(v,1,len);
            v=v.subspan(1+len);
        }
        require(n<=500000 && (type!=13 || n<=4096));
        return part(v,0,n*(type==13?2*ref:type==10?ref:1));
    }
    Str string(Size id)const{return text(sequence(id,5));}
    Size key(Size id,Str name,bool optional=false)const{
        auto dict=sequence(id,13);
        for(Size i=0;i<dict.size()/2;i+=ref){
            Size k=read(dict,i,ref);
            if((object(k)[0]>>4)==5 && string(k)==name)
                return read(dict,i+dict.size()/2,ref);
        }
        require(optional);
        return count;
    }
    Size resolve(Size id)const{
        auto uid=object(id);
        require((uid[0]>>4)==8);
        Size slot=read(uid,1,(uid[0]&15)+1);
        auto ids=sequence(objects,10);
        require(slot<ids.size()/ref);
        return read(ids,slot*ref,ref);
    }
    unsigned field(Str name,unsigned fallback)const{
        auto id=key(root,name,true);
        if(id==count)return fallback;
        auto v=object(id);
        if(v[0]==8||v[0]==9)return v[0]-8;
        require(v[0]>=16 && v[0]<=19);
        auto val=read(v,1,1u<<(v[0]&3));
        require(val<=65536);
        return unsigned(val);
    }
};

// A chunk is one independent LZO1X stream or raw LZ4 block. Both allow
// overlapping matches. Reject missing bytes, extra pixels and bad distances.
Bytes art_tile(B data,Size expected,bool lz4,Size padded=0){
    const auto compact=expected;
    expected=std::max(expected,padded);
    Reader r{data};
    Bytes out;
    out.reserve(expected);
    auto literal=[&](Size n){
        require(n<=expected-out.size());
        auto v=r.take(n);
        out.insert(out.end(),v.begin(),v.end());
    };
    auto copy=[&](Size distance,Size n){
        require(distance && distance<=out.size() && n<=expected-out.size());
        Size p=out.size()-distance;
        if(distance==1)out.insert(out.end(),n,Byte(out[p]));
        else while(n--)out.push_back(out[p++]);
    };
    auto extend=[&](Size n,unsigned marker){
        unsigned x;
        do{
            x=r.byte();
            n+=x==marker?255:x;
            require(n<=expected);
        }while(x==marker);
        return n;
    };
    if(lz4){
        auto block=[&](Reader src){
          while(!src.data.empty()){
            unsigned op=src.byte();
            auto length=[&](Size n){
                if(n==15){
                    unsigned v;
                    do{v=src.byte();n+=v;require(n<=expected);}while(v==255);
                }
                return n;
            };
            Size n=length(op>>4);
            require(n<=expected-out.size());
            auto bytes=src.take(n);
            out.insert(out.end(),bytes.begin(),bytes.end());
            if(src.data.empty())break;
            auto offset=src.u16(true);
            copy(offset,4+length(op&15));
          }
        };
        if(!match(data,"bv4"))block(r);
        else for(;;){
            auto tag=text(r.take(4));
            if(tag=="bv4$"){require(r.data.empty());break;}
            auto n=r.u32(true);
            require(n && n<=expected-out.size());
            Size end=out.size()+n;
            if(tag=="bv4-")literal(n);
            else{
                require(tag=="bv41");
                block(Reader{r.take(r.u32(true))});
            }
            require(out.size()==end);
        }
    }else{
        unsigned state=0;
        if(!r.data.empty() && r.data[0]>17){
            state=r.byte()-17;
            literal(state);
        }
        for(;;){
            unsigned op=r.byte(),tail=op&3;
            Size n,dist;
            if(op<16){
                if(!state){
                    literal(3+(op?op:extend(15,0)));
                    state=4;
                    continue;
                }
                n=state<4?2:3;
                dist=(state<4?1:2049)+(op>>2)+4*r.byte();
            }else if(op>=64){
                n=1+(op>>5);
                dist=1+((op>>2)&7)+8*r.byte();
            }else{
                unsigned mask=op<32?7:31;
                n=2+((op&mask)?op&mask:extend(mask,0));
                auto word=r.u16(true);
                tail=word&3;
                dist=word>>2;
                if(op<32){
                    dist+=(op&8)<<11;
                    if(!dist){require(n==3 && r.data.empty());break;}
                    dist+=16384;
                }else ++dist;
            }
            copy(dist,n);
            literal(tail);
            state=tail;
        }
    }
    require(out.size()==compact||out.size()==expected);
    return out;
}

struct ArtComposite {
    unsigned w,h,tile,rotation;
    bool flipX,flipY;
    std::string prefix;
    explicit ArtComposite(const ArtPlist& doc){
        auto size=doc.string(doc.resolve(doc.key(doc.root,"size")));
        require(size.starts_with("{") && size.ends_with("}") && size.size()<64);
        auto sep=size.find(',');
        require(sep!=Str::npos);
        w=number<int>(size.substr(1,sep-1));
        size.remove_prefix(sep+1);
        while(size.starts_with(' '))size.remove_prefix(1);
        h=number<int>(size.substr(0,size.size()-1));
        geometry(w,h);
        tile=doc.field("tileSize",256);
        rotation=doc.field("orientation",1);
        flipX=doc.field("flippedHorizontally",0)!=0;
        flipY=doc.field("flippedVertically",0)!=0;
        require(tile>=64&&tile<=1024&&rotation>=1&&rotation<=4&&doc.field("colorSpace",1)==1);
        auto layer=doc.resolve(doc.key(doc.root,"composite"));
        prefix=doc.string(doc.resolve(doc.key(layer,"UUID")));
        require(prefix.size()==36&&prefix.find_first_not_of("abcdefABCDEF0123456789-")==Str::npos);
        prefix+='/';
    }
    Image draw(Archive& a,unsigned edge)const{
        bool turn=rotation>2;
        Grid grid(turn?h:w,turn?w:h,edge);
        auto xs=Grid::inverse(w,turn?grid.image.height:grid.image.width);
        auto ys=Grid::inverse(h,turn?grid.image.width:grid.image.height);
        unsigned found=0;
        for(unsigned y=0;y<h;y+=tile)for(unsigned x=0;x<w;x+=tile){
            auto base=prefix+std::to_string(x/tile)+"~"+std::to_string(y/tile);
            bool lz4=a.entries.contains(base+".lz4");
            if(!lz4 && !a.entries.contains(base+".chunk"))continue;
            auto width=std::min(tile,w-x),height=std::min(tile,h-y);
            Size size=4*Size(width)*height;
            if(std::all_of(xs.begin()+x,xs.begin()+x+width,[](int i){return i<0;}) ||
               std::all_of(ys.begin()+y,ys.begin()+y+height,[](int i){return i<0;}))continue;
            // Producers can retain full tile pitch on a partial right/bottom edge.
            Size padded=4*Size(tile)*tile;
            auto bytes=a.get(lz4?base+".lz4":base+".chunk",padded+padded/8+1024);
            auto rgba=art_tile(bytes,size,lz4,padded);
            auto pitch=rgba.size()==size?width:tile;
            ++found;
            for(unsigned j=0;j<height;++j)if(ys[y+j]>=0)
                for(unsigned i=0;i<width;++i)if(xs[x+i]>=0){
                    unsigned u=xs[x+i],v=ys[y+j];
                    if(turn)std::swap(u,v);
                    if(flipX!=(rotation==2||rotation==3))u=grid.image.width-1-u;
                    if(flipY!=(rotation==1||rotation==3))v=grid.image.height-1-v;
                    auto dst=grid.at(u,v);
                    auto src=rgba.data()+4*(j*pitch+i);
                    unsigned alpha=dst[3]=src[3];
                    if(alpha==255){dst[0]=src[2];dst[1]=src[1];dst[2]=src[0];}
                    else if(alpha)for(unsigned k=0;k<3;++k)
                        dst[k]=Byte(std::min(255u,(src[2-k]*255u+alpha/2)/alpha));
                }
        }
        require(found);
        return std::move(grid.image);
    }
};
Scene procreate(Archive&);
Scene procreate_canvas(std::shared_ptr<Archive> a){
    auto archive=a->get("Document.archive",8<<20);
    ArtComposite plane{ArtPlist(archive)};
    bool rotated=plane.rotation>2;
    Scene s{{"Procreate",rotated?plane.h:plane.w,rotated?plane.w:plane.h}};
    s.projection=std::make_shared<Scene::Projection>(Scene::Projection::merged);
    s.draw=[a,plane,source=s.projection](unsigned,unsigned edge){
        auto local=*a;
        if(edge && local.entries.contains("QuickLook/Thumbnail.png")){
            try{return procreate(local).poster(edge);}
            catch(const std::runtime_error&){}
        }
        try{
            auto im=plane.draw(local,edge);
            if(!edge)*source=Scene::Projection::merged;
            return im;
        }catch(const std::runtime_error&){
            auto fallback=*a;
            auto preview=procreate(fallback).poster(0);
            *source=Scene::Projection::thumbnail;
            return preview;
        }
    };
    return s;
}
