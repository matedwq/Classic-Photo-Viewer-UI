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
    inspect();
    if(std::getenv("CPV_VERIFY_LAYER")&&inputId==13){
        auto saved=send<CGRect>(s.view,"frame");
        send(s.view,"setFrameSize:",CGSizeMake(1024,768));
        invalidate();
        auto live=inspect();
        if(!s.motionLayer||!live)return 15;
        if(live!=s.front.image.get()){
            if(CFGetTypeID(live)!=CGImageGetTypeID()||
               CGImageGetWidth(live)!=CGImageGetWidth(s.front.image.get())||
               CGImageGetHeight(live)!=CGImageGetHeight(s.front.image.get()))return 16;
            auto a=CGDataProviderCopyData(CGImageGetDataProvider(live));
            auto b=CGDataProviderCopyData(CGImageGetDataProvider(s.front.image.get()));
            if(!a||!b||!CFEqual(a,b))return 17;
            CFRelease(a);
            CFRelease(b);
        }
        send(s.view,"setFrameSize:",CGSizeMake(128,96));
        invalidate();
        inspect();
        if(s.motionLayer||Geometry{}.zoom>=1.)return 18;
        send(s.view,"setFrame:",saved);
        invalidate();
    }
}
