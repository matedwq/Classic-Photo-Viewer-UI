// Development-only transform for the four pinned clips in stage51-bpg.json.
// Pipe the result into stage70_bpg and compare with the reference durations
// and CRCs. Only the initial access point changes. No CABAC data is recoded.
#include <cstdint>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
int main()try{
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    using Byte=std::uint8_t;
    std::vector<Byte> b(std::istreambuf_iterator<char>(std::cin),{});
    if(b.size()>16u<<20)return 1;
    unsigned layers=0;
    for(std::size_t i=3;i+4<=b.size();++i){
        if(b[i-3]||b[i-2]||b[i-1]!=1||b[i]!=38)continue;
        // Known header extents before byte_alignment(), including WPP
        // entry point offsets. None of these headers contains an escape.
        unsigned bits=0;
        switch(b[i+2]*256+b[i+3]){
            case 0xae4c:bits=13;break;
            case 0xaf26:bits=14;break;
            case 0xafcc:bits=87;break;
            case 0xaf8a:bits=113;break;
            case 0xafc5:bits=132;break;
            default:return 2;
        }
        const auto start=i+2,end=start+bits/8+1;
        if(end>b.size()||++layers>2)return 3;
        std::vector<Byte> header;
        unsigned written=0;
        auto bit=[&](unsigned value){
            if(!(written%8))header.push_back(0);
            header.back()|=Byte((value&1)<<(7-written%8));
            ++written;
        };
        for(unsigned n=0;n<bits;++n){
            // After first_slice, no_output, pps_id=0 and slice_type=I
            // insert POC 0, an empty local RPS (0, ue(0), ue(0)) and
            // disabled temporal MVP. Restore byte alignment afterwards.
            if(n==6){
                for(int j=0;j<9;++j)bit(0);
                bit(1);bit(1);bit(0);
            }
            bit(b[start+n/8]>>(7-n%8));
        }
        bit(1);
        b[i]=42;
        b.erase(b.begin()+start,b.begin()+end);
        b.insert(b.begin()+start,header.begin(),header.end());
        i=start+header.size()-1;
    }
    if(!layers)return 4;
    std::cout.write(reinterpret_cast<const char*>(b.data()),std::streamsize(b.size()));
    return std::cout?0:5;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 6;}
