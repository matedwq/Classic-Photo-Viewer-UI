// Standalone T.88 files, sequential and random-access segment order.
// Bitmap data is decoded only for the page requested by the viewer.
namespace jb2 {
using V=std::vector<byte>;
struct Bitmap {
    U w,h;
    V bits;
    Bitmap(U width,U height,bool fill=false):w(width),h(height){
        check(w&&h&&w<=65536&&h<=65536&&size_t(w)*h<=40u<<20);
        bits.resize(size_t(w)*h,byte(fill));
    }
    U get(int x,int y)const{return U(x)<w&&U(y)<h?bits[size_t(y)*w+U(x)]:0;}
    void paint(const Bitmap& from,int64_t left,int64_t top,U op){
        check(op<=4);
        for(U j=0;j<from.h;j++){
            if(top+j<0||top+j>=h)continue;
            for(U i=0;i<from.w;i++){
                if(left+i<0||left+i>=w)continue;
                auto& dst=bits[size_t(top+j)*w+size_t(left+i)];
                auto src=from.bits[size_t(j)*from.w+i];
                dst=byte(op==0?dst|src:op==1?dst&src:op==2?dst^src:op==3?dst==src:src);
            }
        }
    }
};
struct Arithmetic {
    struct State {U qe,mps,lps;};
    static constexpr State states[]={
#include "mq_states.inc"
    };
    B data;
    U a=32768,c,last,count=0,tail=0;
    explicit Arithmetic(B b):data(b){
        check(!b.empty());
        last=data.front();data=data.subspan(1);c=last<<16;load();c<<=7;count-=7;
    }
    void load(){
        if(data.empty()||(last==255&&data[0]>143)){
            check(++tail<=16);
            c+=0xff00;count=8;return;
        }
        count=last==255?7:8;
        last=data[0];data=data.subspan(1);
        c+=last<<(16-count);
    }
    U bit(byte& ctx){
        auto index=ctx&63;
        auto q=states[index];
        U mps=ctx>>7;
        a-=q.qe;
        bool rare;
        if(c>>16<q.qe){
            rare=a>=q.qe;a=q.qe;
        }else{
            c-=q.qe<<16;
            if(a>=32768)return mps;
            rare=a<q.qe;
        }
        bool flip=rare&&(index==0||index==6||index==14);
        ctx=byte(((mps^flip)<<7)|(rare?q.lps:q.mps));
        do{
            if(!count)load();
            a*=2;c*=2;--count;
        }while(a<32768);
        return mps^rare;
    }
    using Model=std::array<byte,512>;
    static constexpr int stop=INT32_MIN;
    int number(Model& tree,bool allowStop=false){
        U node=1;
        auto next=[&](){
            U v=bit(tree[node]);
            node=(node>=256?256:0)|((node*2+v)&511);
            return v;
        };
        U neg=next(),k=0;
        while(k<5&&next())++k;
        constexpr U lengths[]={2,4,6,8,12,32},bias[]={0,4,20,84,340,4436};
        U v=0;
        for(U i=0;i<lengths[k];i++)v=v*2+next();
        check(v<1u<<26);
        v+=bias[k];
        if(neg&&!v){check(allowStop);return stop;}
        return neg?-int(v):int(v);
    }
};
struct Template {
    U id;
    int dx[4]{},dy[4]{};
    V prob;
    Template(Cursor& r,U type):id(type),prob(size_t(1)<<(type==0?16:type==1?13:10)){
        for(U i=0;i<(id==0?4u:1u);i++){
            dx[i]=int8_t(r.word(1));dy[i]=int8_t(r.word(1));
            check(dy[i]<0||(!dy[i]&&dx[i]<0));
        }
    }
    void decode(Bitmap& image,Arithmetic& code,bool predict=false){
        constexpr U reuse[]={0x9b25,0x795,0xe5,0x195};
        U same=0;
        for(int y=0;y<int(image.h);y++){
            if(predict)same^=code.bit(prob[reuse[id]]);
            auto line=image.bits.data()+size_t(y)*image.w;
            if(same){
                if(y)std::memcpy(line,line-image.w,image.w);
                continue;
            }
            for(int x=0;x<int(image.w);x++){
                U k=0;
                auto at=[&](U i){k=k*2+image.get(x+dx[i],y+dy[i]);};
                auto row=[&](int offset,int start,int end){
                    for(int j=start;j<=end;++j)k=k*2+image.get(x+j,y+offset);
                };
                if(!id){
                    at(3);row(-2,-1,1);at(2);at(1);row(-1,-2,2);at(0);row(0,-4,-1);
                }else if(id==1){
                    row(-2,-1,2);row(-1,-2,2);at(0);row(0,-3,-1);
                }else if(id==2){
                    row(-2,-1,1);row(-1,-2,1);at(0);row(0,-2,-1);
                }else{
                    row(-1,-3,1);at(0);row(0,-4,-1);
                }
                line[x]=byte(code.bit(prob[k]));
            }
        }
    }
};
void generic(B b,Bitmap& bitmap){
    Cursor r{b};
    U flags=r.word(1);
    check(flags<16);
    if(flags&1){
        U stride=(bitmap.w+7)/8;
        auto data=decode_tiff_fax(b.subspan(1),bitmap.w,bitmap.h,4,0,1,true);
        for(U y=0;y<bitmap.h;y++)for(U x=0;x<bitmap.w;x++)
            bitmap.bits[size_t(y)*bitmap.w+x]=(data[size_t(y)*stride+x/8]>>(7-x%8))&1;
    }else{
        Template model(r,(flags>>1)&3);Arithmetic c(b.subspan(r.pos));
        model.decode(bitmap,c,flags&8);
    }
}
// T.88 6.3. The output and reference templates retain separate
// coordinates, including the half-size correction for refined glyphs.
struct Refinement {
    bool small;
    int ax=-1,ay=-1,bx=-1,by=-1;
    V probs;
    Refinement(Cursor& r,bool enabled,bool compact):small(compact),probs(enabled?8192:0){
        if(enabled&&!small){
            ax=int8_t(r.word(1));ay=int8_t(r.word(1));
            bx=int8_t(r.word(1));by=int8_t(r.word(1));
            check(ay<0||(!ay&&ax<0));
        }
    }
    void apply(Arithmetic& code,Bitmap& out,const Bitmap& ref,int dx,int dy,bool prediction=false){
        bool typical=false;
        for(int y=0;y<int(out.h);++y){
          if(prediction)typical^=code.bit(probs[small?8:16]);
          for(int x=0;x<int(out.w);++x){
            if(typical){
                U v=ref.get(x-dx,y-dy);
                bool same=true;
                for(int j=-1;j<=1 && same;++j)
                    for(int i=-1;i<=1;++i)if(ref.get(x-dx+i,y-dy+j)!=v){same=false;break;}
                if(same){out.bits[size_t(y)*out.w+x]=byte(v);continue;}
            }
            U context=0;
            auto push=[&](U v){context=context*2+v;};
            if(small)push(out.get(x-1,y-1));
            else push(out.get(x+ax,y+ay));
            push(out.get(x,y-1));push(out.get(x+1,y-1));push(out.get(x-1,y));
            auto bit=[&](int i,int j){push(ref.get(x-dx+i,y-dy+j));};
            if(!small)bit(bx,by);
            bit(0,-1);
            if(!small)bit(1,-1);
            bit(-1,0);bit(0,0);bit(1,0);
            if(!small)bit(-1,1);
            bit(0,1);bit(1,1);
            out.bits[size_t(y)*out.w+x]=byte(code.bit(probs[context]));
          }
        }
    }
};
struct Budget {
    size_t symbols=0,area=0,work=0;
    void charge(size_t n){work+=n;check(work<=192u<<20);}
};
using Glyph=std::shared_ptr<const Bitmap>;
using Dictionary=std::vector<Glyph>;
#include "jbig2_huffman.inc"
Dictionary symbols(B b,Dictionary input,Budget& budget){
    Cursor r{b};U flags=r.word();
    if(flags&1)return collective(r,flags,std::move(input),budget);
    check(!(flags&0x300));
    Template model(r,(flags>>10)&3);
    Refinement refinement(r,flags&2,flags&4096);
    U exported=r.word(4),total=r.word(4);
    U bits=std::bit_width(U(input.size()+total?input.size()+total-1:0));
    V ids(flags&2?1u<<bits:0);
    Arithmetic::Model instances{},offsetX{},offsetY{};
    check(total<=65536&&exported<=input.size()+total);
    budget.symbols+=total;check(budget.symbols<=131072);
    Arithmetic c(b.subspan(r.pos));
    Arithmetic::Model heights{},widths{},runs{};
    int h=0;
    for(U i=0;i<total;){
        h+=c.number(heights);check(h>0&&h<=65536);
        int w=0;
        U first=i;
        for(;;){
            int delta=c.number(widths,true);
            if(delta==Arithmetic::stop)break;
            w+=delta;
            check(w>0&&w<=65536&&i<total);
            budget.area+=size_t(w)*h;check(budget.area<=48u<<20);
            auto image=std::make_shared<Bitmap>(U(w),U(h));
            if(flags&2){
                check(c.number(instances)==1);
                U id=1;
                for(U k=0;k<bits;++k)id=id*2+c.bit(ids[id]);
                id-=1u<<bits;
                check(id<input.size());
                int dx=c.number(offsetX),dy=c.number(offsetY);
                refinement.apply(c,*image,*input[id],dx,dy);
            }else model.decode(*image,c);
            input.push_back(std::move(image));i++;
        }
        check(i>first);
    }
    Dictionary result;
    for(size_t i=0,j=0;i<input.size();j++){
        check(j<=input.size()*2);
        U n=U(c.number(runs));check(n<=input.size()-i);
        if(j&1)result.insert(result.end(),input.begin()+i,input.begin()+i+n);
        i+=n;
    }
    check(result.size()==exported);
    return result;
}
void textRegion(B data,Bitmap& target,const Dictionary& dict,Budget& budget){
    Cursor r{data};
    U flags=r.word(),corner=(flags>>4)&3,lines=1u<<((flags>>2)&3);
    bool transposed=flags&64;
    check(!dict.empty() && dict.size()<=131072);
    bool prefix=flags&1;
    U choices=prefix?r.word():0;
    check(!(choices&0xc000) && (choices&3)<2 && ((choices>>2)&3)<3 && ((choices>>4)&3)<3);
    for(U i=6;i<=12;i+=2)check(((choices>>i)&3)<2);
    Refinement refinement(r,flags&2,flags&32768);
    U n=r.word(4);check(n<=1000000);
    if(flags&512)std::fill(target.bits.begin(),target.bits.end(),1);
    PrefixInput huff{data.subspan(r.pos)};
    std::optional<PrefixInput::Codes> codes;
    if(prefix)codes=huff.symbolCodes(dict.size());
    Arithmetic c(data.subspan(r.pos));
    Arithmetic::Model dt{},fs{},ds{},it{},ri{},dw{},dh{},dx{},dy{};
    U bits=std::bit_width(U(dict.size()-1));
    V ids(1u<<bits);
    int offset=(flags>>10)&31;
    if(offset>=16)offset-=32;
    auto deltaT=[&]{return prefix?huff.number(11+((choices>>4)&3)):c.number(dt);};
    int64_t strip=-int64_t(deltaT())*lines,first=0;
    for(U i=0;i<n;){
        strip+=int64_t(deltaT())*lines;
        first+=prefix?huff.number(6+(choices&3)):c.number(fs);
        int64_t s=first;
        for(;;){
            int64_t t=strip+(prefix?int(huff.take((flags>>2)&3)):lines>1?c.number(it):0);
            U id=1;
            if(prefix)id=codes->read(huff);
            else{
                for(U k=0;k<bits;k++)id=2*id+c.bit(ids[id]);
                id-=1u<<bits;
            }
            check(id<dict.size());
            auto instance=dict[id];
            if((flags&2) && (prefix?int(huff.take(1)):c.number(ri))){
                auto diff=[&](U k,Arithmetic::Model& model){
                    return prefix?huff.number(14+((choices>>k)&1)):c.number(model);
                };
                int w=diff(6,dw),h=diff(8,dh);
                int ox=(w>>1)+diff(10,dx),oy=(h>>1)+diff(12,dy);
                auto adjusted=std::make_shared<Bitmap>(U(int(instance->w)+w),U(int(instance->h)+h));
                budget.charge(adjusted->bits.size());
                if(prefix){
                    U length=U(huff.number(1));
                    Arithmetic sub(huff.aligned(length));
                    refinement.apply(sub,*adjusted,*instance,ox,oy);
                }else refinement.apply(c,*adjusted,*instance,ox,oy);
                instance=std::move(adjusted);
            }
            auto& g=*instance;
            budget.charge(g.bits.size());
            int64_t x=transposed?t-(corner&2?g.w-1:0):s;
            int64_t y=transposed?s:t-(corner&1?0:g.h-1);
            target.paint(g,x,y,(flags>>7)&3);
            ++i;
            int delta=prefix?huff.number(8+((choices>>2)&3)):c.number(ds,true);
            if(delta==Arithmetic::stop)break;
            check(i<n);
            s+=int64_t(transposed?g.h:g.w)-1+delta+offset;
        }
    }
}
// T.88 6.6 and 6.7. Arithmetic pattern dictionaries and halftone grids.
// Adjacent gray planes share arithmetic state and adaptive probabilities.
struct Patterns {
    U w, h, count;
    Bitmap atlas;
};
Patterns patterns(B data,Budget& budget){
    Cursor r{data};
    U flags=r.word(1),w=r.word(1),h=r.word(1),last=r.word(4);
    check(flags<8 && !(flags&1) && w && w<=128 && h && last<4096 && w*(last+1)<=65536);
    budget.charge(size_t(w)*h*(last+1));
    Bitmap atlas(w*(last+1),h);
    const byte offsets[]={byte(0-w),0,253,255,2,254,254,254};
    Cursor positions{offsets};
    Template model(positions,flags>>1);
    Arithmetic code(data.subspan(r.pos));
    model.decode(atlas,code);
    return {w,h,last+1,std::move(atlas)};
}
void halftone(B data,Bitmap& region,const Patterns& tiles,Budget& budget){
    Cursor r{data};
    U flags=r.word(1),gw=r.word(4),gh=r.word(4);
    int64_t gx=int32_t(r.word(4)),gy=int32_t(r.word(4));
    int64_t rx=r.word(),ry=r.word();
    U type=(flags>>1)&3,op=(flags>>4)&7;
    check(!(flags&9) && op<=4 && gw && gh && gw<=65536 && gh<=65536);
    U depth=std::bit_width(tiles.count-1);
    size_t cells=size_t(gw)*gh;
    check(cells<=4u<<20 && depth);
    budget.charge(cells*(depth+tiles.w*tiles.h));
    const byte offsets[]={byte(type<=1?3:2),255,253,255,2,254,254,254};
    Cursor positions{offsets};
    Template model(positions,type);
    Arithmetic code(data.subspan(r.pos));
    Bitmap plane(gw,gh);
    std::vector<U> gray(cells);
    for(U bit=0;bit<depth;++bit){
        model.decode(plane,code);
        for(size_t i=0;i<cells;++i)
            gray[i]=(gray[i]<<1)|((gray[i]&1)^plane.bits[i]);
    }
    if(flags&128)std::fill(region.bits.begin(),region.bits.end(),1);
    Bitmap tile(tiles.w,tiles.h);
    for(U y=0;y<gh;++y)for(U x=0;x<gw;++x){
        U index=gray[size_t(y)*gw+x];
        check(index<tiles.count);
        int64_t left=(gx+y*ry+x*rx)>>8,top=(gy+y*rx-x*ry)>>8;
        if(left>=region.w || top>=region.h || left+tiles.w<=0 || top+tiles.h<=0)continue;
        for(U j=0;j<tiles.h;++j)
            std::memcpy(tile.bits.data()+j*tiles.w,tiles.atlas.bits.data()+size_t(j)*tiles.atlas.w+index*tiles.w,tiles.w);
        region.paint(tile,left,top,op);
    }
}
struct Segment {
    U number,type,page,size;
    std::vector<U> refs;
    B payload;
};
struct Page {
    U id,w,h,options;
};
struct Pages {
    std::vector<Segment> list;
    std::vector<Page> pages;
    Bitmap render(U index) const;
};
Pages parse(B b,bool embedded){
    // PDF contains sequential segments without a standalone header.
    Cursor r{b,embedded?0u:8u};
    U flags=embedded?3:r.word(1);
    check(flags<=3);
    bool sequential=flags&1;
    U count=flags&2?0:r.word(4);
    std::vector<Segment> list;
    size_t refs=0;
    while(r.left()){
        check(list.size()<65536);
        U number=r.word(4),tag=r.word(1),n=r.word(1)>>5;
        if(n==7){
            --r.pos;n=r.word(4)&0x1fffffff;r.take((n+8)/8);
        }
        refs+=n;check(refs<=262144);
        Segment part{number,tag&63,0,0,{},{}};
        for(U k=0;k<n;k++)part.refs.push_back(r.word(number<=256?1:number<=65536?2:4));
        part.page=r.word(tag&64?4:1);part.size=r.word(4);
        if(sequential)part.payload=r.take(part.size);
        list.push_back(std::move(part));
        if((tag&63)==51)break;
    }
    std::vector<Page> pages;
    for(auto& seg:list){
        if(!sequential)seg.payload=r.take(seg.size);
        if(seg.type==48){
            auto p=seg.payload;
            check(seg.size>=19&&seg.page);
            pages.push_back({seg.page,be(p,0),be(p,4),p[16]});
        }
    }
    check(!pages.empty()&&(!count||pages.size()==count));
    for(auto& p:pages)if(p.h==UINT32_MAX){
        check(pages.size()==1);
        p.h=0;
        for(auto& seg:list)if(seg.type==50&&seg.page==p.id){
            U last=be(seg.payload,0);
            check(last<65536);p.h=std::max(p.h,last+1);
        }
    }
    return {std::move(list),std::move(pages)};
}
Bitmap Pages::render(U index) const {
    auto p=pages.at(index);
    Bitmap canvas(p.w,p.h,p.options&4);
    Budget budget;
    std::map<U,Dictionary> dicts;
    std::map<U,Patterns> grids;
    std::map<U,Bitmap> buffers;
    bool painted=false;
    for(auto& seg:list){
        if(seg.page&&seg.page!=p.id)continue;
        U t=seg.type;
        if(t==48||t==49||t==50||t==51||t==62)continue;
        Dictionary dict;
        for(U id:seg.refs){
            auto it=dicts.find(id);
            if(it!=dicts.end()){
                budget.charge(it->second.size()*16);
                dict.insert(dict.end(),it->second.begin(),it->second.end());
            }
        }
        auto data=seg.payload;
        if(!t){
            dicts.emplace(seg.number,symbols(data,std::move(dict),budget));
            continue;
        }
        if(t==16){
            check(grids.emplace(seg.number,patterns(data,budget)).second);
            continue;
        }
        bool grid=t==20||t==22||t==23;
        check(grid||t==36||t==38||t==39||t==4||t==6||t==7||t==40||t==42||t==43);
        check(data.size()>=18);
        U w=be(data,0),h=be(data,4);
        check(w && h && w<=65536 && h<=65536);
        budget.charge(size_t(w)*h);
        U op=p.options&64?data[16]&7:(p.options>>3)&3;
        // A first page-sized OR onto white or a replacement can be
        // decoded directly into the canvas, including large scans.
        bool direct=!painted && (t&3) && t<40 && w==p.w && h==p.h &&
                    !be(data,8) && !be(data,12) && !(p.options&4) && (op==0 || op==4);
        std::optional<Bitmap> tile;
        if(!direct)tile.emplace(w,h);
        Bitmap &region=direct?canvas:*tile;
        if(grid){
            check(seg.refs.size()==1 && grids.contains(seg.refs.front()));
            halftone(data.subspan(17),region,grids.at(seg.refs.front()),budget);
        }else if(t>=40){
            Cursor r{data,17};
            U flags=r.word(1);
            check(flags<=3 && seg.refs.size()<=1);
            Refinement refinement(r,true,flags&1);
            Arithmetic decoder(data.subspan(r.pos));
            if(seg.refs.empty()){
                check(be(data,8)<=65536 && be(data,12)<=65536);
                refinement.apply(decoder,region,canvas,-int(be(data,8)),-int(be(data,12)),flags&2);
            }else{
                auto it=buffers.find(seg.refs[0]);
                check(it!=buffers.end());
                refinement.apply(decoder,region,it->second,0,0,flags&2);
            }
        }else if(t>=36)generic(data.subspan(17),region);
        else textRegion(data.subspan(17),region,dict,budget);
        if((t&3)==0){
            check(buffers.emplace(seg.number,std::move(region)).second);
            continue;
        }
        if(!direct)canvas.paint(region,int32_t(be(data,8)),int32_t(be(data,12)),op);
        painted=true;
    }
    check(painted);
    return canvas;
}
Scene document(B b,bool embedded=false){
    auto doc=parse(b,embedded);
    Scene result{{"JBIG2",doc.pages[0].w,doc.pages[0].h}};
    result.pages=U(doc.pages.size());
    result.draw=[doc=std::move(doc)](U index,U edge){
        auto canvas=doc.render(index);
        const U w=canvas.w,h=canvas.h,n=std::max(w,h);
        Output o{{},{},true,edge};
        o.init("JBIG2",w,h);
        if(!edge||edge>1024||n<=edge){
            o.allocate();
            for(size_t i=0;i<canvas.bits.size();++i){
                byte value=byte(canvas.bits[i]-1);
                o.put(i,gray(value));
            }
        }else{
            // Same rational pixel areas and rounding as OpaqueRows. Sum
            // black coverage only once instead of expanding into four channels.
            auto size=[&](U k){return std::max(1u,(k*edge+n/2)/n);};
            const U tw=size(w),th=size(h),area=w*h;
            o.im={tw,th,V(size_t(tw)*th*4,255)};
            std::vector<U> coverage(tw);
            for(U y=0;y<h;++y){
                auto row=canvas.bits.data()+size_t(y)*w;
                for(U top=y*th;top<(y+1)*th;){
                    U j=top/h,end=std::min((j+1)*h,(y+1)*th);
                    for(U i=0;i<tw;++i){
                        U left=i*w,right=left+w,a=left/tw,b=(right-1)/tw;
                        U black=row[a]*(std::min((a+1)*tw,right)-left);
                        for(U x=a+1;x<b;++x)black+=row[x]*tw;
                        if(b!=a)black+=row[b]*(right-b*tw);
                        coverage[i]+=black*(end-top);
                    }
                    if(end==(j+1)*h){
                        for(U i=0;i<tw;++i){
                            auto white=std::uint64_t(area-coverage[i])*255;
                            o.put(size_t(j)*tw+i,gray(byte((white+area/2)/area)));
                            coverage[i]=0;
                        }
                    }
                    top=end;
                }
            }
        }
        return std::move(o.im);
    };
    return result;
}
} // namespace jb2
