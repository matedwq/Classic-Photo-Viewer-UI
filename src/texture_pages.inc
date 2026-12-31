namespace texture {
bool indexed(B b) noexcept {
    if(b.size()<16)return false;
    return is(b,"DDS ")||is(b,"BLP1")||is(b,"BLP2")||le(b,0)==0x03525650||le(b,0)==0x465456||
        is(b,"\xabKTX 11\xbb\r\n\x1a\n")||is(b,"\xabKTX 20\xbb\r\n\x1a\n")||
        le(b,0)==0x5ca1ab13||(is(b,"sB")&&b.size()>=77&&le(b,4,2)==77);
}
// Images are numbered by surface first and mip level second. Decoding
// page zero and requesting a thumbnail preserve the normal choice of mip.
Scene pages(B b){
    const bool direct=is(b,"DDS ");
    auto decode=[b,direct](Output& o){
        if(direct)dds(b,o);
        else check(read_container(b,o));
    };
    Output info{{},{},false,0};
    decode(info);
    U levels=1,faces=1,depth=1;
    std::vector<std::pair<U,U>> slices;
    auto name=info.info.format;
    if(direct){
        levels=std::max(1u,le(b,28));
        depth=std::max(1u,le(b,24));
        if(depth==1){
            if((le(b,80)&4)&&le(b,84)==0x30315844){
                faces=std::max(1u,le(b,140));
                check(faces<=4096);
                if((le(b,136)&4)||ddsTightCube(b))faces*=6;
            }else if(le(b,112)&0x200)
                faces=std::max(1u,U(std::popcount(le(b,112)&0xfc00)));
        }
    }else if(name=="KTX"||name=="KTX2"){
        bool second=name=="KTX2";
        bool big=!second&&le(b,12)==0x01020304;
        auto field=[&](U i){return big?be(b,i):le(b,i);};
        U base=second?28:44;
        levels=std::max(1u,field(base+12));
        U layers=std::max(1u,field(base+4)),sides=std::max(1u,field(base+8));
        check(layers<=4096&&(sides==1||sides==6));
        depth=std::max(1u,field(base));
        faces=layers*sides;
    }else if(name=="PVR"){
        if(le(b,12)||le(b,8)<270){
            depth=le(b,32);
            levels=le(b,44);
            check(le(b,36)<=4096&&le(b,40)<=6);
            faces=le(b,36)*le(b,40);
        }
    }else if(name=="ASTC"){
        depth=le(b,13,3);
    }else if(name=="Basis"){
        U count=le(b,14,3);check(count<=65536);
        auto list=slice(b,le(b,65),23*count);
        for(U i=0;i<count;i++){
            auto entry=list.subspan(size_t(i)*23,23);
            if(!b[20]&&(entry[4]&1))continue;
            check(entry[3]<32);
            slices.emplace_back(le(entry,0,3),entry[3]);
            levels=std::max(levels,1u+entry[3]);
            faces=std::max(faces,1u+le(entry,0,3));
        }
        std::sort(slices.begin(),slices.end());
        slices.erase(std::unique(slices.begin(),slices.end()),slices.end());
        check(!slices.empty()&&slices.front()==std::pair{0u,0u});
    }else if(name=="BLP"){
        levels=blpLevels(b,b[3]=='2'?20:28,b.size());
    }else if(name=="VTF"){
        levels=b[56];faces=le(b,24,2);
        if(le(b,8)>=2)depth=std::max(1u,le(b,63,2));
        if(le(b,20)&0x400){
            U sides=le(b,8)<5&&le(b,26,2)!=65535?7:6;
            if(levels==1 && le(b,12)<=b.size()) {
                auto n=vtfCodec(le(b,52)).size(le(b,16,2),le(b,18,2));
                if(n && (b.size()-le(b,12))/n<faces*sides)sides=1;
            }
            faces*=sides;
        }
    }
    if(!levels||levels>32||!faces||faces>65536/levels)levels=faces=1;
    Scene s{info.info};
    s.textureLevels=levels;
    s.pages=levels*faces;
    // A volume loses slices at every smaller mip. Number the physical
    // planes of each level consecutively, without inventing empty faces.
    if(depth>1) {
        check(depth<=65536);
        s.pages=0;
        for(U i=0;i<levels;i++) {
            U n=dim(depth,i);
            check(faces<=(65536-s.pages)/n);
            s.pages+=faces*n;
        }
    }
    if(!slices.empty()){
        s.pages=U(slices.size());
        if(s.pages!=faces*levels)s.textureLevels=1;
    }
    std::shared_ptr<TextureLevel> level;
    if(is(b,"\xabKTX 20\xbb\r\n\x1a\n")&&(le(b,44)==2||le(b,44)==3))
        level=std::make_shared<TextureLevel>();
    s.draw=[decode,levels,faces,depth,total=s.pages,slices=std::move(slices),level](U page,U edge){
        Output out{{},{},true,edge};
        out.level=level.get();
        check(page<total);
        if(page&&!slices.empty()){
            out.face=slices[page].first;out.mip=slices[page].second;
        }else if(page && depth>1) {
            out.mip=0;
            while(page>=faces*dim(depth,out.mip)) {
                page-=faces*dim(depth,out.mip);
                ++out.mip;
            }
            out.face=page;
        } else if(page){
            out.face=page/levels;
            out.mip=page%levels;
        }
        decode(out);
        check(out.im.width&&out.im.height);
        return std::move(out.im);
    };
    return s;
}
} // namespace texture
