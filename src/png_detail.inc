// A PNG has one continuous DEFLATE stream. While reading the overview,
// index differences between complete, colour-managed BGRA scanlines.
// Each key row starts a new independent group. Flat and repeating rows
// cost one descriptor. Hidden RGB under zero alpha is retained exactly.
namespace {
constexpr std::uint64_t fullPngPixels=64ull<<20;
constexpr std::uint64_t streamedPngPixels=128ull<<20;
bool panorama_png(View b){
    if(b.size()<33||!has_png_signature(b))return false;
    b=b.subspan(png_header_shift(b));
    return !b[28]&&be32(b,20)<=65536&&std::uint64_t(be32(b,16))*be32(b,20)>fullPngPixels;
}
class PngDetail final:public PhotoDetail {
    static constexpr unsigned group=64;
    static constexpr std::size_t limit=48u<<20;
    struct Patch {unsigned first,last;Bytes data;};
    std::vector<Patch> rows;
    Bytes previous,original;
    std::size_t used=0;
public:
    explicit PngDetail(View b){
        b=b.subspan(png_header_shift(b));
        width=be32(b,16);height=be32(b,20);
        if(!width||!height||width>65536||height>65536||
           std::uint64_t(width)*height>streamedPngPixels)bad();
        rows.reserve(height);
    }
    void add(View line){
        if(used>limit)return;
        if(line.size()!=4ull*width||rows.size()==height)bad();
        unsigned l=0,r=width;
        if(rows.size()%group){
            if(!std::memcmp(previous.data(),line.data(),line.size())){
                rows.push_back({});return;
            }
            while(l<r&&!std::memcmp(previous.data()+4*l,line.data()+4*l,4))++l;
            while(r>l&&!std::memcmp(previous.data()+4*(r-1),line.data()+4*(r-1),4))--r;
        }
        used+=4*(r-l);
        if(used>limit){
            // For photographic textures the encoded snapshot is cheaper.
            // Keep just that snapshot and stream a window on demand.
            std::vector<Patch>().swap(rows);Bytes().swap(previous);return;
        }
        rows.push_back({l,r,Bytes(line.begin()+4*l,line.begin()+4*r)});
        previous.assign(line.begin(),line.end());
    }
    void finish(Bytes& input){
        if(used>limit)original=std::move(input);
        else if(rows.size()!=height)bad();
        Bytes().swap(previous);
    }
    Image region(unsigned x,unsigned y,unsigned w,unsigned h,std::stop_token stop)const override{
        if(!w||!h||w>width||h>height||x>width-w||y>height-h||
           std::uint64_t(w)*h>(16ull<<20)||stop.stop_requested())bad();
        const auto stride=4ull*w;
        Image out{w,h,Bytes(stride*h)};
        if(!original.empty()){
            // The immutable input already passed CRC, filter, and Adler
            // checks during open. Stop after the last requested row.
            struct Complete{};
            unsigned i=0;
            try{
                png_rows(original,[&](View line){
                    if(stop.stop_requested())bad();
                    if(i>=y)std::memcpy(out.pixels.data()+stride*(i-y),line.data()+4*x,stride);
                    if(++i==y+h)throw Complete{};
                });
            }catch(const Complete&){return out;}
            bad();
        }
        for(unsigned i=y-y%group;i<y+h;++i){
            if(stop.stop_requested())bad();
            auto dst=out.pixels.data()+(i>y?(i-y)*stride:0);
            if(i>y&&i%group)std::memcpy(dst,dst-stride,stride);
            const auto& row=rows[i];
            const auto l=std::max(x,row.first),r=std::min(x+w,row.last);
            if(r>l)std::memcpy(dst+4*(l-x),row.data.data()+4*(l-row.first),4*(r-l));
        }
        return out;
    }
};
}
PngDisplay open_png_view(Bytes& input,std::shared_ptr<const PhotoDetail>& detail){
    detail.reset();
    if(!panorama_png(input))return decode_png_for_display(input);
    auto source=std::make_shared<PngDetail>(input);
    PngRow collect=[&](View line){source->add(line);};
    bool opaque=false;
    auto overview=parse_png(input,false,true,4096,false,nullptr,&collect,{},nullptr,&opaque);
    source->finish(input);
    detail=std::move(source);
    return {std::move(overview),false,false,opaque};
}
