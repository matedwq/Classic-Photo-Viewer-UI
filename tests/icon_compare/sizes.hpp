#pragma once
#include "app_icon.hpp"
#include <set>

namespace comparison {
inline std::set<int> sizes(bool expanded) {
    std::set<int> result{16,20,24,28,32,36,40,48,56,64,72,80,96,112,128,144,160,192,256};
    if(expanded) {
        // The viewer uses 16/32 logical pixels. Include the 24-unit shell
        // series for sizing estimates as well as the custom P9 DPI profiles.
        auto add=[&](int dpi) {
            for(int base:{16,24,32}) result.insert((base*dpi+48)/96);
        };
        for(int dpi=96;dpi<=480;dpi+=24) add(dpi);
        for(int dpi:{106,130,154,178}) add(dpi);
    }
    return result;
}
}
