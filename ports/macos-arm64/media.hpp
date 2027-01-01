#pragma once
#include <array>
#include "viewer_playback.hpp"
#include "animation_buffers.hpp"
#include "viewport.hpp"
#include "avif_raster.hpp"
#include "camera_raw.hpp"
#include "cr2.hpp"
#include "dng.hpp"
#include "image_decode.hpp"
#include "jpeg.hpp"
#include "heif_detail.hpp"
#include "photo_detail.hpp"
#include "jxr.hpp"
#include "png.hpp"
#include "apng.hpp"
#include "professional.hpp"
#include "scientific_pair.hpp"
#include "flat_raster.hpp"
#include "heif_parallel.hpp"
#include "format_registry.hpp"
#include "thumbnail_admission.hpp"
#include "thumbnail_decode.hpp"
#include "animation_rows.hpp"
#include "thumbnail_rows.hpp"
#include <filesystem>
#include <mutex>
#include <fstream>
#include <cerrno>
#include <cstring>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#ifdef __APPLE__
#include <algorithm>
#include <chrono>
#include <sys/event.h>
#endif

namespace cpv::mac {
namespace fs=std::filesystem;
using Bytes=std::vector<std::uint8_t>;
// Seekable local file, one descriptor and a logical cursor. Keep the
// validated snapshot in owned memory so truncation cannot fault a mapping.
class Stream final: public ThumbnailInputStream {
    int fd;
    std::uint64_t size=0,pos=0;
public:
    explicit Stream(const fs::path& file):fd(::open(file.c_str(),O_RDONLY|O_NONBLOCK|O_CLOEXEC)){
        struct stat info{};
        if(fd<0||::fstat(fd,&info)||!S_ISREG(info.st_mode)||info.st_size<0){
            if(fd>=0)::close(fd);
            throw std::runtime_error("Expected a local file");
        }
        size=std::uint64_t(info.st_size);
    }
    Stream(const Stream&)=delete;
    Stream& operator=(const Stream&)=delete;
    ~Stream() override{::close(fd);}
    bool length(std::uint64_t& n)override{n=size;return true;}
    bool seek(std::uint64_t offset)override{
        if(offset>size)return false;
        pos=offset;return true;
    }
    void rewind()override{pos=0;}
#ifdef __APPLE__
    void read_ahead()const noexcept{
        if(size<(4u<<20))return;
        // This path already needs the entire file. Overlap a bounded
        // advisory read with allocation, preserving checked pread below.
        struct radvisory hint{0,int(std::min<std::uint64_t>(size,8u<<20))};
        (void)::fcntl(fd,F_RDADVISE,&hint);
    }
#endif
    void read_at(std::uint64_t offset,std::span<std::uint8_t> dest)const{
        if(offset>size||dest.size()>size-offset)throw std::runtime_error("Invalid read range");
        while(!dest.empty()){
            auto n=::pread(fd,dest.data(),dest.size(),off_t(offset));
            if(n<0&&errno==EINTR)continue;
            if(n<=0)throw std::runtime_error("Short raster read");
            offset+=n;dest=dest.subspan(n);
        }
    }
    ThumbnailReadResult read(std::span<std::uint8_t> dst)override{
        ssize_t n;
        do{n=::pread(fd,dst.data(),dst.size(),off_t(pos));}while(n<0&&errno==EINTR);
        if(n<0)throw std::runtime_error("Image read failed");
        pos+=std::size_t(n);
        return {std::size_t(n),n==0};
    }
};
inline Bytes read_image(const fs::path& path,std::stop_token stop){
    Stream stream(path);
    std::uint64_t length=0;
    stream.length(length);
    if(!length||length>science::xisf_limit)throw std::runtime_error("File outside the viewer input limit");
    if(length>(256ull<<20)){
        std::uint8_t head[8];
        std::uint8_t footer[40];
        if(stream.read(head).bytes!=8||(!science::xisf_header(head)&&
           (!stream.seek(length-40)||stream.read(footer).bytes!=40||
            !science::nd_footer(footer,science::nd_legacy_head(head)))))
            throw std::runtime_error("File outside the viewer input limit");
        stream.rewind();
    }
#ifdef __APPLE__
    stream.read_ahead();
#endif
    Bytes data(length);
    std::span<std::uint8_t> tail(data);
    while(!tail.empty()){
        if(stop.stop_requested())throw std::runtime_error("Cancelled");
        auto part=stream.read(tail.first(std::min<std::size_t>(tail.size(),8u<<20)));
        if(!part.bytes)throw std::runtime_error("Short image read");
        tail=tail.subspan(part.bytes);
    }
    std::uint8_t extra;
    if(stream.read({&extra,1}).bytes)throw std::runtime_error("File changed");
    if(!science::within_viewer_limit(data))throw std::runtime_error("File outside the viewer input limit");
    return data;
}
inline Bytes read_file(const fs::path& path){return read_image(path,{});}
// Locate a complete APNG default image without reading animation payloads.
// This is only a read hint. The decoder validates the exact borrowed prefix,
// including IDAT checksums, filters and zlib termination. Keep ordinary PNG,
// long directories and small savings on the single contiguous read path.
inline std::size_t poster_extent(const Stream& file,std::size_t length){
    if(length<(256u<<10))return length;
    std::array<std::uint8_t,1024> head;
    file.read_at(0,head);
    if(!has_apng_control(head))return length;
    std::size_t pos=8;
    bool control=false,idat=false;
    for(unsigned n=0;n<64&&length-pos>=12;++n){
        std::array<std::uint8_t,8> chunk;
        const auto* p=chunk.data();
        if(pos+8<=head.size())p=head.data()+pos;
        else file.read_at(pos,chunk);
        const std::size_t size=(std::size_t(p[0])<<24)|(p[1]<<16)|(p[2]<<8)|p[3];
        if(size>length-pos-12)break;
        if(!std::memcmp(p+4,"IDAT",4)){
            if(!control)break;
            idat=true;
        }else if(idat){
            if(size==26&&!std::memcmp(p+4,"fcTL",4)&&pos+8<=length/2)return pos+8;
            break;
        }else if(!std::memcmp(p+4,"acTL",4)&&size==8)control=true;
        else if(!std::memcmp(p+4,"IEND",4))break;
        pos+=size+12;
    }
    return length;
}
inline ThumbnailBitmap thumbnail(const fs::path& file,unsigned edge){
    static ThumbnailAdmission admission;
    Stream stream(file);
    ThumbnailLimits limits;
    limits.large_flat_stream=true;
    // Quick Look can interleave requests for adjacent files during a folder
    // refresh. Match the input length and all bytes used by the decoder,
    // including metadata. File identity alone never authorises reuse.
    std::uint64_t length=0;
    if(edge&&edge<=1024&&stream.length(length)&&length>=64&&length<=(12u<<20)){
        std::uint8_t header[12];
        if(stream.read(header).bytes==sizeof header){
            const bool png=length<=(8u<<20)&&has_png_signature(header);
            // Keep large HEIF files on the sparse embedded-item reader.
            const bool heic=length<=(2u<<20)&&!std::memcmp(header+4,"ftyp",4)&&
                (!std::memcmp(header+8,"heic",4)||!std::memcmp(header+8,"heix",4)||
                 !std::memcmp(header+8,"mif1",4)||!std::memcmp(header+8,"avif",4)||
                 !std::memcmp(header+8,"avis",4));
            const bool compact=length<=(6u<<20)&&
                ((header[0]==255&&header[1]==216&&header[2]==255)||
                 !std::memcmp(header,"GIF87a",6)||!std::memcmp(header,"GIF89a",6));
            // DC25 has a small fixed sensor strip. Limit the snapshot path
            // to compact K25 requests and still validate the actual codec.
            const bool dc25=length<=(256u<<10)&&
                (!std::memcmp(header,"MM\0*",4)||!std::memcmp(header,"II*\0",4))&&
                (file.native().ends_with(".k25")||file.native().ends_with(".K25"));
            if(!png&&!heic&&!compact&&!dc25&&!has_jxl_signature(header)&&!has_webp_signature(header)){
                stream.rewind();
                return decode_thumbnail_stream(stream,edge,limits,{},&admission).bitmap;
            }
            {
                const auto fileSize=length;
                if(png)length=poster_extent(stream,fileSize);
                struct Entry{
                    std::unique_ptr<std::uint8_t[]> source;
                    std::size_t size,fileSize;
                    unsigned edge;
                    ThumbnailBitmap result;
                    Image original;
                    AnimationRows runs;
                    std::size_t cost()const{
                        return size+result.pixels.capacity()+original.pixels.capacity()+runs.storage();
                    }
                };
                static std::mutex lock;
                // Keep the original 12 MiB input + 4 MiB result budget.
                // Compare and copy immutable hits outside the lock. Snapshot
                // only entries whose dimensions and byte counts could match.
                using Ring=std::array<std::shared_ptr<const Entry>,4>;
                static Ring recent{};
                Ring hits{};
                unsigned candidates=0;
                {
                    std::lock_guard guard(lock);
                    for(const auto& item:recent)
                        if(item&&(item->edge==edge||item->runs.width()||!item->original.pixels.empty())&&item->size==length&&item->fileSize==fileSize&&
                           !std::memcmp(item->source.get(),header,sizeof header))
                            hits[candidates++]=item;
                }
                // Validate a possible hit in cache-sized bands. The source
                // is immutable, so we only need a full snapshot on a miss.
                // Rebuild the equal prefix from the last surviving entry.
                std::size_t pos=sizeof header;
                std::unique_ptr<std::uint8_t[]> input;
                if(candidates){
                    std::array<std::uint8_t,65536> band;
                    while(pos<length){
                        const auto n=std::min<std::size_t>(band.size(),length-pos);
                        stream.read_at(pos,{band.data(),n});
                        auto prior=hits[0];
                        unsigned kept=0;
                        for(unsigned i=0;i<candidates;++i){
                            if(!std::memcmp(hits[i]->source.get()+pos,band.data(),n))
                                hits[kept++]=hits[i];
                        }
                        candidates=kept;
                        if(!kept){
                            input=std::make_unique_for_overwrite<std::uint8_t[]>(length);
                            std::memcpy(input.get(),prior->source.get(),pos);
                            std::memcpy(input.get()+pos,band.data(),n);
                            pos+=n;
                            break;
                        }
                        pos+=n;
                    }
                }else{
                    input=std::make_unique_for_overwrite<std::uint8_t[]>(length);
                    std::memcpy(input.get(),header,sizeof header);
                }
                if(pos<length)stream.read_at(pos,{input.get()+pos,std::size_t(length)-pos});
                std::uint8_t extra;
                if(length<fileSize)stream.read_at(fileSize-1,{&extra,1});
                if(!stream.seek(fileSize)||stream.read({&extra,1}).bytes)
                    throw std::runtime_error("Thumbnail input changed");
                if(candidates){
                    const auto& hit=*hits[0];
                    // Selection always follows complete byte verification.
                    // Refilter the straight original, never a smaller thumbnail.
                    if(hit.edge==edge)return hit.result;
                    if(hit.runs.width()){
                        const auto& runs=hit.runs;
                        if(std::max(runs.width(),runs.height())<=edge){
                            Image full;
                            runs.expand(full);
                            return finish_thumbnail(std::move(full),edge,1,limits,{});
                        }
                        ThumbnailRows rows(runs.width(),runs.height(),edge,limits,{});
                        rows.poster(runs);
                        return rows.finish();
                    }
                    const auto full=std::max(hit.original.width,hit.original.height);
                    if(hit.edge>=full&&edge>=full)return hit.result;
                    return make_thumbnail(hit.original,edge,1,limits);
                }
                hits={};
                std::span bytes(input.get(),std::size_t(length));
                Image original;
                AnimationRows runs;
                DecodedThumbnail decoded;
                try{
                    decoded=decode_thumbnail(bytes,edge,limits,{},&admission,&original,&runs);
                }catch(const std::runtime_error&){
                    if(length==fileSize)throw;
                    // A damaged poster can require the first animation
                    // rectangle. Retry the existing seek and recovery path.
                    stream.rewind();
                    return decode_thumbnail_stream(stream,edge,limits,{},&admission).bitmap;
                }
                if(length<fileSize&&decoded.info.path!="apng-default-bounded"){
                    stream.rewind();
                    return decode_thumbnail_stream(stream,edge,limits,{},&admission).bitmap;
                }
                if((decoded.info.path=="png-default-image"||decoded.info.path=="apng-default-bounded"||
                    (dc25&&decoded.info.format=="K25")||decoded.info.format=="JPEG XL"||
                    decoded.info.format=="HEIF"||decoded.info.format=="AVIF"||
                    decoded.info.format=="WebP"||decoded.info.format=="JPEG"||decoded.info.format=="GIF")&&
                   decoded.info.path.find("partial")==std::string_view::npos&&
                   decoded.bitmap.pixels.size()<=(4u<<20)){
                    auto item=std::make_shared<Entry>(std::move(input),bytes.size(),fileSize,edge,decoded.bitmap,std::move(original),std::move(runs));
                    Ring next;
                    next[0]=std::move(item);
                    auto used=next[0]->cost();
                    std::lock_guard guard(lock);
                    unsigned count=1;
                    for(auto& previous:recent){
                        if(!previous||count==next.size())break;
                        const auto cost=previous->cost();
                        if(cost>(16u<<20)-used)continue;
                        used+=cost;
                        next[count++]=std::move(previous);
                    }
                    recent.swap(next);
                }
                return std::move(decoded.bitmap);
            }
        }
        stream.rewind();
    }
    return decode_thumbnail_stream(stream,edge,limits,{},&admission).bitmap;
}
inline bool supported(const fs::path& path){
    const std::string_view name=path.native();
    const auto dot=name.rfind('.');
    if(dot==name.npos||!dot||name[dot-1]=='/'||name.size()-dot>32)return false;
    wchar_t ext[32];
    for(std::size_t i=dot;i<name.size();++i){
        const auto c=static_cast<unsigned char>(name[i]);
        if(c>=128||c=='/')return false;
        ext[i-dot]=wchar_t(c);
    }
    auto suffix=std::wstring_view(ext,name.size()-dot);
    if(registered_extension(suffix))return true;
    if(dot<=4||name[dot-5]=='/')return false;
    auto ends=[&](std::string_view tail){
        auto value=name.substr(dot-4);
        return std::equal(value.begin(),value.end(),tail.begin(),tail.end(),
            [](char x,char y){return (x>='A'&&x<='Z'?x+32:x)==y;});
    };
    return ends(".xcf.gz")||ends(".xcf.bz2")||ends(".nii.gz");
}
#ifdef __APPLE__
// Keep only names. Arm a directory watch before enumerating so a change
// during the scan cannot leave a stale list for the next navigation key.
struct FolderNames {
    using Clock=std::chrono::steady_clock;
    fs::path dir;
    Clock::time_point since=Clock::now();
    int fd=-1,queue=-1;
    std::vector<std::string> names;
    size_t bytes=0;
    FolderNames(const FolderNames&)=delete;
    FolderNames& operator=(const FolderNames&)=delete;
    explicit FolderNames(const fs::path& path):dir(path){
        if(!dir.is_absolute())return;
        fd=::open(dir.c_str(),O_EVTONLY|O_DIRECTORY|O_CLOEXEC);
        if(fd<0)return;
        queue=::kqueue();
        if(queue<0)return;
        struct kevent watch{};
        EV_SET(&watch,fd,EVFILT_VNODE,EV_ADD|EV_CLEAR,
               NOTE_WRITE|NOTE_RENAME|NOTE_DELETE|NOTE_REVOKE|NOTE_ATTRIB,0,nullptr);
        if(::fcntl(queue,F_SETFD,FD_CLOEXEC)<0||::kevent(queue,&watch,1,nullptr,0,nullptr)<0){
            ::close(queue);queue=-1;
        }
    }
    ~FolderNames(){
        if(queue>=0)::close(queue);
        if(fd>=0)::close(fd);
    }
    bool current()const{
        if(queue<0||Clock::now()-since>=std::chrono::seconds(5))return false;
        struct stat now{},opened{};
        struct kevent event{};
        const timespec poll{};
        return !::stat(dir.c_str(),&now)&&!::fstat(fd,&opened)&&
               now.st_dev==opened.st_dev&&now.st_ino==opened.st_ino&&
               ::kevent(queue,nullptr,0,&event,1,&poll)==0;
    }
    bool next(const fs::path& file,int delta,fs::path* following,fs::path& result)const{
        const auto key=file.filename().native();
        auto it=std::lower_bound(names.begin(),names.end(),key);
        if(it==names.end()||*it!=key)return false;
        const auto n=names.size(),i=size_t(it-names.begin());
        auto step=[&](size_t k){return dir/names[(i+(delta>0?k:n-k))%n];};
        result=n>1?step(1):file;
        if(following)*following=n>2?step(2):fs::path{};
        return true;
    }
};
#endif
inline fs::path adjacent(const fs::path& file,int delta,fs::path* following=nullptr,std::stop_token stop={}){
    if(stop.stop_requested())throw std::runtime_error("Cancelled");
#ifdef __APPLE__
    static std::mutex lock;
    static std::unique_ptr<FolderNames> last;
    const auto dir=file.parent_path();
    {
        std::lock_guard guard(lock);
        fs::path result;
        if(last&&last->dir==dir&&last->current()&&last->next(file,delta,following,result))return result;
        last.reset();
    }
    auto list=std::make_unique<FolderNames>(dir);
    if(list->queue<0)list.reset();
#endif
    // Always select the two nearest neighbours during the first scan.
    // An unwatched or oversized directory still works in constant space.
    fs::path first,second;
    auto earlier=[&](const auto& a,const auto& b){
        if(b.empty())return true;
        bool aw=delta>0?a<file:a>file,bw=delta>0?b<file:b>file;
        return aw!=bw?!aw:delta>0?a<b:a>b;
    };
    std::error_code ec;
    for(auto& entry:fs::directory_iterator(file.parent_path(),fs::directory_options::skip_permission_denied)){
        if(stop.stop_requested())throw std::runtime_error("Cancelled");
        const auto& name=entry.path();
        if(!supported(name))continue;
#ifdef __APPLE__
        if(list){
            if(entry.is_symlink(ec)||ec)list.reset();
            else if(entry.is_regular_file(ec)){
                const auto leaf=name.filename();
                list->bytes+=leaf.native().size();
                if(list->names.size()>=32768||list->bytes>1024*1024)list.reset();
                else list->names.emplace_back(leaf.native());
            }else if(ec)list.reset();
            else continue;
        }
#endif
        if(name==file)continue;
        const bool lead=earlier(name,first);
        if(!lead&&(!following||!earlier(name,second)))continue;
        // Only candidates for the two closest positions need a stat.
        if(!entry.is_regular_file(ec))continue;
        if(lead){second=std::move(first);first=name;}
        else second=name;
    }
#ifdef __APPLE__
    if(list&&list->names.size()>1&&!stop.stop_requested()){
        std::sort(list->names.begin(),list->names.end());
        std::lock_guard guard(lock);
        if(list->current())last=std::move(list);
    }
#endif
    if(following)*following=second;
    return first.empty()?file:first;
}

struct FileRaster {
    fs::path path;
    std::uint64_t size,pos{};
    fs::file_time_type stamp;
    std::ifstream file;
    std::stop_token stop;
    explicit FileRaster(const fs::path& p):path(p),size(fs::file_size(p)),
        stamp(fs::last_write_time(p)),file(p,std::ios::binary){
        if(!file)throw std::runtime_error("Raster unavailable");
    }
    void verify()const{
        if(stop.stop_requested()||fs::file_size(path)!=size||fs::last_write_time(path)!=stamp)
            throw std::runtime_error("Raster changed or request cancelled");
    }
    static void read(void* ctx,std::uint64_t offset,std::span<std::uint8_t> out){
        auto& f=*static_cast<FileRaster*>(ctx);
        if(f.stop.stop_requested()||offset>f.size||out.size()>f.size-offset)
            throw std::runtime_error("Invalid raster read");
        if(f.pos!=offset){f.file.clear();f.file.seekg(offset);}
        if(!f.file.read(reinterpret_cast<char*>(out.data()),out.size()))
            throw std::runtime_error("Short raster read");
        f.pos=offset+out.size();
    }
    TiffInput input(){return {size,this,read};}
};

// Full, uncompressed 24-bit BMPs. Keep each disk read sequential within a
// strip and give the workers disjoint destination rows. The descriptor and
// cancellation token live until the last strip has joined.
inline Image bgr_file(const fs::path& path,const FlatRaster& f,std::stop_token stop){
    Stream input(path);
    std::uint64_t bytes=0;
    input.length(bytes);
    if(!f.valid(bytes)||f.first+f.height*f.stride!=bytes||f.step!=3||f.rgb||f.needs_overview())
        throw std::runtime_error("Invalid BGR file");
    const auto rows=std::max(1u,unsigned((1u<<20)/f.stride));
    Image result{f.width,f.height,Bytes(4ull*f.width*f.height)};
    heif_parallel_for(0,(f.height+rows-1)/rows,3,[&](std::size_t strip){
        if(stop.stop_requested())throw std::runtime_error("Cancelled");
        const auto first=strip*rows;
        const auto n=std::min<std::size_t>(rows,f.height-first);
        auto block=std::make_unique_for_overwrite<std::uint8_t[]>(n*f.stride);
        input.read_at(f.first+first*f.stride,{block.get(),n*f.stride});
        for(std::size_t i=0;i<n;++i){
            auto y=f.bottom?f.height-1-first-i:first+i;
            pixel_ops::expand24(block.get()+i*f.stride,result.pixels.data()+4*y*f.width,f.width,false);
        }
    });
    return result;
}

// Owned by the serial decode queue. The UI receives immutable display buffers.
struct Media {
    fs::path path;
    Image still;
    std::string_view photoType;
    std::vector<float> linear;
    std::shared_ptr<ViewerPlayback> animation;
    AnimationBuffers animationBuffers;
    std::unique_ptr<ScenePlayback> book;
    viewport::PageHistory history;
    std::shared_ptr<SvgPage> vector;
    std::vector<TiffPage> directories;
    Bytes tiff;
    std::optional<FlatRaster> flat;
    std::shared_ptr<const PhotoDetail> photoSource;
    std::unique_ptr<FileRaster> source;
    std::shared_ptr<FileRaster> stack;
    TiffInput raster_input(){return source?source->input():TiffInput{std::span<const std::uint8_t>(tiff)};}
    unsigned page=0,pages=1;
    bool partial=false,preview=false,savedComposite=false,knownOpaque=false;
    // File opens run on a serial queue which can migrate between threads.
    // Keep two small immutable surfaces for back/forward. Compressed bytes
    // are compared outside the lock, including for in-place replacements.
    struct Recent {
        fs::path name;
        float headroom;
        bool opaque;
        Bytes input;
        std::shared_ptr<const Image> surface;
        size_t size()const{return input.size()+surface->pixels.size();}
    };
    std::shared_ptr<const Image> sharedStill;
    const Image& frame()const{return animation?animation->image():sharedStill?*sharedStill:still;}
    template<class T>void play(T&& a){
        animationBuffers={};
        animation=std::make_shared<ViewerPlayback>(std::forward<T>(a));
        if(animation->finished()){still=animation->image();animation.reset();}
    }
    void select(unsigned n,std::stop_token stop={}){
        if(n>=pages)throw std::runtime_error("Page outside document");
        std::shared_ptr<SvgPage> prepared;
        if(book){
            if(still.width && n==page)return;
            if(stack){stack->stop=stop;stack->verify();}
            auto entry=history.take(n);
            Image next;
            if(entry.overview.width){
                next=std::move(entry.overview);
                prepared=std::move(entry.page);
            } else next=book->page(n,&prepared);
            if(stack)stack->verify();
            if(stop.stop_requested())throw std::runtime_error("Page request cancelled");
            history.remember({page,std::move(still),std::move(vector),{},0,0,0});
            still=std::move(next);
        }
        else {
            const auto& p=directories.at(n);
            if(source){source->stop=stop;source->verify();}
            auto input=raster_input();
            const bool overview=std::uint64_t(p.full.width)*p.full.height>64ull*1024*1024;
            Image next;
            bool recovered=false;
            try{next=overview?tiff_overview(input,p):decode_tiff_region(input,p.full.offset);}
            catch(const std::runtime_error&){
                if(stop.stop_requested()||overview)throw;
                next=recover_tiff_rows(input,p.full.offset);
                recovered=true;
            }
            if(source)source->verify();
            still=std::move(next);partial=recovered;
            preview=overview;
        }
        vector=std::move(prepared);
        page=n;
    }
    void decode(Bytes&& data,float edr=0){
        const auto avif=avif_kind(data);
        bool camera=false,base=false;
        if(alternative_raster(data)||(data.size()>=6&&data[0]=='B'&&data[1]=='P'&&
            data[2]=='G'&&data[3]==0xfb&&!(data[5]&1)))still=decode_extra(data);
        else if(edr>0&&avif!=AvifKind::sequence&&data.size()>=12&&
                ((data[4]=='f'&&data[5]=='t'&&!heif_timed(data))||
                 (has_png_signature(data)&&!has_apng_control(data))||
                 jxr_signature(data)||(data[0]==255&&data[1]==216))&&hdr_signature(data)){
            // Decode once on the EDR path. A malformed optional gain map
            // must not hide the still image or leave a partial float buffer.
            try{still=decode_hdr(data,{0,1,false,&linear,edr});}
            catch(const std::runtime_error&){linear.clear();decode(std::move(data),0);return;}
        }
        else if(data.size()>1&&data[0]==255&&data[1]==216&&camera_signature(data).empty()){
            auto j=open_jpeg_view(data,photoSource);
            partial=j.partial;preview=j.reduction!=1;still=std::move(j.image);
            knownOpaque=!partial; // The standalone JPEG path writes alpha 255.
        }else if(jxr_signature(data))
            read_jxr(data,&still,&preview);
        else if(scene_signature(data)){
            auto s=std::make_unique<ScenePlayback>(std::move(data));
            if(!s->finished())play(std::move(*s));
            else{
                still=s->take_still();vector=s->take_page();
                savedComposite=s->saved_composite();
                pages=s->pages();page=s->index();preview=s->preview()&&pages==1;
                if(pages>1||s->levels())book=std::move(s);
            }
        }else if(has_svg_signature(data)){
            bool active=false;SvgAssets assets;
            read_svg(data,&still,0,0,&active,&assets);
            if(active)play(SvgPlayback(data,std::move(still),std::move(assets)));
            else{
                vector=std::make_shared<SvgPage>();
                vector->markup.assign(reinterpret_cast<const char*>(data.data()),data.size());
            }
        }else if(avif==AvifKind::sequence||heif_timed(data)){
            try{
                if(avif==AvifKind::sequence)play(AvifPlayback(std::move(data)));
                else play(HeifPlayback(std::move(data)));
            }catch(const std::runtime_error&){
                if(data.empty())data=read_file(path);
                still=decode_for_viewer(data,camera,&base);preview=true;
            }
        }else if(avif==AvifKind::still){
            FlatRaster descriptor{};
            still=decode_avif_for_display(data,&preview,3,&descriptor,&partial);
            if(descriptor.gray)flat=std::move(descriptor);
        }
        else if(has_jxl_signature(data)){
            JxlPlayback p(std::move(data),false,true);
            if(p.finished())still=p.release_image();else play(std::move(p));
        }else if(has_apng_control(data)){
            try{play(prepare_apng_viewer(data,partial));}
            catch(const std::runtime_error&){still=decode_apng_default(data);preview=true;}
        }else if(has_png_signature(data)){
            auto png=open_png_view(data,photoSource);
            knownOpaque=png.knownOpaque;partial=png.partial;preview=png.embedded||bool(photoSource);still=std::move(png.image);
        }else if(has_gif_signature(data))play(prepare_gif_viewer(data,partial));
        else if(has_webp_signature(data)){
            auto webp=parse_webp_for_display(data,true);
            if(webp.animated){
                auto decoded=prepare_webp_viewer(std::move(data));
                partial=decoded.partial;play(std::move(decoded));
            }
            else still=decode_webp_still_for_display(data,webp.frames.front(),partial);
        }else if(data.size()>=4&&((data[0]=='I'&&data[1]=='I'&&(data[2]==42||data[2]==43)&&!data[3])||
            (data[0]=='M'&&data[1]=='M'&&!data[2]&&(data[3]==42||data[3]==43)))&&
            !science::signature(data)&&!has_cr2_signature(data)&&camera_signature(data).empty()&&!has_dng_signature(data)){
            tiff=std::move(data);
            directories=tiff_pages(std::span<const std::uint8_t>(tiff));
            pages=unsigned(directories.size());select(0);
            if(pages==1&&!preview)Bytes().swap(tiff);
        }else if(hdr_signature(data)&&!(data.size()>=12&&data[4]=='f'&&data[5]=='t')){
            ProfessionalView options;
            if(edr){options.linear=&linear;options.headroom=edr;}
            still=decode_hdr(data,options);
        }else{
            still=decode_for_viewer(data,camera,&base,&partial,&savedComposite);
            preview=camera||base;
            if(base)photoSource=heif_overview_detail(data,still);
        }
        if(!animation&&!book&&!partial&&!preview&&!data.empty()){
            book=ScenePlayback::photo_views(data,still,path.extension().string(),photoType);
            if(book)pages=book->pages();
        }
        if(!frame().width||!frame().height)throw std::runtime_error("No image");
    }
    explicit Media(fs::path file,float edr=0,std::stop_token stop={}):path(std::move(file)){
        {
            auto suffix=path.extension().string();
            for(auto& c:suffix)if(c>='A'&&c<='Z')c+=32;
            if(suffix==".arq"&&fs::is_regular_file(path)){
                FileRaster file(path);
                file.stop=stop;
                still=decode_sony_arq(file.input());
                file.verify();
                knownOpaque=true;
                return;
            }
            if((suffix==".nd2"||suffix==".lif")&&fs::is_regular_file(path)){
                auto fileSource=std::make_shared<FileRaster>(path);
                fileSource->stop=stop;
                if(auto volume=ScenePlayback::microscopy(fileSource->input(),fileSource)){
                    fileSource->verify();
                    still=volume->take_still();pages=volume->pages();page=volume->index();
                    if(pages>1){book=std::move(volume);stack=std::move(fileSource);}
                    return;
                }
            }
            bool tif=false;
            for(auto ext:{".tif",".tiff",".btf",".tf8",".bigtiff",".svs",".lsm",".geotiff",".geotif"})
                if(suffix==ext)tif=true;
            if((tif||suffix.empty()||suffix==".bmp"||suffix==".pgm"||suffix==".ppm"||suffix==".pnm")&&
               fs::is_regular_file(path)&&fs::file_size(path)>(16ull<<20)){
                source=std::make_unique<FileRaster>(path);
                source->stop=stop;
                auto in=source->input();
                // Stream ordinary 24-bit BMPs directly into the final surface.
                // This also handles extensionless camera exports. Do not change
                // the overview threshold or bypass other formats' decoders.
                auto f=flat_probe(in);
                const bool bgr=f&&f->step==3&&!f->rgb&&f->first==54&&
                    f->first+f->stride*f->height==in.length&&!f->needs_overview();
                if(f&&(bgr||(!suffix.empty()&&(f->large()||in.length>(256ull<<20))))){
                    still=bgr?bgr_file(path,*f,stop):flat_region(in,*f,f->initial(),stop);
                    knownOpaque=bgr;
                    source->verify();
                    if(f->needs_overview()){flat=f;preview=true;}
                    else source.reset();
                    return;
                }
                if(tif){
                    Bytes prefix(4096);flat_read(in,0,prefix);
                    if(!has_cr2_signature(prefix)&&!has_dng_signature(prefix)&&camera_signature(prefix).empty()&&
                       !science::signature(prefix)){
                        try{
                            directories=tiff_pages(in);
                            if(!directories.empty()){
                                pages=unsigned(directories.size());
                                select(0,stop);return;
                            }
                        }catch(const std::runtime_error&){
                            if(stop.stop_requested()||in.length>(256ull<<20))throw;
                            directories.clear();pages=1;
                        }
                    }
                }
                source.reset();
            }
        }
        if(stop.stop_requested())throw std::runtime_error("Cancelled");
        auto bytes=read_image(path,stop);
        science::resolve_pair(path,bytes,read_file);
        if(stop.stop_requested())throw std::runtime_error("Cancelled");
        static std::mutex guard;
        static std::array<std::shared_ptr<const Recent>,2> recent;
        constexpr size_t budget=64u<<20;
        if(bytes.size()<budget){
            std::shared_ptr<const Recent> match;
            {
                std::lock_guard lock(guard);
                for(auto& entry:recent)if(entry&&entry->name==path&&entry->headroom==edr){
                    match=entry;
                    break;
                }
            }
            if(match&&match->input==bytes){sharedStill=match->surface;knownOpaque=match->opaque;return;}
        }
        decode(std::move(bytes),edr);
        if(!bytes.empty()&&!partial&&!preview&&!animation&&!book&&!vector&&!flat&&!photoSource&&
           !savedComposite&&photoType.empty()&&linear.empty()&&directories.empty()&&pages==1&&
           still.pixels.size()+bytes.size()<=budget&&!stop.stop_requested()){
            // Never retain mutable timelines, documents or external resources.
            if(!has_png_signature(bytes)&&!has_webp_signature(bytes)&&!has_jxl_signature(bytes)&&
               !(bytes.size()>=2&&bytes[0]==255&&bytes[1]==216)&&
               !(bytes.size()>=12&&bytes[4]=='f'&&bytes[5]=='t'))return;
            auto item=std::make_shared<Recent>();
            item->name=path;
            item->headroom=edr;
            item->opaque=knownOpaque;
            item->input=std::move(bytes);
            item->surface=sharedStill=std::make_shared<const Image>(std::move(still));
            std::lock_guard lock(guard);
            if(recent[0]&&recent[0]->name!=path)recent[1]=std::move(recent[0]);
            if(recent[1]&&(recent[1]->name==path||recent[1]->size()+item->size()>budget))recent[1].reset();
            recent[0]=std::move(item);
        }
    }
    Media()=default;
};
}
