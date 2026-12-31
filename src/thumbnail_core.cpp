#include "pixel_ops.hpp"
#include "thumbnail_rows.hpp"
#include "professional.hpp"
#include "thumbnail_core.hpp"
#include "cr2.hpp"
#include "camera_raw.hpp"
#include <algorithm>
#include <array>
#include <limits>
#include <numeric>

namespace cpv {
namespace {
[[noreturn]] void fail(ThumbnailFailure reason,const char* message){throw ThumbnailError(reason,message);}
std::uint64_t pixels(std::uint32_t w,std::uint32_t h,const ThumbnailLimits& limits,bool plane=false){
    if(!w||!h)fail(ThumbnailFailure::invalid,"Thumbnail has empty geometry");
    if(!limits.source_axis||limits.source_axis>65536||!limits.source_pixels||
       limits.source_pixels>16ULL*1024*1024||!limits.output_edge||
       limits.output_edge>1024||w>limits.source_axis||h>limits.source_axis)
        fail(ThumbnailFailure::budget,"Thumbnail geometry exceeds admission limit");
    const auto count=std::uint64_t(w)*h;
    const auto cap=plane?std::min<std::uint64_t>(limits.jpeg_coded_pixels,64ULL*1024*1024):limits.source_pixels;
    if(count>cap||count>std::numeric_limits<std::size_t>::max()/4)
        fail(ThumbnailFailure::budget,"Thumbnail source raster exceeds admission limit");
    // A weighted channel sum is bounded by 255*255*source_pixel_count.
    if(count>std::numeric_limits<std::uint64_t>::max()/65025)
        fail(ThumbnailFailure::budget,"Thumbnail arithmetic bound");
    return count;
}
std::size_t source_offset(std::uint32_t x,std::uint32_t y,
    std::uint32_t w,std::uint32_t h,unsigned orientation){
    std::uint32_t sx=x,sy=y;
    switch(orientation){
    case 1:break;
    case 2:sx=w-1-x;break;
    case 3:sx=w-1-x;sy=h-1-y;break;
    case 4:sy=h-1-y;break;
    case 5:sx=y;sy=x;break;
    case 6:sx=y;sy=h-1-x;break;
    case 7:sx=w-1-y;sy=h-1-x;break;
    case 8:sx=w-1-y;sy=x;break;
    default:fail(ThumbnailFailure::invalid,"Thumbnail orientation outside 1..8");
    }
    return (std::size_t(sy)*w+sx)*4;
}
std::uint64_t rounded_divide(std::uint64_t value,std::uint64_t divisor){
    return value/divisor+(value%divisor>=divisor/2+divisor%2);
}
}
void ThumbnailCancellation::check() const{
    if(requested&&requested(context))fail(ThumbnailFailure::cancelled,"Thumbnail request cancelled");
}
ThumbnailSize thumbnail_size(std::uint32_t w,std::uint32_t h,std::uint32_t edge,const ThumbnailLimits& limits){
    return thumbnail_row_size(w,h,edge,limits,false);
}
ThumbnailSize thumbnail_row_size(std::uint32_t w,std::uint32_t h,std::uint32_t edge,const ThumbnailLimits& limits,bool plane){
    (void)pixels(w,h,limits,plane);
    if(!edge)fail(ThumbnailFailure::invalid,"Thumbnail requested edge is zero");
    edge=std::min(edge,limits.output_edge);
    if(w<=edge&&h<=edge)return {w,h};
    if(w>=h)return {edge,static_cast<std::uint32_t>(std::max<std::uint64_t>(1,(std::uint64_t(h)*edge+w/2)/w))};
    return {static_cast<std::uint32_t>(std::max<std::uint64_t>(1,(std::uint64_t(w)*edge+h/2)/h)),edge};
}
static ThumbnailBitmap resize_thumbnail(const Image& source,std::uint32_t edge,unsigned orientation,
    const ThumbnailLimits& limits,ThumbnailCancellation cancellation,Image* owned){
    cancellation.check();
    const auto count=pixels(source.width,source.height,limits);
    if(!limits.resize_taps||limits.resize_taps>64ULL*1024*1024)
        fail(ThumbnailFailure::budget,"Thumbnail resize configuration limit");
    if(source.pixels.size()!=count*4)fail(ThumbnailFailure::invalid,"Thumbnail source raster byte count");
    if(orientation<1||orientation>8)fail(ThumbnailFailure::invalid,"Thumbnail orientation outside 1..8");
    const auto w=orientation>=5?source.height:source.width;
    const auto h=orientation>=5?source.width:source.height;
    const auto size=thumbnail_size(w,h,edge,limits);
    // Exact number of nonzero source/output interval intersections. Each axis
    // has at most source+output-1 taps; the product bounds the nested loop.
    const auto x_taps=std::uint64_t(w)+size.width-std::gcd(w,size.width);
    const auto y_taps=std::uint64_t(h)+size.height-std::gcd(h,size.height);
    if(x_taps>limits.resize_taps||y_taps>limits.resize_taps||
       x_taps>limits.resize_taps/y_taps)
        fail(ThumbnailFailure::budget,"Thumbnail resize work limit");
    const auto bytes=std::uint64_t(size.width)*size.height*4;
    if(bytes>4ULL*1024*1024||bytes>std::numeric_limits<std::size_t>::max())
        fail(ThumbnailFailure::budget,"Thumbnail output byte limit");
    if(orientation==1&&size.width==w&&size.height==h){
#if defined(__APPLE__) && defined(CPV_ARM64)
        // Quick Look keeps the straight original for later sizes. Write
        // the associated copy directly, even for transparent APNG posters.
        if(!owned&&!decode_policy.scalar&&!cancellation.requested&&count>=4096){
            ThumbnailBitmap out{w,h,{},false};
            out.pixels.resize(count*4);
            pixel_ops::convert(source.pixels.data(),out.pixels.data(),count,pixel_ops::Op::premultiply);
            out.has_alpha=has_transparency(source);
            return out;
        }
#endif
        const bool alpha=has_transparency(source);
        ThumbnailBitmap out{w,h,{},alpha};
        if(owned)out.pixels=std::move(owned->pixels);
        else out.pixels=source.pixels;
        if(alpha||cancellation.requested)for(unsigned y=0;y<h;++y){
            cancellation.check();
            if(alpha){
                auto p=out.pixels.data()+4*y*w;
                cpv::pixel_ops::convert(p,p,w,cpv::pixel_ops::Op::premultiply);
            }
        }
        cancellation.check();
        return out;
    }
    // Box weights are separable and symmetric. Reduce in storage order,
    // then orient only the small bitmap. Limit the extra output to 1 MiB.
    if(count>=65536&&(orientation==1||(bytes<=1048576&&bytes<count))){
        ThumbnailRows rows(source.width,source.height,edge,limits,cancellation);
        auto bytesPerRow=std::size_t(source.width)*4;
        auto append=[&]<bool alpha>(){
            rows.batch<4,alpha>(source.pixels,bytesPerRow,source.height);
        };
        if(!rows.try_half(source.pixels)
#ifdef CPV_ARM64
           &&!rows.try_bgra(source.pixels)
#endif
        ){
            if(has_transparency(source))append.template operator()<true>();
            else append.template operator()<false>();
        }
        auto bitmap=rows.finish();
        if(orientation==1)return bitmap;
        ThumbnailBitmap rotated{size.width,size.height,std::vector<std::uint8_t>(std::size_t(bytes)),bitmap.has_alpha};
        for(unsigned y=0;y<size.height;++y){
            cancellation.check();
            for(unsigned x=0;x<size.width;++x){
                auto src=source_offset(x,y,bitmap.width,bitmap.height,orientation);
                std::copy_n(bitmap.pixels.data()+src,4,rotated.pixels.data()+4*(y*size.width+x));
            }
        }
        return rotated;
    }
    ThumbnailBitmap out{size.width,size.height,std::vector<std::uint8_t>(static_cast<std::size_t>(bytes)),false};
    if(!has_transparency(source)){
        // Exact box integration. Every interior column has the same
        // weight. Only the two fractional boundaries need multiplies.
        // Integrate in storage order. Only the small output is scattered,
        // including for a 90 degree EXIF rotation on a large camera image.
        const auto tw=orientation>=5?size.height:size.width;
        const auto th=orientation>=5?size.width:size.height;
        const unsigned inverse=orientation==6?8:orientation==8?6:orientation;
        struct Span{unsigned first,last,left,right;};
        auto span=[](unsigned i,unsigned in,unsigned scaled){
            unsigned start=i*in,end=start+in,a=start/scaled,b=(end-1)/scaled;
            return Span{a,b,(a+1)*scaled-start,end-b*scaled};
        };
        std::vector<Span> columns(tw);
        for(unsigned i=0;i<tw;++i)columns[i]=span(i,source.width,tw);
        const auto den=std::uint64_t(w)*h;
        for(unsigned y=0;y<th;++y){
            cancellation.check();
            auto r=span(y,source.height,th);
            unsigned column=0;
            for(const auto& col:columns){
                std::uint64_t sum[3]{};
                for(unsigned j=r.first;j<=r.last;++j){
                    auto row=source.pixels.data()+4*(std::size_t(j)*source.width);
                    auto wy=j==r.first?r.left:j==r.last?r.right:th;
                    unsigned middle[4]{};
                    unsigned x=col.first+1;
                    x=pixel_ops::accumulate_row<4,false>(row,x,col.last,middle);
                    for(;x<col.last;++x)
                        for(unsigned c=0;c<3;++c)middle[c]+=row[4*x+c];
                    for(unsigned c=0;c<3;++c){
                        auto line=middle[c]*tw+row[4*col.first+c]*col.left;
                        if(col.last!=col.first)line+=row[4*col.last+c]*col.right;
                        sum[c]+=std::uint64_t(line)*wy;
                    }
                }
                auto dst=out.pixels.data()+source_offset(column++,y,size.width,size.height,inverse);
                for(unsigned c=0;c<3;++c)dst[c]=std::uint8_t((sum[c]+den/2)/den);
                dst[3]=255;
            }
        }
        cancellation.check();
        return out;
    }
    const std::uint64_t alpha_den=std::uint64_t(w)*h,channel_den=alpha_den*255;
    for(std::uint32_t dy=0;dy<size.height;++dy){
        cancellation.check();
        const auto y0=std::uint64_t(dy)*h,y1=std::uint64_t(dy+1)*h;
        const auto first_y=static_cast<std::uint32_t>(y0/size.height);
        const auto last_y=static_cast<std::uint32_t>((y1-1)/size.height);
        for(std::uint32_t dx=0;dx<size.width;++dx){
            const auto x0=std::uint64_t(dx)*w,x1=std::uint64_t(dx+1)*w;
            const auto first_x=static_cast<std::uint32_t>(x0/size.width);
            const auto last_x=static_cast<std::uint32_t>((x1-1)/size.width);
            std::array<std::uint64_t,4> sums{};
            for(auto y=first_y;y<=last_y;++y){
                const auto wy=std::min(y1,std::uint64_t(y+1)*size.height)-std::max(y0,std::uint64_t(y)*size.height);
                for(auto x=first_x;x<=last_x;++x){
                    const auto wx=std::min(x1,std::uint64_t(x+1)*size.width)-std::max(x0,std::uint64_t(x)*size.width);
                    const auto offset=source_offset(x,y,source.width,source.height,orientation);
                    const auto alpha=source.pixels[offset+3];
                    const auto weight=wx*wy;
                    sums[3]+=std::uint64_t(alpha)*weight;
                    for(unsigned c=0;c<3;++c)sums[c]+=std::uint64_t(source.pixels[offset+c])*alpha*weight;
                }
            }
            auto* dest=out.pixels.data()+(std::size_t(dy)*size.width+dx)*4;
            dest[3]=static_cast<std::uint8_t>(rounded_divide(sums[3],alpha_den));
            for(unsigned c=0;c<3;++c)dest[c]=static_cast<std::uint8_t>(rounded_divide(sums[c],channel_den));
            out.has_alpha|=dest[3]!=255;
        }
    }
    cancellation.check();
    return out;
}
ThumbnailBitmap make_thumbnail(const Image& source,std::uint32_t edge,unsigned orientation,
    const ThumbnailLimits& limits,ThumbnailCancellation cancellation){
    return resize_thumbnail(source,edge,orientation,limits,cancellation,nullptr);
}
ThumbnailBitmap finish_thumbnail(Image&& source,std::uint32_t edge,unsigned orientation,
    const ThumbnailLimits& limits,ThumbnailCancellation cancellation){
    return resize_thumbnail(source,edge,orientation,limits,cancellation,&source);
}
namespace {
// X3F directories are at EOF. Read the header and image extents directly,
// retaining the original orientation, RAW geometry and bounded preview data.
// The compact snapshot contains no sensor payload and cannot be developed.
std::vector<std::uint8_t> x3f_preview(ThumbnailInputStream& stream,std::size_t size,
        const ThumbnailLimits& limits,ThumbnailCancellation cancellation){
    using Buffer=std::vector<std::uint8_t>;
    auto check=[](bool ok){if(!ok)fail(ThumbnailFailure::invalid,"Invalid X3F image directory");};
    std::size_t remaining=static_cast<std::size_t>(limits.input_bytes);
    auto append=[&](Buffer& out,std::size_t pos,std::size_t n){
        check(pos<=size&&n<=size-pos);
        if(n>remaining)fail(ThumbnailFailure::budget,"X3F preview budget");
        remaining-=n;
        if(!stream.seek(pos))fail(ThumbnailFailure::stream,"X3F seek");
        const auto base=out.size();
        out.resize(base+n);
        for(std::size_t done=0;done<n;){
            cancellation.check();
            auto count=std::min<std::size_t>(n-done,65536);
            auto got=stream.read(std::span(out).subspan(base+done,count));
            if(!got.bytes||got.bytes>count||(got.end&&pos+done+got.bytes!=size))
                fail(ThumbnailFailure::stream,"X3F short read");
            done+=got.bytes;
        }
    };
    auto read=[&](std::size_t pos,std::size_t n){
        Buffer out;
        append(out,pos,n);
        return out;
    };
    auto get=[](const Buffer& b,unsigned i){
        unsigned value=0;
        for(unsigned j=4;j>0;--j)value=value*256+b.at(i+j-1);
        return value;
    };
    auto put=[](Buffer& b,unsigned v){for(unsigned j=0;j<4;++j)b.push_back(std::uint8_t(v>>(8*j)));};
    auto offset=get(read(size-4,4),0);
    check(offset>=64&&offset<=size-16);
    auto head=read(offset,12);
    auto count=get(head,8);
    check(get(head,0)==0x64434553&&count>0&&count<=128&&offset+12+count*12<=size-4);
    auto entries=read(offset+12,count*12);
    Buffer out=read(0,64),directory;
    unsigned raw=0,previews=0;
    bool large=false;
    for(unsigned j=0;j<count;++j){
        auto pos=get(entries,12*j),n=get(entries,12*j+4);
        check(pos>=64&&pos<=offset&&n<=offset-pos);
        if(n<28)continue;
        auto header=read(pos,28);
        if(get(header,0)!=0x69434553)continue;
        auto type=get(header,8),format=get(header,12);
        if(type==1||type==3){check(!raw&&n>28);++raw;n=29;}
        else if(type==2&&(format==18||format==25||format==3)){
            check(++previews<=4);
            large|=format==18&&std::max(get(header,16),get(header,20))>=1024;
        }
        else continue;
        put(directory,unsigned(out.size()));put(directory,n);put(directory,get(entries,12*j+8));
        out.insert(out.end(),header.begin(),header.end());
        if(n>28)append(out,pos+28,n-28);
    }
    if(!large&&size<=limits.input_bytes)return {};
    check(raw&&previews);
    unsigned end=unsigned(out.size());
    put(out,0x64434553);put(out,get(head,4));put(out,raw+previews);
    out.insert(out.end(),directory.begin(),directory.end());put(out,end);
    check(out.size()<=limits.input_bytes);
    return out;
}
}
std::vector<std::uint8_t> read_thumbnail_input(ThumbnailInputStream& stream,
    const ThumbnailLimits& limits,ThumbnailCancellation cancellation,std::span<const std::uint8_t> signature){
    cancellation.check();
    if(!limits.input_bytes||limits.input_bytes>64ULL*1024*1024||
       limits.input_bytes>std::numeric_limits<std::size_t>::max())
        fail(ThumbnailFailure::budget,"Thumbnail input limit");
    std::uint64_t advertised=0;
    const bool known=stream.length(advertised);
    if(known&&advertised>limits.input_bytes){
        // Read only a camera JPEG or Photoshop image resources. Avoid copying
        // large layers and sensor planes into the shell process.
        if(limits.input_bytes!=64ULL*1024*1024||advertised>256ULL*1024*1024)
            fail(ThumbnailFailure::budget,"Thumbnail stream exceeds input limit");
        std::vector<std::uint8_t> prefix;

        auto read_to=[&](std::size_t end){
            auto pos=prefix.size();
            prefix.resize(end);
            while(pos<end){
                cancellation.check();
                auto want=std::min<std::size_t>(65536,end-pos);
                auto got=stream.read(std::span(prefix).subspan(pos,want));
                if(!got.bytes||got.bytes>want||got.end)
                    fail(ThumbnailFailure::stream,"Invalid thumbnail prefix read");
                pos+=got.bytes;
            }
        };
        if(signature.size()==16&&stream.seek(signature.size())){
            prefix.resize(16);
            std::copy_n(signature.data(),16,prefix.data());
        }else{
            stream.rewind();
            read_to(16);
        }
        if(camera_signature(prefix)=="X3F"&&stream.seek(advertised-4))
            return x3f_preview(stream,static_cast<std::size_t>(advertised),limits,cancellation);
        if(prefix[0]=='8'&&prefix[1]=='B'&&prefix[2]=='P'&&prefix[3]=='S'){
            read_to(65536);
            std::size_t end;
            try{end=photoshop_resources_end(prefix);}
            catch(const std::runtime_error&){fail(ThumbnailFailure::invalid,"Photoshop resources");}
            if(end>limits.input_bytes)fail(ThumbnailFailure::budget,"Photoshop resources exceed input budget");
            if(end>prefix.size())read_to(end);
            prefix.resize(end);
            return prefix;
        }
        const bool canon=has_cr2_signature(prefix);
        if(!canon&&!((prefix[0]=='I'&&prefix[1]=='I'&&prefix[2]==42&&!prefix[3])||
                     (prefix[0]=='M'&&prefix[1]=='M'&&!prefix[2]&&prefix[3]==42)))
            fail(ThumbnailFailure::budget,"Thumbnail stream exceeds input limit");
        read_to(canon?65536:1024*1024);
        std::uint64_t end;
        try{end=canon?cr2_preview_end(prefix):camera_preview_end(prefix,limits.input_bytes);}
        catch(const std::runtime_error&){fail(ThumbnailFailure::invalid,"Invalid camera preview directory");}
        if(!end||end>limits.input_bytes)fail(ThumbnailFailure::budget,"No in-budget camera preview");
        if(end>prefix.size())read_to(static_cast<std::size_t>(end));
        cancellation.check();
        return prefix;
    }
    std::vector<std::uint8_t> bytes;
    if(known)bytes.reserve(static_cast<std::size_t>(advertised));
    if(known&&advertised>=signature.size()&&signature.size()==16&&
       ((signature[0]==255&&signature[1]==216)||(signature[0]==137&&signature[1]==80))&&
       stream.seek(signature.size()))
        bytes.assign(signature.begin(),signature.end());
    else stream.rewind();
    std::array<std::uint8_t,65536> chunk{};
    std::size_t previewEnd=0;
    for(;;){
        cancellation.check();
        const auto remaining=(known?advertised:limits.input_bytes)-bytes.size();
        const auto want=static_cast<std::size_t>(std::min<std::uint64_t>(chunk.size(),remaining?remaining:1));
        const auto got=stream.read(std::span(chunk).first(want));
        if(got.bytes>want||(!got.bytes&&!got.end))
            fail(ThumbnailFailure::stream,"Thumbnail stream invalid read count or no progress");
        if(got.bytes>remaining)
            fail(known?ThumbnailFailure::stream:ThumbnailFailure::budget,"Thumbnail stream length changed or input budget exceeded");
        // SRF stores the preview ahead of a fixed-size sensor payload.
        // Verify the whole TIFF extent is in the prefix before returning it.
        if(bytes.empty() && known && advertised>=862144+3360*2460*2 && got.bytes>=8 &&
           (chunk[0]=='I'||chunk[0]=='M') && camera_signature(std::span(chunk).first(got.bytes))=="SRF"){
            try {
                previewEnd=static_cast<std::size_t>(camera_preview_end(std::span(chunk).first(got.bytes),862144));
            }catch(const std::runtime_error&){ /* read the full file below */ }
        }
        if(bytes.empty()&&known&&advertised>8*1024*1024&&got.bytes>=4&&!got.end&&
           chunk[0]=='F'&&chunk[1]=='O'&&chunk[2]=='V'&&chunk[3]=='b'&&stream.seek(advertised-4)){
            auto compact=x3f_preview(stream,static_cast<std::size_t>(advertised),limits,cancellation);
            if(!compact.empty())return compact;
            if(!stream.seek(got.bytes))fail(ThumbnailFailure::stream,"X3F stream position");
        }
        bytes.insert(bytes.end(),chunk.begin(),chunk.begin()+static_cast<std::ptrdiff_t>(got.bytes));
        if(previewEnd && bytes.size()>=previewEnd){
            try {
                if(!embedded_camera_info(bytes).preview.empty())return bytes;
            }catch(const std::runtime_error&){ /* sensor data may still be usable */ }
            previewEnd=0;
        }
        if(got.end){
            if(known&&bytes.size()!=advertised)fail(ThumbnailFailure::stream,"Thumbnail stream ended before advertised length");
            break;
        }
    }
    cancellation.check();
    return bytes;
}
} // namespace cpv
