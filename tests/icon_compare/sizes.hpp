#pragma once
#include "app_icon.hpp"
#include <set>

namespace comparison {
inline std::set<int> sizes(bool expanded) {
    std::set<int> result(cpv::app_icon::sizes.begin(),cpv::app_icon::sizes.end());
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
