#include "read_number.hpp"
#include <cstring>
#include "tiff.hpp"
#include "flat_raster.hpp"
#include "webp_alpha.hpp"
#include "heif_parallel.hpp"
#include "tiff_packbits.hpp"
#include "tiff_lzw.hpp"
#include "tiff_predictor.hpp"
#include "tiff_fax.hpp"
#include "deflate.hpp"
#include "jpeg.hpp"
#ifdef CPV_PIXEL_OPS
#include "heif_icc.hpp"
#endif
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstring>
#include <set>
#include <map>
#include <limits>
#include <stdexcept>
#include <utility>
namespace cpv {
namespace {
using View=std::span<const std::uint8_t>;
constexpr std::size_t limit=256u*1024u*1024u;
[[noreturn]] void bad(){throw std::runtime_error("invalid or unsupported TIFF");}
constexpr std::uint8_t reverseBits(std::uint8_t v){
    unsigned x=v;
    x=((x&0x55u)<<1)|((x>>1)&0x55u);
    x=((x&0x33u)<<2)|((x>>2)&0x33u);
    return static_cast<std::uint8_t>((x<<4)|(x>>4));
}
static_assert(reverseBits(0x12)==0x48&&reverseBits(0x80)==1);
struct Reader {
    TiffInput src;
    bool little;
    mutable std::vector<std::uint8_t> cache;
    mutable std::uint64_t start{};
    void check(std::uint64_t p,std::uint64_t n) const {
        if(p>src.length||n>src.length-p)bad();
    }
    View block(std::uint64_t p,std::uint64_t n,std::vector<std::uint8_t>& buffer) const {
        check(p,n);
        if(n>limit)bad();
        if(!src.read)return src.memory.subspan(p,n);
        buffer.resize(n);
        src.read(src.context,p,buffer);
        return buffer;
    }
    View at(std::uint64_t p,std::uint64_t n) const {
        check(p,n);
        if(!src.read)return src.memory.subspan(p,n);
        if(p<start||p-start>cache.size()||n>cache.size()-(p-start)){
            start=p;
            block(p,std::min(src.length-p,std::max<std::uint64_t>(8192,n)),cache);
        }
        return View(cache).subspan(p-start,n);
    }
    explicit Reader(TiffInput input):src(input),little(false){
        if(src.length>1ull<<42||(!src.read&&src.memory.size()!=src.length))bad();
        auto b=at(0,2);
        little=b[0]=='I'&&b[1]=='I';
        if(!little&&!(b[0]=='M'&&b[1]=='M'))bad();
    }
    std::uint16_t u16(std::uint64_t p) const {
        auto v=at(p,2);
        return static_cast<std::uint16_t>(little?(unsigned(v[0])|(unsigned(v[1])<<8)):(unsigned(v[1])|(unsigned(v[0])<<8)));
    }
    std::uint32_t u32(std::uint64_t p) const {
        auto v=at(p,4);std::uint32_t result=0;
        for(unsigned i=0;i<4;++i)result|=std::uint32_t(v[little?i:3-i])<<(8*i);
        return result;
    }
    std::uint64_t u64(std::uint64_t p) const {
        auto v=at(p,8);std::uint64_t result=0;
        for(unsigned i=0;i<8;++i)result|=std::uint64_t(v[little?i:7-i])<<(8*i);
        return result;
    }
};
struct Entry {unsigned type;std::uint64_t count;std::uint64_t value;};
struct Directory {
    const Reader& r;
    bool big;
    unsigned fieldBytes;
    std::uint64_t ifd,next,directoryEnd;
    std::map<unsigned,Entry> entries;
    Directory(const Reader& reader,std::uint64_t offset,unsigned cap=4096):r(reader){
        const auto magic=r.u16(2);
        big=magic==43;
        if(magic!=42&&!big)bad();
        if(big&&(r.u16(4)!=8||r.u16(6)!=0))bad();
        const std::uint64_t header=big?16:8, countBytes=big?8:2, entryBytes=big?20:12; fieldBytes=big?8:4;
        ifd=offset?offset:big?r.u64(8):r.u32(4);
        // Accept even IFD offsets for interoperability; all actual ranges
        // are checked with 64-bit arithmetic before converting to span indices.
        if(ifd<header||(big&&ifd%2))bad();
        const auto n=big?r.u64(ifd):r.u16(ifd);
        if(!n||n>std::min(4096u,cap))bad();
        r.check(ifd+countBytes,n*entryBytes);
        for(std::uint64_t i=0;i<n;++i){
            const auto p=ifd+countBytes+i*entryBytes;
            const auto tag=r.u16(p);
            if(tag==305||(!tag&&!r.u16(p+2)))continue; // Software is optional and sometimes duplicated by scanners.
            if(!entries.emplace(tag,Entry{r.u16(p+2),big?r.u64(p+4):r.u32(p+4),p+4+fieldBytes}).second)bad();
        }
        const auto nextField=ifd+countBytes+n*entryBytes;
        directoryEnd=nextField+fieldBytes;
        // Some fax writers end the file at the last complete IFD entry.
        // Only a self-contained single strip entirely before the IFD is
        // usable if its trailing link was lost.
        const auto singleFax=[&]{
            if(big||!entries.contains(273)||!entries.contains(279)||scalar(259,1)!=4)return false;
            auto pos=scalar(273,0),size=scalar(279,0);
            return pos>=8&&pos<ifd&&size&&size<=ifd-pos;
        };
        if(nextField==r.src.length&&singleFax()){directoryEnd=nextField;next=0;return;}
        next=big?r.u64(nextField):r.u32(nextField);
        if(next>=r.src.length&&singleFax())next=0;
        if(next){
            if(next<header||(big&&next%2)||next==ifd)bad();
            r.check(next,countBytes);
        }
    }
    std::uint64_t data(const Entry& e,std::uint64_t total) const {
        return total<=fieldBytes?e.value:(big?r.u64(e.value):r.u32(e.value));
    }
    std::string_view flavor() const {
        if(entries.contains(34412))return "LSM";
        if(auto i=entries.find(270);i!=entries.end()&&i->second.type==2&&i->second.count){
            const auto& e=i->second;
            try{
                auto bytes=r.at(data(e,e.count),std::min<std::uint64_t>(4096,e.count));
                std::string_view desc(reinterpret_cast<const char*>(bytes.data()),bytes.size());
                if(desc.starts_with("\xef\xbb\xbf"))desc.remove_prefix(3);
                desc.remove_prefix(std::min(desc.size(),desc.find_first_not_of(" \t\r\n")));
                if(desc.starts_with("Aperio"))return "SVS";
                // OME XML permits an arbitrary namespace prefix. Verify
                // the root's namespace as well as the qualified name.
                for(size_t at=0;(at=desc.find(":OME",at))!=desc.npos;at+=4){
                    const auto lt=desc.rfind('<',at);
                    if(lt==desc.npos||at<=lt+1||at-lt>64)continue;
                    auto prefix=desc.substr(lt+1,at-lt-1);
                    if(prefix.find_first_of(" \t\r\n:>/")!=prefix.npos)continue;
                    const auto close=desc.find('>',at);
                    const auto node=desc.substr(at,close-at);
                    if(node.starts_with(":OME")&&node.size()>4&&
                       std::string_view(" \t\r\n").find(node[4])!=node.npos&&
                       node.find(std::string("xmlns:")+std::string(prefix)+"=")!=node.npos&&
                       node.find("openmicroscopy.org/Schemas/OME/")!=node.npos)return "OME-TIFF";
                }
                for (std::string_view root:{"<OME","<OME:OME"}) {
                    auto at=desc.find(root);
                    if(at!=desc.npos && at+root.size()<desc.size() &&
                       std::string_view(" \t\r\n>").find(desc[at+root.size()])!=desc.npos)return "OME-TIFF";
                }
            }catch(const std::runtime_error&){} // Optional description.
        }
        if(entries.contains(34735) || entries.contains(34264) ||
           (entries.contains(33550) && entries.contains(33922)))return "GeoTIFF";
        return {};
    }
    std::vector<std::uint64_t> values64(unsigned tag,std::size_t count) const {
        const auto i=entries.find(tag);
        if(i==entries.end())bad();
        const auto& e=i->second;
        if(tag==274&&e.type==1&&count==1&&e.count==1)return {r.at(e.value,1)[0]};
        if(!count||e.count!=count||(e.type!=3&&e.type!=4&&!(big&&e.type==16)&&!(tag==330&&(e.type==13||(big&&e.type==18)))))bad();
        const std::size_t size=e.type==3?2:(e.type==4||e.type==13)?4:8;
        if(count>limit/size)bad();
        const auto total=count*size;
        const auto p=total<=fieldBytes?e.value:(big?r.u64(e.value):r.u32(e.value));
        r.check(p,total);
        std::vector<std::uint64_t> v;v.reserve(count);
        for(std::size_t k=0;k<count;++k)v.push_back(size==2?r.u16(p+k*size):size==4?r.u32(p+k*size):r.u64(p+k*size));
        return v;
    }
    std::vector<std::uint32_t> values(unsigned tag,std::size_t count) const {
        const auto wide=values64(tag,count);
        std::vector<std::uint32_t> v;v.reserve(count);
        for(auto x:wide){if(x>0xffffffffull)bad();v.push_back(static_cast<std::uint32_t>(x));}
        return v;
    }
    unsigned scalar(unsigned tag,std::uint32_t fallback,bool required=false) const {
        if(!entries.contains(tag)){if(required)bad();return fallback;}
        return values(tag,1).front();
    }
    struct Layout { unsigned w,h,photo,spp,channels,alpha,depth,format,orientation; };
    Layout layout() const {
        const auto w=scalar(256,0,true),h=scalar(257,0,true);
        if(!w||!h||w>(1u<<26)||h>(1u<<26))bad();
        // Some single-band floating point scans omit PhotometricInterpretation.
        const bool grayFloat=!entries.contains(262)&&scalar(277,1)==1&&
            scalar(339,1)==3&&scalar(258,1)==32;
        const auto compression=scalar(259,1);
        const auto samples=scalar(277,1);
        const bool bilevel=samples==1&&compression>=2&&compression<=4&&scalar(258,1)==1;
        const bool rgb=samples==3&&compression==1&&!entries.contains(320)&&!entries.contains(530);
        // Older separated writers sometimes leave the tag ID as 0xffff
        // with the original CMYK value and four uncompressed planes.
        const bool separated=!entries.contains(262)&&samples==4&&compression==1&&
            scalar(284,1)==2&&scalar(65535,0)==5&&!entries.contains(338);
        const auto photo=scalar(262,separated?5:bilevel?0:rgb?2:1,!grayFloat&&!bilevel&&!rgb&&!separated);
        const auto spp=scalar(277,photo==6&&compression==6?3:1),orientation=scalar(274,1);
        if(!spp||spp>16||orientation<1||orientation>8)bad();
        const bool lab=photo==8||photo==9||photo==10;
        if(photo>3&&photo!=5&&photo!=6&&!lab&&photo!=32844&&photo!=32845)bad();
        // ITU Lab may override its fax gamut with a six-value Decode tag.
        if(photo==10&&entries.contains(433))bad();
        const unsigned channels=photo==5?4:photo==2||photo==6||photo==32845||lab?3:1;
        if(photo==5&&(scalar(332,1)!=1||scalar(334,4)!=4||entries.contains(333)))bad();
        unsigned alpha=0;
        if(entries.contains(338)){
            if(spp<=channels||entries.at(338).type!=3)bad();
            auto extra=values(338,spp-channels);
            // The first extra may be alpha. Trailing unspecified samples
            // affect the source stride only. Never guess an alpha position.
            alpha=extra.front();
            // Some legacy writers use 999 to mark straight alpha.
            if(alpha==999&&(photo==1||photo==2))alpha=2;
            if(!std::all_of(extra.begin()+1,extra.end(),[](auto v){return !v;}))bad();
            if(!alpha){
                if(photo!=3&&photo!=5&&!(photo==1&&(entries.contains(34735)||scalar(284,1)==2)))bad();
            }else if(alpha>2||photo==6||(alpha==1&&(photo==0||photo==3||photo==5||lab)))bad();
        }else if(spp!=channels){
            // Legacy RGBX has no ExtraSamples declaration. Its fourth
            // component is padding, not evidence of transparency.
            if(photo!=2||spp!=4||scalar(284,1)!=1||(compression!=1&&compression!=5))bad();
        }
        auto common=[&](unsigned tag){
            if(!entries.contains(tag))return 1u;
            // A single unsigned SampleFormat applies to all samples
            // on some otherwise ordinary RGB strips.
            if(tag==339&&photo==2&&spp==3&&entries.at(tag).count==1&&scalar(tag,0)==1)return 1u;
            auto v=values(tag,spp);
            for(auto x:v)if(x!=v.front())bad();
            return v.front();
        };
        const unsigned depth=common(258),format=common(339);
        const bool nibbleRgb=photo==2&&depth==4&&format==1;
        if(!depth||(depth>16&&depth!=24&&depth!=32&&depth!=64)||
           (channels>1&&depth<6&&!nibbleRgb)||(photo==3&&depth>16)||(alpha&&depth<8&&!nibbleRgb))bad();
        if(!format||format>3||(format==3&&depth!=16&&depth!=32&&depth!=64)||
           (photo>=3&&photo!=32844&&photo!=32845&&format!=1)||(photo==5&&depth!=8&&depth!=16)||
           (lab&&depth!=8&&depth!=16)||(photo==10&&depth!=8)||(photo==6&&depth!=8))bad();
        return {w,h,photo,spp,channels,alpha,depth,format,orientation};
    }
    void inheritMap(const Directory& parent){
        // Reduced GeoTIFF directories normally omit the coordinate keys
        // and missing-data marker. Both point into this same source.
        if(!parent.entries.contains(34735) && !parent.entries.contains(42113))return;
        for(unsigned tag:{34735u,42113u}){
            auto it=parent.entries.find(tag);
            if(it!=parent.entries.end())entries.try_emplace(tag,it->second);
        }
    }
    TiffLevel level() const {
        auto l=layout();
        return {ifd,l.w,l.h,l.orientation,l.alpha!=0||entries.contains(42113)};
    }
    unsigned epsg() const {
        if(!entries.contains(34735))return 0;
        const auto& e=entries.at(34735);
        if(e.type!=3||e.count<4||e.count>16384)return 0;
        auto keys=values(34735,e.count);
        unsigned code=0;
        for(unsigned k=4;k+3<keys.size()&&k/4<=keys[3];k+=4){
            if(keys[k+1]||keys[k+2]!=1||keys[k+3]==32767)continue;
            if(keys[k]==3072)return keys[k+3];
            if(keys[k]==2048)code=keys[k+3];
        }
        return code;
    }
    Image render(TiffRegion region,double* range,bool survey=false,bool prefix=false) const;
    std::vector<std::uint8_t> jpegScan(View scan,unsigned w,unsigned h,unsigned hs,unsigned vs) const;
};
}
std::string_view tiff_format(TiffInput input) noexcept{
    try{
        Reader reader(input);
        return Directory(reader,0).flavor();
    }catch(...){return {};}
}
std::vector<TiffPage> tiff_pages(TiffInput input,bool firstOnly,unsigned cap){
    Reader r(input);
    std::vector<TiffPage> pages;
    std::set<std::uint64_t> seen;
    std::uint64_t offset=0;
    unsigned budget=65536;
    std::uint64_t map=0;
    bool aperio=false,ome=false;
    do{
        Directory d(r,offset,cap);
        if(!seen.insert(d.ifd).second||seen.size()>1024||d.entries.size()>budget)bad();
        budget-=static_cast<unsigned>(d.entries.size());
        offset=d.next;
        const unsigned flags=d.scalar(254,0);
        if(!pages.empty()&&(flags&4))continue;
        if(pages.empty()) {
            auto flavor=d.flavor();
            aperio=flavor=="SVS";
            ome=flavor=="OME-TIFF";
        }
        else if(aperio && (flags&1) && !d.entries.contains(324)) {
            // A strip-based associated label can have the same aspect ratio as the slide.
            // Keep the dedicated reduced thumbnails (NewSubfileType zero).
            if(auto i=d.entries.find(270);i!=d.entries.end() && i->second.type==2 && i->second.count) {
                auto &e=i->second;
                try {
                    auto bytes=r.at(d.data(e,e.count),std::min<std::uint64_t>(e.count,4096));
                    std::string_view desc(reinterpret_cast<const char*>(bytes.data()),bytes.size());
                    if(desc.starts_with("\xef\xbb\xbf"))desc.remove_prefix(3);
                    desc.remove_prefix(std::min(desc.size(),desc.find_first_not_of(" \t\r\n")));
                    if(desc.starts_with("label ") || desc.find("\nlabel ")!=desc.npos ||
                       desc.starts_with("macro ") || desc.find("\nmacro ")!=desc.npos)continue;
                } catch(const std::runtime_error&) {}
            }
        }
        // Aperio stores reduced levels as ordinary IFDs. Label and macro
        // images must not replace the slide when choosing a pyramid level.
        if(aperio&&!pages.empty()){
            if(!(flags&8)){
                try{
                    auto level=d.level();
                    const auto& full=pages.front().full;
                    auto a=std::uint64_t(full.width)*level.height,b=std::uint64_t(full.height)*level.width;
                    if(level.width<full.width&&level.height<full.height&&
                       std::max(a,b)-std::min(a,b)<=std::max(full.width,full.height))
                        pages.front().levels.push_back(level);
                }catch(const std::runtime_error&){}
            }
            continue;
        }
        if(!pages.empty() && (flags&1) && !(flags&8)){
            if(map)d.inheritMap(Directory(r,map,cap));
            try{pages.back().levels.push_back(d.level());}catch(const std::runtime_error&){}
            continue;
        }
        if(firstOnly&&!pages.empty())break;
        if(d.entries.contains(50706)||d.entries.contains(33422)||
           (!d.big&&d.entries.contains(271)&&d.flavor().empty()&&(d.entries.contains(330)||d.entries.contains(50740))))bad();
        pages.push_back({d.level(),{},d.epsg()});
        map=(d.entries.contains(34735)||d.entries.contains(42113))?d.ifd:0;
        if(d.entries.contains(330)){
            const auto n=d.entries.at(330).count;
            if(n>64)bad();
            for(auto sub:d.values64(330,n)){
                if(!sub||!seen.insert(sub).second||seen.size()>1024)bad();
                Directory child(r,sub,cap);
                if(child.entries.size()>budget)bad();
                budget-=static_cast<unsigned>(child.entries.size());
                const auto subFlags=child.scalar(254,1);
                // Some OME writers explicitly store zero in reduced
                // SubIFDs. Geometry and orientation are checked by tiff_level.
                if(((subFlags&1) || (ome && !subFlags)) && !(subFlags&12)){
                    child.inheritMap(d);
                    try{pages.back().levels.push_back(child.level());}catch(const std::runtime_error&){}
                }
            }
        }
    }while(offset);
    return pages;
}
TiffLevel tiff_level(const TiffPage& page,unsigned edge){
    const auto main=page.full;
    auto best=main;
    for(auto v:page.levels){
        if(v.orientation!=main.orientation||v.alpha!=main.alpha||
           v.width>best.width||v.height>best.height||
           (v.width==best.width && v.height==best.height)||std::max(v.width,v.height)<edge)continue;
        auto a=std::uint64_t(v.width)*main.height,b=std::uint64_t(v.height)*main.width;
        if(std::max(a,b)-std::min(a,b)<=std::max(main.width,main.height))best=v;
    }
    return best;
}
namespace {
double floating(std::uint64_t bits,unsigned depth){
    if(depth==64)return std::bit_cast<double>(bits);
    if(depth==32)return std::bit_cast<float>(static_cast<std::uint32_t>(bits));
    const unsigned e=(bits>>10)&31,m=bits&1023;
    if(e==31)return std::numeric_limits<double>::quiet_NaN();
    const double v=e?std::ldexp(double(1024+m),int(e)-25):double(m)/16777216;
    return bits&32768?-v:v;
}
void restore(std::vector<std::uint8_t>& bytes,std::size_t row,unsigned depth,unsigned stride,bool little,unsigned predictor){
    if(predictor==2&&depth<=16&&stride<=4){
        undo_tiff_predictor2(bytes,row,depth,stride,little);
        return;
    }
    const unsigned n=depth/8;
    std::vector<std::uint8_t> shuffled;
    if(predictor==3)shuffled.resize(row);
    for(std::size_t p=0;p<bytes.size();p+=row){
        auto* line=bytes.data()+p;
        if(predictor==3){
            // Technical Note 3: the delta chain continues across byte planes.
            for(std::size_t i=stride;i<row;++i)line[i]+=line[i-stride];
            for(unsigned k=0;k<n;++k)
                for(std::size_t i=0;i<row/n;++i)shuffled[i*n+(little?n-1-k:k)]=line[k*(row/n)+i];
            std::memcpy(line,shuffled.data(),row);
        }else{
            for(std::size_t i=n*stride;i<row;i+=n){
                unsigned carry=0;
                for(unsigned k=0;k<n;++k){
                    const auto j=i+(little?k:n-1-k);
                    carry+=unsigned(line[j])+line[j-n*stride];
                    line[j]=static_cast<std::uint8_t>(carry);
                    carry>>=8;
                }
            }
        }
    }
}
std::uint8_t unit(double v){
    return !(v>0)?0:v>=1?255:static_cast<std::uint8_t>(v*255+0.5);
}
void lab(std::uint8_t* dst,unsigned l,unsigned a,unsigned b,unsigned depth,unsigned photo){
    // CIELab is signed. ICC v2 Lab offsets neutral chroma by 128 and
    // represents L*=100 as 0xff00 in a 16-bit sample. T.42 has a
    // different default a*, b* gamut for 8-bit fax images.
    const auto chroma=[&](unsigned v,bool blue){
        if(photo==9)return (int(v)-(1<<(depth-1)))/(depth==8?1.:256.);
        if(photo==10)return blue?(int(v)-96)*(200./255):(int(v)-128)*(170./255);
        return (v<1u<<(depth-1)?int(v):int(v)-(1<<depth))/(depth==8?1.:256.);
    };
    const auto inv=[](double f){return f>6./29?f*f*f:(f-4./29)*(108./841);};
    const auto maxL=photo==9&&depth==16?65280u:(1u<<depth)-1;
    const double t=(100.*std::min(l,maxL)/maxL+16)/116;
    const double x=.96422*inv(t+chroma(a,false)/500),y=inv(t),z=.82521*inv(t-chroma(b,true)/200);
    const auto encode=[](double v){return unit(v<=.0031308?12.92*v:1.055*std::pow(v,1/2.4)-.055);};
    dst[2]=encode(3.1338561*x-1.6168667*y-.4906146*z);
    dst[1]=encode(-.9787684*x+1.9161415*y+.033454*z);
    dst[0]=encode(.0719453*x-.2289914*y+1.4052427*z);
}
// Chunky 16-bit RGB pixels to opaque BGRA. For word = 256*h+l,
// rounding word/257 gives h plus the nearest integer to (l-h)/257.
// Keep both corrections in signed 16-bit lanes. The AMD64 fourth load consumes
// two bytes of the next pixel, so the last pixel always uses the scalar tail.
template<bool little>
void rgb16(const std::uint8_t* src,std::uint8_t* dst,unsigned count){
#if defined(CPV_ARM64)
#include "arch/arm64/rgb16.inc"
#else
#include "arch/amd64/rgb16.inc"
#endif
    while(count--){
        for(unsigned i=0;i<3;++i,src+=2){
            const auto word=unsigned(src[little?0:1])+256u*src[little?1:0];
            dst[2-i]=static_cast<std::uint8_t>((word+128)/257);
        }
        dst[3]=255;dst+=4;
    }
}
// Old-style JPEG stores the table payloads outside the entropy-coded
// scan. Recreate a bounded baseline header for the shared JPEG decoder.
std::vector<std::uint8_t> Directory::jpegScan(View scan,unsigned w,unsigned h,unsigned hs,unsigned vs) const {
    if(scan.size()>limit-4096||scalar(515,0))bad();
    std::vector<std::uint8_t> stream{255,216};
    auto byte=[&](unsigned v){stream.push_back(static_cast<std::uint8_t>(v));};
    auto word=[&](unsigned v){byte(v>>8);byte(v);};
    for(unsigned tag=519;tag<=521;++tag){
        auto positions=values64(tag,3);
        for(unsigned i=0;i<3;++i){
            unsigned n=64;
            if(tag!=519){
                n=16;
                for(auto x:r.at(positions[i],16))n+=x;
                if(n>272)bad();
            }
            word(tag==519?0xffdb:0xffc4);word(3+n);byte(i+(tag==521?16:0));
            auto table=r.at(positions[i],n);
            stream.insert(stream.end(),table.begin(),table.end());
        }
    }
    word(0xffc0);word(17);byte(8);word(h);word(w);byte(3);
    for(unsigned i=0;i<3;++i){byte(i+1);byte(i?17:hs*16+vs);byte(i);}
    word(0xffda);word(12);byte(3);
    for(unsigned i=0;i<3;++i){byte(i+1);byte(i*17);}
    byte(0);byte(63);byte(0);
    stream.insert(stream.end(),scan.begin(),scan.end());
    if(scan.size()<2||scan[scan.size()-2]!=255||scan.back()!=217)word(0xffd9);
    return stream;
}
// SGILog luminance uses two independently run-coded byte planes per row.
// ThunderScan packs absolute nibbles, repeats and signed two- or
// three-bit deltas. Each row starts a new predictor at black.
// NeXT 2-bit grayscale. A line can be verbatim, a byte span on
// white, or runs whose high two bits hold the sample.
std::vector<std::uint8_t> nextGray(View src,unsigned w,unsigned h){
    const auto stride=(std::size_t(w)+3)/4;
    std::vector<std::uint8_t> out(stride*h,255);
    std::size_t pos=0;
    auto read=[&](){if(pos==src.size())bad();return unsigned(src[pos++]);};
    auto word=[&](){auto hi=read();return hi*256+read();};
    for(unsigned y=0;y<h;++y){
        auto* row=out.data()+y*stride;
        auto code=read();
        if(code==0||code==64){
            const auto start=code?word():0;
            const auto size=code?word():stride;
            if(start>stride||size>stride-start||size>src.size()-pos)bad();
            if(size)std::memcpy(row+start,src.data()+pos,size);
            pos+=size;
            continue;
        }
        unsigned x=0;
        for(;;){
            const auto count=code&63;
            if(!count||count>w-x)bad();
            for(unsigned i=0;i<count;++i,++x){
                const auto shift=6-2*(x%4);
                row[x/4]=std::uint8_t((row[x/4]&~(3u<<shift))|((code>>6)<<shift));
            }
            if(x==w)break;
            code=read();
        }
    }
    if(pos!=src.size())bad();
    return out;
}
std::vector<std::uint8_t> thunder(View src,unsigned w,unsigned h,unsigned* complete=nullptr){
    const auto stride=(w+1ull)/2;
    std::vector<std::uint8_t> out(stride*h);
    std::size_t pos=0;
    for(unsigned y=0;y<h;++y){
        if(complete&&pos==src.size()&&y){
            *complete=y;
            out.resize(y*stride);
            return out;
        }
        unsigned x=0,v=0;
        auto emit=[&](unsigned sample){
            if(x==w)bad();
            v=sample&15;
            out[y*stride+x/2]|=std::uint8_t(v<<((x&1)?0:4));
            ++x;
        };
        while(x<w){
            if(pos==src.size())bad();
            unsigned op=src[pos++];
            switch(op>>6){
            case 0:
                for(unsigned j=0;j<op;++j)emit(v);
                break;
            case 3:emit(op);break;
            default:{
                const unsigned bits=(op&128)?3:2,skip=1u<<(bits-1),mask=2*skip-1;
                for(unsigned b=6;b;b-=bits){
                    unsigned d=(op>>(b-bits))&mask;
                    if(d!=skip)emit(v+(d>skip?d-2*skip:d));
                }
            }}
        }
    }
    if(pos!=src.size())bad();
    return out;
}
std::vector<std::uint8_t> logLuminance(View src,unsigned w,unsigned h,unsigned bytes){
    std::vector<std::uint8_t> out(std::size_t(w)*h*bytes);
    std::size_t pos=0;
    for(unsigned y=0;y<h;++y)for(unsigned k=0;k<bytes;++k){
        unsigned x=0;
        while(x<w){
            if(pos==src.size())bad();
            const unsigned op=src[pos++],n=op>=128?op-126:op;
            if(!n||n>w-x||(op>=128?1:n)>src.size()-pos)bad();
            for(unsigned j=0;j<n;++j)
                out[bytes*(std::size_t(y)*w+x+j)+k]=src[pos+(op>=128?0:j)];
            pos+=op>=128?1:n;x+=n;
        }
    }
    if(pos!=src.size())bad();
    return out;
}
Image Directory::render(TiffRegion region,double* range,bool survey,bool prefix) const {
    const bool little=r.little;
    const auto [w,declaredHeight,photo,spp,channels,alpha,depth,format,orientation]=layout();
    auto h=declaredHeight;
    const auto compression=scalar(259,1);
    const bool interchange=compression==6&&entries.contains(513)&&(photo==6||photo==2||photo<=1);
    const bool oldScan=compression==6&&!interchange&&photo==6&&scalar(512,0)==1;
    const bool jpeg=compression==7||interchange||oldScan;
    bool studio=false;
    const bool logL=photo==32844&&compression==34676;
    const bool luv=photo==32845&&compression==34676;
    if((photo==32844||photo==32845||compression==34676)&&
       ((!logL&&!luv)||spp!=(luv?3u:1u)||depth!=16||format!=2||scalar(284,1)!=1||scalar(317,1)!=1))bad();
    const bool scan4=compression==32809;
    if(scan4&&(spp!=1||depth!=4||photo>1||format!=1))bad();
    const bool fax=compression==2||compression==3||compression==4;
    const bool cmyk=photo==5;
    const CmykIcc* ink=nullptr;
#ifdef CPV_PIXEL_OPS
    CmykIcc profile;
    if(cmyk&&entries.contains(34675)){
        const auto& e=entries.at(34675);
        if(e.type==7&&e.count>=132&&e.count<=4u*1024*1024){
            auto pos=data(e,e.count);
            if(pos<=r.src.length&&e.count<=r.src.length-pos){
                std::vector<std::uint8_t> buffer;
                profile=read_cmyk_icc(r.block(pos,e.count,buffer));
                if(profile)ink=&profile;
            }
        }
    }
#endif
    const bool rgba=photo==2&&compression==7&&depth==8&&spp==4&&alpha==2&&scalar(284,1)==1;
    if(jpeg&&(photo==3||(photo>=8&&photo<=10)||format!=1||(!rgba&&spp!=channels)))bad();
    const auto planar=scalar(284,1);
    if(planar!=1&&planar!=2)bad();
    // 50013 is the legacy ZIP tag used by some Adobe writers.
    const bool zlibCompression=compression==8||compression==32946||compression==50013;
    const auto predictor=scalar(317,1);

    const bool webp=compression==50001;
    if(webp&&(photo!=2||depth!=8||format!=1||planar!=1||predictor!=1||
             (spp!=3&&!(spp==4&&alpha==2))))bad();
    const bool nextCodec=compression==32766;
    if(nextCodec&&(depth!=2||photo>1||spp!=1||format!=1||predictor!=1||scalar(266,1)!=1))bad();
    if((!nextCodec&&!webp&&compression!=1&&compression!=32773&&compression!=5&&!zlibCompression&&!jpeg&&!fax&&!logL&&!luv&&!scan4)||
       !predictor||predictor>3||(predictor==3&&format!=3))bad();
    const bool tiled=entries.contains(322)||entries.contains(323)||entries.contains(324)||entries.contains(325);
    const bool oldTiles=tiled&&!entries.contains(324)&&!entries.contains(325)&&
        entries.contains(32996)&&entries.contains(32997)&&entries.contains(32998)&&scalar(278,0)==scalar(323,0);
    // RowsPerStrip alone is redundant when explicit tile offsets and
    // counts describe the data. Conflicting strip arrays remain invalid.
    if(tiled&&!oldTiles&&(entries.contains(273)||entries.contains(279)))bad();
    const bool predictiveGray=compression==7&&photo<=1&&(depth==12||depth==16)&&planar==1;
    if(jpeg&&((depth!=8&&!predictiveGray)||(alpha&&!rgba)||predictor!=1||(planar==2&&photo==6)))bad();
    if(fax&&(depth!=1||photo>1||spp!=1||alpha||predictor!=1))bad();
    const auto faxOptions=compression==3?scalar(292,0):compression==4?scalar(293,0):0u;
    if(fax&&(compression==3?(faxOptions&~5u)!=0:faxOptions!=0))bad();
    if(predictor!=1&&((depth!=8&&depth!=16&&depth!=32&&depth!=64)||(compression!=5&&!zlibCompression)))bad();
    // Normalize raw storage bytes before byte-oriented codecs.
    // Fax reads the declared bit order itself; JPEG markers stay unchanged.
    const auto fill=scalar(266,1);
    if(fill!=1&&fill!=2)bad();
    unsigned hsub=1,vsub=1;
    bool rec709=false;
    std::vector<std::uint8_t> tableBuffer;
    View jpegTables{};
    if(jpeg||photo==6){
        if(jpeg&&entries.contains(347)){
            const auto& t=entries.at(347);
            if(t.type!=7||t.count<4||t.count>1024u*1024u)bad();
            jpegTables=r.block(data(t,t.count),t.count,tableBuffer);
        }
        if(photo==6){
            const auto sub=entries.contains(530)?values(530,2):std::vector<std::uint32_t>{2,2};
            hsub=sub[0];vsub=sub[1];
            if(!((hsub==1&&vsub==1)||(hsub==2&&(vsub==1||vsub==2))||
                 (!jpeg&&hsub==4&&(vsub==1||vsub==2||vsub==4))))bad();
            const auto positioning=scalar(531,1);
            if(positioning!=1&&(positioning!=2||jpeg))bad();
            // Keep the JPEG path on its own matrix. Raw YCbCr also supports BT.709.
            auto rational=[&](unsigned tag,std::span<const double> expected){
                const auto& t=entries.at(tag);
                if(t.type!=5||t.count!=expected.size())bad();
                const auto size=t.count*8;
                const auto p=size<=fieldBytes?t.value:(big?r.u64(t.value):r.u32(t.value));
                r.check(p,size);
                constexpr std::array<double,3> hd{0.2126,0.7152,0.0722};
                constexpr std::array<double,6> video{16,235,128,240,128,240};
                bool match=true,hdMatch=tag==529&&!jpeg,videoMatch=tag==532&&!jpeg;
                for(std::size_t i=0;i<expected.size();++i){
                    const auto a=r.u32(p+i*8),b=r.u32(p+i*8+4);
                    if(!b)bad();
                    const auto delta=double(a)/b-expected[i];
                    if(delta< -0.00011||delta>0.00011)match=false;
                    if(hdMatch&&std::abs(double(a)/b-hd[i])>0.00011)hdMatch=false;
                    if(videoMatch&&std::abs(double(a)/b-video[i])>0.00011)videoMatch=false;
                }
                // Some Xerox JPEG scanners write 0.144 for the last
                // BT.601 coefficient. The embedded JPEG uses standard YCbCr.
                if(!match&&!hdMatch&&!videoMatch){
                    if(!jpeg||tag!=529||!entries.contains(271)||entries.at(271).type!=2||
                       entries.at(271).count<5||std::memcmp(r.at(data(entries.at(271),entries.at(271).count),5).data(),"Xerox",5))bad();
                    constexpr double scanner[]{.299,.587,.144};
                    for(unsigned k=0;k<3;++k)
                        if(std::abs(double(r.u32(p+k*8))/r.u32(p+k*8+4)-scanner[k])>.00011)bad();
                }
                if(videoMatch)studio=true;
                if(hdMatch)rec709=true;
            };
            constexpr std::array<double,3> coeff{0.299,0.587,0.114};
            constexpr std::array<double,6> range{0,255,128,255,128,255};
            if(entries.contains(529))rational(529,coeff);
            if(oldScan&&entries.contains(532)&&entries.at(532).type==4){
                if(values(532,6)!=std::vector<std::uint32_t>{16,235,128,240,128,240})bad();
                studio=true;
            }else if(entries.contains(532))rational(532,range);
        }
    }
    const bool ycc=!jpeg&&photo==6;
    const bool separateYcc=ycc&&planar==2;
    if(ycc&&(separateYcc?((compression!=1&&compression!=5&&!zlibCompression&&compression!=32773)||fill!=1||predictor>2):predictor!=1))bad();
    const unsigned maxSample=depth>=32?0xffffffffu:(1u<<depth)-1;
    bool noData=false;
    double missing=0;
    if((photo<=1||(photo==2&&!jpeg&&!webp))&&entries.contains(42113)){
        const auto& e=entries.at(42113);
        if(e.type==2&&e.count>1&&e.count<=128){
            auto bytes=r.at(data(e,e.count),e.count);
            const char* p=reinterpret_cast<const char*>(bytes.data());
            const auto end=p+e.count-(bytes.back()==0);
            auto space=[](char c){return c==' '||c=='\t'||c=='\n'||c=='\r';};
            while(p<end&&space(*p))++p;
            auto result=::cpv::read_number(p,end,missing);
            while(result.ptr<end&&space(*result.ptr))++result.ptr;
            noData=result.ec==std::errc{}&&result.ptr==end;
            if(format==3&&depth==32)missing=static_cast<float>(missing);
        }
    }
    std::vector<std::uint32_t> colors;
    if(photo==3){
        const auto count=3u*(1u<<depth);
        const auto i=entries.find(320);
        if(i==entries.end()||i->second.type!=3)bad();
        colors=values(320,count);
    }

    const auto blockWidth=tiled?scalar(322,0,true):w;
    auto blockHeight=tiled?scalar(323,0,true):scalar(278,0xffffffffu);
    // RowsPerStrip=0 occurs in single-strip exports. The only strip must
    // cover the entire page and still pass the codec's exact output checks.
    if(!blockHeight&&!tiled&&entries.contains(273)&&entries.at(273).count==1&&
       (compression==1||(planar==1&&entries.contains(279)&&entries.at(279).count==1&&
        (compression==5||compression==8||compression==32946||compression==32773))))blockHeight=h;
    if(!blockWidth||!blockHeight||(tiled&&(blockWidth%16||blockHeight%16)))bad();
    if(oldScan&&(tiled||planar!=1||blockHeight<h))bad();
    unsigned legacyRows=0;
    if(interchange){
        if(tiled||planar!=1)bad();
        legacyRows=blockHeight;
        // OJPEG often splits one entropy scan into contiguous pieces
        // rather than restarting JPEG at each TIFF strip boundary.
        blockHeight=h;
    }
    if(jpeg){
        if(tiled&&(blockWidth%(8*hsub)||blockHeight%(8*vsub)))bad();
        if(!tiled&&blockHeight<h&&blockHeight%(8*vsub))bad();
        if(blockWidth>65535||(tiled&&blockHeight>65535))bad();
    }
    const auto rowBytes=luv?4ull*blockWidth:separateYcc?blockWidth:ycc?((std::uint64_t(blockWidth)+hsub-1)/hsub)*(hsub*vsub+2):jpeg?std::uint64_t(blockWidth)*4:(std::uint64_t(blockWidth)*(planar==2?1:spp)*depth+7)/8;
    if(!rowBytes||rowBytes>limit)bad();
    const std::uint64_t across=(std::uint64_t(w)+blockWidth-1)/blockWidth;
    const std::uint64_t down=(std::uint64_t(h)+blockHeight-1)/blockHeight;
    const unsigned planes=planar==2?spp:1;
    if(separateYcc&&down>1&&blockHeight%vsub)bad();
    if(across*down>1048576/planes)bad();
    const std::size_t blocks=static_cast<std::size_t>(across*down);
    const auto totalBlocks=blocks*planes;
    const auto encodedBlocks=interchange?1u+(h-1)/legacyRows:totalBlocks;
    if(encodedBlocks>1048576)bad();
    // A palette writer can pad the tile grid with a complete extra
    // row. Require the correct raw size at every consecutive boundary.
    auto storedBlocks=encodedBlocks;
    if(tiled&&!oldTiles&&photo==3&&spp==1&&compression==1&&w%blockWidth==0&&h%blockHeight==0&&
       entries.contains(324)&&entries.at(324).count==encodedBlocks+across&&encodedBlocks+across<=1048576)
        storedBlocks+=across;
    auto offsets=values64(tiled&&!oldTiles?324:273,storedBlocks);
    auto counts=values64(tiled&&!oldTiles?325:279,storedBlocks);
    if(storedBlocks!=encodedBlocks){
        for(std::size_t i=0;i<storedBlocks;++i){
            if(counts[i]!=rowBytes*blockHeight||(i&&offsets[i]!=offsets[i-1]+counts[i-1]))bad();
            r.check(offsets[i],counts[i]);
        }
        offsets.resize(encodedBlocks);counts.resize(encodedBlocks);
    }
    std::vector<std::uint8_t> jpegPrefix;
    if(interchange){
        auto end=offsets.front();
        for(std::size_t i=0;i<encodedBlocks;++i){
            if(!counts[i]||offsets[i]!=end)bad();
            r.check(end,counts[i]);end+=counts[i];
        }
        auto start=offsets.front();
        auto hasSOI=[&](std::uint64_t at){
            const auto bytes=r.at(at,2);
            return bytes[0]==255&&bytes[1]==216;
        };
        if(!hasSOI(start)){
            const auto base=scalar(513,0,true),length=scalar(514,0,true);
            if(!base||base>=start||start-base>1048576||!hasSOI(base))bad();
            if(length>=start-base){
                // The interchange extent can include the marker omitted
                // from the last strip. Accept only the exact EOI boundary.
                const auto declared=std::uint64_t(base)+length;
                if(declared>end&&declared-end<=2&&declared<=r.src.length){
                    auto eoi=r.at(declared-2,2);
                    if(eoi[0]==255&&eoi[1]==217)end=declared;
                }
                start=base;
            }else{
                // The directory can separate a table header from SOS.
                if(length<4)bad();
                auto sos=r.at(start,2);if(sos[0]!=255||sos[1]!=218)bad();
                auto header=r.at(base,length);
                jpegPrefix.assign(header.begin(),header.end());
            }
        }
        if(end-start>limit-jpegPrefix.size())bad();
        offsets[0]=start;counts[0]=end-start;
    }
    // A fax with a missing byte count can occupy the rest of the
    // file. Only the last single strip can be delimited by EOF.
    if(fax&&!tiled&&totalBlocks==1&&!counts[0]&&!next&&
       offsets[0]>=directoryEnd&&offsets[0]<r.src.length)
        counts[0]=r.src.length-offsets[0];
    std::vector<unsigned> missingLines;
    std::vector<std::uint8_t> recovered;
    // A complete directory can outlive the tail of its image data. Only
    // recover a contiguous, physically truncated strip run. All colour
    // planes must cover the same output rows. Earlier strips remain strict.
    std::size_t recoveredIndex=blocks-1;
    if(prefix&&!tiled&&!next&&!r.src.contiguousOnly&&!survey&&!range&&!noData&&
       (compression==1||compression==5||compression==32773||zlibCompression)&&
       (orientation==1||orientation==2)&&format==1&&photo<=3&&fill==1&&
       offsets.front()>=directoryEnd&&offsets.front()<r.src.length&&
       (offsets.back()>=r.src.length||counts.back()>r.src.length-offsets.back())){
        if(std::uint64_t(w)*h>limit/4||rowBytes>limit/h||rowBytes*h>limit/planes)bad();
        for(const auto& [tag,e]:entries){
            if(tag!=273&&tag!=279&&tag!=258&&tag!=320&&tag!=338&&tag!=339)continue;
            const auto bytes=e.count*(e.type==3?2:e.type==4?4:8);
            if(bytes>fieldBytes){
                auto start=data(e,bytes);
                if(start>offsets.front()||bytes>offsets.front()-start)bad();
            }
        }
        auto end=offsets.front();
        for(std::size_t i=0;i<totalBlocks;++i){
            auto n=std::min<std::uint64_t>(blockHeight,h-std::uint64_t(i%blocks)*blockHeight);
            if(offsets[i]!=end||!counts[i]||counts[i]>limit||end>UINT64_MAX-counts[i]||
               (compression==1&&counts[i]!=n*rowBytes))bad();
            end+=counts[i];
        }
        recoveredIndex=(planes-1)*blocks;
        while(recoveredIndex<totalBlocks&&offsets[recoveredIndex]<=r.src.length&&
              counts[recoveredIndex]<=r.src.length-offsets[recoveredIndex])++recoveredIndex;
        if(recoveredIndex==totalBlocks||offsets[recoveredIndex]>r.src.length)bad();
        const auto y=unsigned((recoveredIndex%blocks)*blockHeight);
        const auto n=std::min(h-y,blockHeight);
        auto& count=counts[recoveredIndex];
        count=r.src.length-offsets[recoveredIndex];
        unsigned rows=0;
        if(compression==1){
            rows=unsigned(count/rowBytes);
            count=rows*rowBytes;
        }else if(count>=(compression==32773?1u:compression==5?2u:6u)){
            std::vector<std::uint8_t> buffer;
            auto part=r.block(offsets[recoveredIndex],count,buffer);
            if(compression==32773)recovered=recover_tiff_packbits(part,rowBytes,n);
            else if(compression==5)recovered=recover_tiff_lzw(part,rowBytes*n);
            else recovered=deflate::inflate_zlib_prefix(part,rowBytes*n);
            rows=unsigned(recovered.size()/rowBytes);
            recovered.resize(rows*rowBytes);
            if(predictor!=1&&rows)restore(recovered,rowBytes,depth,planes==1?spp:1,little,predictor);
        }
        if(rows>n||(!y&&!rows))bad();
        h=y+rows;
    }else if(prefix&&compression==8){
        // A scanner may write an extra pad row into a fixed-size buffer
        // with a broken Adler trailer. Accept only a complete raw member
        // and the known flush/zero-fill envelope, for partial display.
        if(tiled||blocks!=1||planar!=1||orientation!=1||fill!=1||photo!=2||spp!=3||
           format!=1||depth!=8||predictor!=2||r.src.contiguousOnly||noData||survey||range||
           rowBytes>limit/(h+1)||std::uint64_t(w)*h>limit/4)bad();
        std::vector<std::uint8_t> buffer;
        auto z=r.block(offsets.front(),counts.front(),buffer);
        if(z.size()<12||z[0]!=120||(z[1]&32)||(256*z[0]+z[1])%31||z.back()!=0)bad();
        auto end=z.size();
        while(end>6&&!z[end-1])--end;
        if(z[end-1]!=255||z[end-2]!=255||z[end-3]||z[end-4])bad();
        std::size_t used=0;
        recovered=deflate::inflate_raw_member(z.subspan(2),rowBytes*(h+1),used);
        if(used+6>end||end-used>65536||recovered.size()!=rowBytes*(h+1))bad();
        recovered.resize(rowBytes*h);
        restore(recovered,rowBytes,depth,spp,little,predictor);
    }else if(prefix&&(scan4||compression==3||compression==4)){
        // Complete rows of one damaged fax strip, or the last strip of
        // an otherwise intact ThunderScan page. Keep the original stride.
        if(tiled||planar!=1||orientation!=1||fill!=1||survey||range||noData||
           std::uint64_t(w)*h>limit/4||r.src.contiguousOnly||(!scan4&&blocks!=1))bad();
        const auto first=unsigned((blocks-1)*blockHeight);
        unsigned lines=h-first;
        std::vector<std::uint8_t> buffer;
        const auto last=r.block(offsets.back(),counts.back(),buffer);
        if(scan4)recovered=thunder(last,w,lines,&lines);
        else recovered=recover_tiff_fax(last,w,lines,compression,faxOptions,fill,missingLines);
        if(!lines||lines>h-first)bad();
        h=first+lines;
    }else if(prefix){
        bad();
    }
    // A few planar writers record a scanline size instead of a plane
    // size. Infer only when *every* boundary, including the IFD, agrees.
    const auto planeBytes=rowBytes*h;
    const bool contiguousPlanes=compression==1&&!tiled&&planes==3&&blocks==1&&
        offsets[0]>=8&&offsets[0]<ifd&&planeBytes<limit&&offsets[0]+3*planeBytes==ifd&&
        offsets[1]==offsets[0]+planeBytes&&offsets[2]==offsets[1]+planeBytes&&
        counts[0]==counts[1]&&counts[1]==counts[2]&&counts[0]==std::uint64_t(w)*3;
    auto blockRows=[&](std::size_t i)->std::uint64_t{
        return tiled?blockHeight:std::min<std::uint64_t>(blockHeight,h-(i/across)*blockHeight);
    };
    const bool transpose=orientation>=5;
    const unsigned width=transpose?h:w,height=transpose?w:h;
    auto [left,top,rw,rh,ow,oh,premul]=region;
    if(!rw&&!rh){rw=width;rh=height;}
    if(!rw||!rh||rw>width||rh>height||left>width-rw||top>height-rh)bad();
    if(!ow&&!oh){ow=rw;oh=rh;}
    if(!ow||!oh||ow>rw||oh>rh)bad();
    const bool shrink=ow!=rw||oh!=rh;
    const auto area=std::uint64_t(rw)*rh,output=std::uint64_t(ow)*oh;
    // Large uncompressed scans with contiguous strips need no strip-sized
    // temporary. Validate every offset and byte count before starting I/O.
    if((r.src.contiguousOnly||std::uint64_t(w)*h>64ull*1024*1024)&&output<=4194304&&compression==1&&!tiled&&
       orientation==1&&planar==1&&format==1&&depth==8&&predictor==1&&fill==1&&
       !noData&&!survey&&!range&&((photo==2&&spp==3)||(photo==1&&spp==1))){
        FlatRaster flat{w,h,spp,offsets.front(),rowBytes,false,true};
        bool contiguous=flat.valid(r.src.length);
        for(std::size_t i=0;contiguous&&i<blocks;++i)
            contiguous=offsets[i]==flat.first+i*rowBytes*blockHeight&&counts[i]==blockRows(i)*rowBytes;
        if(contiguous)return flat_region(r.src,flat,{left,top,rw,rh,ow,oh});
    }
    // A large, single sparse LZW strip can describe gigabytes of zeros.
    // Do not admit arbitrary dense LZW or bypass ordinary decode budgets.
    const bool sparse=compression==5&&!tiled&&blocks==1&&planar==1&&
        orientation==1&&format==1&&predictor==1&&fill==1&&!noData&&!range&&!survey&&
        (depth==8||depth==16)&&((photo==1&&spp==1)||(photo==2&&spp==3+unsigned(alpha!=0)))&&
        std::uint64_t(w)*h>(64ull<<20)&&w<=65536&&h<=65536&&output<=4194304&&
        rowBytes*h<=(1ull<<31)&&counts[0]<=(8u<<20);
    if(r.src.contiguousOnly||(!sparse&&area>limit)||output>(shrink?4194304:limit/4))bad();
    const bool flipX=orientation==2||orientation==3||orientation==7||orientation==8;
    const bool flipY=orientation==3||orientation==4||orientation==6||orientation==7;
    const unsigned sw=transpose?rh:rw,sh=transpose?rw:rh;
    const unsigned sx=flipX?w-sw-(transpose?top:left):(transpose?top:left);
    const unsigned sy=flipY?h-sh-(transpose?left:top):(transpose?left:top);
    // A narrow file-backed region does not require reading whole
    // uncompressed strips. Retain full-strip offset and length checks.
    const bool window=r.src.read&&!tiled&&!prefix&&compression==1&&!ycc&&
        predictor==1&&fill==1&&(depth==8||depth==16)&&rowBytes>=16384&&sw<=w/4;
    const auto pixelStride=(depth/8u)*(planar==2?1:spp);
    const auto readPitch=window?std::uint64_t(sw)*pixelStride:rowBytes;
    // Only visit intersecting block groups. Include all sample planes, and
    // charge the padded and compressed sizes before touching the payload.
    constexpr std::uint64_t workLimit=512ull*1024*1024;
    std::uint64_t work=0,faxWork=0,inputWork=0;
    if(fax&&blockWidth>262144)bad();
    std::vector<std::size_t> selected;
    for(unsigned by=sy/blockHeight;by<=(sy+sh-1)/blockHeight;++by)
        for(unsigned bx=sx/blockWidth;bx<=(sx+sw-1)/blockWidth;++bx)
            selected.push_back(by*across+bx);
    const auto chromaWidth=(std::uint64_t(blockWidth)+hsub-1)/hsub;
    const auto lines=[&](std::size_t i){return ycc&&!separateYcc?(blockRows(i)+vsub-1)/vsub:blockRows(i);};
    const unsigned displayPlanes=planar==2&&photo==1&&!alpha?1:planes;
    std::vector<TiffLzwByte> nonzero;
    if(sparse){
        std::vector<std::uint8_t> encoded;
        nonzero=sparse_tiff_lzw(r.block(offsets[0],counts[0],encoded),rowBytes*h);
        selected.clear();
    }
    for(auto s:selected)for(unsigned p=0;p<displayPlanes;++p){
        const auto i=p*blocks+s;
        auto nr=lines(s);
        if(prefix&&p+1<planes)nr=std::min<std::uint64_t>(blockHeight,declaredHeight-s*blockHeight);
        if(compression==1){
            if(!contiguousPlanes&&counts[i]!=(separateYcc&&p?chromaWidth*((nr+vsub-1)/vsub):nr*rowBytes))bad();
            if(!ycc)nr=std::min<std::uint64_t>(nr,sh);
        }
        if(nr>limit/readPitch||(jpeg&&nr>65535))bad();
        const auto size=readPitch*nr;
        if(fax){
            constexpr std::uint64_t faxLimit=128ull*1024*1024;
            if(nr>(faxLimit-faxWork)/blockWidth)bad();
            faxWork+=nr*blockWidth;
        }
        if(size>limit/planes||size>workLimit-work)bad();
        work+=size;
        if(!counts[i]||(zlibCompression&&size>pack::limit))bad();
        if(compression!=1){
            if(counts[i]>limit/planes||counts[i]>workLimit-inputWork)bad();
            inputWork+=counts[i];
        }
        r.check(offsets[i],counts[i]);
    }
    Image out{ow,oh,{}};
    if(!survey)out.pixels.resize(output*4);
    std::vector<std::array<std::uint64_t,4>> sums;
    if(shrink&&!survey)sums.resize(output);
    // Map storage coordinates directly to display coordinates, without a
    // second full-size raster. TIFF orientation is applied exactly once.
    auto pixelAt=[&](std::uint32_t x,std::uint32_t y){
        std::uint32_t dx=x,dy=y;
        switch(orientation){
            case 2:dx=w-1-x;break;
            case 3:dx=w-1-x;dy=h-1-y;break;
            case 4:dy=h-1-y;break;
            case 5:dx=y;dy=x;break;
            case 6:dx=h-1-y;dy=x;break;
            case 7:dx=h-1-y;dy=w-1-x;break;
            case 8:dx=y;dy=w-1-x;break;
            default:break;
        }
        return std::pair{dx-left,dy-top};
    };
    // Each source pixel touches at most four destination cells. Accumulate
    // exact integer overlap before the one and only rounding to BGRA8.
    auto put=[&](unsigned x,unsigned y,const std::uint8_t* d){
        auto [dx,dy]=pixelAt(x,y);
        if(!shrink){
            std::memcpy(out.pixels.data()+(std::size_t(dy)*ow+dx)*4,d,4);
            return;
        }
        const auto x1=std::uint64_t(dx)*ow,y1=std::uint64_t(dy)*oh;
        for(auto j=y1/rh;j*rh<y1+oh;++j){
            const auto wy=std::min((j+1)*rh,y1+oh)-std::max(j*rh,y1);
            for(auto i=x1/rw;i*rw<x1+ow;++i){
                const auto wx=std::min((i+1)*rw,x1+ow)-std::max(i*rw,x1);
                auto& v=sums[j*ow+i];
                const auto a=wx*wy*d[3];
                v[3]+=a;
                for(unsigned c=0;c<3;++c)v[c]+=a*d[c];
            }
        }
    };
    auto scale=[](unsigned sample,unsigned maximum){
        return static_cast<std::uint8_t>((std::uint64_t(sample)*255+maximum/2)/maximum);
    };
    // Expand low-bit grayscale and indexed scans with one lookup per
    // sample. The table is immutable and shared by the block workers.
    const bool direct=!shrink&&orientation==1&&format==1&&!noData&&!range&&!survey;
    const bool indexed=direct&&spp==1&&depth<=8&&(photo<=1||photo==3);
    std::array<std::uint32_t,256> palette{};
    if(indexed){
        const unsigned n=1u<<depth;
        for(unsigned k=0;k<n;++k){
            auto component=[&](unsigned c){
                if(photo==3)return scale(colors[c*n+k],65535);
                return scale(photo?k:n-1-k,n-1);
            };
            palette[k]=0xff000000u|(unsigned(component(0))<<16)|(unsigned(component(1))<<8)|component(2);
        }
    }
    if(sparse){
        // An absent RGB sample is black. With alpha it is transparent,
        // otherwise every destination footprint has full opacity.
        if(!alpha&&!shrink)
            for(std::size_t k=3;k<out.pixels.size();k+=4)out.pixels[k]=255;
        const unsigned bytes=depth/8,step=bytes*spp;
        for(std::size_t k=0;k<nonzero.size();){
            const unsigned pixel=nonzero[k].offset/step,x=pixel%w,y=pixel/w;
            unsigned v[4]{};
            do{
                auto b=nonzero[k++];
                unsigned pos=b.offset%step;
                v[pos/bytes]|=unsigned(b.value)<<(8*(little?pos%bytes:bytes-1-pos%bytes));
            }while(k<nonzero.size()&&nonzero[k].offset/step==pixel);
            if(x<left||x-left>=rw||y<top||y-top>=rh)continue;
            const unsigned a=alpha?v[3]:maxSample;
            auto channel=[&](unsigned c){
                unsigned value=v[photo==1?0:c];
                if(alpha==1){
                    if(value>a)bad();
                    if(a)value=unsigned((std::uint64_t(value)*maxSample+a/2)/a);
                }
                return scale(value,maxSample);
            };
            std::uint8_t d[]{channel(2),channel(1),channel(0),scale(a,maxSample)};
            put(x,y,d);
        }
        if(!alpha)for(auto& v:sums)v[3]=area*255;
    }
    // Blocks write disjoint display rectangles. Reductions share sums,
    // and external readers may have a shared seek pointer, so keep those serial.
    const bool parallel=!sparse&&(!r.src.read||r.src.concurrent)&&!survey&&!shrink&&area>=512*1024&&
        blockRows(selected.front())*rowBytes*planes<=8*1024*1024&&
        std::ranges::all_of(counts,[](auto n){return n<=4*1024*1024;});
    heif_parallel_for(0,selected.size(),parallel?4u:1u,[&](std::size_t index){
        const auto s=selected[index];
        std::vector<std::uint8_t> compressed;
        const auto x0=window?sx:static_cast<unsigned>((s%across)*blockWidth);
        const auto y0=static_cast<unsigned>((s/across)*blockHeight);
        const auto nr=lines(s);
        const unsigned firstY=std::max(y0,sy)-y0,firstX=std::max(x0,sx)-x0;
        const unsigned visibleRows=static_cast<unsigned>(std::min<std::uint64_t>(blockRows(s),sy+sh-y0));
        const unsigned visibleWidth=std::min(blockWidth,sx+sw-x0);
        if(jpeg&&planar==2){
            // Independent monochrome JPEG per sample plane. Keep only one
            // tile/strip group in memory; TIFF determines component order.
            std::array<Image,4> samples;
            for(unsigned p=0;p<planes;++p){
                const auto i=std::size_t(p)*blocks+s;
                try{samples[p]=decode_jpeg_tiff(r.block(offsets[i],counts[i],compressed),jpegTables,blockWidth,static_cast<unsigned>(nr),1,1,1);}
                catch(const std::runtime_error&){bad();}
            }
            for(unsigned yy=firstY;yy<visibleRows;++yy)for(unsigned x=firstX;x<visibleWidth;++x){
                const auto pos=(std::size_t(yy)*blockWidth+x)*4;
                std::uint8_t d[4];
                auto v=[&](unsigned p){return unsigned(samples[p].pixels[pos]);};
#ifdef CPV_PIXEL_OPS
                if(ink)ink->store(d,v(0)/255.,v(1)/255.,v(2)/255.,v(3)/255.);
                else
#endif
                if(cmyk){
                    const auto k=255-v(3);
                    for(unsigned c=0;c<3;++c)d[2-c]=static_cast<std::uint8_t>(((255-v(c))*k+127)/255);
                }else if(photo==2){
                    for(unsigned c=0;c<3;++c)d[2-c]=static_cast<std::uint8_t>(v(c));
                }else d[0]=d[1]=d[2]=static_cast<std::uint8_t>(photo==0?255-v(0):v(0));
                d[3]=255;put(x0+x,y0+yy,d);
            }
            return;
        }
        if(jpeg||webp){
            Image im;
            try{
                auto stream=r.block(offsets[s],counts[s],compressed);
                std::vector<std::uint8_t> assembled;
                if(oldScan){
                    assembled=jpegScan(stream,w,h,hsub,vsub);
                    stream=assembled;
                }
                if(interchange){
                    if(!jpegPrefix.empty()){
                        assembled.reserve(jpegPrefix.size()+stream.size());
                        assembled.insert(assembled.end(),jpegPrefix.begin(),jpegPrefix.end());
                        assembled.insert(assembled.end(),stream.begin(),stream.end());
                        stream=assembled;
                    }
                    auto end=stream.size();
                    while(end>=2&&(stream[end-2]!=255||stream[end-1]!=217))--end;
                    if(end<2)bad();
                    stream=stream.first(end);
                }
                if(webp){
                    auto container=parse_webp(stream);
                    if(container.animated||container.width!=blockWidth||container.height!=nr||
                       container.frames.size()!=1||(spp==3&&container.alpha_flag))bad();
                    im=decode_webp_frame(stream,container.frames.front());
                    if(im.width!=blockWidth||im.height!=nr)bad();
                }else{
                    // With no TIFF subsampling declaration, honour the
                    // checked sampling factors of the complete JPEG.
                    const bool implicit=interchange&&photo==6&&!entries.contains(530);
                    auto decode=[&](std::span<const std::uint8_t> bytes){
                        return decode_jpeg_tiff(bytes,jpegTables,blockWidth,static_cast<unsigned>(nr),photo,
                            implicit?0:hsub,implicit?0:vsub,studio,ink,depth,
                            interchange?TiffJpegMode::interchange:rgba?TiffJpegMode::rgba:TiffJpegMode::normal);
                    };
                    try{im=decode(stream);}
                    catch(const std::runtime_error&){
                        // Some older OJPEG writers reset DC prediction on
                        // each strip but omit DRI and the restart markers.
                        // Reconstruct only complete, aligned MCU intervals
                        // from validated, contiguous entropy boundaries.
                        if(!interchange||jpegPrefix.empty()||encodedBlocks<2||implicit||
                           legacyRows%(8*vsub)||scalar(515,0)!=0||
                           6+2*(encodedBlocks-1)>limit-stream.size())throw;
                        const auto interval=std::uint64_t((w+8*hsub-1)/(8*hsub))*(legacyRows/(8*vsub));
                        if(!interval||interval>65535)throw;
                        auto restarted=jpegPrefix;
                        restarted.reserve(stream.size()+6+2*(encodedBlocks-1));
                        restarted.insert(restarted.end(),{255,221,0,4,std::uint8_t(interval>>8),std::uint8_t(interval)});
                        auto pos=jpegPrefix.size();
                        for(std::size_t i=1;i<encodedBlocks;++i){
                            const auto stop=jpegPrefix.size()+(offsets[i]-offsets[0]);
                            if(stop<=pos||stop>=stream.size()-2)throw;
                            restarted.insert(restarted.end(),stream.begin()+pos,stream.begin()+stop);
                            restarted.push_back(255);restarted.push_back(std::uint8_t(208+((i-1)&7)));
                            pos=stop;
                        }
                        restarted.insert(restarted.end(),stream.begin()+pos,stream.end());
                        im=decode(restarted);
                    }
                }
            }
            catch(const std::runtime_error&){bad();}
            for(unsigned yy=firstY;yy<visibleRows;++yy){
                const auto* p=im.pixels.data()+std::size_t(yy)*blockWidth*4;
                if(orientation==1&&photo!=0&&!shrink){
                    auto dst=out.pixels.data()+((std::size_t(y0+yy-top)*ow)+(x0+firstX-left))*4;
                    std::memcpy(dst,p+firstX*4,(visibleWidth-firstX)*4);
                }else for(unsigned x=firstX;x<visibleWidth;++x){
                    std::uint8_t d[4];
                    std::memcpy(d,p+std::size_t(x)*4,4);
                    if(photo==0)for(unsigned c=0;c<3;++c)d[c]=255-d[c];
                    put(x0+x,y0+yy,d);
                }
            }
            return;
        }
        std::array<View,16> raw{};
        std::array<std::vector<std::uint8_t>,16> decoded;
        const unsigned skip=compression==1&&!ycc?firstY:0;
        for(unsigned p=0;p<displayPlanes;++p){
            const auto i=std::size_t(p)*blocks+s;
            if(!recovered.empty()&&i==recoveredIndex){raw[p]=recovered;continue;}
            const auto pitch=separateYcc&&p?chromaWidth:rowBytes;
            const auto planeRows=prefix&&p+1<planes?std::min<std::uint64_t>(blockHeight,declaredHeight-y0):
                                 separateYcc&&p?(nr+vsub-1)/vsub:nr;
            if(window){
                decoded[p].resize((visibleRows-skip)*readPitch);
                for(auto y=skip;y<visibleRows;++y){
                    auto pos=offsets[i]+y*rowBytes+std::uint64_t(sx)*pixelStride;
                    auto dst=std::span(decoded[p]).subspan((y-skip)*readPitch,readPitch);
                    r.src.read(r.src.context,pos,dst);
                }
                raw[p]=decoded[p];
            }else if(compression==1&&!ycc){
                raw[p]=r.block(offsets[i]+skip*rowBytes,(visibleRows-skip)*rowBytes,decoded[p]);
            }else raw[p]=r.block(offsets[i],counts[i],compression==1?decoded[p]:compressed);
            std::vector<std::uint8_t> normalized;
            if(fill==2&&!fax){
                normalized.resize(raw[p].size());
                std::transform(raw[p].begin(),raw[p].end(),normalized.begin(),reverseBits);
                raw[p]=normalized;
            }
            if(fax){
                decoded[p]=decode_tiff_fax(raw[p],blockWidth,static_cast<unsigned>(nr),compression,faxOptions,fill);
                raw[p]=decoded[p];
            }else if(nextCodec){
                decoded[p]=nextGray(raw[p],blockWidth,static_cast<unsigned>(nr));
                raw[p]=decoded[p];
            }else if(scan4){
                decoded[p]=thunder(raw[p],blockWidth,static_cast<unsigned>(nr));
                raw[p]=decoded[p];
            }else if(logL||luv){
                decoded[p]=logLuminance(raw[p],blockWidth,static_cast<unsigned>(nr),luv?4:2);
                raw[p]=decoded[p];
            }else if(compression==32773){
                decoded[p]=decode_tiff_packbits(raw[p],pitch,planeRows);
                raw[p]=decoded[p];
            }else if(compression==5){
                const auto expected=pitch*planeRows;
                try{decoded[p]=decode_tiff_lzw(raw[p],expected,true);}
                catch(const std::runtime_error&){
                    // Some YCbCr writers pad the final strip to RowsPerStrip.
                    const auto padded=(std::uint64_t(blockHeight)+vsub-1)/vsub;
                    if(separateYcc&&raw[p].size()>1&&raw[p].back()==0){
                        // A zero byte may align the following chroma plane.
                        // The shortened stream must end at an explicit EOI.
                        decoded[p]=decode_tiff_lzw(raw[p].first(raw[p].size()-1),expected);
                    }else{
                        if(!ycc||separateYcc||tiled||padded<=nr||padded>limit/rowBytes||padded*rowBytes>workLimit-work)throw;
                        decoded[p]=decode_tiff_lzw(raw[p],rowBytes*padded);
                    }
                }
                raw[p]=decoded[p];
            }else if(zlibCompression){
                try{decoded[p]=deflate::inflate_zlib(raw[p],pitch*planeRows);}
                catch(const std::runtime_error&){
                    // Complete padded last strip, or a legacy encoder that
                    // ended at Z_SYNC_FLUSH after writing the entire raster.
                    const auto z=raw[p];
                    if(!prefix&&!tiled&&!ycc&&blockHeight<=h&&nr<blockHeight&&
                       blockHeight<=pack::limit/rowBytes&&rowBytes*blockHeight<=workLimit-work){
                        try{decoded[p]=deflate::inflate_zlib(z,rowBytes*blockHeight);}
                        catch(const std::runtime_error&){bad();}
                    }else if(!prefix&&!separateYcc&&compression==32946&&z.size()>6&&z[z.size()-4]==0&&z[z.size()-3]==0&&
                             z[z.size()-2]==255&&z.back()==255&&rowBytes*nr<pack::limit){
                        decoded[p]=deflate::inflate_zlib_prefix(z,rowBytes*nr+1);
                        if(decoded[p].size()!=rowBytes*nr)bad();
                    }else bad();
                }
                raw[p]=decoded[p];
            }else if(fill==2){
                decoded[p]=std::move(normalized);
                raw[p]=decoded[p];
            }
            if(predictor!=1)restore(decoded[p],separateYcc&&p?chromaWidth:rowBytes,
                                    depth,planar==2?1:spp,little,predictor);
        }
        for(unsigned yy=firstY;yy<visibleRows;++yy){
            if(luv){
                // SGILog LogLuv32 stores signed LogL16 and quantised CIE
                // 1976 u',v'. Reconstruct XYZ before the sRGB transfer.
                auto encode=[](double z){
                    return unit(z<=.0031308?12.92*z:1.055*std::pow(z,1./2.4)-.055);
                };
                const auto* row=raw[0].data()+yy*rowBytes;
                for(unsigned x=firstX;x<visibleWidth;++x){
                    const auto* q=row+4*x;
                    const unsigned code=unsigned(q[0])*256+q[1];
                    const double Y=code&&code<32768?std::exp2((code+.5)/256.-64):0.;
                    const double u=(q[2]+.5)/410.,v=(q[3]+.5)/410.;
                    const double X=2.25*Y*u/v,Z=Y*(12-3*u-20*v)/(4*v);
                    std::uint8_t d[]{encode(.0556434*X-.2040259*Y+1.0572252*Z),
                                     encode(-.969266*X+1.8760108*Y+.041556*Z),
                                     encode(3.2404542*X-1.5371385*Y-.4985314*Z),255};
                    put(x0+x,y0+yy,d);
                }
                continue;
            }
            if(logL){
                auto row=raw[0].data()+yy*rowBytes;
                for(unsigned x=firstX;x<visibleWidth;++x){
                    const auto code=unsigned(row[2*x])*256+row[2*x+1];
                    const auto gray=code&&code<32768?unit(std::exp2((code+.5)/512-32)):std::uint8_t(0);
                    const std::uint8_t d[]{gray,gray,gray,255};
                    put(x0+x,y0+yy,d);
                }
                continue;
            }
            if(separateYcc){
                for(unsigned x=firstX;x<visibleWidth;++x){
                    auto i=std::size_t(yy/vsub)*chromaWidth+x/hsub;
                    double y=raw[0][std::size_t(yy)*blockWidth+x],cb=raw[1][i]-128,cr=raw[2][i]-128;
                    if(studio){y=(y-16)*255/219;cb*=127.0/112;cr*=127.0/112;}
                    std::uint8_t d[]{unit((y+1.772*cb)/255),unit((y-.344136*cb-.714136*cr)/255),unit((y+1.402*cr)/255),255};
                    if(rec709){
                        d[0]=unit((y+1.8556*cb)/255);
                        d[1]=unit((y-.18732427*cb-.46812427*cr)/255);
                        d[2]=unit((y+1.5748*cr)/255);
                    }
                    put(x0+x,y0+yy,d);
                }
                continue;
            }
            std::array<View,16> line;
            for(unsigned p=0;p<displayPlanes;++p)
                line[p]=raw[p].subspan(std::size_t(ycc?yy/vsub:yy-skip)*readPitch,readPitch);
            if(ycc){
                for(unsigned x=firstX;x<visibleWidth;++x){
                    auto b=line[0].data()+(x/hsub)*(hsub*vsub+2);
                    double y=b[(yy%vsub)*hsub+x%hsub],cb=b[hsub*vsub]-128,cr=b[hsub*vsub+1]-128;
                    if(studio){y=(y-16)*255/219;cb*=127.0/112;cr*=127.0/112;}
                    std::uint8_t d[]{unit((y+1.772*cb)/255),unit((y-.344136*cb-.714136*cr)/255),unit((y+1.402*cr)/255),255};
                    if(rec709){
                        d[0]=unit((y+1.8556*cb)/255);
                        d[1]=unit((y-.18732427*cb-.46812427*cr)/255);
                        d[2]=unit((y+1.5748*cr)/255);
                    }
                    put(x0+x,y0+yy,d);
                }
                continue;
            }
            if(indexed){
                auto* dst=out.pixels.data()+((std::size_t(y0+yy-top)*ow)+(x0+firstX-left))*4;
                const auto* src=line[0].data();
                auto emit=[&](unsigned index){
                    std::memcpy(dst,&palette[index],4);dst+=4;
                };
                if(depth==8){
                    for(unsigned x=firstX;x<visibleWidth;++x)emit(src[x]);
                }else if(depth==1){
                    unsigned x=firstX;
                    for(;x<visibleWidth&&(x&7);++x)emit((src[x/8]>>(7-x%8))&1);
                    for(;x+8<=visibleWidth;x+=8){
                        const unsigned v=src[x/8];
                        for(unsigned k=0;k<8;++k)emit((v>>(7-k))&1);
                    }
                    for(;x<visibleWidth;++x)emit((src[x/8]>>(7-x%8))&1);
                }else{
                    for(unsigned x=firstX;x<visibleWidth;++x){
                        const unsigned bit=x*depth,shift=bit%8;
                        unsigned value=unsigned(src[bit/8])<<8;
                        if(shift+depth>8)value|=src[bit/8+1];
                        emit((value>>(16-shift-depth))&maxSample);
                    }
                }
                continue;
            }
            if(direct&&alpha!=1&&(photo<=1||photo==2)&&spp==channels+unsigned(alpha!=0)&&(depth==8||depth==16)){
                auto* dst=out.pixels.data()+((std::size_t(y0+yy-top)*ow)+(x0+firstX-left))*4;
                if(depth==16&&spp==3&&planar==1){
                    auto convert=little?rgb16<true>:rgb16<false>;
                    convert(line[0].data()+firstX*6,dst,visibleWidth-firstX);
                    continue;
                }
                // (word+128)/257 is exactly round(word*255/65535).
                auto expand=[&]<bool wide,bool separate>(){
                    constexpr unsigned step=wide?2:1;
                    for(unsigned x=firstX;x<visibleWidth;++x,dst+=4){
                        auto get=[&](unsigned c)->std::uint8_t{
                            const auto* ptr=separate?line[c].data()+x*step:line[0].data()+(x*spp+c)*step;
                            if constexpr(!wide)return *ptr;
                            const unsigned value=ptr[little?0:1]+256u*ptr[little?1:0];
                            return static_cast<std::uint8_t>((value+128)/257);
                        };
                        if(photo==2){
                            dst[0]=get(2);dst[1]=get(1);dst[2]=get(0);
                        }else dst[0]=dst[1]=dst[2]=photo?get(0):255-get(0);
                        dst[3]=alpha?get(channels):255;
                    }
                };
                if(depth==16){
                    if(planar==2)expand.operator()<true,true>();
                    else expand.operator()<true,false>();
                }else if(planar==2)expand.operator()<false,true>();
                else expand.operator()<false,false>();
                continue;
            }
            auto sample=[&](unsigned x,unsigned c)->std::uint64_t{
                const auto& bytes=line[planar==2?c:0];
                const auto i=planar==2?std::size_t(x):std::size_t(x)*spp+c;
                if(depth==8)return bytes[i];
                if(depth==16){
                    auto a=unsigned(bytes[2*i]),b=unsigned(bytes[2*i+1]);
                    return little?a|(b<<8):b|(a<<8);
                }
                if(depth>=24){
                    const auto n=depth/8;
                    std::uint64_t v=0;
                    for(unsigned k=0;k<n;++k)v=(v<<8)|bytes[i*n+(little?n-1-k:k)];
                    return v;
                }
                const auto bit=i*depth;
                unsigned v=0;
                for(unsigned k=0;k<depth;++k){
                    auto pos=bit+k;
                    v=(v<<1)|((bytes[pos/8]>>(7-pos%8))&1u);
                }
                return v;
            };
            for(unsigned x=firstX;x<visibleWidth;++x){
                std::uint8_t d[4];
                if(format!=1||depth>16||noData||survey||range){
                    auto numeric=[&](unsigned c){
                        auto v=sample(x,c);
                        if(format==3)return floating(v,depth);
                        if(format==2){
                            const auto sign=1ull<<(depth-1);
                            return v&sign?-double((sign-1)-(v-sign)+1):double(v);
                        }
                        return double(v);
                    };
                    const auto v=numeric(0);
                    if(survey){
                        if(std::isfinite(v)&&(!noData||v!=missing)){
                            range[0]=std::min(range[0],v);range[1]=std::max(range[1],v);
                        }
                        continue;
                    }
                    auto normalize=[&](double value){
                        if(range&&range[1]>range[0])return (value-range[0])/(range[1]-range[0]);
                        if(format==3)return value;
                        const double span=std::ldexp(1.,depth);
                        return (value+(format==2?span*.5:0))/(span-1);
                    };
                    const double a=alpha?normalize(numeric(channels)):1.;
                    auto straight=[&](double value){return unit(alpha==1?(a>0?value/a:0):value);};
                    if(photo==2){
                        d[2]=straight(normalize(v));d[1]=straight(normalize(numeric(1)));d[0]=straight(normalize(numeric(2)));
                    }else d[0]=d[1]=d[2]=straight(photo?normalize(v):1-normalize(v));
                    // A shared GDAL sentinel masks a whole RGB tuple.
                    // A single matching component is a valid colour.
                    const bool absent=noData&&v==missing&&
                        (photo!=2||(numeric(1)==missing&&numeric(2)==missing));
                    d[3]=!std::isfinite(v)||absent?0:unit(a);
                    put(x0+x,y0+yy,d);
                    continue;
                }
                const auto a=alpha?static_cast<unsigned>(sample(x,channels)):maxSample;
                auto straight=[&](unsigned v)->unsigned{
                    if(alpha!=1)return v;
                    if(v>a){if(depth==8||depth==16)bad();v=a;}
                    if(!a)return 0;
                    return static_cast<unsigned>((std::uint64_t(v)*maxSample+a/2)/a);
                };
#ifdef CPV_PIXEL_OPS
                if(ink){
                    const double den=maxSample;
                    ink->store(d,sample(x,0)/den,sample(x,1)/den,sample(x,2)/den,sample(x,3)/den);
                }else
#endif
                if(cmyk){
                    // Unprofiled subtractive conversion, at source precision.
                    const auto k=maxSample-sample(x,3);
                    auto channel=[&](unsigned c){
                        const auto denominator=std::uint64_t(maxSample)*maxSample;
                        return static_cast<std::uint8_t>((std::uint64_t(maxSample-sample(x,c))*k*255+denominator/2)/denominator);
                    };
                    d[0]=channel(2);d[1]=channel(1);d[2]=channel(0);
                }else if(photo==2){
                    d[0]=scale(straight(sample(x,2)),maxSample);
                    d[1]=scale(straight(sample(x,1)),maxSample);
                    d[2]=scale(straight(sample(x,0)),maxSample);
                }else if(photo>=8&&photo<=10){
                    lab(d,static_cast<unsigned>(sample(x,0)),static_cast<unsigned>(sample(x,1)),static_cast<unsigned>(sample(x,2)),depth,photo);
                }else if(photo==3){
                    auto idx=static_cast<unsigned>(sample(x,0)),size=1u<<depth;
                    d[0]=scale(colors[2*size+idx],65535);
                    d[1]=scale(colors[size+idx],65535);
                    d[2]=scale(colors[idx],65535);
                }else{
                    auto v=sample(x,0);if(photo==0)v=maxSample-v;
                    d[0]=d[1]=d[2]=scale(straight(v),maxSample);
                }
                d[3]=scale(a,maxSample);put(x0+x,y0+yy,d);
            }
        }
    });
    for(std::size_t i=0;i<sums.size();++i){
        auto* d=out.pixels.data()+4*i;
        const auto& v=sums[i];
        const auto den=premul?area*255:v[3];
        for(unsigned c=0;c<3;++c)d[c]=den?static_cast<std::uint8_t>((v[c]+den/2)/den):0;
        d[3]=static_cast<std::uint8_t>((v[3]+area/2)/area);
    }
    // The recovery path renders the full page in source orientation.
    for(auto y:missingLines)
        std::memset(out.pixels.data()+std::size_t(y)*w*4,0,w*4);
    return out;
}
}
TiffCoding tiff_coding(TiffInput input){
    Reader reader(input);
    Directory d(reader,0);
    auto layout=d.layout();
    return {d.scalar(259,1),layout.photo,layout.depth};
}
Image decode_tiff_region(TiffInput input,std::uint64_t offset,TiffRegion region){
    Reader reader(input);
    Directory d(reader,offset);
    if(d.scalar(262,0)==1&&(d.entries.contains(34735)||d.entries.contains(339)||(d.scalar(254,0)&1)||
       (d.scalar(277,1)==1&&d.scalar(258,1)>16))){
        // Use the same intensity window at every zoom, even when starting
        // directly at a reduced IFD. Never read a huge master to set it.
        for(const auto& page:tiff_pages(input)){
            if(page.full.offset!=d.ifd&&!std::ranges::any_of(page.levels,[&](auto v){return v.offset==d.ifd;}))continue;
            Directory parent(reader,page.full.offset);
            d.inheritMap(parent);
            const auto l=d.layout();
            const bool geo=d.entries.contains(34735);
            if(l.alpha||(l.format==1&&l.depth<=(geo?8u:16u)))break;
            auto v=tiff_level(page,1);
            if(std::uint64_t(v.width)*v.height>4194304)break;
            Directory low(reader,v.offset);
            low.inheritMap(parent);
            auto layout=low.layout();
            if(layout.photo!=1||layout.format!=l.format||layout.depth!=l.depth||layout.alpha)break;
            double range[]{std::numeric_limits<double>::max(),std::numeric_limits<double>::lowest()};
            low.render({},range,true);
            if(range[1]<range[0])break;
            if(!geo){
                // Preserve ordinary full-scale imagery. Auto-window only
                // when distinct scientific values quantize to a single tone.
                const auto span=std::ldexp(1.,l.depth);
                auto shade=[&](double x){return unit(l.format==3?x:(x+(l.format==2?span*.5:0))/(span-1));};
                if(range[0]==range[1]||shade(range[0])!=shade(range[1]))break;
            }
            if(range[0]==range[1]){range[0]=0;range[1]=1;}
            return d.render(region,range);
        }
    }
    return d.render(region,nullptr);
}
Image recover_tiff_rows(TiffInput input,std::uint64_t offset){
    Reader reader(input);
    return Directory(reader,offset).render({},nullptr,false,true);
}
Image decode_tiff(View bytes){
    if(bytes.size()>limit)bad();
    return decode_tiff_region(bytes,0);
}
}
namespace cpv {
Image tiff_overview(TiffInput input,const TiffPage& page){
    const auto main=page.full;
    if(std::uint64_t(main.width)*main.height<=16ull*1024*1024)
        return decode_tiff_region(input,main.offset);
    const auto level=tiff_level(page,2048);
    if(level.offset!=main.offset&&std::uint64_t(level.width)*level.height<=16ull*1024*1024){
        try{return decode_tiff_region(input,level.offset);}
        catch(const std::runtime_error&){}
    }
    const unsigned w=main.orientation>=5?main.height:main.width,h=main.orientation>=5?main.width:main.height;
    const auto axis=std::max(w,h);
    auto scale=[&](unsigned n){return static_cast<unsigned>(std::max<std::uint64_t>(1,(std::uint64_t(n)*2048+axis/2)/axis));};
    return decode_tiff_region(input,main.offset,{0,0,w,h,scale(w),scale(h)});
}
}
