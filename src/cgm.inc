// ISO 8632 binary encoding. Compile the first picture to the same bounded
// page used by TinyVG. File strings can only become escaped text nodes.
struct Cgm {
    B input;
    using Str=std::string;
    static unsigned word(B b){require(b.size()>=2);return (unsigned(b[0])<<8)|b[1];}
    static bool signature(B b){
        if(b.size()<8||b[0]||b[1]<32||b[1]>63)return false;
        const unsigned n=b[1]&31;
        if(n==31)return b[2]==0&&b[3]>=31&&b[4]==b[3]-1;
        return n&&b[2]+1==n&&b.size()>=4+n+(n&1)&&b[2+n+(n&1)]<=0x10;
    }
    static Str rgb(B p){
        require(p.size()>=3);
        Str out="#000000";
        for(unsigned i=0;i<6;++i)
            out[i+1]="0123456789abcdef"[(p[i/2]>>(i%2?0:4))&15];
        return out;
    }
    static int coord(B p,unsigned off){return int(int16_t(word(slice(p,off,2))));}
    static Str num(int n){return std::to_string(n);}
    static Str point(B p,unsigned off){return num(coord(p,off))+" "+num(coord(p,off+2));}
    Scene parse(){
        std::array<Str,256> table{};
        table[0]="#ffffff";table[1]="#000000";
        bool direct=false,started=false,body=false,drawn=false,done=false,edge=false;
        int x0=0,y0=0,x1=32767,y1=32767,interior=0,size=16;
        Str line="#000000",fill=line,outline=line,ink=line,bg="#ffffff",shapes;
        auto paint=[&](B p){
            if(direct)return rgb(p);
            require(!p.empty()&&!table[p[0]].empty());
            return table[p[0]];
        };
        V scratch;
        for(unsigned count=0;!input.empty()&&!done;++count){
            require(count<65536&&shapes.size()<(8u<<20));
            auto pop=[&](){auto v=word(input);input=input.subspan(2);return v;};
            const unsigned head=pop(),cls=head>>12,id=(head>>5)&127,len=head&31;
            auto block=[&](unsigned n){
                auto b=slice(input,0,n);
                require(input.size()>=n+(n&1));
                input=input.subspan(n+(n&1));return b;
            };
            B p;
            if(len==31){
                scratch.clear();
                for(unsigned j=0;;++j){
                    require(j<128);
                    unsigned part=pop();
                    auto bytes=block(part&32767);
                    require(scratch.size()+bytes.size()<=256*1024);
                    scratch.insert(scratch.end(),bytes.begin(),bytes.end());
                    if(!(part&32768))break;
                }
                p=scratch;
            }else p=block(len);
            if(cls==0){
                if(id==1)require(!count);
                if(id==3){require(!started);started=true;}
                if(id==4){require(started&&!body);body=true;}
                if(id==5){require(body);done=true;}
                if(id==2)require(done);
            }else if(cls==1){
                if(id==3)require(word(p)==0);
                if(id==4||id==6)require(word(p)==16);
                if(id==7||id==8)require(word(p)==8);
            }else if(cls==2){
                if(id==2){require(word(p)<=1);direct=word(p)!=0;}
                if(id==6){
                    require(!body);
                    x0=coord(p,0);y0=coord(p,2);x1=coord(p,4);y1=coord(p,6);
                    require(x1!=x0&&y1!=y0);
                }
                if(id==7)bg=rgb(p);
            }else if(cls==3&&id==1)require(word(p)==16);
            else if(cls==5){
                if(id==4)line=paint(p);
                if(id==14)ink=paint(p);
                if(id==15)size=std::abs(coord(p,0));
                if(id==22)interior=word(p);
                if(id==23)fill=paint(p);
                if(id==29)outline=paint(p);
                if(id==30)edge=word(p)!=0;
                if(id==34){
                    require(!p.empty()&&(p.size()-1)%3==0);
                    unsigned k=p.front();
                    for(size_t i=1;i<p.size();i+=3){
                        require(k<table.size());table[k++]=rgb(p.subspan(i));
                    }
                }
            }else if(cls==4){
                require(body);
                const Str style=" fill='"+(interior==1?fill:"none")+"' stroke='"+
                    (edge?outline:interior==0?fill:"none")+"'/>";
                if(id==1||id==2||id==7){
                    require(p.size()>=8&&!(p.size()%4)&&(id!=2||!(p.size()%8)));
                    shapes+="<path d='";
                    for(unsigned i=0;i<p.size();i+=4){
                        shapes+=(!i||(id==2&&i%8==0))?"M":"L";
                        shapes+=point(p,i);
                    }
                    if(id==7)shapes+="Z'"+style;
                    else shapes+="' fill='none' stroke='"+line+"'/>";
                }else if(id==11){
                    int a=coord(p,0),b=coord(p,2),c=coord(p,4),d=coord(p,6);
                    shapes+="<rect x='"+num(std::min(a,c))+"' y='"+num(std::min(b,d))+
                        "' width='"+num(std::abs(c-a))+"' height='"+num(std::abs(d-b))+"'"+style;
                }else if(id==12){
                    shapes+="<circle cx='"+num(coord(p,0))+"' cy='"+num(coord(p,2))+
                        "' r='"+num(std::abs(coord(p,4)))+"'"+style;
                }else if(id==4){
                    require(p.size()>=7&&p[6]<=p.size()-7&&size<=4096);
                    shapes+="<text transform='translate("+point(p,0)+") scale("+
                        (x1>x0?"1":"-1")+" "+(y1>y0?"-1":"1")+")' font-size='"+num(size)+"' fill='"+ink+"'>";
                    for(auto c:p.subspan(7,p[6])){
                        require(c>=32&&c<127);
                        if(c=='&')shapes+="&amp;";
                        else if(c=='<')shapes+="&lt;";
                        else if(c=='>')shapes+="&gt;";
                        else shapes+=char(c);
                    }
                    shapes+="</text>";
                }else continue;
                drawn=true;
            }
        }
        require(drawn&&done);
        const int w=std::abs(x1-x0),h=std::abs(y1-y0),sx=x1>x0?1:-1,sy=y1>y0?-1:1;
        // Limit the initial raster, retaining original vector coordinates at zoom.
        double scale=std::min(1.,2048./std::max(w,h));
        int rw=std::max(1,int(w*scale+.5)),rh=std::max(1,int(h*scale+.5));
        return vector_page("CGM",rw,rh,"<svg width='"+num(rw)+"' height='"+num(rh)+
            "' viewBox='0 0 "+num(w)+" "+num(h)+"'><rect width='"+num(w)+"' height='"+num(h)+
            "' fill='"+bg+"'/><g transform='matrix("+num(sx)+" 0 0 "+num(sy)+" "+
            num(-sx*x0)+" "+num(-sy*y1)+")'>"+shapes+"</g></svg>");
    }
};
