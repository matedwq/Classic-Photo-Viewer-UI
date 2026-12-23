// Offline master frames for the immutable benchmark pack. stdout is raw RGBA.
#include "benchmark_scene.hpp"
#include <cstdio>
#include <cstdlib>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
int main(int argc,char** argv){
    if(argc!=5)return 2;
#ifdef _WIN32
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    using namespace cpv::bench;
    int w=std::atoi(argv[1]),h=std::atoi(argv[2]),scene=std::atoi(argv[3]),frames=std::atoi(argv[4]);
    if(w<=0||w>8000||h<=0||h>6000||scene<0||scene>7||frames<=0||frames>12)return 3;
    std::vector<Rgba> row(w);
    for(int f=0;f<frames;++f)for(int y=0;y<h;++y){
        for(int x=0;x<w;++x)row[x]=sample(Scene(scene),x,y,w,h,f);
        if(std::fwrite(row.data(),4,w,stdout)!=unsigned(w))return 1;
    }
}
