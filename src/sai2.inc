// An unprotected SAI2 "intg" stores the composite as independent
// 256-pixel tiles. Each row is B, G, R and is padded to a byte boundary.
// Signed residuals follow a clipped gradient predictor, reset per tile.
struct SaiResiduals {
    B data;
    Size bit{};
    unsigned peek()const{
        Size p=bit/8;
        require(p<data.size());
        unsigned v=data[p];
        if(p+1<data.size())v|=unsigned(data[p+1])<<8;
        if(p+2<data.size())v|=unsigned(data[p+2])<<16;
        return v>>(bit&7);
    }
    void read(Byte* line,unsigned width){
        int left=0,diagonal=0;
        unsigned x=0;
        while(x<width){
            unsigned bits=peek();
            auto prefix=unsigned(std::countr_zero(bits));
            require(prefix<=7);
            unsigned q=2*prefix+((bits>>(prefix+1))&1);
            unsigned count=1;
            int delta=0;
            if(q==15){
                bit+=16;
                count=8+((bits>>9)&127);
                require(count<=width-x);
            }else if(q){
                require(q<=8);
                bit+=prefix+q+3;
                unsigned value=bits>>(prefix+2),mask=(1u<<q)-1;
                delta=int(mask+(value&mask));
                if(value&(1u<<q))delta=-delta;
            }else bit+=2;
            require(bit<=data.size()*8);
            do{
                int above=line[x];
                int value=std::clamp(left+above-diagonal,0,255)+delta;
                require(unsigned(value)<=255);
                diagonal=above;left=value;
                line[x++]=Byte(value);
            }while(--count);
        }
    }
};
Image sai_composite(B b,unsigned w,unsigned h,unsigned edge){
    require(match(b,"dpcm")&&Size(w)*h<=(64u<<20));
    const unsigned cols=(w+255)/256,rows=(h+255)/256;
    require(cols<=255&&Size(cols)*rows<=65536);
    Reader payload{b.subspan(4)};
    Reader table{payload.take(4*cols*rows)};
    Grid grid(w,h,edge);
    auto xs=Grid::inverse(w,grid.image.width),ys=Grid::inverse(h,grid.image.height);
    for(unsigned j=0;j<rows;++j){
        const unsigned top=j*256,th=std::min(256u,h-top);
        for(unsigned i=0;i<cols;++i){
            auto tile=payload.take(table.u32(true));
            require(tile.size()>=3&&tile[0]==255&&tile[1]==i);
            const unsigned left=i*256,tw=std::min(256u,w-left);
            if(edge&&(std::none_of(xs.begin()+left,xs.begin()+left+tw,[](int x){return x>=0;})||
                      std::none_of(ys.begin()+top,ys.begin()+top+th,[](int y){return y>=0;})))continue;
            SaiResiduals src{tile.subspan(2)};
            Byte lines[3][256]{};
            for(unsigned y=0;y<th;++y){
                for(auto& line:lines)src.read(line,tw);
                src.bit=(src.bit+7)&~Size(7);
                int v=ys[top+y];
                if(v<0)continue;
                for(unsigned x=0;x<tw;++x){
                    int u=xs[left+x];
                    if(u<0)continue;
                    auto d=grid.at(unsigned(u),unsigned(v));
                    for(unsigned c=0;c<3;++c)d[c]=lines[c][x];
                    d[3]=255;
                }
            }
            require(src.bit==8*src.data.size());
        }
        require(payload.byte()==255&&payload.byte()==cols);
    }
    require(payload.data.size()<=3);
    return std::move(grid.image);
}
// A layer row is a sparse list of 32x32 blocks. The low nibble of
// each tag checks the tile column, including negative origins. Each
// plane is a continuous bit stream with its own predictor and zero runs.
struct SaiPaint {
    using Tile=std::array<std::array<unsigned short,1024>,4>;
    static void residuals(Tile& tile,B bytes){
        Size bit=0;
        for(auto& plane:tile){
            for(unsigned i=0;i<1024;){
                auto p=bit>>3;
                require(p<bytes.size());
                unsigned bits=0;
                for(Size k=0;k<4&&p+k<bytes.size();++k)bits|=unsigned(bytes[p+k])<<(8*k);
                bits>>=bit&7;
                unsigned prefix=unsigned(std::countr_zero(bits));
                require(prefix<=7);
                unsigned q=2*prefix+((bits>>(prefix+1))&1),run=1;
                int delta=0;
                if(q==15){
                    run=8+((bits>>9)&127);
                    require(run<=1024-i);
                    bit+=16;
                }else if(q){
                    unsigned mask=(1u<<q)-1,v=bits>>(prefix+2);
                    delta=int(mask+(v&mask));
                    if(v&(1u<<q))delta=-delta;
                    bit+=prefix+q+3;
                }else bit+=2;
                require(bit<=bytes.size()*8);
                do{
                    int left=(i&31)?plane[i-1]:0;
                    int above=i>=32?plane[i-32]:0;
                    int diag=(i&31)&&i>=32?plane[i-33]:0;
                    int value=std::clamp(left+above-diag,0,16384)+delta;
                    require(unsigned(value)<=16384);
                    plane[i++]=static_cast<unsigned short>(value);
                }while(--run);
            }
        }
        require((bit+7)/8==bytes.size());
    }
    static void paint(Canvas& canvas,B layer,B data,Budget& work){
        auto x=coord(le(layer,28)),y=coord(le(layer,32));
        auto w=le(layer,36),h=le(layer,40);
        auto dx=coord(le(layer,20)),dy=coord(le(layer,24));
        if(!w&&!h)return;
        require(w&&h&&w<=4096&&h<=4096&&match(data,"dpcm"));
        auto key=text(part(layer,44,4));
        auto mode=key=="mult"?Blend::multiply:key=="add "?Blend::add:
                  key=="sub "?Blend::subtract:key=="soft"?Blend::soft:
                  key=="hard"?Blend::hard:key=="ovrl"?Blend::overlay:blend(key);
        auto opacity=le(layer,48);
        require(opacity<=100);
        Reader in{data.subspan(4)},lengths{in.take(h*4)};
        for(unsigned row=0;row<h;++row){
            Reader line{in.take(lengths.u32(true))};
            const int top=dy+32*(y+int(row));
            unsigned col=0;
            while(col<w){
                require(line.byte()==255);
                auto tag=line.byte();
                require((tag&15)==((unsigned(x)+col)&15));
                if(!(tag>>4)){
                    col+=line.u16(true)+1;
                    require(col<=w);
                    continue;
                }
                work.use(32,32);
                int left=dx+32*(x+int(col++));
                bool solid=(tag>>4)==5;
                require(solid||(tag>>4)==10);
                B block=line.take(solid?8:line.u16(true));
                Tile tile;
                bool ready=false;
                canvas.visit(left,top,32,32,[&](Byte* dst,unsigned u,unsigned v){
                    if(!ready){
                        if(solid)for(unsigned k=0;k<4;++k){
                            auto value=le(block,2*k,2);
                            require(value<=16384);
                            tile[k][0]=static_cast<unsigned short>(value);
                        }else residuals(tile,block);
                        ready=true;
                    }
                    unsigned p=solid?0:v*32+u;
                    if(!tile[3][p])return;
                    Byte pixel[4];
                    double exact[4];
                    for(unsigned k=0;k<4;++k){
                        exact[k]=tile[k][p]*(255./16384);
                        pixel[k]=Byte(exact[k]+.5);
                    }
                    canvas.paint(dst,pixel,(opacity*255+50)/100,mode,exact);
                });
            }
            require(line.byte()==255&&line.byte()==(240+((unsigned(x)+w)&15))&&line.data.empty());
        }
        require(in.data.size()<=3);
    }
    static Image render(B file,unsigned w,unsigned h,unsigned edge){
        std::map<unsigned,B> streams;
        std::vector<B> layers;
        unsigned count=le(file,32);
        for(unsigned i=0;i<count;++i){
            auto p=64+i*16;
            auto tag=text(part(file,p,4));
            if(tag!="layr"&&tag!="lpix")continue;
            Size pos=le(file,p+8),end=i+1<count?Size(le(file,p+24)):file.size();
            require(!le(file,p+12)&&pos>=64+16*count&&pos<end&&end<=file.size());
            auto bytes=part(file,pos,end-pos);
            auto id=le(file,p+4);
            if(tag=="lpix")require(streams.emplace(id,bytes).second);
            else{
                require(bytes.size()>=56&&match(bytes,"layr")&&le(bytes,4)==id&&layers.size()<1024);
                if(bytes[54]&1)layers.push_back(bytes);
            }
        }
        require(!layers.empty());
        Canvas canvas(w,h,edge);
        Budget work;
        bool painted=false;
        for(auto i=layers.rbegin();i!=layers.rend();++i){
            require((*i)[54]==1);
            if(!le(*i,48))continue;
            if(!le(*i,36)&&!le(*i,40)){
                // A newly inserted text layer may only have a display name.
                // Skip it only when there is no text record or raster payload.
                if(match(i->subspan(16),"text")){
                    require(!streams.contains(le(*i,4))&&i->size()>=68&&
                            match(i->subspan(56),"name")&&le(*i,60)==i->size()-68&&
                            le(*i,i->size()-4)==0);
                }else require(match(i->subspan(16),"norm"));
                continue;
            }
            require(match(i->subspan(16),"norm"));
            auto stream=streams.find(le(*i,4));
            require(stream!=streams.end());
            paint(canvas,*i,stream->second,work);
            streams.erase(stream);
            painted=true;
        }
        require(painted);
        return std::move(canvas.image);
    }
};
Scene sai2(B b){
    const auto w=le(b,20),h=le(b,24),n=le(b,32);
    geometry(w,h);
    require(n&&n<=65536&&64+16*Size(n)<=b.size());
    B canvas;
    bool paint=false,tiles=false;
    for(unsigned i=0;i<n;++i){
        Size p=64+16*i;
        if(match(b.subspan(p),"layr"))paint=true;
        if(match(b.subspan(p),"lpix"))tiles=true;
        if(!match(b.subspan(p),"intg"))continue;
        auto begin=le(b,p+8);
        auto end=i+1<n?Size(le(b,p+24)):b.size();
        if(le(b,p+12)||begin<64+16*n||end>b.size()||begin>=end)continue;
        auto candidate=b.subspan(begin,end-begin);
        if(match(candidate,"dpcm")){canvas=candidate;break;}
    }
    // A poster-only project must validate the JSSF at parse time and
    // expose its actual dimensions and preview flag to the caller.
    const bool merged=!canvas.empty();
    if(!merged&&!(paint&&tiles))return sai_poster(b);
    Scene s{{"SAI2",w,h}};
    s.projection=std::make_shared<Scene::Projection>(merged?Scene::Projection::merged:Scene::Projection::layers);
    s.draw=[b,canvas,w,h,source=s.projection](unsigned,unsigned edge){
        if(edge){
            try{return sai_poster(b).poster(edge);}
            catch(const std::runtime_error&){}
        }
        if(!canvas.empty()){
            try{
                auto im=sai_composite(canvas,w,h,edge);
                if(!edge)*source=Scene::Projection::merged;
                return im;
            }catch(const std::runtime_error&){}
        }
        try{
            auto im=SaiPaint::render(b,w,h,edge);
            if(!edge)*source=Scene::Projection::layers;
            return im;
        }catch(const std::runtime_error&){
            if(edge)throw;
            auto im=sai_poster(b).poster(0);
            *source=Scene::Projection::thumbnail;
            return im;
        }
    };
    return s;
}
