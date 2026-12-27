#include "media.hpp"
#include <iostream>
#include <ctime>
int main() try{
    std::string source=R"(%PDF-1.6
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R 4 0 R 5 0 R]/MediaBox[0 0 640 480]>>endobj
3 0 obj <</Type/Page/Contents 6 0 R>>endobj
4 0 obj <</Type/Page/Contents 7 0 R>>endobj
5 0 obj <</Type/Page/Contents 8 0 R>>endobj
)";
    for(unsigned i=0;i<3;++i){
        source+=std::to_string(6+i)+" 0 obj <<>>stream\n";
        source+=i==0?"1 0 0 rg\n":i==1?"0 1 0 rg\n":"0 0 1 rg\n";
        for(unsigned y=0;y<24;++y)
            for(unsigned x=0;x<32;++x)
                source+=std::to_string(x*20)+" "+std::to_string(y*20)+" 14.25 12.75 re f\n";
        source+="endstream\nendobj\n";
    }
    source+="%%EOF\n";
    cpv::mac::Media m;
    m.decode({source.begin(),source.end()});
    if(m.pages!=3 || !m.vector)return 1;
    std::vector<cpv::Image> refs;
    for(unsigned i=0;i<3;++i){
        if(i)m.select(i);
        refs.push_back(m.still);
        if(i&&refs[i].pixels==refs[i-1].pixels)return 3;
    }
    const unsigned order[]{1,0,1,2};
    unsigned repeats=0;
    std::vector<double> t;
    for(unsigned k=0;k<20;++k)
        for(unsigned i:order){
            auto start=std::clock();
            m.select(i);
            t.push_back(1.e6*double(std::clock()-start)/CLOCKS_PER_SEC);
            if(m.page!=i || m.still.pixels!=refs[i].pixels || !m.vector)return 4;
            ++repeats;
        }
    std::ranges::sort(t);
    std::cout<<repeats<<" page matches "<<t[t.size()/2]<<" median "<<t[75]<<" p95 CPU us\n";
}catch(std::exception& e){std::cerr<<e.what()<<'\n';return 5;}
