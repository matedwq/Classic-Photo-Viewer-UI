/* Test-only reference adapter. FFmpeg DSP strides are in bytes here. */
#include <stdint.h>
#include <stdio.h>
#include <libavutil/cpu.h>
#include <libavcodec/hevc/dsp.h>
int main(void){
    HEVCDSPContext ctx[2]={0};
    av_force_cpu_flags(0);ff_hevc_dsp_init(&ctx[0],8);ff_hevc_dsp_init(&ctx[1],10);
    unsigned id,depth,comp,orientation,beta,t0,t1,pp0,pp1,pq0,pq1;int rc;
    while((rc=scanf("%u",&id))==1){
        if(scanf("%u%u%u%u%u%u%u%u%u%u",&depth,&comp,&orientation,&beta,&t0,&t1,&pp0,&pp1,&pq0,&pq1)!=10||
           (depth!=8&&depth!=10)||comp>2||orientation>1||beta>64||t0>24||t1>24||pp0>1||pp1>1||pq0>1||pq1>1)return 2;
        _Alignas(64) uint8_t a[64];_Alignas(64) uint16_t b[64];
        for(unsigned row=0;row<8;++row)for(unsigned col=0;col<8;++col){
            int v;if(scanf("%d",&v)!=1||v<0||v>=(1<<depth))return 2;
            unsigned i=orientation?col*8+row:row*8+col;
            a[i]=(uint8_t)v;b[i]=(uint16_t)v;
        }
        int step=depth==8?1:2;
        unsigned origin=orientation?32:4;
        uint8_t* p=step==1?a+origin:(uint8_t*)(b+origin);
        int32_t tc[2]={(int32_t)t0,(int32_t)t1};
        uint8_t np[2]={(uint8_t)pp0,(uint8_t)pp1},nq[2]={(uint8_t)pq0,(uint8_t)pq1};
        HEVCDSPContext* d=&ctx[depth==10];
        if(comp){
            if(orientation)d->hevc_h_loop_filter_chroma_c(p,8*step,tc,np,nq);
            else d->hevc_v_loop_filter_chroma_c(p,8*step,tc,np,nq);
        }else{
            if(orientation)d->hevc_h_loop_filter_luma_c(p,8*step,(int)beta,tc,np,nq);
            else d->hevc_v_loop_filter_luma_c(p,8*step,(int)beta,tc,np,nq);
        }
        printf("%u",id);
        for(unsigned row=0;row<8;++row)for(unsigned col=0;col<8;++col){
            unsigned i=orientation?col*8+row:row*8+col;
            printf(" %u",(unsigned)(step==1?a[i]:b[i]));
        }
        putchar('\n');
    }
    return rc==EOF?0:2;
}
