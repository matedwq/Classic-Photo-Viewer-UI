// Linux qualification only. Exercise the production stream with actual seeks.
// Run once per file. Eviction of clean pages is a best-effort kernel hint.
#include "thumbnail_decode.hpp"
#include <chrono>
#include <cstdio>
#include <fcntl.h>
#include <stdexcept>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {
class Input final : public cpv::ThumbnailInputStream {
    int fd;
    std::uint64_t size{},pos{};
public:
    std::uint64_t transferred{};
    explicit Input(int f) : fd(f) {
        struct stat st{};
        if(fstat(fd,&st)||st.st_size<=0)throw std::runtime_error("stat");
        size=st.st_size;
    }
    bool length(std::uint64_t& n) override { n=size;return true; }
    bool seek(std::uint64_t p) override {
        if(p>size)return false;
        pos=p;return true;
    }
    void rewind() override {pos=0;}
    cpv::ThumbnailReadResult read(std::span<std::uint8_t> output) override {
        auto n=pread(fd,output.data(),output.size(),pos);
        if(n<0)throw std::runtime_error("read");
        pos+=n;transferred+=n;
        return {std::size_t(n),pos==size};
    }
};
}
int main(int argc,char** argv) {
    if(argc!=2)return 1;
    auto fd=open(argv[1],O_RDONLY);
    if(fd<0||posix_fadvise(fd,0,0,POSIX_FADV_DONTNEED))return 2;
    using Clock=std::chrono::steady_clock;
    for(unsigned i=0;i<2;++i){
        Input stream(fd);
        auto start=Clock::now();
        auto thumb=cpv::decode_thumbnail_stream(stream,256);
        auto us=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count();
        std::uint64_t hash=0;
        for(auto b:thumb.bitmap.pixels)hash=hash*131+b;
        rusage usage{};
        if(getrusage(RUSAGE_SELF,&usage))return 3;
        std::printf("%lld %lld %ld %llu\n",static_cast<long long>(us),
            static_cast<long long>(stream.transferred),usage.ru_maxrss,static_cast<unsigned long long>(hash));
    }
    return close(fd)!=0;
}
