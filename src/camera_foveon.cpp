// Sigma X3F section directory and independent sensor planes.
// Section extents are relative to the file, plane sizes to the image payload.
#include "camera_codec.hpp"
#include "raw_parallel.hpp"
#include <array>
#include <limits>

namespace cpv::raw::camera {
namespace {
struct Section {
    unsigned format{},width{},height{},stride{};
    Bytes data;
};
struct Prefix {
    struct Node {unsigned next[2]{},value=~0u;};
    std::vector<Node> tree{Node{}};
    void add(unsigned bits,unsigned length,unsigned value){
        require(length&&length<=26);
        unsigned i=0;
        while(length){
            require(tree[i].value==~0u&&tree.size()<32768);
            unsigned bit=(bits>>--length)&1;
            if(!tree[i].next[bit]){
                tree[i].next[bit]=unsigned(tree.size());
                tree.emplace_back();
            }
            i=tree[i].next[bit];
        }
        require(tree[i].value==~0u&&!tree[i].next[0]&&!tree[i].next[1]);
        tree[i].value=value;
    }
    unsigned read(Bits& bits)const{
        unsigned i=0;
        while(tree[i].value==~0u){
            i=tree[i].next[bits.read(1)];
            require(i);
        }
        return tree[i].value;
    }
};
void legacy(Sensor& s,const Section& a){
    Data d{a.data,true};
    std::array<int,1024> delta{};
    for(unsigned i=0;i<1024;++i)delta[i]=std::int16_t(d.word(2*i));
    Prefix table;
    if(a.format==6){
        require(a.data.size()>=6144+4*s.height);
        for(unsigned i=0;i<1024;++i){
            unsigned code=d.get(2048+4*i);
            if(code)table.add(code&0x7ffffffu,code>>27,i);
        }
    }else require(a.stride==4*s.width&&a.data.size()>=2048+std::size_t(s.height)*a.stride);
    // Older cameras encode signed deltas with a row reset. Lift negative
    // sensor values uniformly, keeping the same offset in the black point.
    std::vector<int> minima(s.height);
    rows(s.height,s.width,[&](unsigned begin,unsigned end){
        for(unsigned y=begin;y<end;++y){
            Bytes line;
            if(a.format==6){
                auto dir=a.data.size()-4*s.height;
                auto first=d.get(dir+4*y);
                auto last=y+1<s.height?d.get(dir+4*y+4):dir-6144;
                require(first<last&&last<=dir-6144);
                line=part(a.data,6144+first,last-first);
            }
            Bits codes(line);
            int value[3]{};
            for(unsigned x=0;x<s.width;++x){
                unsigned packed=a.format==5?d.get(2048+y*a.stride+4*x):0;
                for(unsigned c=0;c<3;++c){
                    unsigned index=a.format==5?(packed>>(20-10*c))&1023:table.read(codes);
                    int sample=value[c]+=delta[index];
                    require(sample>=-32768&&sample<=32767);
                    minima[y]=std::min(minima[y],sample);
                    s.samples[(std::size_t(y)*s.width+x)*3+c]=std::uint16_t(sample);
                }
            }
        }
    });
    int bias=a.format==5?0:-*std::min_element(minima.begin(),minima.end());
    for(auto& v:s.samples)v=std::uint16_t(std::max(0,int(std::int16_t(v))+bias));
    for(auto& black:s.black)black+=bias;
}
void planes(Sensor& s,const Section& a){
    Data d{a.data,true};
    std::size_t pos=s.subsampled_rg?12:0;
    unsigned initial[3]{};
    for(unsigned i=0;i<3;++i)initial[i]=d.word(pos+2*i);
    pos+=8;
    struct Code {unsigned bits{},magnitude{};};
    std::array<Code,256> lut{};
    for(unsigned i=0;;++i){
        auto entry=part(d.b,pos,2);
        pos+=2;
        if(!entry[0])break;
        require(i<=16&&entry[0]<=8);
        unsigned span=256u>>entry[0];
        require(entry[1]%span==0);
        for(unsigned k=entry[1];k<entry[1]+span;++k){
            require(!lut[k].bits);
            lut[k]={entry[0],i};
        }
    }
    if(s.subsampled_rg)pos+=4;
    std::array<Bytes,3> planes{};
    auto start=pos+12;
    for(unsigned i=0;i<3;++i){
        auto count=d.get(pos+4*i);
        planes[i]=part(a.data,start,count);
        start+=(std::size_t(count)+15)&~std::size_t(15);
    }
    rows(3,s.width*s.height,[&](unsigned first,unsigned last){
        for(unsigned c=first;c<last;++c){
            const unsigned pitch=s.subsampled_rg&&c<2?2:1;
            unsigned width=s.width/pitch,height=s.height/pitch;
            // Early dp Quattro bodies store 384 extra columns after each
            // visible blue scanline. Consume them without extending the raster.
            unsigned coded=s.subsampled_rg?d.word(4*c):width;
            if(s.subsampled_rg)require((coded==width||(a.format==35&&c==2&&coded==width+384))&&d.word(4*c+2)==height);
            Bits stream(planes[c]);
            // Four interleaved predictors per plane. The first two columns
            // predict from two rows above, subsequent columns from the left.
            int column[2][2]{};
            for(unsigned y=0;y<height;++y){
                int prev[2]{};
                auto dst=s.samples.data()+std::size_t(y)*pitch*s.width*3+c;
                for(unsigned x=0;x<coded;++x){
                    auto code=lut[stream.peek(8)];
                    require(code.bits);
                    stream.skip(code.bits);
                    int diff=0;
                    if(auto n=code.magnitude){
                        diff=int(stream.read(n));
                        if(diff<(1<<(n-1)))diff-=int((1u<<n)-1);
                    }
                    int value=diff+(x>=2?prev[x&1]:y>=2?column[y&1][x]:int(initial[c]));
                    require(value>=-32768&&value<=65535);
                    if(x<2)column[y&1][x]=value;
                    prev[x&1]=value;
                    if(x<width)dst[x*pitch*3]=std::uint16_t(std::max(0,value));
                }
            }
        }
    });
}
}
CameraInfo foveon(Bytes bytes,Sensor* sensor){
    Data f{bytes,true};
    require(bytes.size()>=64&&bytes.size()<=256u*1024*1024&&f.get(0)==0x62564f46);
    const unsigned major=f.get(4)>>16;
    require(major>=2&&major<=4);
    auto offset=f.get(bytes.size()-4);
    require(offset>=40&&offset<=bytes.size()-16&&f.get(offset)==0x64434553);
    CameraInfo info;
    info.format="X3F";
    info.entries=f.get(offset+8);
    require(info.entries&&info.entries<=128&&offset+12+12*info.entries<=bytes.size()-4);
    auto angle=f.get(major==4?48:36);
    require(angle%90==0&&angle<360);
    constexpr unsigned orientation[]{1,6,3,8};
    info.orientation=info.preview_orientation=orientation[angle/90];
    std::string_view model;
    Section a;
    unsigned small=~0u;
    for(unsigned i=0;i<info.entries;++i){
        auto entry=offset+12+i*12;
        auto at=f.get(entry),size=f.get(entry+4);
        require(at>=40&&at<=offset&&size<=offset-at&&size>=4);
        if(f.get(at)==0x70434553&&size>=24){
            // Only recognize known literal CAMMODEL values. SECp offsets
            // count UTF-16 code units from the end of the entry table.
            Data props{part(bytes,at,size),true};
            const auto count=props.get(8);
            if(count>1024||24+8*count>size)continue;
            const unsigned start=24+8*count,words=(size-start)/2;
            auto matches=[&](unsigned index,std::string_view value){
                if(index>=words||value.size()>=words-index)return false;
                for(char c:value)if(props.word(start+2*index++)!=unsigned(c))return false;
                return props.word(start+2*index)==0;
            };
            for(unsigned j=0;j<count;++j)if(matches(props.get(24+8*j),"CAMMODEL")){
                for(std::string_view name:{"SIGMA SD14","SIGMA SD15","SIGMA DP1","SIGMA DP1S"})
                    if(matches(props.get(28+8*j),name))model=name;
                break;
            }
        }
        if(f.get(at)!=0x69434553)continue;
        require(size>=28);
        auto type=f.get(at+8);
        Section item{f.get(at+12),f.get(at+16),f.get(at+20),f.get(at+24),part(bytes,at+28,size-28)};
        require(item.width&&item.height&&item.width<=16384&&item.height<=16384);
        auto pixels=item.width*item.height;
        if(type==1||type==3){
            require(a.data.empty()&&!item.data.empty());
            a=item;
        }else if(type==2&&item.format==3&&pixels<=2*1024*1024&&
                 item.stride>=3*item.width&&item.stride<=item.data.size()/item.height&&
                 pixels>info.rgb_width*info.rgb_height){
            info.rgb_preview=item.data;
            info.rgb_width=item.width;
            info.rgb_height=item.height;
            info.rgb_stride=item.stride;
            info.rgb_orientation=info.orientation;
        }else if(type==2&&(item.format==18||item.format==25)&&item.data.size()>=4&&
                 item.data[0]==255&&item.data[1]==216){
            if(pixels>info.preview_width*info.preview_height){
                info.preview=item.data;
                info.preview_width=item.width;info.preview_height=item.height;
            }
            if(pixels<small){info.small_preview=item.data;small=pixels;}
        }
    }
    require(a.width>=32&&a.height>=32&&a.width*a.height<=32u*1024*1024);
    info.channels=3;info.depth=16;
    info.width=a.width;info.height=a.height;info.work_pixels=a.width*a.height;
    info.compression=a.format;
    Sensor meta;
    auto& s=sensor?*sensor:meta;
    s.width=a.width;s.height=a.height;s.orientation=info.orientation;
    s.depth=16;s.channels=3;s.stacked_rgb=true;s.subsampled_rg=a.format==35||a.format==37||a.format==39;
    unsigned black=0,white=4095;
    auto crop=[&](unsigned x,unsigned y,unsigned w,unsigned h){
        require(x+w<=a.width&&y+h<=a.height);
        s.left=s.x=x;s.top=s.y=y;s.right=x+w;s.bottom=y+h;
        info.crop_width=s.w=w;info.crop_height=s.h=h;
    };
    if(a.width==2304&&a.height==1531){
        info.model="Sigma SD9 / SD10";crop(20,8,2266,1510);black=15;white=12000;
    }else if(a.width==1440&&a.height==1088){
        info.model="Polaroid x530";crop(10,13,1419,1059);white=2700;
    }else if(a.width==2688&&a.height==1792){
        info.model="Sigma Foveon";crop(18,12,2651,1767);
        white=a.format==6?14000:2200;
        if(!model.empty()){
            info.model=model;
            if(model.starts_with("SIGMA SD"))black=15;
            white=model=="SIGMA SD14"?14000:model=="SIGMA SD15"?2900:model=="SIGMA DP1"?2100:2200;
        }
    }else if(a.width==4928&&a.height==3264){
        info.model="Sigma Merrill";crop(12,0,4807,3205);black=31;white=3900;
    }else if(a.width==5888&&(a.height==3672||a.height==3776)){
        info.model="Sigma Quattro";crop(204,(a.height-3624)/2,5446,3624);black=2047;white=16383;
    }else if(a.width==6656&&a.height==4480){
        info.model="Sigma sd Quattro H";crop(224,160,6208,4160);black=256;white=4000;
    }else{
        info.model="Foveon X3";crop(0,0,a.width,a.height);
    }
    if(!sensor)return info;
    require(a.format==5||a.format==6||a.format==30||s.subsampled_rg);
    if(s.subsampled_rg)require(!(s.width%2||s.height%2||s.x%2||s.y%2));
    s.black.assign(3,black);s.white.fill(white);
    s.samples.resize(std::size_t(s.width)*s.height*3);
    if(a.format<=6)legacy(s,a);
    else planes(s,a);
    return info;
}
}
