#include "bmp.hpp"
#include <iostream>
#include <stdexcept>
#include <vector>
int main() {
    std::vector<std::uint8_t> b(62);
    auto put=[&](int p,std::uint32_t v){for(int i=0;i<4;++i)b[p+i]=static_cast<std::uint8_t>(v>>(i*8));};
    auto check=[](bool v){if(!v) throw std::runtime_error("test failed");};
    b[0]='B';b[1]='M';put(2,62);put(10,54);put(14,40);put(18,1);put(22,2);b[26]=1;b[28]=24;
    b[54]=10;b[55]=20;b[56]=30;b[58]=40;b[59]=50;b[60]=60;
    try {
        auto i=cpv::decode_bmp(b);check(i.width==1 && i.height==2);
        check(i.pixels==std::vector<std::uint8_t>{40,50,60,255,10,20,30,255});
        put(22,0xfffffffeu); i=cpv::decode_bmp(b);check(i.pixels[0]==10 && i.pixels[4]==40);
        b[28]=32;i=cpv::decode_bmp(b);check(i.pixels[3]==255 && i.pixels[4]==40);
        auto reject=[&](){try{cpv::decode_bmp(b);}catch(const std::runtime_error&){return;}throw std::runtime_error("accepted invalid BMP");};
        put(18,0x7fffffffu);reject();put(18,1);put(10,0);reject();put(10,54);
        b.pop_back();reject();b.resize(20);reject();
        b.assign(66,0);b[0]='B';b[1]='M';put(10,62);put(14,40);put(18,4);put(22,1);
        b[26]=1;b[28]=1;b[54]=9;b[59]=253;b[62]=0x50;
        i=cpv::decode_bmp(b);check(i.pixels[0]==9&&i.pixels[5]==253&&i.pixels[8]==9);
        put(46,1);reject();put(46,2);
        b[28]=4;put(30,2);b[62]=4;b[63]=0x10;b[65]=1;
        i=cpv::decode_bmp(b);check(i.pixels[1]==253&&i.pixels[4]==9);
        b[62]=5;reject();
        bool partial=false;
        i=cpv::decode_bmp_for_display(b,partial);
        check(partial&&i.width==4&&i.pixels[1]==253&&i.pixels[13]==0);
        b[62]=4;b[65]=0;reject();
        b[28]=8;put(30,1);b[63]=1;b[65]=1;
        i=cpv::decode_bmp(b);check(i.pixels[13]==253);
        b.resize(70);b[28]=16;put(30,3);put(18,1);put(10,66);
        put(54,0xf800);put(58,0x07e0);put(62,0x001f);put(66,0x07e0);
        i=cpv::decode_bmp(b);check(i.pixels==std::vector<std::uint8_t>{0,255,0,255});
        put(54,0x0020);reject();put(54,0xa000);reject();put(54,0);reject();
        put(54,0xff00);put(58,0xff);put(62,0);put(66,0x1234);
        check(cpv::decode_bmp(b).pixels==std::vector<std::uint8_t>{0,52,18,255});
        b.resize(62);b[28]=64;put(30,0);put(10,54);put(54,0);put(58,0x10002000);
        check(cpv::decode_bmp(b).pixels==std::vector<std::uint8_t>{0,0,255,128});
        b.insert(b.begin(),14,0);b[0]='B';b[1]='A';put(24,68);
        check(cpv::decode_bmp(b).pixels==std::vector<std::uint8_t>{0,0,255,128});
        b.pop_back();reject();
        std::cout<<"Native BMP checks passed\n";return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
