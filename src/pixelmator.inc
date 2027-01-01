// Original Pixelmator (PXMDMETA). A ZIP member may have a zero checksum
// only for stored entries in this container. Layer identifiers never leave
// the archive, and document/info is read as data, without a database engine.
namespace {
Bytes pxm_member(Archive& a,Str name,Size limit){
    auto it=a.entries.find(name);
    require(it!=a.entries.end());
    auto e=it->second;
    if(e.method||e.crc)return a.get(name,limit);
    require(!(e.flags&1)&&e.size&&e.size==e.packed&&e.size<=limit&&e.size<=a.left);
    a.left-=e.size;
    return a.read(a.payload(name,e),e.size);
}
std::pair<int,int> pxm_pair(Str s){
    require(s.size()>=5&&s.size()<64&&s.front()=='{'&&s.back()=='}');
    auto value=[&](Str v){
        while(v.starts_with(' '))v.remove_prefix(1);
        int i=0;
        auto r=std::from_chars(v.data(),v.data()+v.size(),i);
        require(r.ec==std::errc{}&&r.ptr==v.data()+v.size()&&i>=-1000000&&i<=1000000);
        return i;
    };
    auto sep=s.find(',');
    require(sep!=Str::npos);
    return {value(s.substr(1,sep-1)),value(s.substr(sep+1,s.size()-sep-2))};
}
struct PixelmatorStack {
    struct Plane {
        std::string id;
        int order{},opacity=100,x{},y{},w{},h{};
        bool bitmap{},present{},visible=true,clipped{};
        unsigned mode=0x6e6f726d;
    };
    unsigned width{},height{};
    std::vector<Plane> planes;
    explicit PixelmatorStack(B b){
        std::map<std::string,Size,std::less<>> ids;
        ClipStack::tables(b,[&](auto& table){
            using Row=ClipStack::Row;
            table("document_info",[&](const Row& r){
                if(text(r("name").bytes)=="PTImageIOFormatDocumentSizeInfoKey"){
                    auto [w,h]=pxm_pair(text(r("value").bytes));
                    require(!width&&w>0&&h>0);
                    width=unsigned(w);height=unsigned(h);geometry(width,height);
                }
            });
            require(width);
            table("document_layer",[&](const Row& r){
                auto key=text(r("layer_uuid").bytes);
                require(planes.size()<512&&key.size()<=128&&!key.empty()&&
                        key.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-")==Str::npos&&
                        !r("parent_uuid").type&&ids.emplace(key,planes.size()).second);
                Plane plane;
                plane.id=key;
                plane.order=r("index_at_parent").number();
                plane.bitmap=text(r("type").bytes)=="com.pixelmatorteam.pixelmator.layer.bitmap";
                planes.push_back(std::move(plane));
            });
            table("layer_info",[&](const Row& r){
                auto it=ids.find(text(r("layer_uuid").bytes));
                require(it!=ids.end());
                auto& p=planes[it->second];
                auto name=text(r("name").bytes);
                auto value=r("value");
                if(name=="PTImageIOFormatLayerOpacityInfoKey")p.opacity=value.number();
                if(name=="PTImageIOFormatLayerIsVisibleInfoKey")p.visible=value.number()!=0;
                if(name=="PTImageIOFormatLayerHasBitmapDataInfoKey")p.present=value.number()!=0;
                if(name=="PTImageIOFormatLayerIsClippingMaskInfoKey")p.clipped=value.number()!=0;
                if(name=="PTImageIOFormatLayerBlendModeInfoKey")p.mode=unsigned(value.number());
                if(name=="PTImageIOFormatLayerOriginInfoKey")std::tie(p.x,p.y)=pxm_pair(text(value.bytes));
                if(name=="PTImageIOFormatLayerSizeInfoKey")std::tie(p.w,p.h)=pxm_pair(text(value.bytes));
            });
        });
        std::sort(planes.begin(),planes.end(),[](const Plane& a,const Plane& b){return a.order>b.order;});
        for(Size i=1;i<planes.size();++i)require(planes[i].order!=planes[i-1].order);
    }
    Image draw(Archive& a,unsigned edge)const{
        Canvas canvas(width,height,edge);
        Budget work;
        bool any=false,hidden=false;
        ClipRun run(canvas);
        for(Size index=0;index<planes.size();++index){
            auto& p=planes[index];
            if(!p.clipped){run.finish();hidden=!p.visible||!p.opacity;}
            if(hidden||!p.visible||!p.opacity)continue;
            require(p.bitmap&&p.present&&p.w>0&&p.h>0&&p.opacity>0&&p.opacity<=100);
            work.use(p.w,p.h);
            char key[]{char(p.mode>>24),char(p.mode>>16),char(p.mode>>8),char(p.mode)};
            auto mode=blend(Str(key,4));
            auto opacity=(p.opacity*255+50)/100;
            run.begin(p.clipped,index+1<planes.size()&&planes[index+1].clipped,opacity,mode);
            auto data=pxm_member(a,"layers/"+p.id+".data",64u<<20);
            B b=data;
            require(b.size()>52&&match(b,"PT_IMAGEDATA")&&le(b,12)==1&&
                    le(b,24)==unsigned(p.w)&&le(b,28)==unsigned(p.h)&&le(b,36)==266760);
            Size pitch=le(b,32),size=le(b,40);
            require(pitch>=4u*p.w&&pitch<=4u*p.w+4096&&pitch*p.h==size&&size<=(128u<<20));
            // PT_IMAGEDATA splits large surfaces into independent zlib
            // members. The 4 MiB boundary can fall in the middle of a row.
            Reader stream{b.subspan(44)};
            Bytes raw;
            for(unsigned pieces=0;!stream.data.empty();++pieces){
                require(pieces<128);
                Size stored=stream.u32(true),count=stream.u32(true);
                require(stored>4&&count&&count<=size-raw.size());
                auto block=deflate::inflate_zlib(stream.take(stored-4),count);
                require(block.size()==count);
                if(raw.empty()){raw=std::move(block);raw.reserve(size);}
                else raw.insert(raw.end(),block.begin(),block.end());
            }
            require(raw.size()==size);
            canvas.visit(p.x,int(height)-p.h-p.y,p.w,p.h,[&](Byte* dst,unsigned x,unsigned y){
                auto s=raw.data()+y*pitch+4*x;
                unsigned alpha=s[3];
                if(!alpha)return;
                Byte pixel[4]{s[0],s[1],s[2],s[3]};
                if(alpha!=255)for(unsigned k=0;k<3;++k)
                    pixel[k]=Byte(std::min(255u,(s[k]*255u+alpha/2)/alpha));
                run.paint(dst,pixel,opacity,mode,p.clipped);
            });
            any=true;
        }
        run.finish();
        require(any);
        return std::move(canvas.image);
    }
};
}
Scene pixelmator_canvas(std::shared_ptr<Archive> a){
    auto header=a->read(0,20);
    require(match(header,"PXMDMETA")&&match(B(header).subspan(12),"bplist00")&&
            Size(le(header,8))+12<a->start);
    PixelmatorStack stack(pxm_member(*a,"document/info",16u<<20));
    Scene s{{"PXM",stack.width,stack.height}};
    s.draw=[a,stack=std::move(stack)](unsigned,unsigned edge){
        auto local=*a;
        return stack.draw(local,edge);
    };
    return s;
}
