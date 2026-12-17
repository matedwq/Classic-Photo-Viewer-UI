#include "jxl_transform.hpp"
namespace cpv::jxl {
namespace {
unsigned ceilDiv(unsigned a,unsigned b){return (a+b-1)/b;}
struct Contexts {
    unsigned count=15,levels=1;
    List<unsigned> ids{0,1,2,2,3,3,4,5,6,6,6,6,6,7,8,9,9,10,11,12,13,14,14,14,14,14,7,8,9,9,10,11,12,13,14,14,14,14,14};
    std::array<List<int>,3> thresh;
    List<unsigned> quant;
    explicit Contexts(Bits& b){
        if(b.get())return;
        for(auto& t:thresh){
            t.resize(b.get(4));levels*=unsigned(t.size()+1);
            for(auto& v:t)v=sign(b.choice({0,4},{16,8},{272,16},{65808,32}));
        }
        quant.resize(b.get(4));
        for(auto& q:quant)q=b.choice({1,2},{5,3},{13,5},{45,8});
        require(levels*(quant.size()+1)<=1024,"JPEG XL block classes");
        ids=clusters(b,unsigned(39*levels*(quant.size()+1)));
        count=*std::max_element(ids.begin(),ids.end())+1;
    }
    unsigned category(Planes& p,unsigned x,unsigned y,unsigned q)const{
        unsigned value=0;
        for(auto v:quant)value+=q>v;
        for(unsigned c:{0u,2u,1u}){
            value*=unsigned(thresh[c].size()+1);
            for(int limit:thresh[c])value+=p[c<2?1-c:2].at(x,y)>limit;
        }
        return value;
    }
};
using Point=std::pair<unsigned,unsigned>;
using Scan=List<Point>;
struct Orders {
    std::array<std::array<Scan,3>,13> all;
    static Scan natural(unsigned w,unsigned h){
        Scan out;
        for(unsigned d=0;d<2*w-1;++d){
            unsigned start=d<w?0:d-w+1;
            for(unsigned i=start;i<=d-start;i++){
                unsigned x=d&1?d-i:i,y=d-x;
                if(y%(w/h)==0&&(x>=w/8||y>=w/8))out.emplace_back(x,y/(w/h));
            }
        }
        return out;
    }
    explicit Orders(Bits& b){
        unsigned mask=b.choice(95,19,0,{0,13});
        std::unique_ptr<Model> model;std::unique_ptr<Stream> perm;
        if(mask){model=std::make_unique<Model>(b,8);perm=std::make_unique<Stream>(b,*model);}
        for(unsigned idx=0;idx<13;++idx){
            auto shape=std::find_if(std::begin(shapes),std::end(shapes),[&](auto x){return x.order==idx;});
            unsigned w=8*std::max(shape->h,shape->w),h=8*std::min(shape->h,shape->w);
            if(!(mask&(1u<<idx)))continue;
            auto raw=natural(w,h);
            for(auto& seq:all[idx]){
                auto available=raw;
                unsigned limit=perm->take(std::min<unsigned>(7u,std::bit_width(w*h)));
                require(limit<=raw.size(),"Invalid JPEG XL order length");
                unsigned prev=0;
                for(unsigned i=0;i<limit;++i){
                    prev=perm->take(std::min<unsigned>(7u,std::bit_width(prev)));
                    require(prev<available.size(),"JPEG XL permutation index");
                    seq.push_back(available[prev]);
                    available.erase(available.begin()+prev);
                }
                seq.insert(seq.end(),available.begin(),available.end());
            }
        }
        if(perm)perm->finish();
    }
    const Scan& get(Shape shape,unsigned c){
        auto& a=all[shape.order][c];
        if(a.empty())a=natural(8*std::max(shape.w,shape.h),8*std::min(shape.w,shape.h));
        return a;
    }
};
struct Block {unsigned type=27,q=0,category=0;float cx{},cb{};};
unsigned freq(unsigned n){return n<15?n:n<31?15+(n-15)/2:23+(n-31)/4;}
unsigned remaining(unsigned count){
    return count==0?0:count==1?31:count<4?62:count<8?93:count<12?123:count<20?152:count<32?180:206;
}
void smooth(Grid& low,unsigned w,unsigned h,Pixel scale){
    Grid src=low;
    for(unsigned y=1;y+1<h;++y)for(unsigned x=1;x+1<w;++x){
        auto i=y*w+x;
        Pixel delta{};float amount=1;
        for(unsigned c=0;c<3;c++){
            float mid=src[i][c],cross=src[i-w][c]+src[i+w][c]+src[i-1][c]+src[i+1][c];
            float diag=src[i-w-1][c]+src[i-w+1][c]+src[i+w-1][c]+src[i+w+1][c];
            delta[c]=.052262735f*mid+.2034514f*cross+.03348292f*diag-mid;
            amount=std::min(amount,3-4*std::abs(delta[c])/scale[c]);
        }
        if(amount>0)for(unsigned c=0;c<3;c++)low[i][c]+=amount*delta[c];
    }
}
void modular(Bits& b,Planes& channels,const Tree* tree,unsigned sid,unsigned depth){
    Modular m;m.read(b,channels,tree,sid);m.invert(channels,depth);
}
}
Image vardct(const Frame& f,const JxlInfo& info,Bits& global,const Pixel& dq){
    require(info.xyb,"JPEG XL non-XYB VarDCT");
    const unsigned bw=ceilDiv(f.w,8),bh=ceilDiv(f.h,8);
    require(u64(bw)*bh<=524288,"JPEG XL padded size");
    const bool single=f.count()==1;
    unsigned scale=global.choice({1,11},{2049,11},{4097,12},{8193,16});
    unsigned dc=global.choice(16,{1,5},{1,8},{1,16});
    Contexts ctx(global);
    float factor=84,baseX=0,baseB=1,lfX=0,lfB=1;
    if(!global.get()){
        factor=float(global.choice(84,256,{2,8},{258,16}));
        lfX=baseX=global.half();lfB=baseB=global.half();
        lfX+=(int(global.get(8))-128)/factor;lfB+=(int(global.get(8))-128)/factor;
    }
    std::unique_ptr<Tree> tree;
    if(global.get())tree=std::make_unique<Tree>(global);
    Modular extra;
    Planes alpha;
    if(info.alpha){
        alpha.push_back({f.w,f.h,{}});
        extra.read(global,alpha,tree.get(),0,f.group);
        if(!single)alpha.at(extra.meta).allocate();
    }
    if(!single)global.end();
    Grid low(bw*bh);
    List<Block> blocks(bw*bh);
    List<float> strength(bw*bh);
    Pixel unit=dq;for(auto& v:unit)v=float(512.*v/(double(scale)*dc));
    for(unsigned k=0;k<f.lfCount();k++){
        Bits part{f.sections[single?0:k+1]};auto& b=single?global:part;
        unsigned ox=k%f.lx*256,oy=k/f.lx*256,w=std::min(bw-ox,256u),h=std::min(bh-oy,256u);
        unsigned divisor=1u<<b.get(2);
        Planes raw(3,Plane{w,h,{}});modular(b,raw,tree.get(),1+k,info.depth);
        unsigned n=1+b.get(std::bit_width(w*h-1));
        require(n<=w*h,"JPEG XL transform grid");
        Plane corr{ceilDiv(w,8),ceilDiv(h,8),{}};
        Planes meta{corr,corr,{n,2,{}},{w,h,{}}};
        modular(b,meta,tree.get(),1+2*f.lfCount()+k,info.depth);
        if(!single)b.end();
        unsigned cursor=0;
        for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){
            unsigned i=(oy+y)*bw+x+ox;
            auto& l=low[i];
            for(unsigned c=0;c<3;c++)l[c]=float(raw[c<2?1-c:2].at(x,y))*unit[c]/divisor;
            l[0]+=lfX*l[1];l[2]+=lfB*l[1];
            if(blocks[i].q)continue;
            unsigned kind=unsigned(meta[2].at(cursor,0)),q=unsigned(meta[2].at(cursor,1))+1;
            require(kind<27&&q&&q<=65536,"Invalid JPEG XL transform type or multiplier");++cursor;
            auto shape=shapes[kind];
            require(x+shape.w<=w&&y+shape.h<=h&&x%32+shape.w<=32&&y%32+shape.h<=32,"JPEG XL block outside group");
            for(unsigned dy=0;dy<shape.h;++dy)for(unsigned dx=0;dx<shape.w;++dx){
                unsigned p=i+dy*bw+dx;require(!blocks[p].q,"JPEG XL overlapping blocks");
                blocks[p].q=q;
                int sharp=meta[3].at(x+dx,y+dy);require(sharp>=0&&sharp<=7,"Invalid JPEG XL sharpness");
                strength[p]=.46f*65536/scale/q*sharp/7;
            }
            blocks[i]={kind,q,ctx.category(raw,x,y,q),baseX+meta[0].at(x/8,y/8)/factor,baseB+meta[1].at(x/8,y/8)/factor};
        }
        require(cursor==n,"JPEG XL excess transforms");
    }
    if(!f.skipSmooth)smooth(low,bw,bh,unit);
    Bits hf{f.sections[single?0:1+f.lfCount()]};auto& hfb=single?global:hf;
    require(hfb.get()!=0,"JPEG XL custom quant matrices");
    unsigned presets=1+hfb.get(std::bit_width(f.count()-1));
    require(presets<=f.count()&&ctx.count*presets<=2048,"JPEG XL HF context limit");
    Orders orders(hfb);
    Model model(hfb,495*ctx.count*presets);
    if(!single)hfb.end();
    Grid grid(size_t(bw)*bh*64);
    std::array<List<float>,3> coeff;
    const Pixel gain={std::pow(.8f,float(f.xScale)-2),1,std::pow(.8f,float(f.bScale)-2)};
    std::array<std::array<List<float>,3>,27> weights;
    for(unsigned g=0;g<f.count();++g){
        Bits tile{f.sections[single?0:2+f.lfCount()+g]};auto& b=single?global:tile;
        unsigned id=b.get(std::bit_width(presets-1));require(id<presets,"JPEG XL HF preset");
        unsigned offset=id*495*ctx.count;
        Stream in(b,model);
        unsigned ox=g%f.gx*32,oy=g/f.gx*32;
        unsigned prior[3][32]{};
        for(unsigned y=0;y<32&&oy+y<bh;y++)for(unsigned x=0;x<32&&ox+x<bw;x++){
            unsigned i=(oy+y)*bw+ox+x;
            auto block=blocks[i];if(block.type==27)continue;
            auto shape=shapes[block.type];
            unsigned w=8*shape.w,h=8*shape.h,num=shape.w*shape.h;
            bool flip=shape.order!=1&&h>=w;
            for(unsigned p=0;p<3;p++){
                unsigned c=p<2?1-p:2;
                unsigned cls=ctx.ids.at((13*p+shape.order)*ctx.levels*(ctx.quant.size()+1)+block.category);
                unsigned prediction=x?(y?(prior[c][x-1]+prior[c][x]+1)/2:prior[c][x-1]):(y?prior[c][x]:32);
                unsigned nz=in.take(offset+cls+ctx.count*(prediction<8?prediction:4+prediction/2));
                require(nz<=63*num,"JPEG XL coefficient count");
                std::fill_n(prior[c]+x,shape.w,ceilDiv(nz,num));
                auto& a=coeff[c];a.assign(64*num,0);
                if(!nz)continue;
                auto& weight=weights[block.type][c];
                if(weight.empty()){
                    weight.resize(w*h);
                    for(unsigned j=0;j<w*h;j++)weight[j]=quantWeight(block.type,c,j%w,j/w);
                }
                float mul=65536.f/(float(scale)*block.q)*gain[c];
                constexpr float bias[]={.945349927f,.929945501f,.950064897f};
                unsigned prev=nz<=4*num,j=0;
                for(auto [u,v]:orders.get(shape,c)){
                    unsigned bin=2*(remaining((nz-1)/num)+freq(j++/num))+prev;
                    require(bin<458,"JPEG XL AC context");
                    int sym=sign(in.take(offset+37*ctx.count+458*cls+bin));
                    prev=unsigned(sym!=0);if(!sym)continue;
                    unsigned at=flip?u*w+v:v*w+u;
                    require(at<a.size()&&sym>=-16777216&&sym<=16777216,"JPEG XL coefficient range");
                    float val=float(sym);val=std::abs(sym)==1?val*bias[c]:val-.145f/val;
                    a[at]=val*mul*weight[at];
                    if(!--nz)break;
                }
                require(!nz,"Missing JPEG XL AC values");
            }
            for(unsigned j=0;j<w*h;j++){coeff[0][j]+=block.cx*coeff[1][j];coeff[2][j]+=block.cb*coeff[1][j];}
            for(unsigned c=0;c<3;c++)inverse(coeff[c],block.type,c,low,bw,i);
            for(unsigned dy=0;dy<h;dy++)for(unsigned dx=0;dx<w;dx++){
                auto& dst=grid[((oy+y)*8+dy)*bw*8+(ox+x)*8+dx];
                for(int c=0;c<3;c++)dst[c]=coeff[c][dy*w+dx];
            }
        }
        in.finish();
        if(!single&&info.alpha){
            unsigned sx=ox*8,sy=oy*8;
            Planes a{{std::min(256u,f.w-sx),std::min(256u,f.h-sy),{}}};
            modular(b,a,tree.get(),18+3*f.lfCount()+g,info.depth);
            auto& dst=alpha.at(extra.meta);
            for(unsigned y=0;y<a[0].h;y++)std::copy_n(&a[0].at(0,y),a[0].w,&dst.at(sx,sy+y));
        }
        b.end();
    }
    if(info.alpha)extra.invert(alpha,info.alpha);
    return display(grid,f,info,info.alpha?&alpha[0]:nullptr,strength);
}
}
