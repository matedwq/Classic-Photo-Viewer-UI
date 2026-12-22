// PHOTO-PAINT 9 flattened RGB plane. All addresses in the table are
// absolute. Tile predictors restart independently, including at the edges.
struct PaintRaster {
    B bytes;
    unsigned w,h,tw,th,nx,ny,stride;
    Size directory;
    explicit PaintRaster(B data):bytes(data){
        require(match(bytes,"CPT9FILE") && le(bytes,40)>0 && le(bytes,40)<=16384);
        Size offset=le(bytes,52);
        require(offset>=60&&le(bytes,offset+4)==0);
        Size plane=le(bytes,offset);
        require(plane>=offset+Size(le(bytes,40))*8);
        w=le(bytes,plane);h=le(bytes,plane+4);
        geometry(w,h);
        tw=le(bytes,plane+8);th=le(bytes,plane+12);
        require(tw&&th&&tw<=65536&&th<=65536&&le(bytes,plane+16)==24&&le(bytes,plane+24)==1);
        stride=(3*tw+3)&~3u;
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
                for(unsigned i=0;i<3*tw;++i)out[y*stride+i]=data[12+i%3];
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
        for(unsigned x=3;x<3*tw;++x)out[x]+=out[x-3];
        for(unsigned y=1;y<th;++y)
            for(unsigned x=0;x<3*tw;++x)out[y*stride+x]+=out[(y-1)*stride+x];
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
                        std::copy_n(row+3*(x-left),3,dst);dst[3]=255;
                    }
                }
            }
        }
        return std::move(grid.image);
    }
};
Scene corel(B b){
    if(match(b,"CPT9FILE")){
        PaintRaster raster(b);
        Scene s{{"CPT",raster.w,raster.h}};
        s.draw=[raster](unsigned,unsigned edge){return raster.draw(edge);};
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
            auto w=le(dib,4),h=le(dib,8),depth=le(dib,14,2);
            geometry(w,h);
            require(le(dib,0)==40 && !le(dib,16) && (depth==8||depth==24||depth==32));
            auto colors=le(dib,32);
            if(!colors&&depth==8)colors=256;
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
