#include "format_metadata.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <iomanip>
#include <locale>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <vector>
namespace cpv {
namespace {
using F=PropertyField;using B=std::span<const std::uint8_t>;
constexpr std::size_t limit=16u*1024u*1024u;
bool tag(B b,std::size_t p,std::string_view t){
    return p<=b.size()&&t.size()<=b.size()-p&&std::memcmp(b.data()+p,t.data(),t.size())==0;
}
unsigned num(B b,std::size_t p,unsigned n,bool little=false){
    if(n>4||p>b.size()||n>b.size()-p)throw std::runtime_error("format metadata bounds");
    unsigned x=0;for(unsigned i=0;i<n;++i)x=(x<<8)|b[p+(little?n-1-i:i)];return x;
}
std::string decimal(long double x,unsigned precision=6){
    std::ostringstream s;s.imbue(std::locale::classic());s<<std::fixed<<std::setprecision(precision)<<x;
    auto t=s.str();while(t.back()=='0')t.pop_back();if(t.back()=='.')t.pop_back();return t;
}
void dpi(ImageProperties& p,long double x,long double y){
    if(x>0&&y>0)p.add(F::dpi,decimal(x,4)+" x "+decimal(y,4));
}
constexpr auto crc_table(){
    std::array<std::uint32_t,256> t{};
    for(unsigned i=0;i<256;++i){std::uint32_t x=i;for(unsigned j=0;j<8;++j)x=(x>>1)^((x&1)?0xedb88320u:0);t[i]=x;}return t;
}
constexpr auto table=crc_table();
unsigned crc(B b){unsigned v=0xffffffffu;for(auto c:b)v=(v>>8)^table[(v^c)&255];return v^0xffffffffu;}
void png(ImageProperties& p,B b){
    if(b.size()<33||!tag(b,12,"IHDR")||num(b,8,4)!=13||crc(b.subspan(12,17))!=num(b,29,4))return;
    unsigned color=b[25],depth=b[24],w=num(b,16,4),h=num(b,20,4);
    if(!w||!h)return;
    std::array<std::optional<B>,6> opt;std::array<unsigned,6> counts{};
    constexpr const char* names[]{"pHYs","gAMA","sRGB","tRNS","iCCP","PLTE"};
    std::optional<unsigned> frames,plays;
    unsigned ac=0,controls=0,sequence=0;bool anim_ok=true,ended=false,seen_data=false;
    long double duration=0;
    std::size_t pos=8;
    for(unsigned k=0;k<65536&&pos<=b.size()&&b.size()-pos>=12;++k){
        auto n=num(b,pos,4);if(n>b.size()-pos-12)return;
        B d=b.subspan(pos+8,n);
        auto checked=[&]{return n<=limit&&crc(b.subspan(pos+4,std::size_t(n)+4))==num(b,pos+8+n,4);};
        for(unsigned i=0;i<opt.size();++i)if(tag(b,pos+4,names[i])){
            ++counts[i];if(!seen_data&&checked())opt[i]=d;
        }
        if(tag(b,pos+4,"IDAT"))seen_data=true;
        else if(tag(b,pos+4,"acTL")){
            if(++ac!=1||seen_data||n!=8||!checked())anim_ok=false;
            else{frames=num(d,0,4);plays=num(d,4,4);if(!*frames||*frames>4096)anim_ok=false;}
        }else if(tag(b,pos+4,"fcTL")){
            if(!frames||n!=26||!checked()||num(d,0,4)!=sequence++||++controls>4096)anim_ok=false;
            else{
                auto fw=num(d,4,4),fh=num(d,8,4),x=num(d,12,4),y=num(d,16,4);
                if(!fw||!fh||x>w||y>h||fw>w-x||fh>h-y||d[24]>2||d[25]>1)anim_ok=false;
                auto den=num(d,22,2);duration+=1000.L*num(d,20,2)/(den?den:100);
            }
        }else if(tag(b,pos+4,"fdAT")){
            // Do not rescan compressed frame data to calculate a CRC. The
            // viewer has already qualified the image before inspection.
            if(!frames||!controls||n<4||num(d,0,4)!=sequence++)anim_ok=false;
        }else if(tag(b,pos+4,"IEND")){
            ended=n==0&&pos+12==b.size()&&checked();break;
        }
        pos+=std::size_t(n)+12;
    }
    if(!ended)return;
    auto one=[&](unsigned i)->B{return counts[i]==1&&opt[i]?*opt[i]:B{};};
    auto phys=one(0);if(phys.size()==9&&phys[8]==1)dpi(p,num(phys,0,4)*0.0254L,num(phys,4,4)*0.0254L);
    auto gamma=one(1);if(gamma.size()==4&&num(gamma,0,4))p.add(F::gamma,decimal(num(gamma,0,4)/100000.L));
    auto srgb=one(2),trns=one(3),icc=one(4),palette=one(5);
    // iCCP profile name is a declaration, not a decompressed/validated ICC.
    if(counts[2]==1&&counts[4]==0&&srgb.size()==1&&srgb[0]<=3)p.add(F::profile,"sRGB");
    if(counts[2]==0&&!icc.empty()){
        auto z=std::find(icc.begin(),icc.end(),0);
        auto n=static_cast<std::size_t>(z-icc.begin());
        if(n>=1&&n<=79&&n+2<icc.size()&&icc[n+1]==0&&
            std::all_of(icc.begin(),z,[](auto c){return c>=32&&c<=126;}))
            p.add(F::profile,"iCCP declaration: "+std::string(icc.begin(),z));
    }
    if(color==0||color==2||color==3){
        unsigned max=depth==16?65535:depth<16?(1u<<depth)-1:0;
        bool valid=false;
        if(color==0&&trns.size()==2)valid=num(trns,0,2)<=max;
        if(color==2&&trns.size()==6)valid=num(trns,0,2)<=max&&num(trns,2,2)<=max&&num(trns,4,2)<=max;
        if(color==3&&!palette.empty()&&palette.size()%3==0&&palette.size()<=768&&!trns.empty()&&trns.size()<=palette.size()/3)valid=true;
        if(valid)p.add(F::alpha,"tRNS transparency declared");
        else if(counts[3]==0)p.add(F::alpha,"None");
    }
    if(anim_ok&&ac==1&&frames&&plays&&controls==*frames&&seen_data){
        p.add(F::frame_count,std::to_string(*frames));
        p.add(F::duration,decimal(duration,4)+" ms per play");
        p.add(F::loops,*plays?std::to_string(*plays)+" total plays":"Infinite");
    }
}
void jpeg(ImageProperties& p,B b){
    std::optional<B> sof,jfif,adobe;
    unsigned sf=0,jf=0,ad=0;
    std::array<B,256> parts{};unsigned total=0;std::size_t profile_size=0;bool icc_ok=true,ended=false;
    std::size_t pos=2;
    for(unsigned k=0;k<65536&&pos<b.size();++k){
        if(b[pos++]!=255)return;
        while(pos<b.size()&&b[pos]==255)++pos;
        if(pos==b.size())return;
        unsigned m=b[pos++];
        if(m==0xda||m==0xd9){ended=true;break;}
        if(!m||m==0xd8)return;
        if(m==1||(m>=0xd0&&m<=0xd7))continue;
        auto n=num(b,pos,2);if(n<2||n>b.size()-pos)return;
        auto d=b.subspan(pos+2,n-2);
        if(m==0xc0||m==0xc1||m==0xc2||m==0xc9||m==0xca){++sf;sof=d;}
        if(m==0xe0&&tag(d,0,std::string_view("JFIF\0",5))){++jf;jfif=d;}
        if(m==0xee&&tag(d,0,"Adobe")){++ad;adobe=d;}
        if(m==0xe2&&tag(d,0,std::string_view("ICC_PROFILE\0",12))){
            if(d.size()<15){icc_ok=false;}
            else{
                unsigned i=d[12],t=d[13];
                if(!i||!t||i>t||(total&&total!=t)||!parts[i].empty()||d.size()-14>limit-profile_size)icc_ok=false;
                else{total=t;parts[i]=d.subspan(14);profile_size+=d.size()-14;}
            }
        }
        pos+=n;
    }
    if(!ended)return;
    if(jf==1&&jfif&&jfif->size()>=14){
        auto d=*jfif;auto units=d[7];
        if(units==1||units==2){long double factor=units==2?2.54L:1;dpi(p,num(d,8,2)*factor,num(d,10,2)*factor);}
    }
    if(icc_ok&&total){
        std::vector<std::uint8_t> profile;profile.reserve(profile_size);
        for(unsigned i=1;i<=total;++i){if(parts[i].empty()){icc_ok=false;break;}profile.insert(profile.end(),parts[i].begin(),parts[i].end());}
        if(icc_ok&&valid_icc_header(profile))p.add(F::profile,"ICC profile embedded");
    }
    if(sf!=1||!sof||sof->size()<6)return;
    B d=*sof;unsigned n=d[5];
    if(d.size()!=6+3*n||!(n==1||n==3||n==4)||d[0]!=8)return;
    int transform=-1;
    if(ad){if(ad!=1||!adobe||adobe->size()<12)return;transform=(*adobe)[11];}
    if(n==3){
        bool rgb=d[6]=='R'&&d[9]=='G'&&d[12]=='B',ycc=d[6]==1&&d[9]==2&&d[12]==3;
        if(transform==0||(!ad&&jf==0&&rgb))p.add(F::color_model,"RGB");
        else if(transform==1||(!ad&&(jf==1||ycc))){
            p.add(F::color_model,"YCbCr");
            unsigned a=d[7],cb=d[10],cr=d[13];
            if(cb==cr&&cb&&(cb>>4)&&(cb&15)){
                unsigned x=a>>4,y=a&15,cx=cb>>4,cy=cb&15;
                if(x==cx&&y==cy)p.add(F::chroma,"4:4:4");
                if(x==2*cx&&y==cy)p.add(F::chroma,"4:2:2");
                if(x==2*cx&&y==2*cy)p.add(F::chroma,"4:2:0");
                if(x==cx&&y==2*cy)p.add(F::chroma,"4:4:0");
                if(x==4*cx&&y==cy)p.add(F::chroma,"4:1:1");
            }
        }
    }else if(n==4){
        bool cmyk=d[6]=='C'&&d[9]=='M'&&d[12]=='Y'&&d[15]=='K';
        if(transform==2)p.add(F::color_model,"YCCK");
        else if(transform==0||(!ad&&cmyk))p.add(F::color_model,"CMYK");
    }
}
struct Cursor{
    B b;std::size_t pos=0;
    B take(std::size_t n){if(pos>b.size()||n>b.size()-pos)throw std::runtime_error("GIF metadata bounds");auto v=b.subspan(pos,n);pos+=n;return v;}
    unsigned byte(){return take(1)[0];}
    unsigned word(){return num(take(2),0,2,true);}
    void skip(){for(;;){auto n=byte();if(!n)return;(void)take(n);}}
};
void gif(ImageProperties& p,B b){
    if(b.size()<13)return;
    Cursor c{b};c.take(6);unsigned w=c.word(),h=c.word(),flags=c.byte();c.take(2);
    if(!w||!h)return;
    unsigned global=(flags&128)?(flags&7)+1:0;
    if(global)c.take(3u<<global);
    unsigned frames=0,depth=0,interlaced=0,delay=0,transparent_index=0;
    bool mixed_depth=false,transparent=false,pending=false,declared=false;
    std::optional<unsigned> loops;std::uint64_t duration=0;
    while(c.pos<b.size()){
        auto marker=c.byte();
        if(marker==0x3b){
            if(c.pos!=b.size()||pending||!frames)return;
            p.add(F::frame_count,std::to_string(frames));
            if(frames>1||duration||loops)p.add(F::duration,std::to_string(duration)+" ms per play");
            if(loops)p.add(F::loops,*loops?std::to_string(*loops)+" additional repeats":"Infinite");
            p.add(F::alpha,transparent?"Transparent index declared":"None");
            if(!mixed_depth&&depth)p.add(F::bit_depth,std::to_string(depth)+" bits per palette index");
            p.add(F::scan,interlaced==0?"Non-interlaced":interlaced==frames?"Interlaced":"Mixed");
            return;
        }
        if(marker==0x21){
            auto label=c.byte();
            if(label==0xf9){
                if(pending||c.byte()!=4)return;
                auto f=c.byte();if((f&0xe0)||((f>>2)&7)>3)return;
                delay=c.word();transparent_index=c.byte();declared=(f&1)!=0;
                if(c.byte()!=0)return;pending=true;
            }else if(label==0xff){
                if(c.byte()!=11)return;
                auto name=c.take(11);
                if(tag(name,0,"NETSCAPE2.0")||tag(name,0,"ANIMEXTS1.0")){
                    if(loops||c.byte()!=3||c.byte()!=1)return;loops=c.word();if(c.byte()!=0)return;
                }else c.skip();
            }else if(label==1)return;
            else c.skip();
        }else if(marker==0x2c){
            if(++frames>4096)return;
            auto x=c.word(),y=c.word(),fw=c.word(),fh=c.word(),f=c.byte();
            if(!fw||!fh||x>w||y>h||fw>w-x||fh>h-y||(f&0x18))return;
            unsigned d=global;
            if(f&128){d=(f&7)+1;c.take(3u<<d);}
            if(!d||(declared&&transparent_index>=(1u<<d)))return;
            if(!depth)depth=d;else if(depth!=d)mixed_depth=true;
            if(f&64)++interlaced;
            transparent|=declared;duration+=std::uint64_t(delay)*10;
            auto minimum=c.byte();if(minimum<2||minimum>8)return;c.skip();
            pending=false;declared=false;delay=0;
        }else return;
    }
}
}
bool valid_icc_header(B b) noexcept{
    if(b.size()<128||b.size()>limit||!tag(b,36,"acsp"))return false;
    unsigned n=0;for(unsigned i=0;i<4;++i)n=(n<<8)|b[i];return n==b.size();
}
void inspect_format_metadata(ImageProperties& p,B b){
    try{
        if(b.size()>=2&&b[0]==255&&b[1]==216)jpeg(p,b);
        else if(tag(b,0,std::string_view("\x89PNG\r\n\x1a\n",8)))png(p,b);
        else if(tag(b,0,"GIF87a")||tag(b,0,"GIF89a"))gif(p,b);
        else if(tag(b,0,"BM")&&b.size()>=54&&num(b,14,4,true)>=40){
            auto x=num(b,38,4,true),y=num(b,42,4,true);
            if(x&&y&&x<=0x7fffffffu&&y<=0x7fffffffu)dpi(p,x*0.0254L,y*0.0254L);
        }
    }catch(const std::runtime_error&){}
}
}
