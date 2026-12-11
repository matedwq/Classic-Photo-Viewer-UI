/* Test-only adapter for pinned FFmpeg SAO DSP, scalar CPU path. */
#include <stdint.h>
#include <stdio.h>
#include <libavutil/cpu.h>
#include <libavcodec/hevc/dsp.h>
#include <libavcodec/avcodec.h>
int main(void){
    HEVCDSPContext ctx[2]={0};
    av_force_cpu_flags(0);ff_hevc_dsp_init(&ctx[0],8);ff_hevc_dsp_init(&ctx[1],10);
    enum {stride=128+AV_INPUT_BUFFER_PADDING_SIZE};
    unsigned id,depth,type,band,edge;int rc;
    while((rc=scanf("%u",&id))==1){
        if(scanf("%u%u%u%u",&depth,&type,&band,&edge)!=4||
           (depth!=8&&depth!=10)||type<1||type>2||band>31||edge>3)return 2;
        int16_t offsets[5]={0};
        for(unsigned k=1;k<5;++k){int v;if(scanf("%d",&v)!=1||v< -31||v>31)return 2;offsets[k]=(int16_t)v;}
        _Alignas(64) uint8_t a[stride*10]={0},d[64];
        _Alignas(64) uint16_t b[stride/2*10]={0},e[64];
        for(unsigned y=0;y<10;++y)for(unsigned x=0;x<10;++x){
            int v;if(scanf("%d",&v)!=1||v<0||v>=(1<<depth))return 2;
            a[y*stride+x]=(uint8_t)v;b[y*(stride/2)+x]=(uint16_t)v;
        }
        int step=depth==8?1:2;
        uint8_t* src=step==1?a+stride+1:(uint8_t*)(b+stride/2+1);
        uint8_t* dst=step==1?d:(uint8_t*)e;
        HEVCDSPContext* c=&ctx[depth==10];
        if(type==1)c->sao_band_filter[0](dst,src,8*step,stride,offsets,band,8,8);
        else c->sao_edge_filter[0](dst,src,8*step,offsets,edge,8,8);
        printf("%u",id);
        for(unsigned i=0;i<64;++i)printf(" %u",(unsigned)(step==1?d[i]:e[i]));
        putchar('\n');
    }
    return rc==EOF?0:2;
}
