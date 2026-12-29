// PHOTO-PAINT 9 flattened RGB plane. All addresses in the table are
// absolute. Tile predictors restart independently, including at the edges.
struct PaintRaster {
    B bytes;
    unsigned w,h,tw,th,nx,ny,stride,channels;
    Size directory;
    bool coverage{};
    explicit PaintRaster(B data,unsigned index=0,unsigned kind=1):bytes(data){
        require(match(bytes,"CPT9FILE") && le(bytes,40)>0 && le(bytes,40)<=16384);
        Size offset=le(bytes,52);
        require(index<le(bytes,40)&&offset>=60&&le(bytes,offset+index*8+4)==0);
        Size plane=le(bytes,offset+index*8);
        channels=kind==4||le(bytes,plane+16)==8?1:3;
        coverage=kind==4;
        require(plane>=offset+Size(le(bytes,40))*8);
        w=le(bytes,plane);h=le(bytes,plane+4);
        geometry(w,h);
        tw=le(bytes,plane+8);th=le(bytes,plane+12);
        require(tw&&th&&tw<=65536&&th<=65536&&le(bytes,plane+16)==8*channels&&le(bytes,plane+24)==kind);
        stride=(channels*tw+3)&~3u;
        require(Size(stride)*th<=65536);
        nx=(w+tw-1)/tw;ny=(h+th-1)/th;
        require(Size(nx)*ny<=65536&&Size(nx)*ny*stride*th<=(384ull<<20));
        directory=plane+60+le(bytes,plane+32);
        part(bytes,directory,Size(nx)*ny*20);
    }
    void tile(unsigned id,Bytes& out) const{
        Size p=directory+id*8,offset=le(bytes,p),size=le(bytes,p+4);
        require(offset>=directory+Size(nx)*ny*20&&size<=131072);
        auto data=part(bytes,offset,size);
        unsigned tag=le(data,0);
        if(tag==4){
            require(size==16);
            for(unsigned y=0;y<th;++y)
                for(unsigned i=0;i<channels*tw;++i)out[y*stride+i]=data[12+i%channels];
            return;
        }
        require(tag==0x30005,"Unsupported CPT compression");
        Size pos=4;
        unsigned reservoir=0,count=0;
        auto take=[&](unsigned n){
            if(count<n){
                require(pos<data.size());
                reservoir|=unsigned(data[pos++])<<count;
                count+=8;
            }
            auto v=reservoir&((1u<<n)-1);
            count-=n;reservoir>>=n;
            return v;
        };
        // Low five bits store count minus one. An all-zero run has no payload.
        for(Size i=0;i<out.size();){
            unsigned code=take(8),n=(code&31)+1,k=code>>5;
            require(i+n<=65536);
            if(!k){
                auto run=std::min<Size>(n,out.size()-i);
                std::fill_n(out.data()+i,run,Byte{});
                i+=run;continue;
            }
            unsigned sign=1u<<k;
            while(n--){
                auto value=take(k+1);
                if(i<out.size())out[i++]=Byte((value^sign)-sign);
            }
        }
        for(unsigned x=channels;x<channels*tw;++x)out[x]+=out[x-channels];
        for(unsigned y=1;y<th;++y)
            for(unsigned x=0;x<channels*tw;++x)out[y*stride+x]+=out[(y-1)*stride+x];
    }
    Image draw(unsigned edge)const{
        Grid grid(w,h,edge);
        auto xs=Grid::inverse(w,grid.image.width);
        auto ys=Grid::inverse(h,grid.image.height,true);
        Bytes buffer(Size(stride)*th);
        for(unsigned j=0;j<ny;++j){
            auto lo=j*th,hi=std::min(lo+th,h);
            if(std::all_of(ys.begin()+lo,ys.begin()+hi,[](int y){return y<0;}))continue;
            for(unsigned i=0;i<nx;++i){
                auto left=i*tw,right=std::min(left+tw,w);
                if(std::all_of(xs.begin()+left,xs.begin()+right,[](int x){return x<0;}))continue;
                tile(j*nx+i,buffer);
                for(auto y=lo;y<hi;++y)if(ys[y]>=0){
                    auto row=buffer.data()+(y-lo)*stride;
                    for(auto x=left;x<right;++x)if(xs[x]>=0){
                        auto dst=grid.at(unsigned(xs[x]),unsigned(ys[y]));
                        if(coverage)dst[3]=row[x-left];
                        else if(channels==1){std::fill_n(dst,3,row[x-left]);dst[3]=255;}
                        else{std::copy_n(row+3*(x-left),3,dst);dst[3]=255;}
                    }
                }
            }
        }
        return std::move(grid.image);
    }
};
// PHOTO-PAINT object records pair a bottom-up RGB plane (8) with a
// separate coverage plane (4). Keep the saved projection when valid.
Image object_stack(B data,unsigned w,unsigned h,unsigned edge){
    Size dir=le(data,52);
    unsigned count=le(data,40);
    require(count<=4096);
    Canvas canvas(w,h,edge);
    Budget budget;
    bool painted=false;
    for(unsigned i=1;i<count;++i){
        Size pos=le(data,dir+i*8);
        if(le(data,pos+24)!=8)continue;
        auto meta=part(data,pos+60,le(data,pos+32));
        require(le(meta,4)==8 && match(part(meta,12,4),"fnio"));
        int left=coord(le(meta,16)),top=int(h)-1-coord(le(meta,20));
        unsigned opacity=le(meta,52);
        require(opacity<=100 && le(meta,56)==0);
        PaintRaster rgb(data,i,8);
        bool mask=i+1<count && le(data,Size(le(data,dir+(i+1)*8))+24)==4;
        if(mask)++i;
        if(le(meta,64)||!opacity)continue;
        budget.use(rgb.w,rgb.h);
        std::optional<PaintRaster> alpha;
        if(mask){
            alpha.emplace(data,i,4);
            require(alpha->w==rgb.w && alpha->h==rgb.h);
        }
        const auto amount=(opacity*255+50)/100;
        if(!alpha||(alpha->tw==rgb.tw&&alpha->th==rgb.th)){
            // Work in destination coordinates. Reading just the contributing
            // bottom-up tiles also avoids two full object-sized bitmaps.
            Bytes pixels(Size(rgb.stride)*rgb.th),coverage;
            if(alpha)coverage.resize(Size(alpha->stride)*alpha->th);
            for(unsigned j=0;j<rgb.ny;++j)for(unsigned k=0;k<rgb.nx;++k){
                auto tw=std::min(rgb.tw,rgb.w-k*rgb.tw);
                auto th=std::min(rgb.th,rgb.h-j*rgb.th);
                bool ready=false;
                canvas.visit(left+int(k*rgb.tw),top+int(rgb.h-j*rgb.th-th),tw,th,
                    [&](Byte* dst,unsigned x,unsigned y){
                        if(!ready){
                            rgb.tile(j*rgb.nx+k,pixels);
                            if(alpha)alpha->tile(j*rgb.nx+k,coverage);
                            ready=true;
                        }
                        auto row=th-y-1;
                        auto p=pixels.data()+row*rgb.stride+x*rgb.channels;
                        Byte c[]{p[0],p[rgb.channels==3?1:0],p[rgb.channels-1],255};
                        if(alpha)c[3]=coverage[row*alpha->stride+x];
                        canvas.paint(dst,c,amount,Blend::normal);
                    });
            }
        }else{
            auto image=rgb.draw(0),coverage=alpha->draw(0);
            for(Size k=3;k<image.pixels.size();k+=4)image.pixels[k]=coverage.pixels[k];
            canvas.place(image,left,top,amount,Blend::normal);
        }
        painted=true;
    }
    require(painted);
    return std::move(canvas.image);
}
Scene corel(B b){
    if(match(b,"CPT9FILE")){
        auto count=le(b,40);
        Size offset=le(b,52),first=le(b,offset);
        require(count && count<=16384 && offset>=60 && first>=offset+Size(count)*8);
        unsigned w=le(b,first),h=le(b,first+4);
        geometry(w,h);
        Scene s{{"CPT",w,h}};
        s.projection=std::make_shared<Scene::Projection>(Scene::Projection::merged);
        s.draw=[b,w,h,source=s.projection](unsigned,unsigned edge){
            try{
                auto image=PaintRaster(b).draw(edge);
                if(!edge)*source=Scene::Projection::merged;
                return image;
            }catch(const std::runtime_error&){
                auto image=object_stack(b,w,h,edge);
                if(!edge)*source=Scene::Projection::layers;
                return image;
            }
        };
        return s;
    }
    require(match(b,"RIFF")&&match(part(b,8,4),"CDR"));
    Reader chunks{part(b,12,Size(le(b,4))-4)};
    for(unsigned i=0;!chunks.data.empty()&&i<4096;++i){
        auto id=text(chunks.take(4));unsigned len=chunks.u32(true);
        auto payload=chunks.take(len);
        if(id=="DISP"){
            // CF_DIB inside a RIFF display chunk, no BITMAPFILEHEADER.
            require(le(payload,0)==8&&len<=32u<<20);
            auto dib=payload.subspan(4);
            auto w=le(dib,4),h=unsigned(std::abs(coord(le(dib,8)))),depth=le(dib,14,2);
            geometry(w,h);
            require(le(dib,0)==40 && !le(dib,16) && (depth==1||depth==4||depth==8||depth==24||depth==32));
            auto colors=le(dib,32);
            if(!colors&&depth<=8)colors=1u<<depth;
            require(colors<=256);
            Bytes bmp(14);
            bmp[0]='B';bmp[1]='M';
            for(unsigned k=0;k<4;++k){
                bmp[2+k]=Byte((14+dib.size())>>(k*8));
                bmp[10+k]=Byte((54+4*colors)>>(k*8));
            }
            bmp.insert(bmp.end(),dib.begin(),dib.end());
            Scene s{{"CDR",w,h}};
            s.preview=true;
            s.draw=[data=std::move(bmp)](unsigned,unsigned){return decode_bmp(data);};
            return s;
        }
        if(len&1)chunks.take(1);
    }
    fail("No CDR display image");
}
