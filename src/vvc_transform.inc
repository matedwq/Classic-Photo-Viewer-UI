// Integer separable transforms for rectangular blocks and implicit MTS.
// H.266 8.7.4. The anti-symmetric extension of the DST-VII first row
// supplies all frequency rows without a dense matrix at each size.
constexpr int kernel(unsigned n,unsigned k,unsigned i,bool sine){
    if(sine&&n<=16){
        constexpr int a[]{0,29,55,74,84},b[]{0,17,32,46,60,71,78,85,86};
        constexpr int c[]{0,8,17,25,33,40,48,55,62,68,73,77,81,85,87,88,88};
        unsigned period=2*n+1,p=(2*k+1)*(i+1)%(2*period);
        int sign=p>=period?-1:1;p%=period;
        if(p>n)p=period-p;
        return sign*(n==4?a[p]:n==8?b[p]:c[p]);
    }
    if(!k)return 64;
    constexpr int wave[]{90,90,90,90,89,88,87,85,83,82,80,78,75,73,70,67,64,
                         61,57,54,50,46,43,38,36,31,25,22,18,13,9,4,0};
    unsigned p=((2*i+1)*k*(32/n))%128;
    if(p>64)p=128-p;
    return p>32?-wave[64-p]:wave[p];
}
static std::vector<int> inverseBlock(int* input,unsigned w,unsigned h,unsigned depth,bool sine){
    int tmp[1024];
    auto round=[](int v,unsigned shift){return std::clamp((v+(1<<(shift-1)))>>shift,-32768,32767);};
    for(unsigned x=0;x<w;++x){
        unsigned n=h;while(n&&!input[(n-1)*w+x])--n;
        for(unsigned j=0;j<h;++j){
            int v=0;
            for(unsigned k=0;k<n;++k)v+=kernel(h,k,j,sine)*input[k*w+x];
            tmp[j*w+x]=round(v,7);
        }
    }
    std::vector<int> out(w*h);
    for(unsigned y=0;y<h;++y){
        unsigned n=w;while(n&&!tmp[y*w+n-1])--n;
        for(unsigned j=0;j<w;++j){
            int v=0;
            for(unsigned k=0;k<n;++k)v+=kernel(w,k,j,sine)*tmp[y*w+k];
            out[y*w+j]=round(v,20-depth);
        }
    }
    return out;
}
