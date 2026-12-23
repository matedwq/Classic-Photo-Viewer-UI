#include "raster_detail.hpp"
#include "thumbnail_decode.hpp"
#include "jpeg_idct.hpp"
#include <chrono>
#include <iostream>
using namespace cpv;
using Bytes=std::vector<std::uint8_t>;
using U=std::uint64_t;
static void require(bool ok){if(!ok)throw std::runtime_error("Raster parity or I/O bound");}
template<class F>static void rejects(F f){
    try{f();}catch(const std::runtime_error&){return;}
    throw std::runtime_error("Expected a rejected request");
}
static void put(Bytes& b,unsigned pos,U v,unsigned n){
    while(n--){b.at(pos++)=std::uint8_t(v);v>>=8;}
}
static Bytes bmp(unsigned w,unsigned h,unsigned step,bool bottom){
    Bytes b(54);b[0]='B';b[1]='M';put(b,10,54,4);put(b,14,40,4);
    put(b,18,w,4);put(b,22,bottom?h:0u-h,4);put(b,26,1,2);put(b,28,8*step,2);
    return b;
}
static void small(){
    for(auto step:{1u,3u,4u})for(bool bottom:{false,true})for(bool rgb:{false,true}){
        if(step==4&&rgb)continue;
        FlatRaster f{67,23,step,54,(67*step+3)&~3u,bottom,rgb};
        auto b=bmp(f.width,f.height,step,bottom);
        b.resize(f.first+(f.height-1)*f.stride+f.width*step);
        for(size_t i=f.first;i<b.size();++i)b[i]=std::uint8_t(i*i+3*i+1);
        TiffInput input{std::span<const std::uint8_t>(b)};
        if(step>1&&!rgb){
            auto h=flat_probe(input);require(h&&h->bottom==bottom&&h->stride==f.stride);
            require(!flat_header(b,b.size()-1));
        }
        auto full=flat_region(input,f,{2,1,65,22});
        for(unsigned edge:{1,2,3,5,7,16,23,34,65}){
            unsigned oh=std::min(edge,22u);
            auto im=flat_region(input,f,{2,1,65,22,edge,oh});
            for(unsigned y=0;y<oh;++y)for(unsigned x=0;x<edge;++x){
                U sum[3]{};
                for(unsigned j=y*22/oh;j<(y+1)*22/oh+unsigned((y+1)*22%oh!=0);++j)
                    for(unsigned i=x*65/edge;i<((x+1)*65+edge-1)/edge;++i){
                        auto dx=std::min((i+1)*edge,(x+1)*65)-std::max(i*edge,x*65);
                        auto dy=std::min((j+1)*oh,(y+1)*22)-std::max(j*oh,y*22);
                        auto p=b.data()+54+(bottom?21-j:1+j)*f.stride+(2+i)*step;
                        for(unsigned k=0;k<3;++k){
                            auto c=p[step==1?0:rgb?2-k:k];
                            require(full.pixels[(65*j+i)*4+k]==c);
                            sum[k]+=dx*dy*c;
                        }
                    }
                for(unsigned k=0;k<3;++k)require(im.pixels[4*(y*edge+x)+k]==(sum[k]+715)/1430);
                require(im.pixels[4*(y*edge+x)+3]==255);
            }
        }
        rejects([&]{flat_region(input,f,{66,1,2,1});});
    }
    for(std::string s:{"P5\n# test\n31 9\n255\n","P6\r\n31 9\r\n255\r\n"}){
        Bytes b(s.begin(),s.end());b.resize(b.size()+31*9*(b[1]=='6'?3:1),10);
        auto h=flat_header(b,b.size());require(h&&h->first==s.size());
    }
    for(int j=0;j<160;++j){
        jpeg_idct::Block c{};
        for(int v=0;v<4;++v)for(int u=0;u<4;++u)c[v*8+u]=(v+5)*(j+3)*(u+1)%521-266;
        if(j>=64)c[j%64]=j%2?32767:-32768;
        require(jpeg_idct::transform(c)==jpeg_idct::scalar(c));
    }
}
struct Generated:ThumbnailInputStream {
    Bytes header;
    U size,pos{},io{},peak{};
    Generated(Bytes h,U n):header(std::move(h)),size(n+header.size()){}
    bool length(U& n)override{n=size;return true;}
    bool seek(U n)override{pos=n;return pos<=size;}
    void rewind()override{pos=0;}
    ThumbnailReadResult read(std::span<std::uint8_t> out)override{
        if(pos>size||out.size()>size-pos)throw std::runtime_error("Read past file");
        io+=out.size();peak=std::max<U>(peak,out.size());
        std::memset(out.data(),73,out.size());
        if(pos<header.size())std::memcpy(out.data(),header.data()+pos,std::min(header.size()-static_cast<std::size_t>(pos),out.size()));
        pos+=out.size();return {out.size(),pos==size};
    }
    TiffInput input(){return {size,this,[](void* ctx,U n,std::span<std::uint8_t> dst){
        auto& self=*static_cast<Generated*>(ctx);self.pos=n;self.read(dst);
    }};}
};
static void sizes(){
    ThumbnailLimits limits;limits.large_flat_stream=true;
    for(unsigned w:{10000,20000,50000}){
        unsigned h=10000;
        if(w==50000)h=20000;
        for(;;){
            Generated g(bmp(w,h,3,true),U(w)*h*3);
            auto in=g.input();auto f=flat_probe(in);require(bool(f));g.io=0;
            auto tile=raster_detail(in,nullptr,&*f,{w,h,w-127,h-61,127,61});
            require(g.io==127*61*3&&tile.pixels.front()==73&&tile.pixels.back()==255);
            std::stop_source stop;stop.request_stop();
            rejects([&]{flat_region(in,*f,f->overview(128),stop.get_token());});
            g.io=0;
            auto start=std::chrono::steady_clock::now();
            auto thumb=decode_thumbnail_stream(g,256,limits);
            auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            require(thumb.info.path=="streamed-raster"&&thumb.bitmap.width==256&&g.peak<=524288&&g.io<=g.size+4096);
            for(size_t i=0;i<thumb.bitmap.pixels.size();++i)require(thumb.bitmap.pixels[i]==(i%4==3?255:73));
            std::cout<<U(w)*h/1000000<<" MP, "<<g.io<<" bytes, peak read "<<g.peak<<", 256px "<<ms<<" ms\n";
            if(h!=20000)break;
            h=10000;
        }
    }
    // The viewer uses one full-resolution buffer up to the original cap.
    Generated mid(bmp(5100,3600,3,true),5100ull*3600*3);
    auto f=flat_probe(mid.input());
    require(f&&!f->needs_overview()&&f->large());
    auto original=flat_region(mid.input(),*f,f->initial());
    require(original.width==5100&&original.height==3600&&original.pixels[2]==73);
    Generated huge(bmp(10000,10000,3,true),300000000);
    auto desc=flat_probe(huge.input());
    require(desc&&desc->needs_overview()&&desc->initial().targetWidth==4096);
    // One contiguous 100 MP grayscale BigTIFF strip.
    Bytes b(216);b[0]=b[1]='I';put(b,2,43,2);put(b,4,8,2);put(b,8,16,8);put(b,16,9,8);
    unsigned p=24;
    auto field=[&](unsigned tag,unsigned type,U value){
        put(b,p,tag,2);put(b,p+2,type,2);put(b,p+4,1,8);put(b,p+12,value,8);p+=20;
    };
    field(256,4,10000);field(257,4,10000);field(258,3,8);field(259,3,1);field(262,3,1);
    field(273,16,216);field(277,3,1);field(278,4,10000);field(279,16,100000000);
    Generated t(b,100000000);
    auto overview=tiff_overview(t.input(),tiff_pages(t.input()).front());
    require(overview.width==2048&&overview.pixels[0]==73);
    auto thumb=decode_thumbnail_stream(t,128,limits);
    require(thumb.info.path=="streamed-tiff"&&thumb.bitmap.pixels.front()==73&&t.peak<=524288);
    put(t.header,24+8*20+12,99999999,8);
    rejects([&]{decode_thumbnail_stream(t,128,limits);});
    require(!flat_header(bmp(65536,65536,4,true),1ull<<36));
}
int main()try{small();sizes();std::cout<<"Large raster tests passed\n";}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
