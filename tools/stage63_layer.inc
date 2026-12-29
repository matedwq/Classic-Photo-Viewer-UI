// Executed after collecting the current series, outside timed playback.
// A hosted display can constrain the window to less than 800 x 600 pixels.
{
    auto inspect=[&]{
        Geometry g;
        auto live=send<CGImageRef>(s.motionLayer,"contents");
        std::cerr<<"viewport "<<g.w<<"x"<<g.h<<" at "<<g.scale
                 <<" frame "<<s.front.width<<"x"<<s.front.height
                 <<" surface "<<CGImageGetWidth(s.front.image.get())<<"x"<<CGImageGetHeight(s.front.image.get())
                 <<" zoom "<<g.zoom<<" animated "<<s.front.animated
                 <<" layer "<<!!s.motionLayer<<" identical "<<(live==s.front.image.get())<<'\n';
        return live;
    };
    auto direct=inspect();
    if(std::getenv("CPV_VERIFY_LAYER")){
        auto check_fit=[&](CGImageRef live){
            Geometry g;
            const auto w=g.image.right-g.image.left,h=g.image.bottom-g.image.top;
            if(!live||CGImageGetWidth(live)!=unsigned(w)||CGImageGetHeight(live)!=unsigned(h))return false;
            if(g.zoom==1.)return live==s.front.image.get();
            // Reference the old drawRect transform at the destination size.
            std::vector<std::uint8_t> pixels(4ull*w*h);
            auto flags=CGBitmapInfo(unsigned(kCGBitmapByteOrder32Little)|unsigned(kCGImageAlphaPremultipliedFirst));
            auto ctx=CGBitmapContextCreate(pixels.data(),w,h,8,4*w,display_srgb(),flags);
            if(!ctx)return false;
            CGContextSetRGBFillColor(ctx,1,1,1,1);
            CGContextFillRect(ctx,CGRectMake(0,0,w,h));
            CGContextSetInterpolationQuality(ctx,kCGInterpolationHigh);
            CGContextTranslateCTM(ctx,w/2.,h/2.);
            CGContextDrawImage(ctx,CGRectMake(-w/2.,-h/2.,w,h),s.front.image.get());
            CGContextRelease(ctx);
            auto a=CGDataProviderCopyData(CGImageGetDataProvider(live));
            if(!a)return false;
            auto stride=CGImageGetBytesPerRow(live);
            bool equal=stride>=4u*w&&std::size_t(CFDataGetLength(a))>=stride*h;
            for(int y=0;equal&&y<h;++y)
                equal=!std::memcmp(CFDataGetBytePtr(a)+y*stride,pixels.data()+y*4*w,4*w);
            CFRelease(a);
            return equal;
        };
        if(!check_fit(direct))return 15;
        if(inputId==13){
            auto saved=send<CGRect>(s.view,"frame");
            send(s.view,"setFrameSize:",CGSizeMake(1024,768));
            invalidate();
            if(!check_fit(inspect()))return 16;
            send(s.view,"setFrameSize:",CGSizeMake(128,96));
            invalidate();
            if(!check_fit(inspect()))return 17;
            s.zoom=2.;
            invalidate();
            if(inspect())return 18;
            s.zoom=0;
            send(s.view,"setFrame:",saved);
            invalidate();
        }
    }
}
