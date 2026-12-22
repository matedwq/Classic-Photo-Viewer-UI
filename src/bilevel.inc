// ITU-T T.82 single-resolution interchange. Each stripe initializes a new
// arithmetic interval. SDNORM retains both the probability and line history.
struct Qm {
    struct State { unsigned short qe; byte lps,mps,flip; };
    static constexpr State states[]={
#include "qm_states.inc"
    };
    B b;
    U a=65536,c=0,hold=0,left=0;
    U next(){
        if(b.empty())return 0;
        U n=b[0];b=b.subspan(n==255?2:1);return n;
    }
    explicit Qm(B data):b(data){c=next()<<8;c+=next();}
    U get(byte& ctx){
        auto q=states[ctx&127];
        U mps=ctx>>7;
        a-=q.qe;
        bool upper=c>=a;
        if(!upper&&a>=32768)return mps;
        bool rare=upper!=(a<q.qe);
        if(upper){c-=a;a=q.qe;}
        ctx=byte(((mps^(rare&&q.flip))<<7)|(rare?q.lps:q.mps));
        while(a<32768){
            if(!left){hold=next();left=8;}
            c=2*c+((hold>>--left)&1);a*=2;
        }
        return mps^rare;
    }
};
bool jbig(B b,Output& o){
    if(b.size()<22||be(b,0)!=256||b[18]>15||(b[19]&0x83)||b[b.size()-2]!=255||
       (b.back()!=2&&b.back()!=3))return false;
    U w=be(b,4),h=be(b,8),stripe=be(b,12);
    if(!w||!h||!stripe||w>65536||h>65536||size_t(w)*h>64u<<20)return false;
    if(!o.init("JBIG",w,h))return true;
    const bool two=b[19]&64,typical=b[19]&8;
    int dx=2,dy=-1;
    U noncopy=1;
    std::array<byte,1024> states{};
    std::vector<byte> last(w+10),above(w+10),line(w+10);
    OpaqueRows out(o);out.start(true);
    size_t pos=20;
    for(U y=0;y<h;){
        U shift=UINT32_MAX;
        int nx=0,ny=0;
        while(pos+2<=b.size()&&b[pos]==255&&b[pos+1]>=6){
            if(b[pos+1]==6){
                auto m=slice(b,pos,8);pos+=8;
                shift=be(m,2);nx=int8_t(m[6]);ny=-int(m[7]);
                check(ny>=-2&&(ny<0||nx>0));
            }else{
                check(b[pos+1]==7);
                auto n=be(b,pos+2);pos+=6;
                check(n<=b.size()-pos);pos+=n;
            }
        }
        size_t start=pos;
        while(pos+1<b.size()){
            if(b[pos]!=255)++pos;
            else if(!b[pos+1])pos+=2;
            else break;
        }
        check(pos+1<b.size()&&(b[pos+1]==2||b[pos+1]==3));
        Qm code(b.subspan(start,pos-start));
        U lines=std::min(h-y,stripe);
        for(U i=0;i<lines;i++,y++){
            if(i==shift){dx=-nx;dy=ny;}
            if(typical)noncopy^=1^code.get(states[two?0x195:0xe5]);
            if(!noncopy)line=last;
            else for(U x=0;x<w;x++){
                auto p=x+4;
                U context=0;
                if(!two)for(U j=p-1;j<=p+1;j++)context=context*2+above[j];
                for(U j=p-(two?3:2);j<p+2;j++)context=context*2+last[j];
                int ax=int(x)+dx;
                auto& prev=dy==-2?above:dy==-1?last:line;
                context=context*2+(ax<0||ax>=int(w)?0:prev[U(ax)+4]);
                for(U j=p-(two?4:2);j<p;j++)context=context*2+line[j];
                line[p]=byte(code.get(states[context]));
            }
            auto dst=out.line(y);
            for(U x=0;x<w;x++){
                auto v=gray(line[x+4]?0:255);
                std::memcpy(dst+4*x,v.data(),4);
            }
            out.finish(y);
            above.swap(last);last.swap(line);
        }
        if(b[pos+1]==3){
            states.fill(0);noncopy=1;dx=2;dy=-1;
            std::fill(last.begin(),last.end(),0);
            std::fill(above.begin(),above.end(),0);
        }
        pos+=2;
    }
    check(pos==b.size());
    return true;
}
