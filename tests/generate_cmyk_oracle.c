/* Optional test-only generator, libjpeg. Run in a scratch directory.
   Reference: Pillow 12.3.0 Image.open(...).convert("RGB").tobytes(). */
#include <stdio.h>
#include <jpeglib.h>
#include <stdlib.h>
int main(void){
    for(int i=0;i<4;i++){
        int w=13+i*2,h=9+i*2;struct jpeg_compress_struct c;struct jpeg_error_mgr e;
        char path[32];snprintf(path,sizeof(path),"%d.jpg",i);FILE* f=fopen(path,"wb");if(!f)return 1;
        c.err=jpeg_std_error(&e);jpeg_create_compress(&c);jpeg_stdio_dest(&c,f);
        c.image_width=w;c.image_height=h;c.input_components=4;c.in_color_space=JCS_CMYK;
        jpeg_set_defaults(&c);jpeg_set_colorspace(&c,i<2?JCS_CMYK:JCS_YCCK);
        for(int k=0;k<4;k++)c.comp_info[k].h_samp_factor=c.comp_info[k].v_samp_factor=1;
        if(i==3){c.comp_info[0].h_samp_factor=c.comp_info[0].v_samp_factor=c.comp_info[3].h_samp_factor=c.comp_info[3].v_samp_factor=2;}
        jpeg_set_quality(&c,85,TRUE);c.optimize_coding=TRUE;if(i%2)jpeg_simple_progression(&c);if(i==3)c.restart_interval=2;
        jpeg_start_compress(&c,TRUE);unsigned char row[256];
        while(c.next_scanline<c.image_height){
            unsigned y=c.next_scanline;
            for(int x=0;x<w;x++){row[x*4]=40+5*x+2*y;row[x*4+1]=220-3*x-4*y;row[x*4+2]=75+2*x+5*y;row[x*4+3]=180-2*x+3*y;}
            JSAMPROW p=row;jpeg_write_scanlines(&c,&p,1);
        }
        jpeg_finish_compress(&c);jpeg_destroy_compress(&c);fclose(f);
    }
    return 0;
}
