/* Test-only adapter for the pinned FFmpeg reference prediction kernels. */
#include <stdint.h>
#include <stdio.h>
#include <libavutil/cpu.h>
#include <libavcodec/hevc/pred.h>
int main(void){
    HEVCPredContext ctx[2]={0};
    av_force_cpu_flags(0);
    ff_hevc_pred_init(&ctx[0],8);ff_hevc_pred_init(&ctx[1],10);
    unsigned id,depth,log,comp,mode;int corner,rc;
    while((rc=scanf("%u",&id))==1){
        if(scanf("%u%u%u%u%d",&depth,&log,&comp,&mode,&corner)!=5||
           (depth!=8&&depth!=10)||log<2||log>5||comp>2||mode>34||
           corner<0||corner>=(1<<depth))return 2;
        int n=1<<log,step=depth==8?1:2;
        _Alignas(64) uint16_t edge16[2][80]={0},dst16[1024]={0};
        _Alignas(64) uint8_t edge8[2][80]={0},dst8[1024]={0};
        for(int e=0;e<2;++e){
            edge16[e][0]=(uint16_t)corner;edge8[e][0]=(uint8_t)corner;
            for(int j=1;j<=2*n;++j){
                int v;if(scanf("%d",&v)!=1||v<0||v>=(1<<depth))return 2;
                edge16[e][j]=(uint16_t)v;edge8[e][j]=(uint8_t)v;
            }
        }
        uint8_t* top=step==1?edge8[0]+1:(uint8_t*)(edge16[0]+1);
        uint8_t* left=step==1?edge8[1]+1:(uint8_t*)(edge16[1]+1);
        uint8_t* dst=step==1?dst8:(uint8_t*)dst16;
        /* The scalar HEVC prediction kernels take stride in samples, not bytes. */
        HEVCPredContext* p=&ctx[depth==10];
        if(mode==0)p->pred_planar[log-2](dst,top,left,n);
        else if(mode==1)p->pred_dc(dst,top,left,n,log,comp);
        else p->pred_angular[log-2](dst,top,left,n,comp,mode);
        printf("%u",id);
        for(int j=0;j<n*n;++j)printf(" %u",(unsigned)(step==1?dst8[j]:dst16[j]));
        putchar('\n');
    }
    return rc==EOF?0:2;
}
