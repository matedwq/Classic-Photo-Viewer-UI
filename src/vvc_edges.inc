// H.266 8.8.3, intra transform boundaries (bS = 2). Process the two
// directions in sequence, before SAO. Both sides read the original edge.
struct EdgeFilter {
    int beta,tc,peak;
    bool uv;
    EdgeFilter(const Intra& s,unsigned c,int chromaQ=-1):peak((1<<s.depth)-1),uv(c!=0){
        constexpr unsigned short threshold[]{
            3,4,4,4,4,5,5,5,5,7,7,8,9,10,10,11,13,14,15,17,19,21,24,25,29,33,36,41,45,51,
            57,64,71,80,89,100,112,125,141,157,177,198,222,250,280,314,352,395
        };
        int qp=(chromaQ<0?s.q[c]:chromaQ)-6*int(s.depth-8);
        int q=std::clamp(qp+s.beta[c],0,63);
        beta=(q<16?0:q<28?q-10:2*q-38)<<(s.depth-8);
        q=std::clamp(qp+s.tc[c]+2,0,65);
        tc=q<18?0:threshold[q-18];
        if(s.depth==8)tc=(tc+2)>>2;
    }
    using Line=std::array<int,8>;
    struct Side {
        Line samples[4]{};
        int n{},activity{};
        static int second(const int* p){return std::abs(p[2]-2*p[1]+p[0]);}
        int curvature(const Line& v,bool deep)const{
            int d=second(v.data());
            return deep&&n==7?(d+second(v.data()+3)+1)>>1:d;
        }
        int slope(const Line& v,bool deep)const{
            int d=std::abs(v[3]-v[0]);
            if(!deep||n!=7)return d;
            return (d+std::abs(v[7]-v[6]-v[5]+v[4])+std::abs(v[3]-v[7])+1)>>1;
        }
    };
    static int halfway(const Line& p,const Line& q,bool pLong,bool qLong){
        int sum=2*(p[0]+q[0]);
        for(int i=1;i<7;++i)sum+=p[i]+q[i];
        if(!pLong)sum+=p[0]+2*p[1]+p[2]-p[3]-p[4]-p[5]-p[6];
        if(!qLong)sum+=q[0]+2*q[1]+q[2]-q[3]-q[4]-q[5]-q[6];
        return (sum+8)>>4;
    }
    void apply(std::uint16_t* origin,int step,int across,int lines,int before,int after,bool ctb)const{
        if(!tc)return;
        Side p,q;
        bool small=std::min(before,after)<8;
        p.n=small?1:ctb?(uv?1:3):!uv&&before>=32?7:3;
        q.n=small?1:!uv&&after>=32?7:3;
        for(int k=0;k<lines;++k){
            auto edge=origin+k*across;
            for(int j=0;j<=(p.n==7?7:3);++j)p.samples[k][j]=edge[-(1+j)*step];
            for(int j=0;j<=(q.n==7?7:3);++j)q.samples[k][j]=edge[j*step];
            if(uv&&p.n==1)p.samples[k][2]=p.samples[k][3]=p.samples[k][1];
        }
        auto decide=[&](bool deep){
            bool strong=!small;
            p.activity=q.activity=0;
            for(int k:{0,lines-1}){
                const auto& a=p.samples[k];const auto& b=q.samples[k];
                int da=p.curvature(a,deep),db=q.curvature(b,deep);
                p.activity+=da;q.activity+=db;
                strong&=2*(da+db)<(deep?beta>>4:beta>>2)&&
                        p.slope(a,deep)+q.slope(b,deep)<(deep?3*beta>>5:beta>>3)&&
                        std::abs(a[0]-b[0])<((5*tc+1)>>1);
            }
            return strong&&p.activity+q.activity<beta;
        };
        bool deep=(p.n==7||q.n==7)&&decide(true);
        bool strong=deep||decide(false);
        if(!uv&&!deep&&p.activity+q.activity>=beta)return;
        for(int k=0;k<lines;++k){
            auto edge=origin+k*across;
            const auto& first=p.samples[k];const auto& second=q.samples[k];
            int middle=deep?halfway(first,second,p.n==7,q.n==7):0;
            int delta=uv?(4*(second[0]-first[0])+first[1]-second[1]+4)>>3:
                           (9*(second[0]-first[0])-3*(second[1]-first[1])+8)>>4;
            if(!strong&&!uv&&std::abs(delta)>=10*tc)continue;
            delta=std::clamp(delta,-tc,tc);
            auto side=[&](const Side& self,const Line& a,const Line& b,int sign){
                auto dst=sign>0?edge-step:edge;
                auto put=[&](int i,int v,int limit){
                    int sample=std::clamp(v,a[i]-limit,a[i]+limit);
                    dst[-sign*i*step]=std::uint16_t(std::clamp(sample,0,peak));
                };
                if(!strong){
                    put(0,a[0]+sign*delta,tc);
                    if(!uv&&!small&&self.activity<((beta+(beta>>1))>>3))
                        put(1,a[1]+((((a[2]+a[0]+1)>>1)-a[1]+sign*delta)>>1),tc>>1);
                }else if(deep){
                    constexpr int weights[]{59,50,41,32,23,14,5},limits[]{6,5,4,3,2,1,1};
                    constexpr int narrow[]{53,32,11};
                    int n=self.n,ref=(a[n]+a[n-1]+1)>>1;
                    for(int i=0;i<n;++i){
                        int w=n==7?weights[i]:narrow[i];
                        put(i,(middle*w+ref*(64-w)+32)>>6,tc*(n==7?limits[i]:6-2*i)>>1);
                    }
                }else if(uv){
                    put(0,(a[3]+a[2]+a[1]+2*a[0]+b[0]+b[1]+b[2]+4)>>3,tc);
                    if(self.n==3){
                        put(1,(2*a[3]+a[2]+2*a[1]+a[0]+b[0]+b[1]+4)>>3,tc);
                        put(2,(3*a[3]+2*a[2]+a[1]+a[0]+b[0]+4)>>3,tc);
                    }
                }else{
                    put(0,(a[2]+2*a[1]+2*a[0]+2*b[0]+b[1]+4)>>3,3*tc);
                    put(1,(a[2]+a[1]+a[0]+b[0]+2)>>2,2*tc);
                    put(2,(2*a[3]+3*a[2]+a[1]+a[0]+b[0]+4)>>3,tc);
                }
            };
            side(p,first,second,1);
            side(q,second,first,-1);
        }
    }
};
