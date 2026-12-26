#pragma once
#include "jpeg.hpp"
#include <memory>
#include <stop_token>

namespace cpv {
// The index and the exact byte snapshot belong to the same immutable
// object. The display worker may outlive the selected file.
struct PhotoDetail {
    unsigned width{},height{};
    virtual ~PhotoDetail()=default;
    virtual Image region(unsigned x,unsigned y,unsigned w,unsigned h,std::stop_token stop={})const=0;
};
// Takes ownership of input only for a reduced image with refinable detail.
JpegDisplay open_jpeg_view(std::vector<std::uint8_t>& input,
                           std::shared_ptr<const PhotoDetail>& detail,unsigned reduction=1);
}
