// H.264 8.4, progressive 4:2:0 with one active short-term reference.
struct Motion {
    int x{},y{},dx{},dy{};
    int reference{-2}; // -2 unavailable, -1 intra, 0 previous picture
};
struct Macro {
    unsigned slice{},pattern{},chroma{},dc{};
    int qp{},filter{},da{},db{};
    bool intra{},large{},skipped{},eight{};
};

// Motion is in quarter luma samples, hence eighth chroma samples. Filter
// the unrounded six-tap intermediates in the other direction for the centre.
void compensate(Plane& dst,const std::vector<Byte>& data,int x,int y,int w,int h,
                const Motion& motion,bool chroma){
    const int pitch=dst.pitch,height=int(data.size())/pitch,shift=chroma?3:2;
    const int left=x+(motion.x>>shift),top=y+(motion.y>>shift);
    const int offX=motion.x&((1<<shift)-1),offY=motion.y&((1<<shift)-1);
    auto get=[&](int u,int v)->int{
        return data[std::clamp(v,0,height-1)*pitch+std::clamp(u,0,pitch-1)];
    };
    if(!offX&&!offY&&left>=0&&left+w<=pitch&&top>=0&&top+h<=height){
        for(int j=0;j<h;++j)
            std::copy_n(data.data()+(top+j)*pitch+left,w,dst.at(x,y+j));
        return;
    }
    auto six=[](int a,int b,int c,int d,int e,int f){return a+f-5*(b+e)+20*(c+d);};
    auto horizontal=[&](int u,int v){
        return six(get(u-2,v),get(u-1,v),get(u,v),get(u+1,v),get(u+2,v),get(u+3,v));
    };
    auto half=[&](int u,int v,int a,int b){
        u+=a>>2;v+=b>>2;
        if(!(a&2)){
            if(!(b&2))return get(u,v);
            return clip((six(get(u,v-2),get(u,v-1),get(u,v),get(u,v+1),get(u,v+2),get(u,v+3))+16)>>5);
        }
        if(!(b&2))return clip((horizontal(u,v)+16)>>5);
        return clip((six(horizontal(u,v-2),horizontal(u,v-1),horizontal(u,v),
                         horizontal(u,v+1),horizontal(u,v+2),horizontal(u,v+3))+512)>>10);
    };
    for(int j=0;j<h;++j)for(int i=0;i<w;++i){
        const int u=left+i,v=top+j;
        int result;
        if(chroma){
            const int a=get(u,v)*(8-offX)+get(u+1,v)*offX;
            const int b=get(u,v+1)*(8-offX)+get(u+1,v+1)*offX;
            result=(a*(8-offY)+b*offY+32)>>6;
        }else if((offX&offY)&1){
            result=(half(u,v,2,offY==3?4:0)+half(u,v,offX==3?4:0,2)+1)>>1;
        }else if(offX&1)result=(half(u,v,offX-1,offY)+half(u,v,offX+1,offY)+1)>>1;
        else if(offY&1)result=(half(u,v,offX,offY-1)+half(u,v,offX,offY+1)+1)>>1;
        else result=half(u,v,offX,offY);
        *dst.at(x+i,y+j)=Byte(result);
    }
}

struct Prediction {
    const AvcReference& previous;
    Plane* planes;
    std::vector<Motion>& vectors;
    int first,cols;

    Motion get(int x,int y)const{
        if(x<0||y<0||x>=cols*16||(y/16)*cols+x/16<first)return {};
        return vectors[planes[0].index(x,y)];
    }
    void partition(Bits& bits,Arithmetic* coder,int x,int y,int w,int h,bool skip){
        const auto a=get(x-4,y),b=get(x,y-4);
        auto c=get(x+w,y-4);
        if(c.reference==-2)c=get(x-4,y-4);
        Motion m;
        m.reference=0;
        auto zero=[](Motion p){return p.reference==-2||(!p.reference&&!p.x&&!p.y);};
        if(!skip||(!zero(a)&&!zero(b))){
            auto predict=[&](int Motion::*field){
                if(w==16&&h==8){
                    auto t=(y&8)?a:b;
                    if(t.reference==0)return t.*field;
                }else if(w==8&&h==16){
                    auto t=(x&8)?c:a;
                    if(t.reference==0)return t.*field;
                }
                if(b.reference==-2&&c.reference==-2)return a.*field;
                if((a.reference==0)+(b.reference==0)+(c.reference==0)==1)
                    return a.reference==0?a.*field:b.reference==0?b.*field:c.*field;
                int t=a.*field,u=b.*field,v=c.*field;
                return std::clamp(v,std::min(t,u),std::max(t,u));
            };
            if(!skip){
                m.dx=coder?coder->difference(40,std::abs(a.dx)+std::abs(b.dx)):bits.se();
                m.dy=coder?coder->difference(47,std::abs(a.dy)+std::abs(b.dy)):bits.se();
            }
            m.x=predict(&Motion::x)+m.dx;m.y=predict(&Motion::y)+m.dy;
            need(m.x>=-32768&&m.x<=32767&&m.y>=-32768&&m.y<=32767);
        }
        for(int j=0;j<h;j+=4)for(int i=0;i<w;i+=4)
            vectors[planes[0].index(x+i,y+j)]=m;
        for(int i=0;i<3;++i){
            int n=i?2:1;
            compensate(planes[i],previous.planes[i],x/n,y/n,w/n,h/n,m,i!=0);
        }
    }
    bool apply(Bits& b,Arithmetic* coder,int x,int y,int mode,bool skip){
        if(mode<3){
            int w=mode==2?8:16,h=mode==1?8:16;
            for(int v=y;v<y+16;v+=h)for(int u=x;u<x+16;u+=w)
                partition(b,coder,u,v,w,h,skip);
            return true;
        }
        // For one active reference P_8x8 and P_8x8ref0 coincide.
        int sizes[4];
        for(int& n:sizes){
            if(!coder)n=int(b.ue(3));
            else n=coder->bin(21)?0:!coder->bin(22)?1:coder->bin(23)?2:3;
        }
        for(int i=0;i<4;++i){
            int u=x+8*(i&1),v=y+4*(i&2);
            int w=(sizes[i]&2)?4:8,h=(sizes[i]&1)?4:8;
            for(int j=0;j<8;j+=h)for(int k=0;k<8;k+=w)
                partition(b,coder,u+k,v+j,w,h,false);
        }
        return !(sizes[0]|sizes[1]|sizes[2]|sizes[3]);
    }
};

struct Weight {
    int factor{1},offset{},shift{};
    void read(Bits& b,int bits,bool explicitPair){
        shift=bits;
        factor=explicitPair?b.se(128):1<<bits;
        offset=explicitPair?b.se(128):0;
        need(!explicitPair||(factor<128&&offset<128));
    }
    void apply(Plane& p,int mx,int my)const{
        if(!offset&&factor==(1<<shift))return;
        const int round=(1<<shift)>>1;
        for(int y=0;y<p.size;++y){
            Byte* row=p.at(mx*p.size,my*p.size+y);
            for(int i=0;i<p.size;++i)row[i]=Byte(clip(((row[i]*factor+round)>>shift)+offset));
        }
    }
};
