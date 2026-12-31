#pragma once
#include "cocoa.hpp"
#include <cstring>
#include "animation_buffers.hpp"
#include "viewer_playback.hpp"
#include "gif_palette.hpp"
#include "pixel_ops.hpp"
#include "heif_parallel.hpp"

namespace cpv::mac {
inline Picture animation_surface(const std::shared_ptr<ViewerPlayback>& playback,
                                 AnimationBuffers* buffers=nullptr){
    if(auto* rows=playback->direct_rows()){
        const auto w=rows->width(),h=rows->height();
        const auto n=std::size_t(w)*h*4;
        auto surface=AnimationBuffers::acquire(buffers,n);
        // Feed the owning provider directly. Expanding a second straight
        // BGRA frame first would double the output traffic on every advance.
        const unsigned bands=n>=(4u<<20)?std::min(3u,h):1u;
        auto* bytes=surface->render(*rows,[&](auto* dst,const auto& old){
            heif_parallel_for(0,bands,bands,[&](std::size_t i){
                rows->update(unsigned(i*h/bands),unsigned((i+1)*h/bands),dst,
                    [](const auto* src,auto* out,unsigned count){
                        pixel_ops::convert(src,out,count,pixel_ops::Op::premultiply);
                    },old);
            });
        });
        return make_picture(w,h,std::move(surface),bytes,n);
    }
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
    auto surface=AnimationBuffers::acquire(buffers,im.pixels.size());
    auto* bytes=surface->data();
    if(gif&&gif->premultiplied_canvas()){
        // Binary alpha on a transparent-black or opaque background is
        // already premultiplied. The display still owns a separate copy.
        std::memcpy(bytes,im.pixels.data(),im.pixels.size());
        return make_picture(im.width,im.height,std::move(surface),bytes,im.pixels.size());
    }
    constexpr std::size_t band=256*1024;
    const auto pixels=im.pixels.size()/4;
    heif_parallel_for(0,(pixels+band-1)/band,pixels>=4*band?3:1,[&](std::size_t i){
        const auto base=band*i;
        pixel_ops::convert(im.pixels.data()+4*base,bytes+4*base,std::min(pixels-base,band),
                           pixel_ops::Op::premultiply);
    });
    return make_picture(im.width,im.height,std::move(surface),bytes,im.pixels.size());
}
}
