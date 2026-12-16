#include "read_only_input.hpp"
#include "file_snapshot_win.hpp"
#include <algorithm>
#include <stdexcept>
namespace cpv {
std::vector<std::uint8_t> read_image_bytes(const std::filesystem::path& path,std::size_t limit,FileSnapshot* snapshot){
    detail::ReadHandle file(path);
    if(!file.valid())throw std::runtime_error("open read-only image");
    const auto before=detail::file_snapshot(file.value);
    if(!before.size||before.size>std::min(limit,image_input_limit))
        throw std::runtime_error("image input size");
    std::vector<std::uint8_t> result(static_cast<std::size_t>(before.size));
    std::size_t offset=0;
    while(offset<result.size()){
        const DWORD count=static_cast<DWORD>(std::min<std::size_t>(result.size()-offset,1024u*1024u));
        DWORD got=0;
        if(!ReadFile(file.value,result.data()+offset,count,&got,nullptr)||!got||got>count)
            throw std::runtime_error("read image bytes");
        offset+=got;
    }
    if(detail::file_snapshot(file.value)!=before||!detail::path_matches(path,before))
        throw std::runtime_error("image changed during read");
    if(snapshot)*snapshot=before;
    return result;
}
}
