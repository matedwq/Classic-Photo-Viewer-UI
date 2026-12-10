/* Test-only driver for the pinned FFmpeg internal HEVC DSP API. */
#include <stdint.h>
#include <stdio.h>
#include <libavutil/cpu.h>
#include <libavcodec/hevc/dsp.h>
int main(void){
    HEVCDSPContext ctx[2]={0};
    av_force_cpu_flags(0);
    ff_hevc_dsp_init(&ctx[0],8);
    ff_hevc_dsp_init(&ctx[1],10);
    unsigned id,depth,log,dst;
    int rc;
    while((rc=scanf("%u",&id))==1){
        if(scanf("%u%u%u",&depth,&log,&dst)!=3 ||
            (depth!=8&&depth!=10)||log<2||log>5||dst>1||(dst&&log!=2))
            return 2;
        unsigned n=1u<<log;
        _Alignas(64) int16_t v[1024];
        for(unsigned i=0;i<n*n;++i){
            int q;if(scanf("%d",&q)!=1||q< -32768||q>32767)return 2;
            v[i]=(int16_t)q;
        }
        HEVCDSPContext *d=&ctx[depth==10];
        if(dst)d->transform_4x4_luma(v);
        else d->idct[log-2](v,n);
        printf("%u",id);
        for(unsigned i=0;i<n*n;++i)printf(" %d",(int)v[i]);
        putchar('\n');
    }
    return rc==EOF?0:2;
}
