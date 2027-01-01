// Progressive frame scan. CAVLC interleaves four independently coded
// coefficient lists, retaining each list's own nC until the slice ends.
constexpr Byte scan8[]{
     0, 1, 8,16, 9, 2, 3,10,17,24,32,25,18,11, 4, 5,
    12,19,26,33,40,48,41,34,27,20,13, 6, 7,14,21,28,
    35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,
    58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63
};
void reconstruct8(Byte* dst,int pitch,int* coefficients,int qp){
    // H.264 8.5, flat scaling lists only. Keep signed headroom through
    // both butterfly passes. Round once when adding to the prediction.
    static constexpr int scale8[][6]={
        {20,18,32,19,25,24},{22,19,35,21,28,26},{26,23,42,24,33,31},
        {28,25,45,26,35,33},{32,28,51,30,40,38},{36,32,58,34,46,43}
    };
    static constexpr int group[]{0,3,4,3,3,1,5,1,4,5,2,5,3,1,5,1};
    using Wide=std::int64_t;
    Wide v[64];
    for(int i=0;i<64;++i){
        int g=group[((i>>1)&12)+(i&3)];
        v[i]=(Wide(coefficients[i])*(scale8[qp%6][g]<<(qp/6))+2)>>2;
    }
    auto pass=[](Wide* p,int n){
        auto x=[&](int i)->Wide&{return p[i*n];};
        Wide a=x(0)+x(4),b=x(0)-x(4),c=(x(2)>>1)-x(6),d=x(2)+(x(6)>>1);
        Wide e=-x(3)+x(5)-x(7)-(x(7)>>1),f=x(1)+x(7)-x(3)-(x(3)>>1);
        Wide g=-x(1)+x(7)+x(5)+(x(5)>>1),h=x(3)+x(5)+x(1)+(x(1)>>1);
        Wide p1=e+(h>>2),p3=f+(g>>2),p5=(f>>2)-g,p7=h-(e>>2);
        x(0)=a+d+p7;x(7)=a+d-p7;x(1)=b+c+p5;x(6)=b+c-p5;
        x(2)=b-c+p3;x(5)=b-c-p3;x(3)=a-d+p1;x(4)=a-d-p1;
    };
    for(int i=0;i<8;++i)pass(v+i*8,1);
    for(int i=0;i<8;++i)pass(v+i,8);
    for(int i=0;i<64;++i){
        auto& px=dst[(i/8)*pitch+(i%8)];
        px=Byte(std::clamp<Wide>(px+((v[i]+32)>>6),0,255));
    }
}
