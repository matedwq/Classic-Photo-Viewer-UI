// Runs in the visual probe process against the viewer's real window procedure.
#include "dialog_style.hpp"
#include "window_icon_checks.hpp"
#include <array>

int checkViewerWindowIcons(HWND window) {
    using namespace cpv;
    if (!icon_test::pair(window,ui::dpi_for(window))) return 41;
    // Include all 21 covered profiles plus 3 non-table requests.
    constexpr std::array dpis{96,120,144,168,192,216,240,264,288,312,336,360,
        384,408,432,456,480,106,130,154,178,102,139,252};
    auto apply=[&](int dpi) {
        RECT suggested{0,0,900,650};
        SendMessageW(window,ui::dpi_changed,MAKEWPARAM(dpi,dpi),
                     reinterpret_cast<LPARAM>(&suggested));
    };
    auto cycle=[&] {
        for (int dpi:dpis) {
            apply(dpi);
            if (!icon_test::pair(window,dpi)) return false;
            auto smallHandle=icon_test::get(window,ICON_SMALL),largeHandle=icon_test::get(window,ICON_BIG);
            apply(dpi);
            if (icon_test::get(window,ICON_SMALL)!=smallHandle ||
                icon_test::get(window,ICON_BIG)!=largeHandle) return false;
        }
        return true;
    };
    if (!cycle()) return 42;
    const auto process=GetCurrentProcess();
    const auto beforeUser=GetGuiResources(process,GR_USEROBJECTS);
    const auto beforeGdi=GetGuiResources(process,GR_GDIOBJECTS);
    for (int i=0;i<4;++i) if (!cycle()) return 43;
    if (GetGuiResources(process,GR_USEROBJECTS)>beforeUser ||
        GetGuiResources(process,GR_GDIOBJECTS)>beforeGdi) return 44;
    return 0;
}
