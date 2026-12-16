#include "controls.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace cpv;
namespace {
void check(bool ok){if(!ok)throw std::runtime_error("UI resource mismatch");}
}
int main(int argc,char** argv) {
#ifndef _WIN32
    check(argc==2);
    std::ifstream f(argv[1],std::ios::binary);
    std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>());
    check(!data.empty());
    controls::setTestResource(data);
#else
    (void)argc;(void)argv;
#endif
    controls::verify();
    controls::Panel panel;
    for(int dpi:controls::profiles) {
        using Clock=std::chrono::steady_clock;
        auto start=Clock::now();
        panel.prepare(dpi,0xf0f0f0);
        auto prepare=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
        auto address=panel.normal.pixels.data();
        check(panel.sourceDpi==dpi && panel.bytes()<8*1024*1024);
        std::uint64_t total=0;
        start=Clock::now();
        for(int k=0;k<10000;++k) {
            panel.prepare(dpi,0xf0f0f0);
            const auto& tile=panel.button(toolbar::Control(k%8),toolbar::State((k/8)%4));
            total+=tile.pixels[4*(k%(tile.width*tile.height))];
        }
        auto reuse=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
        check(total && address==panel.normal.pixels.data());
        check(panel.normal.pixels[0]==240 && panel.normal.pixels[3]==255);
        std::cout<<"UI "<<dpi<<" cold_us="<<prepare<<" lookup_10k_us="<<reuse<<" cache="<<panel.bytes()<<"\n";
        panel.prepare(dpi,0x102030);
        check(panel.normal.pixels[0]==16 && panel.normal.pixels[1]==32 && panel.normal.pixels[2]==48);
    }
    for(int d:{97,109,155,197,277,403,460,511}) {
        panel.prepare(d,0xffffff);
        check(panel.sourceDpi>=d || panel.sourceDpi==480);
    }
    std::cout<<"PASS: 21 profiles, 672 button states, 168 symbols, 8 custom DPI requests\n";
}
