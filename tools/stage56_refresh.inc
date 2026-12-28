// Test-only alternative in schedule(). Reuse the same frame queue,
// latency request, deadline check and worker completion as the release.
static const bool useRefresh=std::getenv("CPV_TEST_REFRESH")!=nullptr;
if(useRefresh){
    static id link{};
    if(playing){
        if(!link){
            link=send<id>(s.view,"displayLinkWithTarget:selector:",s.delegate,sel_registerName("tick:"));
            if(!link)throw std::runtime_error("No AppKit display link");
            auto loop=send<id>(type("NSRunLoop"),"mainRunLoop");
            send(link,"addToRunLoop:forMode:",loop,(id)kCFRunLoopCommonModes);
        }
        return;
    }
    if(link){
        send(link,"invalidate");
        link=nullptr;
    }
}
