#include "avc_prediction.inc"

struct Header {
    unsigned frame{},identifier{},kind{},poc{},marking{};
    int delta{},delta2{};
    bool operator==(const Header&)const=default;
};
constexpr unsigned interCBP[]={
    0,16,1,2,4,8,32,3,5,10,12,15,47,7,11,13,14,6,9,31,35,37,42,44,
    33,34,36,40,39,43,45,46,17,18,20,24,19,21,26,28,23,27,29,30,22,25,38,41
};

HevcVisiblePicture picture(const Parameters& s,const std::vector<B>& packets,
                           unsigned w,unsigned h,AvcReference* state){
    const int cols=int(s.cols),rows=int(s.rows),total=cols*rows;
    Plane planes[]={{cols*16,rows*16},{cols*8,rows*8},{cols*8,rows*8}};
    auto& luma=planes[0];
    for(auto& p:planes)p.size=(&p==&luma)?16:8;
    std::vector<Byte> modes(luma.counts.size(),2);
    std::vector<Macro> metadata(total);
    std::vector<Motion> motion;
    Header header{};
    int index=0;
    for(auto packet:packets){
        const bool idr=(packet[0]&31)==5;
        need((packet[0]&96)&&index<total);
        Bits b(packet,idr?5:1,s.cabac);
        const int first=int(b.ue(total-1));
        need(first==index);
        const auto slice=b.ue(9)%5;
        const bool predictive=slice==0;
        need((slice==2||(!idr&&predictive))&&b.ue(255)==s.pid);
        Header current{};
        current.kind=packet[0];
        current.frame=b.read(s.num);
        if(idr){
            need(!current.frame);
            current.identifier=b.ue();
        }else{
            need(state&&state->width==s.cols*16&&state->height==s.rows*16&&
                 current.frame==((state->number+1)&((1u<<s.num)-1)));
            for(unsigned k=0;k<3;++k)need(state->planes[k].size()==planes[k].pixels.size());
        }
        if(!s.poc){current.poc=b.read(s.order);if(s.bottom)current.delta=b.se();}
        if(s.poc==1&&!s.constant){current.delta=b.se();if(s.bottom)current.delta2=b.se();}
        if(s.redundant)need(!b.ue());
        Weight weights[3];
        if(predictive){
            const unsigned active=b.bit()?b.ue(31)+1:s.active;
            need(active==1&&s.references&&!b.bit()); // default short-term list
            if(s.weighted){
                int yDen=int(b.ue(7)),cDen=int(b.ue(7));
                weights[0].read(b,yDen,b.bit());
                bool chroma=b.bit();
                for(int c=1;c<3;++c)weights[c].read(b,cDen,chroma);
            }
            if(motion.empty()){
                need(!index);
                motion.resize(luma.counts.size());
            }
        }else need(motion.empty());
        current.marking=b.read(idr?2:1);
        if(!idr)need(!current.marking);
        if(index)need(current==header);
        else header=current;
        const unsigned table=s.cabac&&predictive?1+b.ue(2):0;
        int qp=s.start+b.se(51);
        need(qp>=0&&qp<=51);
        const int filter=s.filter?int(b.ue(2)):0;
        int da=0,db=0;
        if(s.filter&&filter!=1){da=b.se(6)*2;db=b.se(6)*2;}
        Arithmetic coder(b);
        if(s.cabac)coder.start(table,qp);
        bool changed=false,more=true;
        int run=-1;
        while(more){
            need(index<total);
            const int mx=index%cols,my=index/cols,x=mx*16,y=my*16;
            auto& m=metadata[index];
            m.slice=unsigned(first);m.da=da;m.db=db;m.filter=filter;
            const bool left=mx&&index>first,above=index>=first+cols;
            const auto* a=left?&metadata[index-1]:nullptr;
            const auto* t=above?&metadata[index-cols]:nullptr;
            if(predictive){
                if(s.cabac)m.skipped=coder.bin(11+(a&&!a->skipped)+(t&&!t->skipped))!=0;
                else{
                    if(run<0)run=int(b.ue(total-index));
                    m.skipped=run-- > 0;
                }
            }
            int type=0,mode=0;
            m.intra=!predictive;
            if(!m.skipped){
                if(!s.cabac){
                    type=int(b.ue(predictive?30:25));
                    if(predictive){
                        m.intra=type>=5;
                        if(m.intra)type-=5;
                        else {mode=type;type=0;}
                    }
                }else if(!predictive||coder.bin(14)){
                    type=int(coder.intra((a&&a->large)+(t&&t->large),predictive));
                    m.intra=true;
                }else if(!coder.bin(15))mode=coder.bin(16)?3:0;
                else mode=coder.bin(17)?1:2;
            }
            m.large=m.intra&&type;
            for(auto& p:planes){
                p.left=left;p.above=above;p.corner=mx&&index>=first+cols+1;
                p.upperRight=mx+1<cols&&index>=first+cols-1;
            }
            bool canUseEight=false;
            if(!m.intra){
                canUseEight=Prediction{*state,planes,motion,first,cols}.apply(b,s.cabac?&coder:nullptr,x,y,mode,m.skipped);
                if(s.weighted)for(int c=0;c<3;++c)weights[c].apply(planes[c],mx,my);
            }else if(predictive){
                need(!s.constrained);
                for(int i=0;i<16;++i)motion[luma.index(x+dx(i),y+dy(i))].reference=-1;
            }
            const auto samples=[&]{
                if(m.skipped){m.qp=qp;changed=false;return;}
                if(type==25){
                    while(b.pos&7)need(!b.bit());
                    for(auto& p:planes){
                        const int n=p.size;
                        for(int j=0;j<n;++j){
                            auto dst=p.at(mx*n,my*n+j);
                            for(int i=0;i<n;++i)dst[i]=Byte(b.read(8));
                            if(!(j&3))std::fill_n(&p.counts[p.index(mx*n,my*n+j)],n/4,16);
                        }
                    }
                    if(s.cabac)coder.restart();
                    m.pattern=47;m.dc=7;changed=false;return;
                }
                if(m.intra&&!type&&s.eight)m.eight=b.bit();
                if(m.intra&&!type)for(int i=0;i<16;i+=m.eight?4:1){
                    const int u=x+dx(i),v=y+dy(i),k=luma.index(u,v);
                    const int pred=luma.hasLeft(u)&&luma.hasAbove(v)?
                        std::min(modes[k-1],modes[k-luma.pitch/4]):2;
                    if(s.cabac?coder.bin(68):b.bit())modes[k]=Byte(pred);
                    else{
                        int rem=0;
                        if(s.cabac)for(int j=0;j<3;++j)rem|=int(coder.bin(69))<<j;
                        else rem=int(b.read(3));
                        modes[k]=Byte(rem+(rem>=pred));
                    }
                    if(m.eight)modes[k+1]=modes[k+luma.pitch/4]=modes[k+luma.pitch/4+1]=modes[k];
                }
                if(m.intra)m.chroma=s.cabac?coder.chroma((a&&a->chroma)+(t&&t->chroma)):b.ue(3);
                if(type)m.pattern=16*(((type-1)/4)%3)+(type>=13?15:0);
                else if(s.cabac)m.pattern=coder.pattern(a?a->pattern:15,t?t->pattern:15);
                else m.pattern=m.intra?intraCBP[b.ue(47)]:interCBP[b.ue(47)];
                if(canUseEight&&s.eight&&(m.pattern&15))m.eight=b.bit();
                int change=0;
                if(type||m.pattern)change=s.cabac?coder.delta(changed):b.se(26);
                need(change<=25);
                qp=(qp+change+52)%52;
                m.qp=qp;changed=change!=0;
                auto dcBlock=[&](int plane,Block& block){
                    if(!s.cabac){
                        residual(b,plane?-1:luma.context(x,y),plane?4:16,block);
                        return;
                    }
                    const unsigned flag=1u<<plane;
                    const unsigned context=(a?!!(a->dc&flag):m.intra)+2*(t?!!(t->dc&flag):m.intra);
                    if(coder.block(plane?3:0,context,block))m.dc|=flag;
                };
                auto acBlock=[&](Plane& p,int u,int v,int category,Block& block){
                    const auto context=p.context(u,v,s.cabac,m.intra);
                    const auto count=s.cabac?coder.block(category,context,block):
                        residual(b,context,category==2?16:15,block);
                    p.counts[p.index(u,v)]=Byte(count);
                };
                Block dc{};
                if(type){
                    luma.predict(x,y,(type-1)&3,false);
                    dcBlock(0,dc);dc4(dc,qp);
                }
                for(int i=0;i<16;i+=m.eight?4:1){
                    int u=x+dx(i),v=y+dy(i),k=luma.index(u,v);
                    if(m.eight){
                        if(m.intra)luma.directional<8>(u,v,i/4,modes[k]);
                        if(m.pattern&(1<<(i/4))){
                            int coefficients[64]{};
                            for(int part=0;part<4;++part){
                                Block list{};
                                acBlock(luma,u+dx(part),v+dy(part),2,list);
                                for(int j=0;j<16;++j)coefficients[scan8[j*4+part]]=list[zig[j]];
                            }
                            reconstruct8(luma.at(u,v),luma.pitch,coefficients,qp);
                        }
                        continue;
                    }
                    if(m.intra&&!type)luma.directional<4>(u,v,i,modes[k]);
                    Block block{};
                    if(m.pattern&(1<<(i/4)))acBlock(luma,u,v,type?1:2,block);
                    if(type)block[0]=dc[dy(i)+dx(i)/4];
                    if(luma.counts[k]||block[0])reconstruct(luma.at(u,v),luma.pitch,block,qp,type!=0);
                }
                Block uv[2]{};
                if(m.pattern>=16)for(int c=0;c<2;++c)dcBlock(c+1,uv[c]);
                for(int c=0;c<2;++c){
                    auto& plane=planes[1+c];
                    if(m.intra)plane.predict(x/2,y/2,m.chroma,true);
                    if(m.pattern<16)continue;
                    const int q=chromaQ(qp+s.offset[c]);
                    dc2(uv[c],q);
                    for(int i=0;i<4;++i){
                        const int u=x/2+dx(i),v=y/2+dy(i),k=plane.index(u,v);
                        Block block{};
                        if(m.pattern>=32)acBlock(plane,u,v,4,block);
                        block[0]=uv[c][i];
                        if(block[0]||plane.counts[k])reconstruct(plane.at(u,v),plane.pitch,block,q,true);
                    }
                }
            };
            samples();
            ++index;
            more=s.cabac?!coder.terminate():(run>0||b.pos<b.end);
        }
        if(s.cabac)need(b.pos+8>=b.end);
        else need(b.pos==b.end);
    }
    need(index==total);
    // After CAVLC context prediction, deblocking uses the 8x8 block's
    // combined nonzero status at all four of its 4x4 positions.
    if(s.eight)for(int i=0;i<total;++i)if(metadata[i].eight)for(int j=0;j<16;j+=4){
        int k=luma.index((i%cols)*16+dx(j),(i/cols)*16+dy(j)),d=luma.pitch/4;
        auto& v=luma.counts;
        v[k]=v[k+1]=v[k+d]=v[k+d+1]=Byte(v[k]||v[k+1]||v[k+d]||v[k+d+1]);
    }
    HevcVisiblePicture pic;
    pic.bit_depth=8;pic.chroma=1;pic.vui=s.color;
    for(int c=0;c<3;++c){
        auto& p=planes[c];
        const int n=p.size,unit=n/4;
        auto q=[&](int k){return c?chromaQ(metadata[k].qp+s.offset[c-1]):metadata[k].qp;};
        for(int my=0;my<rows;++my)for(int mx=0;mx<cols;++mx){
            const int k=my*cols+mx,here=q(k);
            const auto& m=metadata[k];
            if(m.filter==1)continue;
            for(int direction:{0,1}){
                const int neighbour=direction?cols:1;
                const int step=direction?p.pitch:1,across=direction?1:p.pitch;
                for(int i=0;i<n;i+=4){
                    if(!c&&m.eight&&(i&4))continue;
                    if(!i&&(!(direction?my:mx)||(m.filter==2&&m.slice!=metadata[k-neighbour].slice)))continue;
                    const int qp=i?here:(here+q(k-neighbour)+1)/2;
                    auto* dst=p.at(mx*n+(direction?0:i),my*n+(direction?i:0));
                    if(m.intra||(!i&&metadata[k-neighbour].intra)){
                        p.edge(dst,step,across,n,qp,m.da,m.db,i?3:4,c!=0);
                        continue;
                    }
                    for(int j=0;j<4;++j){
                        const int right=luma.index(mx*16+(direction?4*j:i*16/n),my*16+(direction?i*16/n:4*j));
                        const int left=right-(direction?cols*4:1);
                        int strength=luma.counts[left]||luma.counts[right]?2:
                            std::abs(motion[left].x-motion[right].x)>=4||std::abs(motion[left].y-motion[right].y)>=4;
                        if(strength)p.edge(dst+j*unit*across,step,across,unit,qp,m.da,m.db,strength,c!=0);
                    }
                }
            }
        }
        auto& out=pic.planes[c];
        out.width=w>>(c!=0);out.height=h>>(c!=0);
        out.samples.reserve(out.width*out.height);
        for(unsigned y=0;y<out.height;++y){
            auto row=p.at(int(s.left>>(c!=0)),int((s.top>>(c!=0))+y));
            out.samples.insert(out.samples.end(),row,row+out.width);
        }
    }
    if(state){
        state->width=s.cols*16;state->height=s.rows*16;state->number=header.frame;
        for(int i=0;i<3;++i)state->planes[i]=std::move(planes[i].pixels);
    }
    return pic;
}
