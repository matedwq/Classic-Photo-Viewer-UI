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
Scene sai2(B b){
    const auto w=le(b,20),h=le(b,24),n=le(b,32);
    geometry(w,h);
    require(n&&n<=65536&&64+16*Size(n)<=b.size());
    B canvas;
    for(unsigned i=0;i<n;++i){
        Size p=64+16*i;
        if(!match(b.subspan(p),"intg"))continue;
        auto begin=le(b,p+8);
        auto end=i+1<n?Size(le(b,p+24)):b.size();
        if(le(b,p+12)||begin<64+16*n||end>b.size()||begin>=end)break;
        canvas=b.subspan(begin,end-begin);
        break;
    }
    if(!match(canvas,"dpcm"))return sai_poster(b);
    Scene s{{"SAI2",w,h}};
    s.projection=std::make_shared<Scene::Projection>(Scene::Projection::merged);
    s.draw=[b,canvas,w,h,source=s.projection](unsigned,unsigned edge){
        if(edge){
            try{return sai_poster(b).poster(edge);}
            catch(const std::runtime_error&){}
        }
        try{
            auto im=sai_composite(canvas,w,h,edge);
            if(!edge)*source=Scene::Projection::merged;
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
