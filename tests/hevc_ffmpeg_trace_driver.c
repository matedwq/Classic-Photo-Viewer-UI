/* Test-only decoder driver, linked only with the pinned external FFmpeg build. */
#include <stdio.h>
#include <stdlib.h>
#include <libavcodec/avcodec.h>
#include <libavutil/error.h>
#include <libavutil/frame.h>
static int receive(AVCodecContext *c, AVFrame *f, int *frames){
    int err;
    while((err=avcodec_receive_frame(c,f))>=0){
        if((f->flags&AV_FRAME_FLAG_CORRUPT)||f->decode_error_flags)return AVERROR_INVALIDDATA;
        ++*frames;av_frame_unref(f);
    }
    return err==AVERROR(EAGAIN)||err==AVERROR_EOF?0:err;
}
int main(int argc,char **argv){
    if(argc!=2)return 2;
    FILE *in=fopen(argv[1],"rb");if(!in)return 2;
    if(fseek(in,0,SEEK_END))return 2;
    long n=ftell(in);if(n<=0||n>64*1024*1024||fseek(in,0,SEEK_SET))return 2;
    const AVCodec *codec=avcodec_find_decoder(AV_CODEC_ID_HEVC);
    AVCodecContext *c=codec?avcodec_alloc_context3(codec):NULL;
    AVPacket *p=av_packet_alloc();AVFrame *f=av_frame_alloc();
    if(!c||!p||!f||av_new_packet(p,(int)n)<0)return 2;
    if(fread(p->data,1,(size_t)n,in)!=(size_t)n)return 2;
    fclose(in);c->thread_count=1;c->thread_type=0;c->err_recognition=AV_EF_EXPLODE|AV_EF_BITSTREAM;
    int frames=0,err=avcodec_open2(c,codec,NULL);
    if(err>=0)err=avcodec_send_packet(c,p);
    if(err>=0)err=receive(c,f,&frames);
    if(err>=0)err=avcodec_send_packet(c,NULL);
    if(err>=0)err=receive(c,f,&frames);
    if(err<0){char msg[AV_ERROR_MAX_STRING_SIZE];av_strerror(err,msg,sizeof(msg));fprintf(stderr,"reference error: %s\n",msg);}
    av_packet_free(&p);av_frame_free(&f);avcodec_free_context(&c);
    if(err<0||frames!=1)return 1;
    printf("FRAMES %d\n",frames);return 0;
}
