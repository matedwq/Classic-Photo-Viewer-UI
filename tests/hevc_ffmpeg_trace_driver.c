/* Test-only decoder driver, linked only with the pinned external FFmpeg build. */
#include <stdio.h>
#include <stdlib.h>
#include <libavcodec/avcodec.h>
#include <libavutil/error.h>
#include <libavutil/frame.h>
#include <libavutil/pixdesc.h>
#include <string.h>
static int dump_planes,dump_color,dump_binary;
static void u32(unsigned v){for(unsigned i=0;i<4;++i)putchar((v>>(8*i))&255);}
static int print_planes(const AVFrame *f){
    const AVPixFmtDescriptor *d=av_pix_fmt_desc_get(f->format);
    if(!d||(d->flags&AV_PIX_FMT_FLAG_BE)||(d->nb_components!=1&&d->nb_components!=3))return AVERROR_INVALIDDATA;
    if(d->nb_components==3&&(d->log2_chroma_w!=1||d->log2_chroma_h!=1))return AVERROR_INVALIDDATA;
    if(dump_binary){if(d->nb_components!=3)return AVERROR_INVALIDDATA;fwrite("YUV1",1,4,stdout);u32(d->comp[0].depth);u32(3);}
    if(dump_color)printf("COLOR %d %d %d %d %d %d\n",f->colorspace,f->color_range,f->chroma_location,f->color_primaries,f->color_trc,d->comp[0].depth);
    for(int c=0;c<d->nb_components;++c){
        int depth=d->comp[c].depth,step=d->comp[c].step;
        int w=c?(f->width+1)/2:f->width,h=c?(f->height+1)/2:f->height;
        if((depth!=8&&depth!=10)||step!=(depth>8?2:1)||d->comp[c].plane!=c||
            d->comp[c].offset||d->comp[c].shift||!f->data[c]||f->linesize[c]<w*step)return AVERROR_INVALIDDATA;
        if(dump_binary){u32(w);u32(h);}else printf("PLANE %d %d %d",c,w,h);
        for(int y=0;y<h;++y)for(int x=0;x<w;++x){
            const uint8_t *v=f->data[c]+(ptrdiff_t)y*f->linesize[c]+x*step;
            unsigned sample=v[0];if(step==2)sample|=(unsigned)v[1]<<8;
            if(sample>=(1u<<depth))return AVERROR_INVALIDDATA;
            if(dump_binary){putchar(sample&255);putchar(sample>>8);}else printf(" %u",sample);
        }
        if(!dump_binary)putchar('\n');
    }
    return 0;
}
static int receive(AVCodecContext *c, AVFrame *f, int *frames){
    int err;
    while((err=avcodec_receive_frame(c,f))>=0){
        if((f->flags&AV_FRAME_FLAG_CORRUPT)||f->decode_error_flags)return AVERROR_INVALIDDATA;
        if(dump_planes&&(err=print_planes(f))<0)return err;
        ++*frames;av_frame_unref(f);
    }
    return err==AVERROR(EAGAIN)||err==AVERROR_EOF?0:err;
}
int main(int argc,char **argv){
    if(argc!=2&&(argc!=3||(strcmp(argv[2],"planes")&&strcmp(argv[2],"cropped")&&strcmp(argv[2],"color")&&strcmp(argv[2],"cropped-binary"))))return 2;
    dump_planes=argc==3;dump_color=dump_planes&&!strcmp(argv[2],"color");dump_binary=dump_planes&&!strcmp(argv[2],"cropped-binary");
    FILE *in=fopen(argv[1],"rb");if(!in)return 2;
    if(fseek(in,0,SEEK_END))return 2;
    long n=ftell(in);if(n<=0||n>64*1024*1024||fseek(in,0,SEEK_SET))return 2;
    const AVCodec *codec=avcodec_find_decoder(AV_CODEC_ID_HEVC);
    AVCodecContext *c=codec?avcodec_alloc_context3(codec):NULL;
    AVPacket *p=av_packet_alloc();AVFrame *f=av_frame_alloc();
    if(!c||!p||!f||av_new_packet(p,(int)n)<0)return 2;
    if(fread(p->data,1,(size_t)n,in)!=(size_t)n)return 2;
    fclose(in);c->thread_count=1;c->thread_type=0;c->err_recognition=AV_EF_EXPLODE|AV_EF_BITSTREAM;
    if(dump_planes){
        c->apply_cropping=strcmp(argv[2],"planes")!=0;
        if(c->apply_cropping)c->flags|=AV_CODEC_FLAG_UNALIGNED;
    }
    int frames=0,err=avcodec_open2(c,codec,NULL);
    if(err>=0)err=avcodec_send_packet(c,p);
    if(err>=0)err=receive(c,f,&frames);
    if(err>=0)err=avcodec_send_packet(c,NULL);
    if(err>=0)err=receive(c,f,&frames);
    if(err<0){char msg[AV_ERROR_MAX_STRING_SIZE];av_strerror(err,msg,sizeof(msg));fprintf(stderr,"reference error: %s\n",msg);}
    av_packet_free(&p);av_frame_free(&f);avcodec_free_context(&c);
    if(err<0||frames!=1)return 1;
    if(!dump_binary)printf("FRAMES %d\n",frames);return ferror(stdout)?1:0;
}
