// A plot is a sequence of coloured strokes in drawing units, Y up. Resolve
// the extents first. Rasterise at the requested size even for shell previews.
namespace plot {
constexpr double pi=3.14159265358979323846;
struct Point {
    double x=0,y=0;
    Point operator+(Point b) const {return {x+b.x,y+b.y};}
    Point operator-(Point b) const {return {x-b.x,y-b.y};}
    Point operator*(double s) const {return {x*s,y*s};}
    Point normal() const {return {-y,x};}
    double length() const {return std::hypot(x,y);}
};
struct Transform {
    Point origin{},u{1,0},v{0,1};
    Point operator()(Point p)const {return origin+u*p.x+v*p.y;}
};
constexpr U pens[]={0,0,0xcc2020,0x008040,0x163ec8,0x008c9c,0xa4269d,0x444444};
constexpr U cad[]={0,0xdb2020,0xa88b00,0x009000,0x009caa,0x163ec8,0xbd30b4,0,0x707070,0x888888};
struct Drawing {
    struct Stroke {Point a,b;U ink;byte alpha=255;};
    std::vector<Stroke> lines;
    struct Family {
        Point start,normal;
        double pitch,shift=0,period=0,solid=0;
        // Sorted intervals in drawing units. A zero-length dash is a dot.
        std::vector<std::pair<double,double>> ink{};
        double coverage(Point q,double offset,double scale)const{
            double gap=pitch*scale;
            double weight=gap<=1?1:1-std::abs(std::remainder(offset,pitch))*scale;
            if(weight<=0||!period)return weight;
            if(period*scale<=1)return weight*solid/period;
            double pos=normal.y*q.x-normal.x*q.y-std::round(offset/pitch)*shift;
            pos=std::fmod(pos,period);
            if(pos<0)pos+=period;
            auto next=std::lower_bound(ink.begin(),ink.end(),pos,
                [](auto range,double v){return range.second<v;});
            auto begin=next==ink.end()?ink.front().first+period:next->first;
            if(begin<=pos)return weight;
            auto end=next==ink.begin()?ink.back().second-period:next[-1].second;
            return weight*std::max(0.,1-scale*std::min(begin-pos,pos-end));
        }
    };
    struct Fill {
        size_t first,end;
        std::vector<Family> stripes{};
        Point axis{};
        U from{},to{};
        double opacity=1;
    };
    struct Label {Point origin,x,y;std::string text;U color;byte alpha=255;};
    std::vector<Fill> fills;
    std::vector<Label> labels;
    void include(Point p){
        check(std::abs(p.x)<1e15 && std::abs(p.y)<1e15);
        low.x=std::min(low.x,p.x); low.y=std::min(low.y,p.y);
        high.x=std::max(high.x,p.x); high.y=std::max(high.y,p.y);
    }
    Point low{1e16,1e16},high{-1e16,-1e16};
    Transform matrix;
    U ink=0;
    byte alpha=255;
    void line(Point a,Point b) {
        check(lines.size()<500000);
        a=matrix(a);b=matrix(b);
        include(a);include(b);
        lines.push_back({a,b,ink,alpha});
    }
    Point arc(Point center, Point axis, double start,double sweep,double ratio=1,bool stroke=true) {
        check(std::abs(sweep)<=200 && std::abs(ratio)<=10000);
        U segments=std::max(2u,U(std::ceil(std::abs(sweep)*40)));
        auto at=[&](double t){return center+axis*std::cos(t)+axis.normal()*(ratio*std::sin(t));};
        Point a=at(start);
        for (U i=1;i<=segments;++i) {
            Point b=at(start+sweep*i/segments);
            if (stroke) line(a,b);
            a=b;
        }
        return a;
    }
    void segment(Point a,Point b,double bulge) {
        if (std::abs(bulge)<1e-7) line(a,b);
        else {
            Point c=(a+b)*.5+(b-a).normal()*((1/bulge-bulge)*.25);
            arc(c,a-c,0,4*std::atan(bulge));
        }
    }
    void rectangle(Point a,Point b) {
        Point p{a.x,b.y},q{b.x,a.y};
        line(a,p);line(p,b);line(b,q);line(q,a);
    }
    void paint(Output &o,S name)const {
        double w=high.x-low.x,h=high.y-low.y,span=std::max(w,h);
        check(!lines.empty() || !labels.empty());
        if(span<1e-12){
            check(!lines.empty());
            if(!o.init(name,1,1))return;
            o.allocate();
            auto rgb=lines.front().ink;
            auto channel=[&](unsigned v){return byte(255-((255-(v&255))*lines.front().alpha+127)/255);};
            o.put(0,{channel(rgb),channel(rgb>>8),channel(rgb>>16),255});
            return;
        }
        auto side=[&](double d){return 48u+U(std::round(2000*d/span));};
        if (!o.init(name,side(w),side(h)))return;
        U edge=o.edge?std::min(2048u,o.edge):2048;
        auto size=[&](U d){return std::max(1u,(d*edge+1024)/2048);};
        U width=size(o.info.width),height=size(o.info.height);
        o.im={width,height,std::vector<byte>(4*width*height,255)};
        const double scale=2000.0*edge/(2048*span);
        const double pad=24.0*edge/2048;
        auto map=[&](Point p){return Point{(p.x-low.x)*scale+pad,(high.y-p.y)*scale+pad};};
        auto mark=[&](int x,int y,U rgb,double intensity){
            if(U(x)>=width||U(y)>=height)return;
            U coverage=U(std::clamp(intensity,0.,1.)*255+.5);
            auto pixel=o.im.pixels.data()+4*(U(y)*width+U(x));
            for(U c=0;c<3;++c,rgb>>=8)pixel[c]=byte(((rgb&255)*coverage+pixel[c]*(255-coverage)+127)/255);
        };
        std::uint64_t steps=0;
        // Use screen-space edge crossings so nested solid hatch loops
        // leave holes and a small thumbnail never allocates a full canvas.
        size_t fill=0;
        std::vector<std::vector<double>> crossings;
        for(size_t i=0;i<lines.size();++i){
            auto &s=lines[i];
            if(fill<fills.size() && fills[fill].first==i){
                const auto& brush=fills[fill++];
                auto end=brush.end;
                // Project the gradient on the actual boundary, including
                // block rotation. Pattern positions stay in drawing units.
                auto along=[&](Point p){return p.x*brush.axis.x+p.y*brush.axis.y;};
                double start=1e30,finish=-1e30;
                bool gradient=brush.axis.x!=0||brush.axis.y!=0;
                if(gradient){
                    for(size_t j=i;j<end;++j)for(auto p:{lines[j].a,lines[j].b}){
                        auto pos=along(p);
                        start=std::min(start,pos);finish=std::max(finish,pos);
                    }
                    gradient=finish>start;
                }
                crossings.resize(height);
                int lo=int(height),hi=0;
                size_t count=0;
                for(size_t j=i;j<end;++j){
                    Point a=map(lines[j].a),b=map(lines[j].b);
                    if(a.y>b.y)std::swap(a,b);
                    auto first=std::max(0,int(std::ceil(a.y))),last=std::min(int(height),int(std::ceil(b.y)));
                    if(first>=last)continue;
                    lo=std::min(first,lo);hi=std::max(last,hi);
                    count+=size_t(last-first);
                    check(count<=2000000);
                    for(int y=first;y<last;++y)
                        crossings[y].push_back(a.x+(b.x-a.x)*((y-a.y)/(b.y-a.y)));
                }
                steps+=count;
                for(int y=lo;y<hi;++y){
                    auto &row=crossings[y];
                    std::sort(row.begin(),row.end());
                    for(size_t k=1;k<row.size();k+=2){
                        int l=int(std::ceil(row[k-1])),r=int(std::ceil(row[k]));
                        steps+=std::uint64_t(r-l)*std::max<size_t>(1,brush.stripes.size());
                        check(steps<=64000000);
                        for(int x=l;x<r;++x){
                            Point world{low.x+(x-pad)/scale,high.y-(y-pad)/scale};
                            U rgb=s.ink;
                            double alpha=brush.stripes.empty()?1.:0.;
                            for(const auto& line:brush.stripes){
                                auto q=world-line.start;
                                double offset=line.normal.x*q.x+line.normal.y*q.y;
                                // Distant lines blend to their area coverage at thumbnail size.
                                alpha=std::max(alpha,line.coverage(q,offset,scale));
                            }
                            if(gradient){
                                auto t=std::clamp((along(world)-start)/(finish-start),0.,1.);
                                rgb=0;
                                for(U bit:{0u,8u,16u}){
                                    auto a=double((brush.from>>bit)&255),b=double((brush.to>>bit)&255);
                                    rgb|=U(std::lerp(a,b,t)+.5)<<bit;
                                }
                            }
                            if(alpha>0)mark(x,y,rgb,alpha*brush.opacity);
                        }
                    }
                    row.clear();
                }
            }
            Point a=map(s.a),b=map(s.b);
            bool flip=std::abs(a.x-b.x)<std::abs(a.y-b.y);
            if (flip) {std::swap(a.x,a.y);std::swap(b.x,b.y);}
            if (a.x>b.x)std::swap(a,b);
            double slope=b.x==a.x?0:(b.y-a.y)/(b.x-a.x);
            int first=int(std::round(a.x)),last=int(std::round(b.x));
            steps+=unsigned(last-first+1);
            check(steps<=64000000);
            double opacity=double(s.alpha)/255;
            for (int x=first;x<=last;++x) {
                double y=a.y+(double(x)-a.x)*slope;
                int j=int(std::floor(y));
                if (flip) {mark(j,x,s.ink,opacity*(1-(y-j)));mark(j+1,x,s.ink,opacity*(y-j));}
                else {mark(x,j,s.ink,opacity*(1-(y-j)));mark(x,j+1,s.ink,opacity*(y-j));}
            }
        }
        if(!labels.empty()){
            auto num=[](double v){return std::to_string(v);};
            std::string xml="<svg width=\""+std::to_string(width)+"\" height=\""+std::to_string(height)+"\">";
            for(auto &label:labels){
                auto p=map(label.origin),x=label.x*scale,y=label.y*scale;
                if(y.length()<.5)continue;
                std::string color="#";
                for(int n=20;n>=0;n-=4)color+="0123456789abcdef"[(label.color>>n)&15];
                xml+="<text font-size=\"1\" transform=\"matrix("+num(x.x)+" "+num(-x.y)+" "+num(-y.x)+
                    " "+num(y.y)+" "+num(p.x)+" "+num(p.y)+")\" fill=\""+color+"\" opacity=\""+num(label.alpha/255.)+"\">"+label.text+"</text>";
            }
            xml+="</svg>";
            Image layer;
            SvgAssets assets;
            assets.document=true;
            try{read_svg(B(reinterpret_cast<const byte*>(xml.data()),xml.size()),&layer,0,0,nullptr,&assets);}
            catch(const std::runtime_error&){
                if(lines.empty())throw;
                return; // A bad optional annotation must not hide the drawing.
            }
            check(layer.width==width && layer.height==height);
            for(size_t i=0;i<layer.pixels.size();i+=4){
                auto p=layer.pixels.data()+i;
                if(!p[3])continue;
                auto dst=o.im.pixels.data()+i;
                for(U k=0;k<3;++k)dst[k]=byte((p[k]*p[3]+dst[k]*(255-p[3])+127)/255);
            }
        }
    }
};
bool space(char c){return c==' '||c=='\r'||c=='\n'||c=='\t';}
S trim(S x) {
    while (!x.empty() && space(x.front())) x.remove_prefix(1);
    while (!x.empty() && space(x.back())) x.remove_suffix(1);
    return x;
}
double number(S &v) {
    if (v.starts_with('+'))v.remove_prefix(1);
    check(!v.empty());
    double n=0;
    auto r=cpv::read_number(v.data(),v.data()+v.size(),n);
    check(r.ec==std::errc{} && std::abs(n)<1e14);
    v.remove_prefix(size_t(r.ptr-v.data()));
    return n;
}
char upper(char x){return x>='a' && x<='z'?char(x-32):x;}
bool hpSignature(S b) {
    b=trim(b);
    if (b.size()<6)return false;
    const char op[2]={upper(b[0]),upper(b[1])};
    S q(op,2);
    if (!(q=="IN"||q=="SP"||q=="PA"||q=="PU"||q=="PD"||q=="DF"||q=="BP"||q=="OP"||
          q=="SC"||q=="IP"||b.starts_with("\033.")||b.starts_with(";\nCO")))return false;
    if (b.find_first_of(";\r\n")==S::npos)return false;
    // Require an actual pen-up/down token. In particular PDS_VERSION_ID
    // starts with the same two letters as pen-down.
    for (size_t i=0;i+2<b.size();++i) {
        if (i && b[i-1]!=';' && !space(b[i-1]))continue;
        if (upper(b[i])!='P' || (upper(b[i+1])!='D' && upper(b[i+1])!='U'))continue;
        char c=b[i+2];
        if (space(c) || c==';' || c==',' || c=='+' || c=='-' || c=='.' ||
            (c>='0' && c<='9'))return true;
        if (upper(c)=='P' && i+3<b.size() && S("ARUD").find(upper(b[i+3]))!=S::npos)return true;
    }
    return false;
}
void hpgl(S input,Output& out) {
    Drawing d;
    Point here{},ip1{},ip2{},factor{1,1},offset{};
    bool down=false,relative=false;
    U commands=0;
    auto map=[&](Point v,bool delta) {
        Point p{v.x*factor.x,v.y*factor.y};
        return delta?p+here:p+offset;
    };
    auto consume=[&](char end) {
        auto n=input.find(end);
        S t=input.substr(0,n);
        input.remove_prefix(n==S::npos?input.size():n+1);
        return t;
    };
    while (!input.empty()) {
        check(++commands<1000000);
        if (space(input[0])||input[0]==';'||!input[0]) {input.remove_prefix(1);continue;}
        if(input[0]=='\033') {consume(';');continue;}
        if (input.size()<2)break;
        const char op[2]={upper(input[0]),upper(input[1])};
        S k(op,2);
        input.remove_prefix(2);
        if (k=="LB") {consume(input.find(char(3))==S::npos?';':char(3));continue;}
        if (k=="CO") {consume(';');continue;}
        // A new opcode can terminate a numeric command without a semicolon.
        auto letter=[](char c){return upper(c)>='A' && upper(c)<='Z';};
        size_t n=0;
        while (n<input.size() && input[n]!=';') {
            if (n+1<input.size() && letter(input[n]) && letter(input[n+1]))break;
            ++n;
        }
        S args=input.substr(0,n);
        input.remove_prefix(n);
        if(k=="SC" && !args.empty() && letter(args[0]))continue;
        bool move=k=="PU"||k=="PD"||k=="PA"||k=="PR";
        if (k=="IN"||k=="DF") {
            down=relative=false;factor={1,1};offset={};
            if(k=="IN"){here={};d.ink=0;}
            continue;
        }
        if (!move && k!="SP"&&k!="CI"&&k!="AA"&&k!="AR"&&k!="EA"&&k!="ER"&&
            k!="RA"&&k!="RR"&&k!="IP"&&k!="SC"&&k!="BZ"&&k!="BR")continue;
        if (k=="PU"||k=="PD")down=k=="PD";
        if (k=="PA"||k=="PR")relative=k=="PR";
        auto skip=[&] {
            while(!args.empty() && (space(args[0])||args[0]==','))args.remove_prefix(1);
            return !args.empty();
        };
        if(k=="SP"){
            if(skip() && args.front()>='0' && args.front()<='9') {
                double pen=number(args);
                if (pen>=0 && pen<256)d.ink=pens[U(pen)%8];
            }
            continue;
        }
        if(k=="SC"){factor={1,1};offset={};}
        while(skip()) {
            double x=number(args);
            if(k=="CI"){d.arc(here,{x*factor.x,0},0,2*pi);break;}
            if(!skip())break;
            double y=number(args);
            if (move) {
                Point p=map({x,y},relative);
                if (down)d.line(here,p);
                here=p;
            } else if(k=="AA"||k=="AR") {
                auto center=map({x,y},k=="AR");
                check(skip());
                here=d.arc(center,here-center,0,number(args)*pi/180,1,down);
                break;
            } else if (k=="IP"||k=="SC") {
                if(!skip())break;
                double a=number(args);
                check(skip());
                double b=number(args);
                if(k=="IP"){ip1={x,y};ip2={a,b};}
                else if(ip1.x!=ip2.x && ip1.y!=ip2.y && x!=y && a!=b) {
                    factor={(ip2.x-ip1.x)/(y-x),(ip2.y-ip1.y)/(b-a)};
                    offset={ip1.x-factor.x*x,ip1.y-factor.y*a};
                }
                break;
            } else if(k=="BZ"||k=="BR") {
                auto next=[&]{check(skip());double v=number(args);check(skip());return map({v,number(args)},k=="BR");};
                Point a=here,b=map({x,y},k=="BR"),c=next(),e=next();
                for(int i=1;i<=32;++i){
                    double t=i/32.,u=1-t;
                    Point p=a*(u*u*u)+b*(3*u*u*t)+c*(3*u*t*t)+e*(t*t*t);
                    if(down)d.line(here,p);
                    here=p;
                }
            } else {d.rectangle(here,map({x,y},k[1]=='R'));break;}
        }
    }
    d.paint(out,"HPGL");
}

struct Pair {unsigned code; S value;};
using Fields=std::span<const Pair>;
S line(S &text) {
    size_t n=text.find_first_of("\r\n");
    auto v=trim(text.substr(0,n));
    if (n==S::npos)text={};
    else {
        bool cr=text[n]=='\r';
        text.remove_prefix(n+1);
        if (cr && text.starts_with('\n'))text.remove_prefix(1);
    }
    return v;
}
bool dxfSignature(S text) {
    if (text.starts_with("\xef\xbb\xbf"))text.remove_prefix(3);
    text=trim(text);
    if (!text.starts_with('0') && !text.starts_with("999"))return false;
    while (!text.empty()) {
        auto code=line(text),value=line(text);
        if (code!="999") return code=="0" && (value=="SECTION" || value=="ENTITIES");
    }
    return false;
}
S field(Fields a,U id){
    for (auto p:a)if (p.code==id)return p.value;
    return {};
}
double value(Fields a,U id,double fallback=0){
    auto t=field(a,id);
    if(t.empty())return fallback;
    double v=number(t);
    check(t.empty());
    return v;
}
int integer(Fields a,U id) {
    double n=value(a,id);
    check(std::abs(n)<=2147483647.);
    return int(n);
}
Point point(Fields a,U id=10){return {value(a,id),value(a,id+10)};}
struct Vertex {Point p;double bulge;};
void poly(Drawing &d,const std::vector<Vertex> &v,bool close) {
    if(v.size()<2)return;
    for (size_t i=1;i<v.size()+size_t(close);++i)
        d.segment(v[i-1].p,v[i%v.size()].p,v[i-1].bulge);
}
void spline(Drawing& d,Fields a) {
    auto degree=integer(a,71);
    if(degree<1 || degree>10)return;
    std::vector<double> k,weights;
    std::vector<Point> p;
    for (auto f:a) {
        if (f.code==40)k.push_back(number(f.value));
        if (f.code==41)weights.push_back(number(f.value));
        if (f.code==10)p.push_back({number(f.value),0});
        if (f.code==20&&!p.empty())p.back().y=number(f.value);
    }
    auto n=unsigned(degree);
    if(p.size()<=n||k.size()!=p.size()+n+1||!std::is_sorted(k.begin(),k.end()))return;
    if(weights.empty())weights.resize(p.size(),1);
    check(weights.size()==p.size());
    struct H{Point p;double w;};
    for (U i=n;i<p.size();++i) {
        if(k[i+1]<=k[i])continue;
        Point last;
        for (unsigned j=0;j<=24;++j) {
            double t=k[i]+(k[i+1]-k[i])*j/24.;
            H q[11];
            for (U r=0;r<=n;++r) {
                auto index=i-n+r;
                q[r]={p[index]*weights[index],weights[index]};
            }
            for(U b=1;b<=n;++b)for(U r=n;r>=b;--r) {
                auto lo=i-n+r,hi=i+r+1-b;
                check(k[hi]>k[lo]);
                double mix=(t-k[lo])/(k[hi]-k[lo]);
                q[r]={q[r-1].p*(1-mix)+q[r].p*mix,q[r-1].w*(1-mix)+q[r].w*mix};
            }
            check(q[n].w>0);
            auto cur=q[n].p*(1/q[n].w);
            if(j)d.line(last,cur);
            last=cur;
        }
    }
}
struct DXF {
    struct Block {Point base;std::vector<Fields> items;};
    std::map<S,Block> blocks;
    std::map<S,int> layer;
    std::map<S,byte> layerAlpha;
    Cyrillic encoding{};
    Drawing d;
    size_t work=0;
    void hatch(Fields a){
        auto begin=d.lines.size();
        bool complete=true;
        for(size_t i=0;i<a.size();){
            if(a[i].code!=92){++i;continue;}
            size_t first=i++;
            while(i<a.size() && a[i].code!=92 && a[i].code!=97 && a[i].code!=75)++i;
            auto loop=a.subspan(first,i-first);
            if(integer(loop,92)&2){
                std::vector<Vertex> path;
                for(auto field:loop){
                    if(field.code==10)path.push_back({{number(field.value),0},0});
                    if(field.code==20&&!path.empty())path.back().p.y=number(field.value);
                    if(field.code==42&&!path.empty())path.back().bulge=number(field.value);
                }
                poly(d,path,true);
                continue;
            }
            for(size_t j=0;j<loop.size();){
                if(loop[j].code!=72){++j;continue;}
                size_t start=j++;
                while(j<loop.size() && loop[j].code!=72)++j;
                auto e=loop.subspan(start,j-start);
                int type=integer(e,72);
                if(type==1)d.line(point(e),point(e,11));
                else if(type==2||type==3){
                    double from=value(e,50),sweep=value(e,51)-from;
                    if(sweep<=0)sweep+=360;
                    if(!integer(e,73)){from=-from;sweep=-sweep;}
                    d.arc(point(e),type==2?Point{value(e,40),0}:point(e,11),
                          from*pi/180,sweep*pi/180,type==2?1:value(e,40));
                }else complete=false;
            }
        }
        if(!complete||d.lines.size()==begin)return;
        Drawing::Fill paint{begin,d.lines.size()};
        paint.opacity=double(d.alpha)/255;
        auto axis=[&](double angle){
            auto dir=d.matrix.u*std::cos(angle)+d.matrix.v*std::sin(angle);
            auto size=dir.length();
            return size>1e-12?dir*(1/size):Point{};
        };
        if(integer(a,450)==1&&field(a,470)=="LINEAR"){
            U colors=0;
            for(auto p:a)if(p.code==421&&colors<2){
                auto n=number(p.value);
                if(n<0||n>0xffffff)break;
                (colors++?paint.to:paint.from)=U(n);
            }
            if(colors==2)paint.axis=axis(value(a,460));
        }else if(integer(a,70)!=1){
            for(size_t i=0;i<a.size();){
                if(a[i].code!=53){++i;continue;}
                auto first=i++;
                while(i<a.size()&&a[i].code!=53&&a[i].code!=98)++i;
                auto family=a.subspan(first,i-first);
                auto count=integer(family,79);
                if(count<0||count>32||paint.stripes.size()>=8)return;
                double angle=value(family,53)*pi/180;
                auto direction=d.matrix.u*std::cos(angle)+d.matrix.v*std::sin(angle);
                auto unit=direction.length();
                if(!(unit>1e-12&&unit<1e15))return;
                auto normal=(direction*(1/unit)).normal();
                auto delta=d.matrix.u*value(family,45)+d.matrix.v*value(family,46);
                double spacing=normal.x*delta.x+normal.y*delta.y;
                double pitch=std::abs(spacing);
                auto start=d.matrix({value(family,43),value(family,44)});
                if(!(pitch>1e-12&&pitch<1e15&&std::abs(start.x)<1e15&&std::abs(start.y)<1e15))return;
                Drawing::Family line{start,normal,pitch};
                if(count){
                    line.shift=(normal.y*delta.x-normal.x*delta.y)*(spacing<0?-1:1);
                    if(!(std::abs(line.shift)<1e15))return;
                    int used=0;
                    for(auto field:family)if(field.code==49){
                        if(++used>count)return;
                        auto length=number(field.value)*unit;
                        if(!(std::abs(length)<1e15))return;
                        if(length>=0){
                            line.ink.emplace_back(line.period,line.period+length);
                            line.solid+=length;
                        }
                        line.period+=std::abs(length);
                    }
                    if(used!=count||line.ink.empty()||line.period<=1e-12)return;
                }
                paint.stripes.push_back(std::move(line));
            }
            if(paint.stripes.empty())return;
        }
        d.fills.push_back(std::move(paint));
    }
    size_t characters=0;
    void label(Fields a,bool multi){
        std::string content;
        for(auto p:a)if(p.code==1 || (multi&&p.code==3)){
            if(p.value.size()>262144-characters)return;
            characters+=p.value.size();
            content+=p.value;
        }
        auto h=value(a,40),width=multi?value(a,41):0.;
        if(h<=0 || content.empty())return;
        double angle=value(a,50)*pi/180;
        if(multi && !field(a,11).empty())angle=std::atan2(value(a,21),value(a,11));
        Point axis{std::cos(angle)*h,std::sin(angle)*h};
        auto pos=point(a);
        if(multi)pos=pos-axis.normal();
        std::string text;
        U chars=0;
        auto flush=[&](){
            if(chars && d.labels.size()<4096){
                auto origin=d.matrix(pos),x=d.matrix(pos+axis)-origin,y=d.matrix(pos+axis.normal())-origin;
                for(Point p:{origin,origin+x*(chars*.64)}){d.include(p);d.include(p+y);}
                d.labels.push_back({origin,x,y,std::move(text),d.ink,d.alpha});
            }
            text.clear();chars=0;
            pos=pos-axis.normal()*1.25;
        };
        auto addUnicode=[&](unsigned cp){
            if(width>0 && chars && chars*.64*h>=width)flush();
            if(cp>=0xd800&&cp<=0xdfff)cp=0xfffd;
            if(cp>=0x800){
                text+=char(0xe0|(cp>>12));
                text+=char(0x80|((cp>>6)&63));
            }else if(cp>=128)text+=char(0xc0|(cp>>6));
            else {
                if(cp=='&')text+="&amp;";
                else if(cp=='<')text+="&lt;";
                else if(cp=='>')text+="&gt;";
                else if(cp>=32)text+=char(cp);
                ++chars;
                return;
            }
            text+=char(0x80|(cp&63));
            ++chars;
        };
        for(size_t j=0;j<content.size();++j){
            char c=content[j];
            if(c=='%'&&j+2<content.size()&&content[j+1]=='%'){
                char marker=content[j+2];
                switch(marker){
                case '%':addUnicode('%');j+=2;continue;
                case 'd':case 'D':addUnicode(0xb0);j+=2;continue;
                case 'p':case 'P':addUnicode(0xb1);j+=2;continue;
                case 'c':case 'C':addUnicode(0x2300);j+=2;continue;
                case 'u':case 'U':case 'o':case 'O':case 'k':case 'K':j+=2;continue;
                }
                if(j+4<content.size()){
                    unsigned code=0;
                    auto first=content.data()+j+2;
                    auto result=::cpv::read_number(first,first+3,code);
                    if(result.ec==std::errc()&&result.ptr==first+3){
                        addUnicode(cyrillic_byte(encoding,code));j+=4;continue;
                    }
                }
            }
            if(c=='\\' && content.size()-j>=7 && content.compare(j,3,"\\U+")==0){
                auto begin=content.data()+j+3;
                unsigned cp{};
                auto r=std::from_chars(begin,begin+4,cp,16);
                if(r.ec==std::errc{}&&r.ptr==begin+4){addUnicode(cp);j+=6;continue;}
            }
            if(byte(c)>=128&&encoding!=Cyrillic::none){
                addUnicode(cyrillic_byte(encoding,byte(c)));
                continue;
            }
            if(multi && (c=='{'||c=='}'))continue;
            if(multi && c=='\\' && j+1<content.size()){
                c=content[++j];
                if(c=='P'){flush();continue;}
                if(c=='~')c=' ';
                else if(c!='\\' && c!='{' && c!='}'){
                    if(S("ACFfHQTWpS").find(c)!=S::npos){
                        auto k=content.find(';',j);
                        if(k!=S::npos)j=k;
                    }
                    continue;
                }
            }
            if(width>0 && chars && chars*.64*h>=width && (byte(c)&192)!=128)flush();
            if(byte(c)>=128){
                // Accept complete UTF-8 sequences. Older single-byte drawings
                // can contain isolated high bytes in otherwise Latin text.
                unsigned n=byte(c)>=240?4:byte(c)>=224?3:byte(c)>=194?2:0;
                bool valid=n && byte(c)<=244 && n<=content.size()-j;
                for(unsigned k=1;valid && k<n;++k)valid=(byte(content[j+k])&192)==128;
                if(valid){text.append(content,j,n);j+=n-1;}
                else text+='?';
                ++chars;
                continue;
            }
            if(c=='&')text+="&amp;";
            else if(c=='<')text+="&lt;";
            else if(c=='>')text+="&gt;";
            else if(byte(c)>=32)text+=c;
            if((byte(c)&192)!=128)++chars;
        }
        flush();
    }
    void draw(const Block& block,U depth) {
        check(depth<16);
        std::vector<Vertex> vertices;
        bool closed=false;
        auto transform=d.matrix;
        U inherited=d.ink;
        auto parentAlpha=d.alpha;
        for(auto a:block.items){
            work+=a.size();check(work<=4000000);
            auto kind=a[0].value;
            if(integer(a,60)==1 || integer(a,67)==1)continue;
            auto attr=U(integer(a,440));
            auto byLayer=layerAlpha.find(field(a,8));
            d.alpha=(attr>>24)==2?byte(attr):(attr>>24)==1?parentAlpha:
                byLayer!=layerAlpha.end()?byLayer->second:byte(255);
            auto color=integer(a,62);
            auto i=layer.find(field(a,8));
            if(i!=layer.end() && i->second<0)continue;
            if(!color||color==256)color=i==layer.end()?0:i->second;
            d.ink=color>=1&&color<10?cad[color]:inherited;
            if(!field(a,420).empty())d.ink=U(integer(a,420))&0xffffff;
            d.matrix=transform;
            if (value(a,230)==-1)d.matrix.u=d.matrix.u*(-1);
            auto origin=point(a);
            if(kind=="LINE")d.line(origin,point(a,11));
            else if(kind=="POINT")d.line(origin,origin);
            else if(kind=="ARC"||kind=="CIRCLE"||kind=="ELLIPSE"){
                bool ellipse=kind=="ELLIPSE";
                double start=ellipse?value(a,41):value(a,50)*pi/180;
                double end=ellipse?value(a,42,2*pi):value(a,51,360)*pi/180;
                if(end<start)end+=2*pi;
                d.arc(origin,ellipse?point(a,11):Point{value(a,40),0},start,end-start,ellipse?value(a,40):1.);
            } else if(kind=="TEXT"||kind=="MTEXT"||kind=="ATTRIB")label(a,kind=="MTEXT");
            else if(kind=="HATCH")hatch(a);
            else if(kind=="LWPOLYLINE"||kind=="LEADER") {
                std::vector<Vertex> path;
                for(auto field:a){
                    if(field.code==10)path.push_back({{number(field.value),0},0});
                    if(field.code==20&&!path.empty())path.back().p.y=number(field.value);
                    if(field.code==42&&!path.empty())path.back().bulge=number(field.value);
                }
                poly(d,path,(integer(a,70)&1)!=0);
            } else if(kind=="POLYLINE") {
                vertices.clear();closed=(integer(a,70)&1)!=0;
            } else if(kind=="VERTEX")vertices.push_back({origin,value(a,42)});
            else if(kind=="SEQEND"){poly(d,vertices,closed);vertices.clear();}
            else if(kind=="SPLINE")spline(d,a);
            else if(kind=="DIMENSION"){
                auto it=blocks.find(field(a,2));
                if(it!=blocks.end())draw(it->second,depth+1);
            }
            else if(kind=="INSERT"||kind=="MINSERT") {
                auto it=blocks.find(field(a,2));
                if(it==blocks.end())continue;
                auto old=d.matrix;
                double angle=value(a,50)*pi/180;
                Point axis{std::cos(angle),std::sin(angle)};
                auto x=axis*value(a,41,1),y=axis.normal()*value(a,42,1);
                Point base=origin-x*it->second.base.x-y*it->second.base.y;
                int cols=std::max(1,integer(a,70)),rows=std::max(1,integer(a,71));
                check(std::uint64_t(cols)*rows<=16384);
                auto dx=axis*value(a,44),dy=axis.normal()*value(a,45);
                auto u=old(base+x)-old(base),v=old(base+y)-old(base);
                for(int j=0;j<rows;++j)for(int k=0;k<cols;++k){
                    check(++work<=4000000);
                    d.matrix={old(base+dx*k+dy*j),u,v};
                    draw(it->second,depth+1);
                }
            } else if(kind=="SOLID" || kind=="TRACE" || kind=="3DFACE") {
                auto b=point(a,11),c=point(a,12),e=point(a,13);
                if(kind!="3DFACE")std::swap(c,e);
                auto first=d.lines.size();
                d.line(origin,b);d.line(b,c);d.line(c,e);d.line(e,origin);
                if(kind!="3DFACE")d.fills.push_back({first,d.lines.size()});
            }
        }
        d.matrix=transform;
        d.ink=inherited;d.alpha=parentAlpha;
    }
    void read(S data,Output& o){
        if(data.starts_with("\xef\xbb\xbf"))data.remove_prefix(3);
        data=trim(data);
        std::vector<Pair> pairs;
        while(!data.empty()){
            auto key=line(data);
            if(key.empty())continue;
            U code=0;
            auto result=std::from_chars(key.data(),key.data()+key.size(),code);
            check(result.ec==std::errc{} && result.ptr==key.data()+key.size() && code<=1071);
            auto v=line(data);
            check(pairs.size()<1200000);
            if(code!=999)pairs.push_back({code,v});
            if(!code && v=="EOF")break;
        }
        // AC1021 and later use UTF-8, even with a legacy header hint.
        bool unicode=false;
        for(size_t i=1;i<pairs.size();++i)if(pairs[i-1].code==9&&(pairs[i].code==3||pairs[i].code==1)){
            if(pairs[i-1].value=="$DWGCODEPAGE")encoding=cyrillic_encoding(pairs[i].value);
            if(pairs[i-1].value=="$ACADVER"&&pairs[i].value.starts_with("AC")&&pairs[i].value>="AC1021")
                unicode=true;
        }
        if(unicode)encoding=Cyrillic::none;
        Block main;
        Block *current=nullptr;
        S section;
        for(size_t i=0;i<pairs.size();) {
            size_t start=i++;
            while(i<pairs.size() && pairs[i].code)++i;
            Fields a(pairs.data()+start,i-start);
            S k=a[0].value;
            if (k=="SECTION") {section=field(a,2);current=section=="ENTITIES"?&main:nullptr;}
            else if(start==0 && k=="ENTITIES"){section="ENTITIES";current=&main;}
            else if (k=="ENDSEC"){section={};current=nullptr;}
            else if (k=="LAYER"&&section=="TABLES"){
                auto name=field(a,2);
                layer[name]=integer(a,62);
                auto attr=U(integer(a,440));
                if((attr>>24)==2)layerAlpha[name]=byte(attr);
            }
            else if (k=="BLOCK" && section=="BLOCKS"){
                current=&blocks[field(a,2)];
                current->base=point(a);
            } else if(k=="ENDBLK")current=nullptr;
            else if(current)current->items.push_back(a);
        }
        draw(main,0);
        d.paint(o,"DXF");
    }
};
} // namespace plot
