// Identical link settings isolate the incremental code and data in this probe.
#include "app_icon.hpp"
int main(int argc,char**) {
    const int size=argc==1?32:16;
#ifdef CPV_LINK_ICON
    const auto image=cpv::app_icon::render(size);
#else
    const cpv::Image image{unsigned(size),unsigned(size),
                           std::vector<std::uint8_t>(size*size*4,0)};
#endif
    return image.width==unsigned(size) && image.pixels[3]==0?0:1;
}
