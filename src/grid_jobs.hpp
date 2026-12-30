#pragma once
#include <cstdint>
#include <cstddef>
#include <span>
#include <vector>
#include <map>

namespace cpv {
// A dimg position is a destination, not a new bitstream. The item ID is
// unique within one validated grid. Group positions before starting workers,
// retaining their individual clipping at the right and bottom edges.
struct GridJobs {
    std::vector<std::size_t> first,next;
    explicit GridJobs(std::span<const std::uint32_t> tiles){
        first.reserve(tiles.size());
        next.assign(tiles.size(),tiles.size());
        std::map<std::uint32_t,std::size_t> last;
        for(std::size_t i=0;i<tiles.size();++i){
            auto [it,inserted]=last.try_emplace(tiles[i],i);
            if(inserted)first.push_back(i);
            else{next[it->second]=i;it->second=i;}
        }
    }
};
}
