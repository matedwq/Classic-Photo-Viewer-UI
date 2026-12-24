// Additional still views only. Never follow an external reference or
// hand the associated video to a player. Failure leaves the primary intact.
namespace cpv {
std::unique_ptr<ScenePlayback> ScenePlayback::photo_views(std::vector<std::uint8_t>& bytes,
        const Image& primary,std::string_view suffix,std::string_view& description) {
    using namespace scene;
    B data(bytes);
    if(data.size()<16||!primary.width||!primary.height)return {};
    bool jpeg=data[0]==255&&data[1]==216;
    bool png=has_png_signature(data);
    auto ext=[&](S name) {
        if(suffix.size()!=name.size())return false;
        for(size_t i=0;i<name.size();++i){
            char c=suffix[i];if(c>='A'&&c<='Z')c+=32;
            if(c!=name[i])return false;
        }
        return true;
    };
    bool pair=(jpeg&&ext(".jps"))||(png&&ext(".pns"));
    bool pano=false;
    std::vector<B> pictures;
    if(jpeg)try {
        size_t at=2;
        for(unsigned i=0;i<128&&at+4<=data.size()&&at<(2u<<20);++i){
            if(data[at++]!=255)break;
            auto tag=data[at++];
            if(tag==218||tag==217)break;
            auto n=be(data,at,2);if(n<2||n>data.size()-at)break;
            auto segment=data.subspan(at+2,n-2);
            at+=n;
            auto value=text(segment);
            if(tag==225) {
                if(value.starts_with("http://ns.adobe.com/xap/1.0/")){
                    if(value.find("GPano:ProjectionType")!=S::npos&&value.find("equirectangular")!=S::npos)
                        pano=primary.width==2*primary.height;
                    if(value.find("MotionPhoto=\"1\"")!=S::npos||value.find("MicroVideo=\"1\"")!=S::npos||
                       value.find("MotionPhoto>1<")!=S::npos)
                        description="Motion Photo still";
                    if(value.find("apple-fi:ContentIdentifier")!=S::npos)description="Live Photo still";
                }
            }
            if(tag!=226||!ext(".mpo")||!value.starts_with(S("MPF\0",4)))continue;
            B mp=segment.subspan(4);
            bool little=text(mp).starts_with("II");
            auto get=[&](size_t pos,unsigned width=4){return little?le(mp,pos,width):be(mp,pos,width);};
            require((little||text(mp).starts_with("MM"))&&get(2,2)==42);
            auto dir=size_t(get(4));
            auto count=get(dir,2);
            require(count<=128);
            std::vector<B> found;
            for(unsigned j=0;j<count;++j){
                size_t p=dir+2+12*j;
                if(get(p,2)!=0xb002)continue;
                auto length=get(p+4);
                require(get(p+2,2)==7&&length>=32&&length<=16*256&&length%16==0);
                size_t table=get(p+8);
                require(table<=mp.size()&&length<=mp.size()-table);
                found.push_back(data);
                for(size_t k=table+16;k<table+length;k+=16){
                    auto type=get(k)&0xffffff;
                    if(type==0x10001||type==0x10002)continue; // VGA and HD previews
                    size_t start=size_t(mp.data()-data.data())+get(k+8);
                    auto part=slice(data,start,get(k+4));
                    require(start>=at&&part.size()>=4&&be(part,0,2)==0xffd8);
                    found.push_back(part);
                }
                break;
            }
            if(found.size()>1)pictures=std::move(found);
            break;
        }
    }catch(const std::runtime_error&){return {};}
    if(!jpeg&&!png&&text(data.subspan(4)).starts_with("ftyp")){
        auto metadata=text(data.first(std::min<size_t>(data.size(),256*1024)));
        if(metadata.find("com.apple.quicktime.content.identifier")!=S::npos||
           metadata.find("apple-fi:ContentIdentifier")!=S::npos)description="Live Photo still";
        if(metadata.find("MotionPhoto=\"1\"")!=S::npos)description="Motion Photo still";
    }
    if(pair&&(primary.width<2||primary.width%2))pair=false;
    if(!pair&&!pano&&pictures.empty())return {};
    description=!pictures.empty()?"MPO":pair?"Stereo pair":"360 panorama";
    auto views=std::unique_ptr<ScenePlayback>(new ScenePlayback());
    // Moving the vector preserves all spans into its immutable storage.
    views->source_=std::move(bytes);
    auto& s=views->scene_;
    s.info={description,primary.width,primary.height};
    s.pages=!pictures.empty()?unsigned(pictures.size()):pair?3u:2u;
    views->done_=true;
    s.draw=[data,pictures=std::move(pictures),pair,png](unsigned index,unsigned){
        // Match the first opening, including ICC conversion on a return
        // to page zero and when isolating an eye or moving the seam.
        if(!pictures.empty())return decode_jpeg_for_display(pictures.at(index)).image;
        auto im=png?decode_png_for_display(data).image:decode_jpeg_for_display(data).image;
        if(index==0)return im;
        auto w=im.width,h=im.height;
        require(w>=2&&!(w&1));
        for(unsigned y=0;y<h;++y){
            auto src=im.pixels.data()+size_t(y)*w*4;
            if(pair)std::memmove(im.pixels.data()+size_t(y)*w*2,src+(index-1)*w*2,w*2);
            else std::rotate(src,src+w*2,src+w*4);
        }
        if(pair){im.width=w/2;im.pixels.resize(size_t(w)*h*2);}
        return im;
    };
    return views;
}
} // namespace cpv
