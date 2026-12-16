#include "hybrid.hpp"
int main(int argc,char**) {
    auto original=cpv::hybrid_study::originals();
    const int size=argc==1?32:16;
    auto image=cpv::hybrid_study::render(original,size);
    return image.width==unsigned(size) && image.pixels[3]==0?0:1;
}
