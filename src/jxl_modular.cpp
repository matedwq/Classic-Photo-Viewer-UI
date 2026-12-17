#include "jxl_internal.hpp"
namespace cpv::jxl {
Tree::Tree(Bits& b){
    Model header(b,6);
    Stream fields(b,header);
    unsigned leaves=0;
    for(unsigned i=0,end=1;i<end;i++){
        require(end<=65535,"JPEG XL MA tree size");
        Node node;
        unsigned test=fields.take(1);
        require(test<=4096,"Invalid JPEG XL MA property");
        if(test){
            node.property=int(test)-1;
            node.split=sign(fields.take(0));
            node.next=end;end+=2;
            weighted|=test==16;
        }else{
            node.context=leaves++;
            node.predictor=fields.take(2);
            node.bias=sign(fields.take(3));
            unsigned shift=fields.take(4),v=fields.take(5);
            require(node.predictor<14&&shift<=30&&v<(0x7fffffffu>>shift),"Invalid JPEG XL MA leaf");
            node.multiplier=(v+1)<<shift;
            weighted|=node.predictor==6;
        }
        nodes.push_back(node);
    }
    fields.finish();
    model=std::make_unique<Model>(b,leaves);
}
namespace {
int narrow(i64 x){
    require(x>=-0x3fffffff&&x<=0x3fffffff,"JPEG XL sample overflow");
    return int(x);
}
struct Around {
    i64 n,w,nw,ne,ww,nn,nee;
    Around(const Plane& p,unsigned x,unsigned y){
        const int* s=p.data.data()+size_t(y)*p.w+x;
        auto up=y?s-p.w:s;
        w=x?s[-1]:(y?*up:0);n=y?*up:w;
        nw=(x&&y)?up[-1]:n;
        ne=(y&&x+1<p.w)?up[1]:n;
        ww=x>=2?s[-2]:w;
        nn=y>=2?*(up-p.w):n;
        nee=(y&&x+2<p.w)?up[2]:ne;
    }
    i64 gradient()const{return std::clamp(n+w-nw,std::min(n,w),std::max(n,w));}
    i64 predict(unsigned code,i64 wp)const{
        switch(code){
        case 0:return 0;case 1:return w;case 2:return n;case 3:return (n+w)/2;
        case 4:return std::abs(n-nw)<std::abs(w-nw)?w:n;
        case 5:return gradient();case 6:return (wp+3)>>3;
        case 7:return ne;case 8:return nw;case 9:return ww;case 10:return (w+nw)/2;
        case 11:return (n+nw)/2;case 12:return (n+ne)/2;
        default:return (6*n-2*nn+7*w+ww+nee+3*ne+8)/16;
        }
    }
};
struct Adaptive {
    using Errors=std::array<unsigned,4>;
    struct State {i64 residual{};Errors costs{};};
    const std::array<int,11>& params;
    List<State> top,row;
    i64 output{},largest{},est[4]{};
    explicit Adaptive(const std::array<int,11>& v,unsigned w):params(v),top(w),row(w){}
    void prepare(unsigned x,const Around& a){
        if(!x)row.swap(top);
        const auto& up=top[x];const auto& ul=top[x?x-1:0];const auto& ur=top[std::min<size_t>(x+1,top.size()-1)];
        i64 w=x?row[x-1].residual:0,n=up.residual,l=ul.residual,r=ur.residual;
        largest=w;
        for(i64 v:{n,l,r})if(std::abs(v)>std::abs(largest))largest=v;
        auto& p=params;
        est[0]=8*(a.w+a.ne-a.n);
        est[1]=8*a.n-(((w+n+r)*p[0])>>5);
        est[2]=8*a.w-(((w+n+l)*p[1])>>5);
        est[3]=8*a.n-((l*p[2]+n*p[3]+r*p[4]+8*((a.nn-a.n)*p[5]+(a.nw-a.w)*p[6]))>>5);
        unsigned weight[4],sum=0;
        for(unsigned i=0;i<4;i++){
            unsigned e=ul.costs[i]+up.costs[i]+ur.costs[i];
            if(x)e+=row[x-1].costs[i];
            if(x>=2)e+=row[x-2].costs[i];
            if(x&&x+1==row.size())e+=row[x-1].costs[i];
            int s=std::max(0,int(std::bit_width(u64(e)+1))-6);
            weight[i]=4+((unsigned(p[7+i])*((1u<<24)/((e>>s)+1)))>>s);
            sum+=weight[i];
        }
        int shift=int(std::bit_width(sum))-5;
        i64 dot=0;sum=0;
        for(int i=0;i<4;i++){weight[i]>>=shift;sum+=weight[i];dot+=est[i]*weight[i];}
        dot+=int(sum/2)-1;
        output=(dot*((1<<24)/int(sum)))>>24;
        if(((n^w)|(n^l))<=0)output=std::clamp(output,8*std::min({a.n,a.w,a.ne}),8*std::max({a.n,a.w,a.ne}));
    }
    void record(unsigned x,i64 value){
        auto& t=row[x];t.residual=output-8*value;
        require(std::abs(t.residual)<(i64(1)<<32),"JPEG XL weighted predictor range");
        for(int i=0;i<4;i++)t.costs[i]=unsigned((std::abs(est[i]-8*value)+3)>>3);
    }
};
void samples(Planes& p,unsigned c,unsigned sid,const Tree& tree,Stream& input,unsigned width,const std::array<int,11>& weights){
    auto& dst=p[c];dst.allocate();
    List<const Plane*> refs;
    for(unsigned i=c;i>0;i--)if(p[i-1].w==dst.w&&p[i-1].h==dst.h)refs.push_back(&p[i-1]);
    Adaptive wp(weights,tree.weighted?dst.w:0);
    for(unsigned y=0;y<dst.h;y++){
        i64 previous=0;
        for(unsigned x=0;x<dst.w;x++){
            Around a(dst,x,y);
            if(tree.weighted)wp.prepare(x,a);
            i64 prop[]={c,sid,y,x,std::abs(a.n),std::abs(a.w),a.n,a.w,a.w-previous,
                a.w+a.n-a.nw,a.w-a.nw,a.nw-a.n,a.n-a.ne,a.n-a.nn,a.w-a.ww,wp.largest};
            previous=prop[9];
            auto property=[&](int id)->i64{
                if(id<16)return prop[id];
                unsigned index=unsigned(id-16)/4;
                if(index>=refs.size())return 0;
                const auto& ref=*refs[index];
                i64 v=ref.data[size_t(y)*ref.w+x];
                if(id&2)v-=Around(ref,x,y).gradient();
                return (id&1)?v:std::abs(v);
            };
            const auto* leaf=tree.nodes.data();
            for(unsigned step=0;leaf->property>=0;++step){
                require(step<128,"JPEG XL MA tree depth");
                leaf=&tree.nodes[leaf->next+(property(leaf->property)<=leaf->split)];
            }
            i64 v=sign(input.take(leaf->context,width));
            v=leaf->bias+v*leaf->multiplier+a.predict(leaf->predictor,wp.output);
            dst.data[size_t(y)*dst.w+x]=narrow(v);
            if(tree.weighted)wp.record(x,v);
        }
    }
}
void reverseColor(Planes& p,unsigned pos,unsigned type){
    auto& a=p.at(pos);auto& b=p.at(pos+1);auto& c=p.at(pos+2);
    require(a.w==b.w&&a.w==c.w&&a.h==b.h&&a.h==c.h,"JPEG XL colour transform dimensions");
    auto kind=type%7;
    for(size_t j=0;j<a.data.size();j++){
        i64 x=a.data[j],y=b.data[j],z=c.data[j];
        if(kind==6){
            i64 t=x-(z>>1);
            x=t-(y>>1);std::swap(x,z);
            i64 green=t+x;
            x=y+z;y=green;
        }else{
            if(kind&1)z+=x;
            if(kind/2==1)y+=x;
            if(kind/2==2)y+=(x+z)>>1;
        }
        a.data[j]=narrow(x);b.data[j]=narrow(y);c.data[j]=narrow(z);
    }
    switch(type/7){
    case 1:std::swap(a,b);std::swap(a,c);break;
    case 2:std::swap(a,b);std::swap(b,c);break;
    case 3:std::swap(b,c);break;case 4:std::swap(a,b);break;case 5:std::swap(a,c);break;
    }
}
}
void Modular::read(Bits& b,Planes& p,const Tree* tree,unsigned sid,unsigned group){
    if(p.empty())return;
    bool use=b.get()!=0;
    if(!b.get())for(unsigned i=0;i<11;++i)weights[i]=int(b.get(i<7?5:4));
    unsigned n=b.choice(0,1,{2,4},{18,8});
    require(n<=64,"JPEG XL transform count limit");
    for(unsigned i=0;i<n;++i){
        unsigned kind=b.get(2);require(kind<=1,"JPEG XL squeeze or unknown transform");
        unsigned pos=b.choice({0,3},{8,6},{72,10},{1096,13});
        Transform t{kind,pos};
        if(!kind){
            t.n=b.choice(6,{0,2},{2,4},{10,6});
            require(t.n<42&&pos+3<=p.size(),"JPEG XL reversible colour index");
        }else{
            t.n=b.choice(1,3,4,{1,13});
            t.colors=b.choice({0,8},{256,10},{1280,12},{5376,16});
            t.delta=b.choice(0,{1,8},{257,10},{1281,16});t.pred=b.get(4);
            require(pos>=meta&&pos+t.n<=p.size()&&t.n<=16&&t.pred<14&&t.colors,"JPEG XL palette shape");
            p.erase(p.begin()+pos+1,p.begin()+pos+t.n);p.insert(p.begin(),Plane{t.colors,t.n,{}});++meta;
        }
        transforms.push_back(t);
    }
    std::unique_ptr<Tree> local;
    if(!use){local=std::make_unique<Tree>(b);tree=local.get();}
    require(tree!=nullptr,"JPEG XL global tree missing");
    unsigned end=0,width=0;
    while(end<p.size()&&(!group||end<meta||(p[end].w<=group&&p[end].h<=group))){
        width=std::max(width,p[end].w);++end;
    }
    Stream input(b,*tree->model);
    for(unsigned i=0;i<end;++i)samples(p,i,sid,*tree,input,width,weights);
    input.finish();
}
void Modular::invert(Planes& p,unsigned depth){
    for(auto it=transforms.rbegin();it!=transforms.rend();++it){
        auto t=*it;
        if(!t.type){reverseColor(p,t.begin,t.n);continue;}
        auto table=std::move(p.front());p.erase(p.begin());
        auto indices=std::move(p.at(t.begin));
        p.insert(p.begin()+t.begin,t.n-1,Plane{});
        for(unsigned c=0;c<t.n;++c){
            auto& out=p.at(t.begin+c);out={indices.w,indices.h,{}};out.allocate();
            Adaptive wp(weights,t.pred==6?out.w:0);
            for(unsigned y=0;y<out.h;++y)for(unsigned x=0;x<out.w;++x){
                int index=indices.at(x,y);
                require(index>=0,"JPEG XL negative palette index");
                int v=0;
                if(unsigned(index)<t.colors)v=table.at(unsigned(index),c);
                else{
                    unsigned k=unsigned(index)-t.colors;
                    if(k<64)v=int(((k>>(2*c))&3)*((1u<<depth)-1)/4+(1u<<(depth>3?depth-3:0)));
                    else{k-=64;for(unsigned j=0;j<c;++j)k/=5;v=int((k%5)*((1u<<depth)-1)/4);}
                }
                Around a(out,x,y);if(t.pred==6)wp.prepare(x,a);
                if(unsigned(index)<t.delta)v=narrow(v+a.predict(t.pred,wp.output));
                out.at(x,y)=v;if(t.pred==6)wp.record(x,v);
            }
        }
    }
}
}
