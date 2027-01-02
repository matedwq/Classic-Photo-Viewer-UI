// H.266 equations (90) and (91). Index by filter set first.
constexpr signed char bases[][12]{
    {0,0,2,-3,1,-4,1,7,-1,1,-1,5},
    {0,0,0,0,0,-1,0,1,0,0,-1,2},
    {0,0,0,0,0,0,0,1,0,0,0,0},
    {0,0,0,0,0,0,0,0,0,0,-1,1},
    {2,2,-7,-3,0,-5,13,22,12,-3,-3,17},
    {-1,0,6,-8,1,-5,1,23,0,2,-5,10},
    {0,0,-1,-1,0,-1,2,1,0,0,-1,4},
    {0,0,3,-11,1,0,-1,35,5,2,-9,9},
    {0,0,8,-8,-2,-7,4,4,2,1,-1,25},
    {0,0,1,-1,0,-3,1,3,-1,1,-1,3},
    {0,0,3,-3,0,-6,5,-1,2,1,-4,21},
    {-7,1,5,4,-3,5,11,13,12,-8,11,12},
    {-5,-3,6,-2,-3,8,14,15,2,-7,11,16},
    {2,-1,-6,-5,-2,-2,20,14,-4,0,-3,25},
    {3,1,-8,-4,0,-8,22,5,-3,2,-10,29},
    {2,1,-7,-1,2,-11,23,-5,0,2,-10,29},
    {-6,-3,8,9,-4,8,9,7,14,-2,8,9},
    {2,1,-4,-7,0,-8,17,22,1,-1,-4,23},
    {3,0,-5,-7,0,-7,15,18,-5,0,-5,27},
    {2,0,0,-7,1,-10,13,13,-4,2,-7,24},
    {3,3,-13,4,-2,-5,9,21,25,-2,-3,12},
    {-5,-2,7,-3,-7,9,8,9,16,-2,15,12},
    {0,-1,0,-7,-5,4,11,11,8,-6,12,21},
    {3,-2,-3,-8,-4,-1,16,15,-2,-3,3,26},
    {2,1,-5,-4,-1,-8,16,4,-2,1,-7,33},
    {2,1,-4,-2,1,-10,17,-2,0,2,-11,33},
    {1,-2,7,-15,-16,10,8,8,20,11,14,11},
    {2,2,3,-13,-13,4,8,12,2,-3,16,24},
    {1,4,0,-7,-8,-4,9,9,-2,-2,8,29},
    {1,1,2,-4,-1,-6,6,3,-1,-1,-3,30},
    {-7,3,2,10,-2,3,7,11,19,-7,8,10},
    {0,-2,-5,-3,-2,4,20,15,-1,-3,-1,22},
    {3,-1,-8,-4,-1,-4,22,8,-4,2,-8,28},
    {0,3,-14,3,0,1,19,17,8,-3,-7,20},
    {0,2,-1,-8,3,-6,5,21,1,1,-9,13},
    {-4,-2,8,20,-2,2,3,5,21,4,6,1},
    {2,-2,-3,-9,-4,2,14,16,3,-6,8,24},
    {2,1,5,-16,-7,2,3,11,15,-3,11,22},
    {1,2,3,-11,-2,-5,4,8,9,-3,-2,26},
    {0,-1,10,-9,-1,-8,2,3,4,0,0,29},
    {1,2,0,-5,1,-9,9,3,0,1,-7,20},
    {-2,8,-6,-4,3,-9,-8,45,14,2,-13,7},
    {1,-1,16,-19,-8,-4,-3,2,19,0,4,30},
    {1,1,-3,0,2,-11,15,-5,1,2,-9,24},
    {0,1,-2,0,1,-4,4,0,0,1,-4,7},
    {0,1,2,-5,1,-6,4,10,-2,1,-4,10},
    {3,0,-3,-6,-2,-6,14,8,-1,-1,-3,31},
    {0,1,0,-2,1,-6,5,1,0,1,-5,13},
    {3,1,9,-19,-21,9,7,6,13,5,15,21},
    {2,4,3,-12,-13,1,7,8,3,0,12,26},
    {3,1,-8,-2,0,-6,18,2,-2,3,-10,23},
    {1,1,-4,-1,1,-5,8,1,-1,2,-5,10},
    {0,1,-1,0,0,-2,2,0,0,1,-2,3},
    {1,1,-2,-7,1,-7,14,18,0,0,-7,21},
    {0,1,0,-2,0,-7,8,1,-2,0,-3,24},
    {0,1,1,-2,2,-10,10,0,-2,1,-7,23},
    {0,2,2,-11,2,-4,-3,39,7,1,-10,9},
    {1,0,13,-16,-5,-6,-1,8,6,0,6,29},
    {1,3,1,-6,-4,-7,9,6,-3,-2,3,33},
    {4,0,-17,-1,-1,5,26,8,-2,3,-15,30},
    {0,1,-2,0,2,-8,12,-6,1,1,-6,16},
    {0,0,0,-1,1,-4,4,0,0,0,-3,11},
    {0,1,2,-8,2,-6,5,15,0,2,-7,9},
    {1,-1,12,-15,-7,-2,3,6,6,-1,7,30},
};
constexpr unsigned char classes[][25]{
    {8,2,2,2,3,4,53,9,9,52,4,4,5,9,2,8,10,9,1,3,39,39,10,9,52},
    {11,12,13,14,15,30,11,17,18,19,16,20,20,4,53,21,22,23,14,25,26,26,27,28,10},
    {16,12,31,32,14,16,30,33,53,34,35,16,20,4,7,16,21,36,18,19,21,26,37,38,39},
    {35,11,13,14,43,35,16,4,34,62,35,35,30,56,7,35,21,38,24,40,16,21,48,57,39},
    {11,31,32,43,44,16,4,17,34,45,30,20,20,7,5,21,22,46,40,47,26,48,63,58,10},
    {12,13,50,51,52,11,17,53,45,9,30,4,53,19,0,22,23,25,43,44,37,27,28,10,55},
    {30,33,62,51,44,20,41,56,34,45,20,41,41,56,5,30,56,38,40,47,11,37,42,57,8},
    {35,11,23,32,14,35,20,4,17,18,21,20,20,20,4,16,21,36,46,25,41,26,48,49,58},
    {12,31,59,59,3,33,33,59,59,52,4,33,17,59,55,22,36,59,59,60,22,36,59,25,55},
    {31,25,15,60,60,22,17,19,55,55,20,20,53,19,55,22,46,25,43,60,37,28,10,55,52},
    {12,31,32,50,51,11,33,53,19,45,16,4,4,53,5,22,36,18,25,43,26,27,27,28,10},
    {5,2,44,52,3,4,53,45,9,3,4,56,5,0,2,5,10,47,52,3,63,39,10,9,52},
    {12,34,44,44,3,56,56,62,45,9,56,56,7,5,0,22,38,40,47,52,48,57,39,10,9},
    {35,11,23,14,51,35,20,41,56,62,16,20,41,56,7,16,21,38,24,40,26,26,42,57,39},
    {33,34,51,51,52,41,41,34,62,0,41,41,56,7,5,56,38,38,40,44,37,42,57,39,10},
    {16,31,32,15,60,30,4,17,19,25,22,20,4,53,19,21,22,46,25,55,26,48,63,58,55},
};
struct Alf {
    struct Filter {int coeff[12]{},clip[12]{};};
    struct Params {
        unsigned char map[25]{};
        std::vector<Filter> y,uv;
        void load(Bits b,int depth){
            bool chroma=b.read()!=0,luma=b.read()!=0,color=chroma&&b.read();
            if(chroma)check(!b.read(2)); // no cross-component ALF
            auto read=[&](std::vector<Filter>& filters,unsigned count){
                bool clip=b.read()!=0;
                unsigned num=1+b.ue();
                check(num<=(count==12?25u:8u));
                if(count==12&&num>1)for(auto& i:map){
                    i=static_cast<unsigned char>(b.read(std::bit_width(num-1)));
                    check(i<num);
                }
                filters.resize(num);
                for(auto& f:filters)for(unsigned i=0;i<count;++i){
                    int v=int(b.ue());if(v&&b.read())v=-v;
                    check(v>=-128&&v<=127);f.coeff[i]=v;
                }
                for(auto& f:filters)for(unsigned i=0;i<count;++i){
                    constexpr int shift[]{0,3,5,7};
                    f.clip[i]=1<<(depth-shift[clip?b.read(2):0]);
                }
            };
            if(luma)read(y,12);
            if(color)read(uv,6);
            check(!b.read());b.stop();
        }
    };
    struct Unit {unsigned id[3]{};};
    Params sets[8];
    unsigned refs[7]{},count{},chromaId{};
    bool enabled[3]{};
    void header(const Parser& p,Bits& b,bool cc){
        enabled[0]=true;
        count=b.read(3);
        auto load=[&](){
            unsigned i=b.read(3);check(p.aps[i].has_value());
            if(sets[i].y.empty()&&sets[i].uv.empty())sets[i].load(*p.aps[i],p.info.depth);
            return i;
        };
        for(unsigned j=0;j<count;++j){
            refs[j]=load();check(!sets[refs[j]].y.empty());
        }
        if(p.info.chroma){
            enabled[1]=b.read()!=0;enabled[2]=b.read()!=0;
            if(enabled[1]||enabled[2]){
                chromaId=load();check(!sets[chromaId].uv.empty());
            }
            if(cc)check(!b.read(2));
        }
    }
    void read(Cabac& code,std::vector<Unit>& state,unsigned index,unsigned stride)const{
        for(unsigned c=0;c<3;++c)if(enabled[c]){
            unsigned ctx=3*c+(index%stride&&state[index-1].id[c])+
                (index>=stride&&state[index-stride].id[c]);
            if(!code.bin(alfFlag+ctx))continue;
            unsigned id=1;
            if(c){
                while(id<sets[chromaId].uv.size()&&code.bin(alfAlt+c-1))++id;
            }else if(count&&code.bin(alfAps)){
                unsigned bits=std::bit_width(count)-1;
                unsigned v=code.bypass(bits),cut=(2u<<bits)-count;
                if(v>=cut)v=v*2+code.bypass()-cut;
                id=17+refs[v];
            }else id+=code.bypass(4);
            state[index].id[c]=id;
        }
    }
    // Classify a 4 by 4 luma region from checkerboard samples. The
    // direction ratios use wide products even on ten-bit inputs.
    template<class Sample>
    static unsigned classify(Sample get,int x,int y,int vb,int depth,unsigned& dir){
        int a[4]{};
        auto sample=[&](int u,int v){return get(u,y==vb?std::max(v,vb):y+4==vb?std::min(v,vb-1):v);};
        int start=y==vb?0:-2,end=y+4==vb?4:6;
        for(int j=start;j<end;++j)for(int i=-2+(j&1);i<6;i+=2){
            int u=x+i,v=y+j;
            int s=2*sample(u,v);
            a[0]+=std::abs(s-sample(u-1,v)-sample(u+1,v));
            a[1]+=std::abs(s-sample(u,v-1)-sample(u,v+1));
            a[2]+=std::abs(s-sample(u-1,v-1)-sample(u+1,v+1));
            a[3]+=std::abs(s-sample(u-1,v+1)-sample(u+1,v-1));
        }
        auto h=std::max(a[0],a[1]),l=std::min(a[0],a[1]);
        auto p=std::max(a[2],a[3]),q=std::min(a[2],a[3]);
        bool diagonal=std::int64_t(p)*l>std::int64_t(h)*q;
        int d1=a[1]>a[0]?1:3,d2=a[2]>a[3]?0:2;
        if(diagonal){std::swap(d1,d2);h=p;l=q;}
        constexpr int angles[]{0,1,0,2,2,3,1,3};
        dir=angles[2*d1+(d2>>1)];
        int strength=2*h>9*l?2:h>2*l?1:0;
        constexpr int variance[]{0,1,2,2,2,2,2,3,3,3,3,3,3,3,3,4};
        int k=(a[0]+a[1])*(end-start==8?2:3)>>(depth-1);
        return variance[std::min(15,k)]+(strength?(strength+2*(d1&1))*5:0);
    }
    template<class Plane>
    void apply(Plane& plane,const std::vector<Unit>& state,unsigned cols,unsigned c,
               unsigned shift,int depth,unsigned ctu)const{
        if(!enabled[c])return;
        auto source=plane.samples;
        int w=int(plane.width),h=int(plane.height);
        auto get=[&](int x,int y){
            return int(source[std::clamp(y,0,h-1)*w+std::clamp(x,0,w-1)]);
        };
        constexpr unsigned order[][12]{
            {0,1,2,3,4,5,6,7,8,9,10,11},{9,4,10,8,1,5,11,7,3,0,2,6},
            {0,3,2,1,8,7,6,5,4,9,10,11},{9,8,10,4,3,7,11,5,1,0,2,6}
        };
        int size=1<<(ctu-shift),peak=(1<<depth)-1;
        for(int y=0;y<h;y+=4)for(int x=0;x<w;x+=4){
            unsigned id=state[(y/size)*cols+x/size].id[c];
            if(!id)continue;
            int vb=(y/size+1)*size-(c?2:4);
            unsigned dir=0;
            Filter f{};
            if(c)f=sets[chromaId].uv[id-1];
            else{
                auto k=classify(get,x,y,vb,depth,dir);
                if(id<=16){
                    for(unsigned j=0;j<12;++j){
                        f.coeff[j]=bases[classes[id-1][k]][j];f.clip[j]=peak+1;
                    }
                }else{
                    const auto& a=sets[id-17];f=a.y[a.map[k]];
                }
            }
            for(int j=y;j<y+4;++j)for(int i=x;i<x+4;++i){
                int radius=c?2:3;
                int distance=j<vb?vb-1-j:j-vb;
                int scale=distance?7:10;
                int center=get(i,j),sum=1<<(scale-1);
                unsigned index=0;
                for(int dy=radius;dy>=0;--dy)for(int dx=radius-dy;dx>=(dy?dy-radius:1);--dx){
                    unsigned k=order[dir][index++];
                    if(!f.coeff[k])continue;
                    int sy=std::min(dy,distance);
                    auto diff=[&](int sign){
                        return std::clamp(get(i+sign*dx,j+sign*sy)-center,-f.clip[k],f.clip[k]);
                    };
                    sum+=f.coeff[k]*(diff(1)+diff(-1));
                }
                plane.samples[j*w+i]=std::uint16_t(std::clamp(center+(sum>>scale),0,peak));
            }
        }
    }
};
