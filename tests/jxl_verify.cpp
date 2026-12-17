#include "jxl.hpp"
#include <cmath>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <stdexcept>
using namespace cpv;
using Bytes=std::vector<unsigned char>;
void verify(bool condition,const char* what){if(!condition)throw std::runtime_error(what);}
Bytes read(const std::string& file){
    std::ifstream in(file,std::ios::binary);
    verify(bool(in),"Missing reference file");
    return {(std::istreambuf_iterator<char>(in)),std::istreambuf_iterator<char>()};
}
int main(int argc,char** argv){
    if(argc!=2)return 2;
    std::filesystem::current_path(argv[1]);
    std::ifstream manifest("manifest.txt");
    std::string name;unsigned w,h,n;
    unsigned count=0,fail=0,compared=0;
    while(manifest>>name>>w>>h>>n){
        try{
            auto bytes=read(name+".jxl");
            JxlPlayback playback(bytes);
            verify(playback.count()==n,"Frame count");
            int peak=0;double diff=0;
            for(unsigned frame=0;frame<n;++frame){
                auto& im=playback.image();
                verify(im.width==w&&im.height==h&&im.pixels.size()==4*w*h,"JPEG XL display geometry");
                auto ref=read(name+"-"+std::to_string(frame)+".rgba");
                verify(ref.size()==im.pixels.size(),"Reference geometry");
                for(unsigned i=0;i<ref.size();i+=4){
                    verify(ref[i+3]==im.pixels[i+3],"JPEG XL alpha mismatch");
                    for(unsigned c=0;c<3;c++){
                        int v=ref[i+c];
                        if(name.starts_with("tf")){
                            double e=v/255.,t=e;
                            if(name=="tf16"){
                                double q=std::pow(e,1/78.84375);
                                t=std::pow(std::max(q-.8359375,0.)/(18.8515625-18.6875*q),1/.1593017578125)*10000/203;
                            }else if(name=="tf18"){
                                double a=.17883277,b=1-4*a,k=.5-a*std::log(4*a);
                                t=std::pow((e<=.5?4*e*e:std::exp((e-k)/a)+b)/12,1.2)*1000/203;
                            }
                            if(name!="tf8")t=t/(1+t);
                            v=int(std::round(255*(t<=.0031308?12.92*t:1.055*std::pow(t,1/2.4)-.055)));
                        }
                        int d=std::abs(v-im.pixels[i+2-c]);peak=std::max(peak,d);diff+=d;
                    }
                }
                if(n>1){
                    verify(playback.index()==frame&&playback.delay_ms()==70+frame*30,"JPEG XL timeline");
                    verify(playback.advance(),"JPEG XL first loop");
                }
                ++compared;
            }
            if(n>1){
                verify(playback.index()==0&&playback.completed_plays()==1,"Loop restart");
                for(unsigned i=0;i<n;i++)verify(playback.advance()==(i+1<n),"Loop termination");
                verify(playback.finished()&&playback.index()==n-1,"Final display");
            }
            auto meta=jxl_info(bytes);
            int allowed=name.starts_with("mod")&&meta.depth==8?0:1;
            if(peak>allowed){
                std::cerr<<name<<" peak="<<peak<<" mean="<<diff/(double(w)*h*3*n)<<"\n";++fail;
            }
            ++count;
        }catch(const std::exception& e){std::cerr<<name<<" failed: "<<e.what()<<"\n";++fail;}
    }
    std::cout<<count<<" files, "<<compared<<" frames, "<<fail<<" failures\n";
    return fail||count!=75||compared!=79;
}
