// Offline, real-file comparison. Reading and frame checks are outside the timer.
#include "apng_playback.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <vector>

int main(int argc, char** argv) try {
    using Clock = std::chrono::steady_clock;
    using Ms = std::chrono::duration<double, std::milli>;
    if (argc < 2) return 2;
    for (int index=1; index<argc; ++index) {
        std::ifstream file(argv[index], std::ios::binary);
        std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(file)), {});
        if (bytes.empty()) return 3;
        for (int trial=0; trial<3; ++trial) {
            bool recovered=false;
            auto start=Clock::now();
            cpv::ApngPlayback player(cpv::prepare_apng_viewer(bytes,recovered));
            double prepare=Ms(Clock::now()-start).count(), advance=0;
            if (recovered) return 4;
            std::uint64_t digest=14695981039346656037ull;
            auto mix=[&](std::uint64_t value) {digest=(digest^value)*1099511628211ull;};
            unsigned frame=0;
            do {
                if (frame!=player.index() || frame>=4096) return 5;
                const auto& image=player.image();
                mix(image.width);
                mix(image.height);
                mix(player.presentation_ns());
                for (auto x:image.pixels) mix(x);
                ++frame;
                start=Clock::now();
                bool moved=player.advance();
                advance+=Ms(Clock::now()-start).count();
                if (!moved) break;
            } while (!player.completed_plays());
            std::cout<<index<<" "<<trial<<" "<<frame<<" "<<digest<<" "<<prepare<<" "<<advance<<"\n";
        }
    }
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 1;
}
