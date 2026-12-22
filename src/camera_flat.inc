// Bare sensor rasters have no magic number. A geometry selects candidates,
// not a decoder. Check packing, optical margins (CHDK), CFA correlation
// and scene variation at separated locations before admitting one.
enum class Storage { chdk,msb,lsb,high,low,ten,kodak,byte,yuyv,yuv420 };
struct Flat {
    Text format,model;
    unsigned width,height,x,y,w,h,depth,black,white;
    Storage packing;
    Text phase="0112";
    std::array<int,9> xyz{};
    unsigned stride()const{
        if(packing==Storage::yuyv)return 1232*depth/4;
        if(packing==Storage::yuv420)return width*3;
        return packing==Storage::msb?3520:width*depth/8;
    }
    unsigned read(const std::uint8_t* row,unsigned x)const{
        if(packing==Storage::kodak||packing==Storage::byte)return row[x];
        if(depth==16){
            unsigned v=row[x*2]+(unsigned(row[x*2+1])<<8);
            return packing==Storage::ten?v>>6:v;
        }
        const auto bit=x*depth,i=bit/8,mask=(1u<<depth)-1;
        if(packing==Storage::lsb)return ((row[i]+(row[i+1]<<8))>>(bit%8))&mask;
        unsigned sw=packing==Storage::chdk;
        return ((row[i^sw]*256u+row[(i+1)^sw])>>(16-depth-bit%8))&mask;
    }
    std::array<std::uint16_t,3> rgb(Bytes bytes,unsigned x,unsigned y,
                                   const std::vector<std::uint16_t>& lut)const{
        int u,v,luma;
        if(packing==Storage::yuyv){
            auto line=bytes.data()+2464*stored_row(y);
            auto uv=line+4*(x/2);
            luma=line[2*x];u=uv[1]-128;v=uv[3]-128;
        }else{
            auto block=bytes.data()+3*width*(y/2);
            auto uv=block+width+2*(x/2);
            luma=block[2*width*(y%2)+x];u=uv[0]-128;v=uv[1]-128;
        }
        int green=luma-((u+v+2)>>2);
        return {lut[std::clamp(green+v,0,255)],lut[std::clamp(green,0,255)],lut[std::clamp(green+u,0,255)]};
    }
    // A C330 two-plane dump interleaves 16 extra lines after every 32.
    unsigned stored_row(unsigned y)const{return depth==24?y+16*(y/32):y;}
    bool yuv()const{return packing==Storage::yuyv||packing==Storage::yuv420;}
    bool valid_yuv(Bytes bytes)const{
        if(bytes.size()!=std::size_t(stride())*height/2)return false;
        unsigned good=0,contrast=0;
        for(unsigned i=0;i<512;++i){
            const auto y=(i*131)%height,x=(i*37)%(width/2-2);
            auto row=bytes.data()+(packing==Storage::yuyv?2464*stored_row(y):3*width*(y/2));
            auto uv=packing==Storage::yuyv?row+4*x+1:row+width+2*x;
            int u=uv[0],v=uv[packing==Storage::yuyv?2:1];
            auto l=row+(packing==Storage::yuyv?4:2)*x;
            int d=std::abs(l[0]-l[packing==Storage::yuyv?2:1]);
            good+=std::abs(u-128)<55&&std::abs(v-128)<55&&d<40;
            contrast+=d;
        }
        return good>=384&&contrast>100;
    }
    bool valid(Bytes bytes)const{
        if(yuv())return valid_yuv(bytes);
        const auto pitch=stride();
        if(bytes.size()!=std::size_t(pitch)*height)return false;
        if(packing==Storage::chdk){
            unsigned masked=0;
            for(unsigned i=0;i<128;++i){
                unsigned v=read(bytes.data()+(i%4)*pitch,(i*173)%width);
                masked+=v>=black/2&&v<=black*2;
            }
            if(masked<100)return false;
        }
        std::uint64_t nearDiff=0,farDiff=0;
        unsigned lowBits=0,minimum=65535,maximum=0;
        for(unsigned i=0;i<384;++i){
            unsigned r=y+(i*139)%h,c=x+(i*257)%(w-4);
            auto row=bytes.data()+r*pitch;
            unsigned v=read(row,c);
            lowBits|=v;
            minimum=std::min(minimum,v);maximum=std::max(maximum,v);
            nearDiff+=std::abs(int(v)-int(read(row,c+2)));
            farDiff+=std::abs(int(v)-int(read(row,(c+width/2)%width)));
        }
        if(packing==Storage::high&&(lowBits&15))return false;
        if(packing==Storage::low&&((lowBits&3)||maximum>white))return false;
        if(packing==Storage::ten){
            for(unsigned i=0;i<128;++i)if(bytes[i*2]&15)return false;
        }
        return maximum>minimum+12&&maximum>black+8&&nearDiff&&nearDiff*4<farDiff*3;
    }
};
constexpr Flat flatLayouts[]{
    {"CRW","CHDK 2888",2888,2136,44,8,2840,2128,10,31,1023,Storage::chdk,"0112",{14062,-5199,-1446,-4712,12470,2243,-1286,2028,4836}},
    {"CRW","CHDK 3152",3152,2340,36,12,3112,2328,10,31,1023,Storage::chdk,"0112",{15265,-6193,-1558,-4125,12116,2010,-888,1639,5220}},
    {"CRW","CHDK 3336",3336,2480,6,6,3298,2471,10,31,1023,Storage::chdk,"1201",{14573,-5482,-1546,-1266,9799,1468,-1040,1912,3810}},
    {"CRW","CHDK 3344",3344,2484,12,6,3288,2472,10,31,1023,Storage::chdk,"0112",{14201,-5308,-1757,-6087,14472,1617,-2191,3105,5348}},
    {"CRW","CHDK 3736",3736,2772,12,6,3672,2760,10,34,1023,Storage::chdk,"0112",{13124,-5329,-1390,-3602,11658,1944,-1612,2863,4885}},
    {"CRW","CHDK 2672",2672,1968,12,8,2616,1960,10,32,1023,Storage::chdk,"0112",{5477,-1435,-992,-1868,6639,510,-58,792,2670}},
    {"CR2","CHDK 4176",4176,3060,96,16,4072,3044,12,118,4095,Storage::chdk,"0112",{54480,-17404,-8039,-7505,44044,1136,-580,7158,11891}},
    {"CR2","CHDK 4464",4464,3276,26,10,4365,3254,12,137,4095,Storage::chdk,"1201",{13014,-4698,-1026,-2001,9615,2386,-164,1423,3759}},
    {"CR2","CHDK 3720",3720,2772,6,12,3684,2760,12,128,4095,Storage::chdk,"0112",{14134,-5576,-1527,-1991,10719,1273,-1158,1929,3581}},
    {"RAW","Optio S4",2346,1737,0,0,2324,1737,12,0,3968,Storage::msb},
    {"RAW","GIT2",4608,3456,0,0,4608,3456,16,3200,65535,Storage::high},
    {"RAW","GIT2",4608,2592,0,0,4608,2592,16,3200,65535,Storage::high},
    {"RAW","GIT2P",4624,3488,8,2,4600,3484,16,4160,65535,Storage::high},
    {"RAW","GIT2P",4624,2616,8,2,4600,2612,16,4160,65535,Storage::high},
    {"RAW","Yi",4608,3456,0,0,4608,3456,16,800,16383,Storage::low},
    {"RAW","Paralenz",3840,2160,0,0,3840,2160,16,896,16383,Storage::low},
    {"RAW","G3 Duo",4000,3000,0,0,4000,3000,16,0,992,Storage::ten},
    {"RAW","SJ6 LEGEND",4624,3488,8,2,4600,3484,12,0,3839,Storage::lsb},
    {"RAW","SJ6 LEGEND",4024,3036,0,0,4024,3036,12,0,3839,Storage::lsb},
    {"RAW","SJ6 LEGEND",3760,2832,0,0,3760,2832,12,0,3839,Storage::lsb},
    {"RAW","M20",4608,3456,0,0,4608,3456,12,200,4095,Storage::lsb},
    {"RAW","5000X Elite",4000,3000,0,0,4000,3000,12,0,4095,Storage::lsb},
    {"RAW","Xplorer V",4320,3240,0,0,4320,3240,10,0,1023,Storage::lsb},
    {"RAW","ImB35mm",4608,3328,0,0,4608,3328,8,0,255,Storage::byte,"1021"},
    {"RAW","C330",1216,912,0,0,1216,912,16,0,65535,Storage::yuyv},
    {"RAW","C330",1216,912,0,0,1216,912,24,0,65535,Storage::yuyv},
    {"RAW","C603/C643 YUV",2848,2134,0,0,2848,2134,12,0,65535,Storage::yuv420},
    {"RAW","C603/C643",2864,2152,0,0,2864,2152,8,0,65535,Storage::kodak}
};
const Flat* flat_sensor(Bytes b){
    for(auto& f:flatLayouts)if(f.valid(b))return &f;
    return nullptr;
}
