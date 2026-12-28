#pragma once
#include "cocoa.hpp"
#include "viewer_playback.hpp"
#include "gif_palette.hpp"
#include "pixel_ops.hpp"

namespace cpv::mac {
inline Picture animation_surface(const std::shared_ptr<ViewerPlayback>& playback){
    const auto& im=playback->image();
    const auto* gif=playback->gif();
    if(gif&&gif->opaque_sequence()&&!gif->retained_opaque()){
        auto owner=std::make_unique<std::shared_ptr<const Image>>(gif->indexed_surface());
        return make_picture(im.width,im.height,std::move(owner),im.pixels.data(),im.pixels.size(),true);
    }
    // Only a retained, immutable opaque frame can outlive the next advance
    // without a copy. Keep the owner alive until Core Graphics releases it.
    if(playback->immutable_frame()&&(gif||gif_detail::opaque(im.pixels))){
        auto owner=std::make_unique<std::shared_ptr<const ViewerPlayback>>(playback);
        return make_picture(im.width,im.height,std::move(owner),im.pixels.data(),im.pixels.size(),true);
    }
    auto surface=std::make_unique_for_overwrite<std::uint8_t[]>(im.pixels.size());
    auto* bytes=surface.get();
    pixel_ops::convert(im.pixels.data(),bytes,im.pixels.size()/4,pixel_ops::Op::premultiply);
    return make_picture(im.width,im.height,std::move(surface),bytes,im.pixels.size());
}
}
