#!/usr/bin/env python3
"""Strict residual and dequantization qualification against pinned dav1d traces.
Preserve mismatch diagnostics but fail CI on any divergence or incomplete tile.
Only the test build tree contains the external decoder or instrumentation.
"""
import hashlib
import json
import os
import random
import re
from pathlib import Path
import shutil
import struct
import subprocess
import sys

PIN = "12da134eb39c7889724a90286e8383312cc62d0e"
URL = "https://github.com/videolan/dav1d.git"

def require(ok, why):
    if not ok:
        raise RuntimeError(why)

def run(args, *, cwd=None, env=None, timeout=180, check=True):
    p = subprocess.run([str(a) for a in args], cwd=cwd, env=env,
                       capture_output=True, timeout=timeout)
    if check and p.returncode:
        raise RuntimeError(f"{args}: {p.returncode}:\n"
                           f"stdout:\n{p.stdout.decode(errors='replace')[-12000:]}\n"
                           f"stderr:\n{p.stderr.decode(errors='replace')[-12000:]}")
    return p

def digest(data):
    return hashlib.sha256(data).hexdigest()

def patch(src):
    path = src / "src/recon_tmpl.c"
    s = path.read_text()
    def replace(old, new, count=1):
        nonlocal s
        require(s.count(old) == count, f"pinned source hook mismatch ({count}): {old}")
        s = s.replace(old, new)
    anchor = "static int decode_coefs(Dav1dTaskContext *const t,"
    helper = """/* Test-only CPV coefficient trace, column-major dav1d to AV1 raster. */
static void cpv_trace(const Dav1dTaskContext *const t, const int plane,
                      const TxfmInfo *const dim, const int type, const int eob,
                      const int *const values, const char *const kind) {
    const int sx = plane && t->f->cur.p.layout != DAV1D_PIXEL_LAYOUT_I444;
    const int sy = plane && t->f->cur.p.layout == DAV1D_PIXEL_LAYOUT_I420;
    const int w = dim->w * 4, h = dim->h * 4;
    const int cw = imin(w, 32), ch = imin(h, 32);
    printf("%s %d %d %d %d %d %d %d", kind, plane, t->by >> sy, t->bx >> sx,
           w, h, type == WHT_WHT ? DCT_DCT : type, eob);
    for (int y = 0; y < ch; y++)
        for (int x = 0; x < cw; x++)
            printf(" %d", values[x * ch + y]);
    putchar('\\n');
}

"""
    replace(anchor, helper + anchor)
    anchor = "    const int tx_ctx = t_dim->ctx * 2 + chroma;"
    replace(anchor, anchor + "\n    int cpv_values[1024] = {0}, cpv_dq[1024] = {0};")
    anchor = "        return -1;\n    }\n\n    // transform type"
    replace(anchor, "        cpv_trace(t, plane, t_dim, DCT_DCT, 0, cpv_values, \"TX\");\n        cpv_trace(t, plane, t_dim, DCT_DCT, 0, cpv_dq, \"DQ\");\n" + anchor)
    anchor = "        cf[0] = (coef) apply_sign_bool(dc_dq, dc_sign);"
    replace(anchor, "        cpv_values[0] = dc_sign ? -(int)dc_tok : (int)dc_tok;\n" + anchor + "\n        cpv_dq[0] = (int)cf[0];", 2)
    anchor = "                cf[rc] = (coef) apply_sign_bool(dq_sat, sign);"
    replace(anchor, "                cpv_values[rc] = sign ? -(int)tok : (int)tok;\n" + anchor + "\n                cpv_dq[rc] = (int)cf[rc];")
    anchor = "                cf[rc] = (coef) apply_sign_bool(dq, sign);"
    replace(anchor, "                cpv_values[rc] = sign ? -(int)tok : (int)tok;\n" + anchor + "\n                cpv_dq[rc] = (int)cf[rc];")
    anchor = "    return eob;\n}"
    replace(anchor, "    cpv_trace(t, plane, t_dim, *txtp, eob + 1, cpv_values, \"TX\");\n    cpv_trace(t, plane, t_dim, *txtp, eob + 1, cpv_dq, \"DQ\");\n" + anchor)
    anchor = '    if (DEBUG_BLOCK_INFO) {\n        printf("Post-pal[pl=%d,sz=%d,cache_size=%d,used_cache=%d]: r=%d, cache=",'
    replace(anchor, """    printf("PAL %d %d %d %d %d %d", pl, t->by, t->bx, pal_sz, n_cache, n_used_cache);
    for (int j = 0; j < pal_sz; j++) printf(" %u", (unsigned)pal[j]);
    putchar('\\n');
""" + anchor)
    anchor = '    if (DEBUG_BLOCK_INFO) {\n        printf("Post-pal[pl=2]: r=%d ", ts->msac.rng);'
    replace(anchor, """    printf("PAL 2 %d %d %d 0 0", t->by, t->bx, b->pal_sz[1]);
    for (int j = 0; j < b->pal_sz[1]; j++) printf(" %u", (unsigned)pal[j]);
    putchar('\\n');
""" + anchor)
    anchor = "                    dsp->ipred.intra_pred[m](dst, f->cur.stride[0], edge,"
    replace(anchor, """                    printf("PE 0 %d %d %d %d %d %d %d %d %d %d %d\\n",
                           t->by, t->bx, t_dim->w * 4, t_dim->h * 4,
                           !!(edge_flags & EDGE_I444_TOP_HAS_RIGHT),
                           !!(edge_flags & EDGE_I444_LEFT_HAS_BOTTOM),
                           t->by > ts->tiling.row_start, t->bx > ts->tiling.col_start,
                           !!(intra_flags & ANGLE_SMOOTH_EDGE_FLAG), !!intra_edge_filter_flag, !!b->skip);
""" + anchor)
    anchor = "                        angle |= intra_edge_filter_flag;\n                        dsp->ipred.intra_pred[m](dst, stride, edge,"
    replace(anchor, """                        printf("PE %d %d %d %d %d %d %d %d %d %d %d %d\\n",
                               pl + 1, ypos, xpos, uv_t_dim->w * 4, uv_t_dim->h * 4,
                               !!(edge_flags & EDGE_I444_TOP_HAS_RIGHT),
                               !!(edge_flags & EDGE_I444_LEFT_HAS_BOTTOM),
                               ypos > ystart, xpos > xstart,
                               !!sm_uv_fl, !!intra_edge_filter_flag, !!b->skip);
""" + anchor)
    anchor = """                    dsp->ipred.intra_pred[m](dst, f->cur.stride[0], edge,
                                             t_dim->w * 4, t_dim->h * 4,
                                             angle | intra_flags,
                                             4 * f->bw - 4 * t->bx,
                                             4 * f->bh - 4 * t->by
                                             HIGHBD_CALL_SUFFIX);"""
    replace(anchor, anchor + """
                    if (m == FILTER_PRED) {
                        const int w = t_dim->w * 4, h = t_dim->h * 4;
                        const int ht = t->by > ts->tiling.row_start;
                        const int hl = t->bx > ts->tiling.col_start;
                        const int aw = imin(w, 4 * (ts->tiling.col_end - t->bx));
                        const int ah = imin(h, 4 * (ts->tiling.row_end - t->by));
                        const ptrdiff_t ps = PXSTRIDE(f->cur.stride[0]);
                        const pixel *raw_top = ht ? (top_sb_edge ? top_sb_edge + 4 * t->bx : dst - ps) : NULL;
                        printf("FI %d %d %d %d %d\\n", t->by, t->bx, w, h, angle & 511);
                        printf("FR %d %d %d %d %d %d %d %d %d %d %d %u",
                               t->by, t->bx, BITDEPTH == 8 ? 8 : f->cur.p.bpc,
                               w, h, angle & 511, ht, hl, aw, ah, ht && !!top_sb_edge,
                               (unsigned)(ht && hl ? raw_top[-1] : 0));
                        if (ht) for (int i = 0; i < aw; i++) printf(" %u", (unsigned)raw_top[i]);
                        if (hl) for (int i = 0; i < ah; i++) printf(" %u", (unsigned)dst[i * ps - 1]);
                        for (int j = 0; j < h; j++)
                            for (int i = 0; i < w; i++) printf(" %u", (unsigned)dst[j * ps + i]);
                        putchar(10);
                    }
""")
    anchor = """                    dsp->ipred.cfl_pred[m](uv_dst[pl], stride, edge,
                                           uv_t_dim->w * 4,
                                           uv_t_dim->h * 4,
                                           ac, b->cfl_alpha[pl]
                                           HIGHBD_CALL_SUFFIX);"""
    replace(anchor, anchor+"""
                    {
                        const int w=uv_t_dim->w*4,h=uv_t_dim->h*4;
                        const int vw=(furthest_r>>ss_hor)*4,vh=(furthest_b>>ss_ver)*4;
                        const int aw=imin(w,( (ts->tiling.col_end>>ss_hor)-xpos)*4);
                        const int ah=imin(h,( (ts->tiling.row_end>>ss_ver)-ypos)*4);
                        const int ht=ypos>ystart,hl=xpos>xstart;
                        const ptrdiff_t ys=PXSTRIDE(f->cur.stride[0]),us=PXSTRIDE(stride);
                        const pixel *raw_top=ht?(top_sb_edge?top_sb_edge+4*xpos:uv_dst[pl]-us):NULL;
                        printf("CF %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d\\n",
                               pl+1,t->by,t->bx,BITDEPTH==8?8:f->cur.p.bpc,ss_hor,ss_ver,
                               w,h,vw,vh,aw,ah,b->cfl_alpha[pl],bw4,bh4,w4,h4,t_dim->w*4,t_dim->h*4,ht,hl,ht&&!!top_sb_edge);
                        printf("CR %d %d %d",pl+1,t->by,t->bx);
                        for(int j=0;j<(vh<<ss_ver);j++)for(int i=0;i<(vw<<ss_hor);i++)
                            printf(" %u",(unsigned)y_src[j*ys+i]);
                        if(ht)for(int i=0;i<aw;i++)printf(" %u",(unsigned)raw_top[i]);
                        if(hl)for(int j=0;j<ah;j++)printf(" %u",(unsigned)uv_dst[pl][j*us-1]);
                        for(int i=0;i<w*h;i++)printf(" %d",(int)ac[i]);
                        for(int j=0;j<h;j++)for(int i=0;i<w;i++)printf(" %u",(unsigned)uv_dst[pl][j*us+i]);
                        putchar(10);
                    }
""")
    anchor = """                f->dsp->ipred.pal_pred(dst, f->cur.stride[0], pal,
                                       pal_idx, bw4 * 4, bh4 * 4);"""
    replace(anchor, anchor+"""
                printf("PP 0 %d %d %d %d %d", t->by, t->bx, BITDEPTH == 8 ? 8 : f->cur.p.bpc, bw4*4, bh4*4);
                for(int yy=0;yy<bh4*4;yy++) for(int xx=0;xx<bw4*4;xx++)
                    printf(" %u",(unsigned)dst[yy*PXSTRIDE(f->cur.stride[0])+xx]);
                putchar(10);
""")
    anchor = """                f->dsp->ipred.pal_pred(((pixel *) f->cur.data[2]) + uv_dstoff,
                                       f->cur.stride[1], pal[2],
                                       pal_idx, cbw4 * 4, cbh4 * 4);"""
    replace(anchor, anchor+"""
                for(int pl=1;pl<=2;pl++){
                    const pixel *pred=((pixel *)f->cur.data[pl])+uv_dstoff;
                    printf("PP %d %d %d %d %d %d",pl,t->by,t->bx,BITDEPTH == 8 ? 8 : f->cur.p.bpc,cbw4*4,cbh4*4);
                    for(int yy=0;yy<cbh4*4;yy++) for(int xx=0;xx<cbw4*4;xx++)
                        printf(" %u",(unsigned)pred[yy*PXSTRIDE(f->cur.stride[1])+xx]);
                    putchar(10);
                }
""")
    # Capture the actual scalar MC source immediately before prediction and
    # actual destination immediately after it, before residual addition.
    anchor = """            f->dsp->mc.mc[filter_2d](dst8, dst_stride, ref, ref_stride, bw4 * h_mul,
                                     bh4 * v_mul, mx << !ss_hor, my << !ss_ver
                                     HIGHBD_CALL_SUFFIX);"""
    replace(anchor, """            const int cpv_ib = refp->p.data[0] == f->cur.data[0] &&
                IS_KEY_OR_INTRA(f->frame_hdr) && filter_2d == FILTER_2D_BILINEAR;
            const int cpv_w=bw4*h_mul,cpv_h=bh4*v_mul;
            if(cpv_ib){
                printf("IB %d %d %d %d %d %d %d %d %d %d %d %d %d %d",
                       pl,t->by,t->bx,BITDEPTH==8?8:f->cur.p.bpc,ss_hor,ss_ver,
                       bx*h_mul,by*v_mul,cpv_w,cpv_h,dx,dy,!!mx,!!my);
                putchar(10);
                printf("IS %d %d %d",pl,t->by,t->bx);
                for(int j=0;j<cpv_h+!!my;j++)for(int i=0;i<cpv_w+!!mx;i++)
                    printf(" %u",(unsigned)ref[j*PXSTRIDE(ref_stride)+i]);
                putchar(10);
            }
""" + anchor + """
            if(cpv_ib){
                printf("IP %d %d %d",pl,t->by,t->bx);
                for(int j=0;j<cpv_h;j++)for(int i=0;i<cpv_w;i++)
                    printf(" %u",(unsigned)dst8[j*PXSTRIDE(dst_stride)+i]);
                putchar(10);
            }
""")
    # Test-only pre-loop-filter reconstructed leaf samples. Observe after
    # residual addition (including skip), before returning to the tile walker.
    anchor = "void bytefn(dav1d_recon_b_intra)(Dav1dTaskContext *const t, const enum BlockSize bs,"
    replace(anchor, """static void cpv_recon_leaf(const Dav1dTaskContext *const t,
                           const int w4,const int h4,const int chroma){
    const Dav1dFrameContext *const f=t->f;
    for(int pl=0;pl<(chroma?3:1);pl++){
        const int sx=pl&&f->cur.p.layout!=DAV1D_PIXEL_LAYOUT_I444;
        const int sy=pl&&f->cur.p.layout==DAV1D_PIXEL_LAYOUT_I420;
        const int w=4*((w4+sx)>>sx),h=4*((h4+sy)>>sy);
        const ptrdiff_t stride=PXSTRIDE(f->cur.stride[!!pl]);
        const pixel *src=(const pixel *)f->cur.data[pl]+4*((t->by>>sy)*stride+(t->bx>>sx));
        printf("PX %d %d %d %d %d",pl,t->by,t->bx,w,h);
        for(int y=0;y<h;y++)for(int x=0;x<w;x++)printf(" %u",(unsigned)src[y*stride+x]);
        putchar(10);
    }
}

""" + anchor)
    anchor = "    }\n}\n\nint bytefn(dav1d_recon_b_inter)"
    replace(anchor, "    }\n    cpv_recon_leaf(t,w4,h4,has_chroma);\n}\n\nint bytefn(dav1d_recon_b_inter)")
    anchor = "        return 0;\n    }\n\n    const TxfmInfo *const uvtx = &dav1d_txfm_dimensions[b->uvtx];"
    replace(anchor, "        if(IS_KEY_OR_INTRA(f->frame_hdr))cpv_recon_leaf(t,w4,h4,has_chroma);\n"+anchor)
    anchor = "    return 0;\n}\n\nvoid bytefn(dav1d_filter_sbrow_deblock_cols)"
    replace(anchor, "    if(IS_KEY_OR_INTRA(f->frame_hdr))cpv_recon_leaf(t,w4,h4,has_chroma);\n"+anchor)
    path.write_text(s)
    recon_hash = digest(path.read_bytes())
    path = src / "src/decode.c"
    s = path.read_text()
    anchor = "    t->c->pal_dsp.pal_idx_finish(pal_idx, pal_tmp, bw4 * 4, bh4 * 4,"
    replace(anchor, """    printf("MAP %d %d %d %d %d", pl, t->by, t->bx, w4 * 4, h4 * 4);
    for (int y = 0; y < h4 * 4; y++)
        for (int x = 0; x < w4 * 4; x++)
            printf(" %u", (unsigned)pal_tmp[y * stride + x]);
    putchar('\\n');
""" + anchor)
    # Independent block modes, actual selected displacement and skip.
    anchor = "        // reconstruction\n        if (t->frame_thread.pass == 1) {\n            f->bd_fn.read_coef_blocks(t, bs, b);\n        } else {\n            f->bd_fn.recon_b_intra(t, bs, intra_edge_flags, b);"
    replace(anchor, """        printf("BLOCK %d %d %d %d %d 0 0 0", t->by, t->bx, bw4, bh4, b->skip);
        putchar('\\n');
        printf("EDGE %d %d %u\\n", t->by, t->bx, (unsigned)intra_edge_flags);
""" + anchor)
    anchor = "        read_vartx_tree(t, b, bs, bx4, by4);\n\n        // reconstruction\n        if (t->frame_thread.pass == 1) {\n            f->bd_fn.read_coef_blocks(t, bs, b);\n            b->filter2d = FILTER_2D_BILINEAR;"
    replace(anchor, """        printf("BLOCK %d %d %d %d %d 1 %d %d", t->by, t->bx, bw4, bh4, b->skip, b->mv[0].y, b->mv[0].x);
        putchar('\\n');
        printf("EDGE %d %d %u\\n", t->by, t->bx, (unsigned)intra_edge_flags);
""" + anchor)
    # Active superres has a separate entropy dispatch. Its x is already
    # a restoration-unit column (unlike the ordinary branch's pixel x).
    # Observe the same actual decoded fields without modifying the decoder.
    anchor="                    read_restoration_info(t, lr, p, frame_type);\n                }\n            } else {"
    replace(anchor,r"""
                    read_restoration_info(t, lr, p, frame_type);
                    const int cpv_type=lr->type==DAV1D_RESTORATION_NONE?0:lr->type==DAV1D_RESTORATION_WIENER?1:2;
                    printf("RU %d %d %d %d",p,y/unit_size,x,cpv_type);
                    for(int k=0;k<3;k++)printf(" %d",cpv_type==1?lr->filter_v[k]:0);
                    for(int k=0;k<3;k++)printf(" %d",cpv_type==1?lr->filter_h[k]:0);
                    putchar(10);
                    if(cpv_type==2)printf("SU %d %d %d %d %d %d\n",p,y/unit_size,x,
                        lr->type-DAV1D_RESTORATION_SGRPROJ,lr->sgr_weights[0],lr->sgr_weights[1]);
                }
            } else {""")
    # Actual decoded unit selection and Wiener coefficients, not a second parser.
    anchor="                read_restoration_info(t, lr, p, frame_type);\n            }\n        }\n        if (decode_sb"
    replace(anchor,r"""
                read_restoration_info(t, lr, p, frame_type);
                const int cpv_type=lr->type==DAV1D_RESTORATION_NONE?0:lr->type==DAV1D_RESTORATION_WIENER?1:2;
                printf("RU %d %d %d %d",p,y/unit_size,x/unit_size,cpv_type);
                for(int k=0;k<3;k++)printf(" %d",cpv_type==1?lr->filter_v[k]:0);
                for(int k=0;k<3;k++)printf(" %d",cpv_type==1?lr->filter_h[k]:0);
                putchar(10);
                if(cpv_type==2)printf("SU %d %d %d %d %d %d\n",p,y/unit_size,x/unit_size,
                    lr->type-DAV1D_RESTORATION_SGRPROJ,lr->sgr_weights[0],lr->sgr_weights[1]);
            }
        }
        if (decode_sb""")
    path.write_text(s)
    decode_hash = digest(path.read_bytes())
    # Observe the actual inverse-transform output, BEFORE prediction addition
    # and pixel clipping. No substitute transform calculation in the oracle.
    path = src / "src/itx_tmpl.c"
    s = path.read_text()
    anchor = "#include <stdint.h>"
    replace(anchor, anchor + "\n#include <stdio.h>")
    anchor = "        for (int y = 0; y < h; y++, dst += PXSTRIDE(stride))"
    replace(anchor, """        if (w == 4 && h == 4) {
            printf("R4 0");
            for (int i = 0; i < 16; i++) printf(" %d", dc);
            putchar('\\n');
        } else if ((w == 8 && h == 8) || (w == 4 && h == 8) || (w == 8 && h == 4)) {
            printf("R8");
            for (int i = 0; i < w*h; i++) printf(" %d", dc);
            putchar('\\n');
        } else if ((w == 16 && (h == 4 || h == 8 || h == 16)) ||
                       (h == 16 && (w == 4 || w == 8))) {
            printf("R16");
            for (int i = 0; i < w*h; i++) printf(" %d", dc);
            putchar('\\n');
        } else if ((w == 32 && (h == 8 || h == 16 || h == 32)) ||
                       (h == 32 && (w == 8 || w == 16))) {
            printf("R32");
            for (int i = 0; i < w*h; i++) printf(" %d", dc);
            putchar('\\n');
        } else if (w == 64 || h == 64) {
            printf("R64");
            for (int i = 0; i < w*h; i++) printf(" %d", dc);
            putchar('\\n');
        }
""" + anchor)
    anchor = "    c = tmp;\n    for (int y = 0; y < h; y++, dst += PXSTRIDE(stride))"
    replace(anchor, """    if (w == 4 && h == 4) {
        printf("R4 0");
        for (int i = 0; i < 16; i++) printf(" %d", (tmp[i] + 8) >> 4);
        putchar('\\n');
    } else if ((w == 8 && h == 8) || (w == 4 && h == 8) || (w == 8 && h == 4)) {
        printf("R8");
        for (int i = 0; i < w*h; i++) printf(" %d", (tmp[i] + 8) >> 4);
        putchar('\\n');
    } else if ((w == 16 && (h == 4 || h == 8 || h == 16)) ||
                   (h == 16 && (w == 4 || w == 8))) {
        printf("R16");
        for (int i = 0; i < w*h; i++) printf(" %d", (tmp[i] + 8) >> 4);
        putchar('\\n');
    } else if ((w == 32 && (h == 8 || h == 16 || h == 32)) ||
                   (h == 32 && (w == 8 || w == 16))) {
        printf("R32");
        for (int i = 0; i < w*h; i++) printf(" %d", (tmp[i] + 8) >> 4);
        putchar('\\n');
    } else if (w == 64 || h == 64) {
        printf("R64");
        for (int i = 0; i < w*h; i++) printf(" %d", (tmp[i] + 8) >> 4);
        putchar('\\n');
    }
""" + anchor)
    anchor = "    c = tmp;\n    for (int y = 0; y < 4; y++, dst += PXSTRIDE(stride))"
    replace(anchor, """    printf("R4 1");
    for (int i = 0; i < 16; i++) printf(" %d", tmp[i]);
    putchar('\\n');
""" + anchor)
    s += """
/* CPV test-only direct invocation of the real scalar inverse DSP.
 * The R4/R8/R16/R32/R64 hooks above emit actual pre-add residuals.
 * Full EOB deliberately exercises all coded coefficients, even zeros.
 */
/* dav1d enables -Werror=missing-prototypes. Keep explicit declarations
 * for the test-only external entry points before their definitions.
 */
#if BITDEPTH == 8
int cpv_inverse_case_8(int depth, int w, int h, int type, int loss,
                       const int32_t *values);
int cpv_inverse_case_8(int depth, int w, int h, int type, int loss,
                       const int32_t *values) {
    if (depth != 8) return 1;
#else
int cpv_inverse_case_16(int depth, int w, int h, int type, int loss,
                        const int32_t *values);
int cpv_inverse_case_16(int depth, int w, int h, int type, int loss,
                        const int32_t *values) {
    if (depth != 10 && depth != 12) return 1;
#endif
    int tx = -1;
    for (int i = 0; i < N_RECT_TX_SIZES; ++i)
        if (dav1d_txfm_dimensions[i].w * 4 == w &&
            dav1d_txfm_dimensions[i].h * 4 == h) tx = i;
    if (tx < 0 || type < 0 || type >= 16 || (loss && (w != 4 || h != 4 || type)))
        return 2;
    Dav1dInvTxfmDSPContext dsp = {0};
    bitfn(dav1d_itx_dsp_init)(&dsp, depth);
    const int t = loss ? WHT_WHT : type;
    if (!dsp.itxfm_add[tx][t]) return 3;
    const int cw = imin(w,32), ch = imin(h,32);
    coef coeff[1024] = {0};
    pixel dst[4096] = {0};
    for (int y = 0; y < ch; ++y)
        for (int x = 0; x < cw; ++x)
            coeff[x * ch + y] = (coef)values[y * cw + x];
#if BITDEPTH == 8
    dsp.itxfm_add[tx][t](dst, w * sizeof(pixel), coeff, cw*ch-1);
#else
    dsp.itxfm_add[tx][t](dst, w * sizeof(pixel), coeff, cw*ch-1, (1 << depth)-1);
#endif
    return 0;
}
"""
    path.write_text(s)
    itx_hash=digest(path.read_bytes())
    path=src/"src/ipred_tmpl.c"
    s=path.read_text()
    s+="""
#include <stdio.h>
/* Test-only invocation of the real prepared-edge scalar prediction DSP. */
#if BITDEPTH == 8
int cpv_basic_pred_8(int depth,int w,int h,int mode,int corner,const int *top,const int *left);
int cpv_basic_pred_8(int depth,int w,int h,int mode,int corner,const int *top,const int *left) {
    if (depth != 8) return 1;
#else
int cpv_basic_pred_16(int depth,int w,int h,int mode,int corner,const int *top,const int *left);
int cpv_basic_pred_16(int depth,int w,int h,int mode,int corner,const int *top,const int *left) {
    if (depth != 10 && depth != 12) return 1;
#endif
    if (w<4 || w>64 || h<4 || h>64 || mode<0 || mode>=10) return 2;
    const int modes[10]={DC_PRED,TOP_DC_PRED,LEFT_DC_PRED,DC_128_PRED,
        VERT_PRED,HOR_PRED,PAETH_PRED,SMOOTH_PRED,SMOOTH_V_PRED,SMOOTH_H_PRED};
    Dav1dIntraPredDSPContext dsp={0};
    bitfn(dav1d_intra_pred_dsp_init)(&dsp);
    pixel edges[257]={0};
    pixel *tl=&edges[128];
    tl[0]=(pixel)corner;
    for(int i=0;i<w;i++)tl[i+1]=(pixel)top[i];
    for(int i=0;i<h;i++)tl[-i-1]=(pixel)left[i];
    /* Aligned output: the reference DC splat uses wide aligned stores. */
    _Alignas(16) pixel dst[64*64];
    memset(dst,0,sizeof(dst));
#if BITDEPTH == 8
    dsp.intra_pred[modes[mode]](dst,w*sizeof(pixel),tl,w,h,0,w,h);
#else
    dsp.intra_pred[modes[mode]](dst,w*sizeof(pixel),tl,w,h,0,w,h,(1<<depth)-1);
#endif
    printf("P");
    for(int i=0;i<w*h;i++)printf(" %u",(unsigned)dst[i]);
    putchar(10);
    return 0;
}
#if BITDEPTH == 8
int cpv_cfl_8(int,int,int,int,int,int,int,int,int,const int*,const int*,const int*);
int cpv_cfl_8(int d,int sx,int sy,int w,int h,int vw,int vh,int mode,int alpha,const int *y,const int *top,const int *left){
    if(d!=8)return 1;
#else
int cpv_cfl_16(int,int,int,int,int,int,int,int,int,const int*,const int*,const int*);
int cpv_cfl_16(int d,int sx,int sy,int w,int h,int vw,int vh,int mode,int alpha,const int *y,const int *top,const int *left){
    if(d!=10&&d!=12)return 1;
#endif
    Dav1dIntraPredDSPContext dsp={0};
    bitfn(dav1d_intra_pred_dsp_init)(&dsp);
    _Alignas(16) pixel luma[64*64],dst[32*32],edge[129]={0};
    _Alignas(16) int16_t ac[32*32];
    pixel *tl=&edge[64];
    for(int i=0;i<(vw<<sx)*(vh<<sy);i++)luma[i]=(pixel)y[i];
    for(int i=0;i<w;i++)tl[i+1]=(pixel)top[i];
    for(int i=0;i<h;i++)tl[-i-1]=(pixel)left[i];
    dsp.cfl_ac[sx?(sy?0:1):2](ac,luma,(vw<<sx)*sizeof(pixel),(w-vw)/4,(h-vh)/4,w,h);
    const int modes[4]={DC_128_PRED,TOP_DC_PRED,LEFT_DC_PRED,DC_PRED};
#if BITDEPTH == 8
    dsp.cfl_pred[modes[mode]](dst,w*sizeof(pixel),tl,w,h,ac,alpha);
#else
    dsp.cfl_pred[modes[mode]](dst,w*sizeof(pixel),tl,w,h,ac,alpha,(1<<d)-1);
#endif
    printf("C");
    for(int i=0;i<w*h;i++)printf(" %d",(int)ac[i]);
    for(int i=0;i<w*h;i++)printf(" %u",(unsigned)dst[i]);
    putchar(10);
    return 0;
}
#if BITDEPTH == 8
int cpv_palette_pred_8(int d,int w,int h,int n,const int *colors,const int *idx);
int cpv_palette_pred_8(int d,int w,int h,int n,const int *colors,const int *idx){
    if(d!=8)return 1;
#else
int cpv_palette_pred_16(int d,int w,int h,int n,const int *colors,const int *idx);
int cpv_palette_pred_16(int d,int w,int h,int n,const int *colors,const int *idx){
    if(d!=10&&d!=12)return 1;
#endif
    if(w<4||w>64||h<4||h>64||(w&1)||n<2||n>8)return 2;
    Dav1dIntraPredDSPContext dsp={0};
    bitfn(dav1d_intra_pred_dsp_init)(&dsp);
    pixel pal[8]={0};
    uint8_t packed[64*64/2];
    _Alignas(16) pixel dst[64*64];
    for(int i=0;i<n;i++)pal[i]=(pixel)colors[i];
    for(int i=0;i<w*h;i+=2)packed[i/2]=(uint8_t)(idx[i]|(idx[i+1]<<4));
    dsp.pal_pred(dst,w*sizeof(pixel),pal,packed,w,h);
    printf("P");
    for(int i=0;i<w*h;i++)printf(" %u",(unsigned)dst[i]);
    putchar(10);
    return 0;
}
#if BITDEPTH == 8
int cpv_filter_intra_8(int depth,int w,int h,int mode,int corner,const int *top,const int *left);
int cpv_filter_intra_8(int depth,int w,int h,int mode,int corner,const int *top,const int *left) {
    if (depth != 8) return 1;
#else
int cpv_filter_intra_16(int depth,int w,int h,int mode,int corner,const int *top,const int *left);
int cpv_filter_intra_16(int depth,int w,int h,int mode,int corner,const int *top,const int *left) {
    if (depth != 10 && depth != 12) return 1;
#endif
    if (w<4 || w>32 || h<4 || h>32 || mode<0 || mode>=5) return 2;
    Dav1dIntraPredDSPContext dsp={0};
    bitfn(dav1d_intra_pred_dsp_init)(&dsp);
    pixel edges[257]={0};
    pixel *tl=&edges[128];
    tl[0]=(pixel)corner;
    for(int i=0;i<w;i++)tl[i+1]=(pixel)top[i];
    for(int i=0;i<h;i++)tl[-i-1]=(pixel)left[i];
    /* Aligned output: the reference DC splat uses wide aligned stores. */
    _Alignas(16) pixel dst[64*64];
    memset(dst,0,sizeof(dst));
#if BITDEPTH == 8
    dsp.intra_pred[FILTER_PRED](dst,w*sizeof(pixel),tl,w,h,mode,w,h);
#else
    dsp.intra_pred[FILTER_PRED](dst,w*sizeof(pixel),tl,w,h,mode,w,h,(1<<depth)-1);
#endif
    printf("I");
    for(int i=0;i<w*h;i++)printf(" %u",(unsigned)dst[i]);
    putchar(10);
    return 0;
}
#if BITDEPTH == 8
int cpv_angle_pred_8(int depth,int w,int h,int angle,int corner,const int *top,const int *left);
int cpv_angle_pred_8(int depth,int w,int h,int angle,int corner,const int *top,const int *left) {
    if(depth!=8)return 1;
#else
int cpv_angle_pred_16(int depth,int w,int h,int angle,int corner,const int *top,const int *left);
int cpv_angle_pred_16(int depth,int w,int h,int angle,int corner,const int *top,const int *left) {
    if(depth!=10&&depth!=12)return 1;
#endif
    if(w<4||w>64||h<4||h>64||angle<36||angle>212)return 2;
    const int mode=angle<90?Z1_PRED:angle==90?VERT_PRED:
                   angle<180?Z2_PRED:angle==180?HOR_PRED:Z3_PRED;
    Dav1dIntraPredDSPContext dsp={0};
    bitfn(dav1d_intra_pred_dsp_init)(&dsp);
    pixel edges[257]={0};
    pixel *tl=&edges[128];
    tl[0]=(pixel)corner;
    const int ext=w<h?w:h;
    for(int i=0;i<w+ext;i++)tl[i+1]=(pixel)top[i];
    for(int i=0;i<h+ext;i++)tl[-i-1]=(pixel)left[i];
    _Alignas(16) pixel dst[64*64];
    memset(dst,0,sizeof(dst));
    /* Raw angle only: flags for edge filter and smooth neighbor disabled. */
#if BITDEPTH == 8
    dsp.intra_pred[mode](dst,w*sizeof(pixel),tl,w,h,angle,w,h);
#else
    dsp.intra_pred[mode](dst,w*sizeof(pixel),tl,w,h,angle,w,h,(1<<depth)-1);
#endif
    printf("A");
    for(int i=0;i<w*h;i++)printf(" %u",(unsigned)dst[i]);
    putchar(10);
    return 0;
}
#if BITDEPTH == 8
int cpv_filtered_pred_8(int depth,int w,int h,int angle,int corner,int smooth,int mw,int mh,const int *top,const int *left);
int cpv_filtered_pred_8(int depth,int w,int h,int angle,int corner,int smooth,int mw,int mh,const int *top,const int *left) {
    if(depth!=8)return 1;
#else
int cpv_filtered_pred_16(int depth,int w,int h,int angle,int corner,int smooth,int mw,int mh,const int *top,const int *left);
int cpv_filtered_pred_16(int depth,int w,int h,int angle,int corner,int smooth,int mw,int mh,const int *top,const int *left) {
    if(depth!=10&&depth!=12)return 1;
#endif
    if(w<4||w>64||h<4||h>64||angle<36||angle>212)return 2;
    const int mode=angle<90?Z1_PRED:angle==90?VERT_PRED:
                   angle<180?Z2_PRED:angle==180?HOR_PRED:Z3_PRED;
    Dav1dIntraPredDSPContext dsp={0};
    bitfn(dav1d_intra_pred_dsp_init)(&dsp);
    pixel edges[257]={0};
    pixel *tl=&edges[128];
    tl[0]=(pixel)corner;
    const int ext=w<h?w:h;
    for(int i=0;i<w+ext;i++)tl[i+1]=(pixel)top[i];
    for(int i=0;i<h+ext;i++)tl[-i-1]=(pixel)left[i];
    _Alignas(16) pixel dst[64*64];
    memset(dst,0,sizeof(dst));
    const int flags=angle | (smooth<<9) | (1<<10);
#if BITDEPTH == 8
    dsp.intra_pred[mode](dst,w*sizeof(pixel),tl,w,h,flags,mw,mh);
#else
    dsp.intra_pred[mode](dst,w*sizeof(pixel),tl,w,h,flags,mw,mh,(1<<depth)-1);
#endif
    printf("F");
    for(int i=0;i<w*h;i++)printf(" %u",(unsigned)dst[i]);
    putchar(10);
    return 0;
}
"""
    path.write_text(s)
    ipred_hash=digest(path.read_bytes())
    path=src/"src/ipred_prepare_tmpl.c"
    s=path.read_text()
    s+="""
#include <stdio.h>
/* Independent preparation from a synthetic reconstructed raster. */
#if BITDEPTH == 8
int cpv_edges_8(int d,int w,int h,int m,int delta,int ht,int hl,int tr,int bl,int filter,
                int aw,int ah,int c,const int *t,const int *l);
int cpv_edges_8(int d,int w,int h,int m,int delta,int ht,int hl,int tr,int bl,int filter,
                int aw,int ah,int c,const int *t,const int *l) {
    if(d!=8)return 1;
#else
int cpv_edges_16(int d,int w,int h,int m,int delta,int ht,int hl,int tr,int bl,int filter,
                 int aw,int ah,int c,const int *t,const int *l);
int cpv_edges_16(int d,int w,int h,int m,int delta,int ht,int hl,int tr,int bl,int filter,
                 int aw,int ah,int c,const int *t,const int *l) {
    if(d!=10&&d!=12)return 1;
#endif
    if(w<4||w>64||h<4||h>64||aw<4||aw>2*w||ah<4||ah>2*h||
       aw%4||ah%4||m<0||m>13)return 2;
    enum { STRIDE=144 };
    pixel raster[STRIDE*STRIDE]={0};
    pixel edges[257]={0};
    pixel *dst=&raster[4*STRIDE+4],*tl=&edges[128];
    dst[-STRIDE-1]=(pixel)c;
    for(int i=0;i<aw;i++)dst[-STRIDE+i]=(pixel)t[i];
    for(int i=0;i<ah;i++)dst[i*STRIDE-1]=(pixel)l[i];
    const enum EdgeFlags flags=(tr?EDGE_I444_TOP_HAS_RIGHT:0)|(bl?EDGE_I444_LEFT_HAS_BOTTOM:0);
    const int mode=bytefn(dav1d_prepare_intra_edges)(1,hl,1,ht,1+aw/4,1+ah/4,flags,
        dst,STRIDE*sizeof(pixel),NULL,(enum IntraPredMode)m,&delta,w/4,h/4,filter,tl
#if BITDEPTH == 16
        ,(1<<d)-1
#endif
    );
    printf("E %d %d %u",mode,delta,(unsigned)tl[0]);
    for(int i=1;i<=2*w;i++)printf(" %u",(unsigned)tl[i]);
    for(int i=1;i<=2*h;i++)printf(" %u",(unsigned)tl[-i]);
    putchar(10);
    return 0;
}
#include "src/ipred.h"
#if BITDEPTH == 8
int cpv_raster_pred_8(int d,int w,int h,int m,int delta,int k,int filter,int sm,unsigned seed);
int cpv_raster_pred_8(int d,int w,int h,int m,int delta,int k,int filter,int sm,unsigned seed) {
    if(d!=8)return 1;
#else
int cpv_raster_pred_16(int d,int w,int h,int m,int delta,int k,int filter,int sm,unsigned seed);
int cpv_raster_pred_16(int d,int w,int h,int m,int delta,int k,int filter,int sm,unsigned seed) {
    if(d!=10&&d!=12)return 1;
#endif
    if(w<4||w>64||h<4||h>64||m<0||m>13||k<0||k>7)return 2;
    enum { SIDE=144,STRIDE=152 };
    pixel raster[SIDE*STRIDE],saved[SIDE],edges[257]={0};
    for(int py=0;py<SIDE;py++)for(int px=0;px<SIDE;px++)
        raster[py*STRIDE+px]=(pixel)((px*73+py*151+px*py*17+seed*29)&((1u<<d)-1));
    const int x=k==0||k==1?4:8,y=k==0||k==2?4:8;
    for(int px=0;px<SIDE;px++)
        saved[px]=(pixel)((px*73+(y-1)*151+px*(y-1)*17+seed*29+53)&((1u<<d)-1));
    const int aw=k==5?imax(4,w/2):k==6?imin(2*w,w+4):2*w;
    const int ah=k==5?imax(4,h/2):k==6?imin(2*h,h+4):2*h;
    const int tr=k==4||k==6||k==7,bl=k==4||k==6;
    const enum EdgeFlags flags=(tr?EDGE_I444_TOP_HAS_RIGHT:0)|(bl?EDGE_I444_LEFT_HAS_BOTTOM:0);
    pixel *tl=&edges[128];
    const int mode=bytefn(dav1d_prepare_intra_edges)(x/4,x>4,y/4,y>4,
        (x+aw)/4,(y+ah)/4,flags,&raster[y*STRIDE+x],STRIDE*sizeof(pixel),
        k==7?saved:NULL,(enum IntraPredMode)m,&delta,w/4,h/4,filter,tl
#if BITDEPTH == 16
        ,(1<<d)-1
#endif
    );
    Dav1dIntraPredDSPContext dsp={0};
    bitfn(dav1d_intra_pred_dsp_init)(&dsp);
    _Alignas(16) pixel dst[64*64];
    const int angle=delta|(filter<<10)|(sm<<9);
#if BITDEPTH == 8
    dsp.intra_pred[mode](dst,w*sizeof(pixel),tl,w,h,angle,imin(w,aw),imin(h,ah));
#else
    dsp.intra_pred[mode](dst,w*sizeof(pixel),tl,w,h,angle,imin(w,aw),imin(h,ah),(1<<d)-1);
#endif
    printf("P %d %d",mode,delta);
    for(int i=0;i<w*h;i++)printf(" %u",(unsigned)dst[i]);
    putchar(10);
    return 0;
}
"""
    path.write_text(s)
    prepare_hash=digest(path.read_bytes())
    path=src/"src/mc_tmpl.c"
    with path.open("a") as stream:
        stream.write(r"""
#include <stdio.h>
#if BITDEPTH == 8
int cpv_intrabc_pred_8(int,int,int,int,int,const int*);
int cpv_intrabc_pred_8(int d,int w,int h,int hx,int hy,const int *input){
    if(d!=8)return 1;
#else
int cpv_intrabc_pred_16(int,int,int,int,int,const int*);
int cpv_intrabc_pred_16(int d,int w,int h,int hx,int hy,const int *input){
    if(d!=10&&d!=12)return 1;
#endif
    const int sw=w+hx,sh=h+hy;
    _Alignas(16) pixel src[129*129],dst[128*128];
    for(int i=0;i<sw*sh;i++)src[i]=(pixel)input[i];
    Dav1dMCDSPContext dsp={0};
    bitfn(dav1d_mc_dsp_init)(&dsp);
#if BITDEPTH == 8
    dsp.mc[FILTER_2D_BILINEAR](dst,w*sizeof(pixel),src,sw*sizeof(pixel),w,h,hx*8,hy*8);
#else
    dsp.mc[FILTER_2D_BILINEAR](dst,w*sizeof(pixel),src,sw*sizeof(pixel),w,h,hx*8,hy*8,(1<<d)-1);
#endif
    printf("B");
    for(int i=0;i<w*h;i++)printf(" %u",(unsigned)dst[i]);
    putchar(10);
    return 0;
}
""")

    with path.open("a") as stream:
        stream.write(r"""
#if BITDEPTH == 8
int cpv_resize_8(int,int,int,int,int,const int*);
int cpv_resize_8(int d,int n,int w,int dx,int mx,const int *input){
    if(d!=8)return 1;
#else
int cpv_resize_16(int,int,int,int,int,const int*);
int cpv_resize_16(int d,int n,int w,int dx,int mx,const int *input){
    if(d!=10&&d!=12)return 1;
#endif
    if(n<1||n>65536||w<1||w>65536)return 2;
    pixel src[65536],dst[65536];
    for(int i=0;i<n;i++)src[i]=(pixel)input[i];
    resize_c(dst,w*sizeof(pixel),src,n*sizeof(pixel),w,1,n,dx,mx
#if BITDEPTH != 8
        ,(1<<d)-1
#endif
    );
    printf("U");
    for(int i=0;i<w;i++)printf(" %u",(unsigned)dst[i]);
    putchar(10);
    return 0;
}
""")
    mc_hash=digest(path.read_bytes())
    path=src/"src/loopfilter_tmpl.c"
    with path.open("a") as stream:
        stream.write(r"""
#include <stdio.h>
#if BITDEPTH == 8
int cpv_deblock_8(int,int,int,int,int,const int*);
int cpv_deblock_8(int d,int w,int l,int s,int dir,const int *input){
    if(d!=8)return 1;
#else
int cpv_deblock_16(int,int,int,int,int,const int*);
int cpv_deblock_16(int d,int w,int l,int s,int dir,const int *input){
    if(d!=10&&d!=12)return 1;
#endif
    pixel buf[16*16]={0};
    for(int k=0;k<4;k++)for(int j=0;j<16;j++)
        buf[dir?j*16+k:k*16+j]=(pixel)input[k*16+j];
    Av1FilterLUT lut={0};
    dav1d_calc_eih(&lut,s);
    const int E=lut.e[l],I=lut.i[l],H=l>>4;
    if(l)loop_filter(buf+(dir?8*16:8),E,I,H,dir?1:16,dir?16:1,w
#if BITDEPTH != 8
        ,(1<<d)-1
#endif
    );
    printf("B %d %d %d",E,I,H);
    for(int k=0;k<4;k++)for(int j=0;j<16;j++)
        printf(" %u",(unsigned)buf[dir?j*16+k:k*16+j]);
    putchar(10);
    return 0;
}
""")
    lf_hash=digest(path.read_bytes())
    path=src/"src/lf_mask.c"
    with path.open("a") as stream:
        stream.write(r"""
#include <stdio.h>
int cpv_deblock_levels_case(int,int,int,int,int,const int*);
int cpv_deblock_levels_case(int mono,int disabled,int seg,int multi,int ref_on,const int *v){
    Dav1dFrameHeader h={0};
    h.segmentation.enabled=seg;
    h.delta.lf.multi=multi;
    h.loopfilter.mode_ref_delta_enabled=ref_on;
    h.loopfilter.level_y[0]=disabled?0:v[0];
    h.loopfilter.level_y[1]=disabled?0:v[1];
    h.loopfilter.level_u=mono?0:v[2];
    h.loopfilter.level_v=mono?0:v[3];
    h.loopfilter.mode_ref_deltas.ref_delta[0]=v[12];
    const int idx=seg?3:0;
    Dav1dSegmentationData *a=&h.segmentation.seg_data.d[idx];
    a->delta_lf_y_v=v[8];a->delta_lf_y_h=v[9];a->delta_lf_u=v[10];a->delta_lf_v=v[11];
    int8_t delta[4]={v[4],v[5],v[6],v[7]};
    uint8_t levels[8][4][8][2]={0};
    dav1d_calc_lf_values(levels,&h,delta);
    printf("L %u %u %u %u\n",(unsigned)levels[idx][0][0][0],(unsigned)levels[idx][1][0][0],
        (unsigned)levels[idx][2][0][0],(unsigned)levels[idx][3][0][0]);
    return 0;
}
""")
    mask_hash=digest(path.read_bytes())
    path=src/"src/lf_apply_tmpl.c"
    s=path.read_text()
    anchor="static inline void filter_plane_cols_y("
    replace(anchor,r"""
#include <stdio.h>
/* Test-only observation of actual scalar DSP dispatch masks after tile
 * boundary reconciliation. Level-cache offset identifies plane MI origin. */
static void cpv_lf_edges(const Dav1dFrameContext *const f, const int plane,
                        const int dir, const uint32_t *const mask,
                        const uint8_t (*const lvl)[2], const ptrdiff_t stride)
{
    const uint8_t *const base=(const uint8_t*)f->lf.level[!!plane];
    const ptrdiff_t off=((const uint8_t*)lvl-base)/2;
    const int x=off%stride, y=off/stride;
    const int classes=plane?2:3;
    for(unsigned k=0;k<32;k++){
        const uint32_t bit=UINT32_C(1)<<k;
        int cls=-1;
        for(int j=0;j<classes;j++)if(mask[j]&bit)cls=j;
        if(cls<0)continue;
        const uint8_t (*const l)[2]=lvl+(dir?k:k*stride);
        const int level=l[0][0]?l[0][0]:l[dir?-stride:-1][0];
        if(!level)continue;
        const int width=plane?4+2*cls:4<<cls;
        printf("LF %d %d %d %d %d %d\n",plane,dir,4*(y+(dir?0:k)),4*(x+(dir?k:0)),width,level);
    }
}
"""+anchor)
    for old,new in (
        ("        loop_filter_sb(&dst[x * 4], ls, hmask, &lvl[x], b4_stride,",
         "        cpv_lf_edges(f,0,0,hmask,&lvl[x],b4_stride);\n        loop_filter_sb(&dst[x * 4], ls, hmask, &lvl[x], b4_stride,"),
        ("        loop_filter_sb(dst, ls, vmask, (const uint8_t(*)[2]) &lvl[0][1],",
         "        cpv_lf_edges(f,0,1,vmask,(const uint8_t(*)[2]) &lvl[0][1],b4_stride);\n        loop_filter_sb(dst, ls, vmask, (const uint8_t(*)[2]) &lvl[0][1],"),
        ("        loop_filter_sb(&u[x * 4], ls, hmask, &lvl[x], b4_stride,",
         "        cpv_lf_edges(f,1,0,hmask,&lvl[x],b4_stride);\n        loop_filter_sb(&u[x * 4], ls, hmask, &lvl[x], b4_stride,"),
        ("        loop_filter_sb(&v[x * 4], ls, hmask, (const uint8_t(*)[2]) &lvl[x][1],",
         "        cpv_lf_edges(f,2,0,hmask,(const uint8_t(*)[2]) &lvl[x][1],b4_stride);\n        loop_filter_sb(&v[x * 4], ls, hmask, (const uint8_t(*)[2]) &lvl[x][1],"),
        ("        loop_filter_sb(&u[off_l], ls, vmask, lvl, b4_stride,",
         "        cpv_lf_edges(f,1,1,vmask,lvl,b4_stride);\n        loop_filter_sb(&u[off_l], ls, vmask, lvl, b4_stride,"),
        ("        loop_filter_sb(&v[off_l], ls, vmask, (const uint8_t(*)[2]) &lvl[0][1],",
         "        cpv_lf_edges(f,2,1,vmask,(const uint8_t(*)[2]) &lvl[0][1],b4_stride);\n        loop_filter_sb(&v[off_l], ls, vmask, (const uint8_t(*)[2]) &lvl[0][1],")):
        replace(old,new)
    path.write_text(s)
    apply_hash=digest(path.read_bytes())
    path=src/"src/cdef_tmpl.c"
    with path.open("a") as stream:
        stream.write(r"""
#include <stdio.h>
#if BITDEPTH == 8
int cpv_cdef_case_8(int,int,int,int,int,int,int,int,int,const int*);
int cpv_cdef_case_8(int kind,int d,int w,int h,int dir,int p,int s,int dam,int edges,const int *input){
    if(d!=8)return 1;
#else
int cpv_cdef_case_16(int,int,int,int,int,int,int,int,int,const int*);
int cpv_cdef_case_16(int kind,int d,int w,int h,int dir,int p,int s,int dam,int edges,const int *input){
    if(d!=10&&d!=12)return 1;
#endif
    if(kind==0){
        pixel a[64];for(int i=0;i<64;i++)a[i]=(pixel)input[i];
        unsigned var=0;
        int best=cdef_find_dir_c(a,8*sizeof(pixel),&var
#if BITDEPTH != 8
            ,(1<<d)-1
#endif
        );
        printf("D %d %u\n",best,var);return 0;
    }
    pixel a[144],left[8][2];const int stride=w+4;
    for(int i=0;i<(w+4)*(h+4);i++)a[i]=(pixel)input[i];
    pixel *dst=a+2*stride+2;
    for(int y=0;y<h;y++)for(int x=0;x<2;x++)left[y][x]=dst[y*stride+x-2];
    if(p||s)cdef_filter_block_c(dst,stride*sizeof(pixel),left,a+2,dst+h*stride,
         p,s,dir,dam,w,h,(enum CdefEdgeFlags)edges
#if BITDEPTH != 8
         ,(1<<d)-1
#endif
    );
    printf("F");for(int y=0;y<h;y++)for(int x=0;x<w;x++)printf(" %u",(unsigned)dst[y*stride+x]);
    putchar(10);return 0;
}
""")
    cdef_hash=digest(path.read_bytes())
    path=src/"src/cdef_apply_tmpl.c"
    s=path.read_text()
    anchor="static int adjust_strength(const int strength, const unsigned var) {"
    replace(anchor,"#include <stdio.h>\n"+anchor)
    anchor="                int dir;\n                unsigned variance;"
    replace(anchor,r"""
                printf("CM %d %d %d %d %d %d %d %d\n",by*4,bx*4,cdef_idx,
                    y_pri_lvl,y_sec_lvl,uv_pri_lvl,uv_sec_lvl,damping);
"""+anchor)
    replace("                int dir;\n                unsigned variance;",
            "                int dir=0;\n                unsigned variance=0;")
    anchor="                if (y_lvl) {\n                    const int adj_y_pri_lvl"
    replace(anchor,r"""
                printf("CA %d %d %d %u %d %d %d %d",by*4,bx*4,dir,variance,
                    y_pri_lvl?adjust_strength(y_pri_lvl,variance):0,y_pri_lvl?dir:0,
                    uv_pri_lvl?uv_dir[dir]:0,b_edges);
                for(int cy=0;cy<8;cy++)for(int cx=0;cx<8;cx++)
                    printf(" %u",(unsigned)bptrs[0][cy*y_stride+cx]);
                putchar(10);
"""+anchor)
    path.write_text(s)
    cdef_apply_hash=digest(path.read_bytes())
    path=src/"src/looprestoration_tmpl.c"
    with path.open("a") as stream:
        stream.write(r"""
#include <stdio.h>
#if BITDEPTH == 8
int cpv_wiener_case_8(int,int,int,int,const int*,const int*);
int cpv_wiener_case_8(int d,int w,int h,int edges,const int *c,const int *input){
    if(d!=8)return 1;
#else
int cpv_wiener_case_16(int,int,int,int,const int*,const int*);
int cpv_wiener_case_16(int d,int w,int h,int edges,const int *c,const int *input){
    if(d!=10&&d!=12)return 1;
#endif
    const int stride=w+6;
    pixel a[70*390],lpf[8*390],left[64][4];
    pixel *dst=a+3*stride+3,*lp=lpf+3;
    for(int i=0;i<(h+6)*stride;i++)a[i]=(pixel)input[i];
    for(int y=0;y<h;y++)for(int x=0;x<4;x++)
        left[y][x]=dst[y*stride+(x==0?-3:x-4)];
    /* left[y][1..3] are x=-3,-2,-1; index zero unused. */
    for(int y=0;y<8;y++){
        int src_y=y<2?y+1:y>=6?h+3+y-6:0;
        for(int x=0;x<stride;x++)lpf[y*stride+x]=(pixel)input[src_y*stride+x];
    }
    LooprestorationParams params={0};
    for(int pass=0;pass<2;pass++){
        const int *v=c+(pass?0:3);
        int16_t *f=params.filter[pass];
        for(int k=0;k<3;k++)f[k]=f[6-k]=v[k];
        f[3]=128-2*(v[0]+v[1]+v[2]);
#if BITDEPTH == 8
        if(!pass)f[3]-=128;
#endif
    }
    wiener_c(dst,stride*sizeof(pixel),left,lp,w,h,&params,(enum LrEdgeFlags)edges
#if BITDEPTH != 8
        ,(1<<d)-1
#endif
    );
    printf("W");
    for(int y=0;y<h;y++)for(int x=0;x<w;x++)printf(" %u",(unsigned)dst[y*stride+x]);
    putchar(10);return 0;
}
#if BITDEPTH == 8
int cpv_sgr_case_8(int,int,int,int,int,const int*,const int*);
int cpv_sgr_case_8(int d,int w,int h,int edges,int set,const int *c,const int *input){
    if(d!=8)return 1;
#else
int cpv_sgr_case_16(int,int,int,int,int,const int*,const int*);
int cpv_sgr_case_16(int d,int w,int h,int edges,int set,const int *c,const int *input){
    if(d!=10&&d!=12)return 1;
#endif
    const int stride=w+6;
    pixel a[70*390],lpf[8*390],left[64][4];
    pixel *dst=a+3*stride+3,*lp=lpf+3;
    for(int i=0;i<(h+6)*stride;i++)a[i]=(pixel)input[i];
    for(int y=0;y<h;y++)for(int x=0;x<4;x++)
        left[y][x]=dst[y*stride+(x==0?-3:x-4)];
    for(int y=0;y<8;y++){
        int src_y=y<2?y+1:y>=6?h+3+y-6:0;
        for(int x=0;x<stride;x++)lpf[y*stride+x]=(pixel)input[src_y*stride+x];
    }
    LooprestorationParams params={0};
    params.sgr.s0=dav1d_sgr_params[set][0];params.sgr.s1=dav1d_sgr_params[set][1];
    params.sgr.w0=c[0];params.sgr.w1=128-c[0]-c[1];
    looprestorationfilter_fn fn=params.sgr.s0?(params.sgr.s1?sgr_mix_c:sgr_5x5_c):sgr_3x3_c;
    fn(dst,stride*sizeof(pixel),left,lp,w,h,&params,(enum LrEdgeFlags)edges
#if BITDEPTH != 8
        ,(1<<d)-1
#endif
    );
    printf("S");
    for(int y=0;y<h;y++)for(int x=0;x<w;x++)printf(" %u",(unsigned)dst[y*stride+x]);
    putchar(10);return 0;
}
""")
    lr_hash=digest(path.read_bytes())
    path=src/"src/lr_apply_tmpl.c"
    s=path.read_text()
    anchor="static void lr_stripe("
    replace(anchor,"#include <stdio.h>\n"+anchor)
    anchor="        lr_fn(p, stride, left, lpf, unit_w, stripe_h, &params, edges HIGHBD_CALL_SUFFIX);"
    replace(anchor,r"""
        if(lr->type>=DAV1D_RESTORATION_SGRPROJ)
            printf("RS %d %d %d %d %d %d %d %d %d %d\n",plane,y,x,unit_w,stripe_h,edges,
                lr->type-DAV1D_RESTORATION_SGRPROJ,lr->sgr_weights[0],lr->sgr_weights[1],params.sgr.w1);
        if(lr->type==DAV1D_RESTORATION_WIENER){
            printf("RW %d %d %d %d %d %d",plane,y,x,unit_w,stripe_h,edges);
            for(int k=0;k<3;k++)printf(" %d",lr->filter_v[k]);
            for(int k=0;k<3;k++)printf(" %d",lr->filter_h[k]);
            putchar(10);
        }
        if(lr->type==DAV1D_RESTORATION_WIENER||lr->type>=DAV1D_RESTORATION_SGRPROJ){
            /* Observe actual saved boundary/left buffers and current
               input before invoking the independent restoration DSP. */
            const ptrdiff_t st=PXSTRIDE(stride);
            printf("%s %d %d %d %d %d %d",lr->type==DAV1D_RESTORATION_WIENER?"RH":"SH",plane,y,x,unit_w,stripe_h,edges);
            for(int j=-3;j<stripe_h+3;j++)for(int i=-3;i<unit_w+3;i++){
                int xx=i,yy=j;
                if(xx<0&&!(edges&LR_HAVE_LEFT))xx=0;
                if(xx>=unit_w&&!(edges&LR_HAVE_RIGHT))xx=unit_w-1;
                const pixel *line=NULL;
                if(j<0&&(edges&LR_HAVE_TOP))line=lpf+(j==-1)*st;
                else if(j>=stripe_h&&(edges&LR_HAVE_BOTTOM))line=lpf+(6+(j>stripe_h))*st;
                else{
                    if(yy<0)yy=0;
                    if(yy>=stripe_h)yy=stripe_h-1;
                }
                unsigned v=line?line[xx]:xx<0?left[yy][4+xx]:p[yy*st+xx];
                printf(" %u",v);
            }
            putchar(10);
        }
"""+anchor+r"""
        if(lr->type==DAV1D_RESTORATION_WIENER){
            printf("RO %d %d %d %d %d %d",plane,y,x,unit_w,stripe_h,edges);
            for(int j=0;j<stripe_h;j++)for(int i=0;i<unit_w;i++)
                printf(" %u",(unsigned)p[j*PXSTRIDE(stride)+i]);
            putchar(10);
        }
""")
    path.write_text(s)
    lr_apply_hash=digest(path.read_bytes())
    # Test-only bridges to the pinned scalar functions; production has
    # no dependency on dav1d, and none of its implementation is linked.
    path=src/"src/filmgrain_tmpl.c"
    s=path.read_text()+r"""
#include <stdio.h>
#include <string.h>
#if BITDEPTH == 8
#define CPV_GRAIN cpv_grain_8
#define CPV_RANDOM cpv_grain_random_8
#define CPV_APPLY cpv_grain_apply_8
#else
#define CPV_GRAIN cpv_grain_16
#define CPV_RANDOM cpv_grain_random_16
#define CPV_APPLY cpv_grain_apply_16
#endif
/* Match the reference build's strict missing-prototypes policy for both
   bit-depth translation units. These are test-only bridge declarations. */
void CPV_RANDOM(unsigned seed,int bits,int n);
void CPV_GRAIN(int depth,int seed,int shift,int lag,int cs,int p,int sx,int sy,int yl,const int *cy,const int *cu);
void CPV_RANDOM(unsigned seed,int bits,int n) {
    printf("R");
    for(int i=0;i<n;i++)printf(" %d",get_random_number(bits,&seed));
    printf(" %u\n",seed);
}
void CPV_GRAIN(int depth,int seed,int shift,int lag,int cs,int p,int sx,int sy,int yl,const int *cy,const int *cu) {
#if BITDEPTH != 8
    const int bitdepth_max=(1<<depth)-1;
#endif
    Dav1dFilmGrainData data={0};
    data.seed=seed;data.grain_scale_shift=shift;data.ar_coeff_lag=lag;data.ar_coeff_shift=cs;
    data.num_y_points=yl||p==0;
    const int n=2*lag*(lag+1);
    for(int i=0;i<n;i++)data.ar_coeffs_y[i]=cy[i];
    for(int i=0;i<n+yl;i++)data.ar_coeffs_uv[p==2][i]=cu[i];
    entry y[GRAIN_HEIGHT][GRAIN_WIDTH]={0},uv[GRAIN_HEIGHT][GRAIN_WIDTH]={0};
    if(data.num_y_points)generate_grain_y_c(y,&data HIGHBD_TAIL_SUFFIX);
    if(p)generate_grain_uv_c(uv,y,&data,p-1,sx,sy HIGHBD_TAIL_SUFFIX);
    printf("G");
    for(int j=0;j<(sy?38:73);j++)for(int i=0;i<(sx?44:82);i++)
        printf(" %d",(int)(p?uv[j][i]:y[j][i]));
    putchar(10);
}
"""
    s+=r"""
void CPV_APPLY(const int *a,const int *g,const int *sc,const int *input,const int *lum);
void CPV_APPLY(const int *a,const int *g,const int *sc,const int *input,const int *lum) {
    const int depth=a[0],seed=a[1],w=a[2],h=a[3],p=a[4],sx=a[5],sy=a[6];
    const int pw=(w+sx)>>sx,ph=(h+sy)>>sy;
#if BITDEPTH != 8
    const int bitdepth_max=(1<<depth)-1;
#endif
    Dav1dFilmGrainData data={0};
    data.seed=seed;data.scaling_shift=a[7];data.overlap_flag=a[8];data.clip_to_restricted_range=a[9];
    data.chroma_scaling_from_luma=a[11];
    if(p){data.uv_mult[p-1]=a[12];data.uv_luma_mult[p-1]=a[13];data.uv_offset[p-1]=a[14];}
    entry grain[GRAIN_HEIGHT][GRAIN_WIDTH]={0};
    uint8_t scaling[SCALING_SIZE];
    // Test bridge padding, not part of the visible comparison. The reference
    // needs aligned stride and the horizontally extended luma edge.
    pixel src[128*128]={0},dst[128*128]={0},luma[160*128]={0};
    const int tw=sx?44:82,th=sy?38:73;
    for(int y=0;y<th;y++)for(int x=0;x<tw;x++)grain[y][x]=g[y*tw+x];
    for(int i=0;i<(1<<depth);i++)scaling[i]=sc[i];
    for(int y=0;y<ph;y++)for(int x=0;x<pw;x++)src[y*128+x]=input[y*pw+x];
    if(p)for(int y=0;y<h;y++){
        for(int x=0;x<w;x++)luma[y*160+x]=lum[y*w+x];
        luma[y*160+w]=luma[y*160+w-1];
    }
    const int bh=32>>sy;
    for(int y=0;y<ph;y+=bh){
        const int n=imin(bh,ph-y);
        if(!p)fgy_32x32xn_c(dst+y*128,src+y*128,128*sizeof(pixel),&data,pw,scaling,grain,n,y/bh HIGHBD_TAIL_SUFFIX);
        else fguv_32x32xn_c(dst+y*128,src+y*128,128*sizeof(pixel),&data,pw,scaling,grain,n,y/bh,
                 luma+(y<<sy)*160,160*sizeof(pixel),p-1,a[10],sx,sy HIGHBD_TAIL_SUFFIX);
    }
    printf("A");
    for(int y=0;y<ph;y++)for(int x=0;x<pw;x++)printf(" %u",(unsigned)dst[y*128+x]);
    putchar(10);
}
"""
    path.write_text(s)
    grain_hash=digest(path.read_bytes())
    path=src/"src/fg_apply_tmpl.c"
    s=path.read_text()+r"""
#include <stdio.h>
#if BITDEPTH == 8
#define CPV_SCALE cpv_grain_scale_8
#else
#define CPV_SCALE cpv_grain_scale_16
#endif
void CPV_SCALE(int depth,int n,const int *x,const int *y);
void CPV_SCALE(int depth,int n,const int *x,const int *y) {
    uint8_t points[14][2]={{0}},scaling[SCALING_SIZE];
    for(int i=0;i<n;i++){points[i][0]=x[i];points[i][1]=y[i];}
    generate_scaling(depth,points,n,scaling);
    printf("S");for(int i=0;i<(1<<depth);i++)printf(" %u",(unsigned)scaling[i]);
    putchar(10);
}
"""
    path.write_text(s)
    grain_scaling_hash=digest(path.read_bytes())
    return {"recon_tmpl.c": recon_hash, "decode.c": decode_hash,
            "itx_tmpl.c": itx_hash, "ipred_tmpl.c":ipred_hash,
            "ipred_prepare_tmpl.c":prepare_hash,"mc_tmpl.c":mc_hash,
            "loopfilter_tmpl.c":lf_hash,"lf_mask.c":mask_hash,"lf_apply_tmpl.c":apply_hash,
            "cdef_tmpl.c":cdef_hash,"cdef_apply_tmpl.c":cdef_apply_hash,
            "looprestoration_tmpl.c":lr_hash,"lr_apply_tmpl.c":lr_apply_hash,
            "filmgrain_tmpl.c":grain_hash,"fg_apply_tmpl.c":grain_scaling_hash}

def build_reference(root):
    src, build = root / "dav1d-source", root / "dav1d-build"
    src.mkdir()
    run(["git", "init", "-q", src])
    run(["git", "-C", src, "fetch", "--depth=1", "--no-tags", URL, PIN], timeout=180)
    run(["git", "-C", src, "checkout", "--detach", "FETCH_HEAD"])
    require(run(["git", "-C", src, "rev-parse", "HEAD"]).stdout.decode().strip() == PIN, "reference revision")
    patched = patch(src)
    # If required, extract build-tool packages into this run's build tree only.
    env = os.environ.copy()
    sdk = root / "tool-sdk"
    downloads = root / "tool-downloads"
    downloads.mkdir()
    for name, package in (("meson", "meson"), ("ninja", "ninja-build")):
        if not shutil.which(name, path=env.get("PATH")):
            run(["apt-get", "download", package], cwd=downloads)
            packages = sorted(downloads.glob(package + "_*.deb"))
            require(len(packages) == 1, "tool package resolution: " + package)
            run(["dpkg-deb", "-x", packages[0], sdk])
            env["PATH"] = str(sdk / "usr/bin") + os.pathsep + env.get("PATH", "")
            env["PYTHONPATH"] = str(sdk / "usr/lib/python3/dist-packages") + os.pathsep + env.get("PYTHONPATH", "")
    require(shutil.which("meson", path=env.get("PATH")) and shutil.which("ninja", path=env.get("PATH")), "build tools")
    run(["meson", "setup", build, src, "-Denable_asm=false", "-Denable_tests=false",
         "-Denable_tools=true", "-Ddefault_library=static", "-Dxxhash_muxer=disabled"],
        env=env, timeout=180)
    p = run(["meson", "compile", "-C", build, "-j", "4"], env=env, timeout=360, check=False)
    (root / "build.log").write_bytes(p.stdout + b"\n--- stderr ---\n" + p.stderr)
    if p.returncode:
        print(p.stdout.decode(errors="replace")[-24000:], flush=True)
        print(p.stderr.decode(errors="replace")[-24000:], file=sys.stderr, flush=True)
        raise RuntimeError(f"reference build failed ({p.returncode}); full build.log retained")
    exe = build / "tools/dav1d"
    require(exe.is_file(), "reference executable")
    return exe, {"commit": PIN, "instrumented_source_sha256": patched,
                 "executable_sha256": digest(exe.read_bytes())}

# Independent synthetic reference qualification. Keep generated files and
# reference dispatcher outside the production source tree.
ITX_DIMS = ((4,4),(8,8),(16,16),(32,32),(64,64),(4,8),(8,4),(8,16),(16,8),
            (16,32),(32,16),(32,64),(64,32),(4,16),(16,4),(8,32),(32,8),(16,64),(64,16))

def independent_inverse_vectors(build, root, fixtures):
    source = root / "inverse-oracle-main.c"
    source.write_text(r"""
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
extern int cpv_inverse_case_8(int,int,int,int,int,const int32_t*);
extern int cpv_inverse_case_16(int,int,int,int,int,const int32_t*);
static const int dims[19][2]={{4,4},{8,8},{16,16},{32,32},{64,64},{4,8},{8,4},
    {8,16},{16,8},{16,32},{32,16},{32,64},{64,32},{4,16},{16,4},{8,32},{32,8},{16,64},{64,16}};
int main(int argc,char **argv) {
    if (argc != 2) return 1;
    FILE *f = fopen(argv[1], "r");
    if (!f) return 2;
    int depth,size,type,loss,n=0;
    while (fscanf(f,"%d",&depth)==1) {
        if (fscanf(f,"%d%d%d",&size,&type,&loss)!=3 || size<0 || size>=19) return 3;
        const int w=dims[size][0],h=dims[size][1],cw=w<32?w:32,ch=h<32?h:32;
        int32_t a[1024];
        for (int i=0;i<cw*ch;++i) {
            int v;
            if (fscanf(f,"%d",&v)!=1) return 4;
            a[i]=v;
        }
        int rc=depth==8?cpv_inverse_case_8(depth,w,h,type,loss,a):
                         cpv_inverse_case_16(depth,w,h,type,loss,a);
        if (rc) { fprintf(stderr,"case %d: %d\n",n,rc); return 5; }
        ++n;
    }
    if (!feof(f)||!n||ferror(stdout)) return 6;
    return fclose(f)!=0;
}
""")
    oracle = root / "inverse-oracle"
    library = root / "dav1d-build/src/libdav1d.a"
    require(library.is_file(),"independent static reference library missing")
    link=run(["cc","-O2",source,library,"-pthread","-lm","-o",oracle],check=False)
    (root/"inverse-oracle-link.txt").write_bytes(link.stdout+b"\n--- stderr ---\n"+link.stderr)
    require(link.returncode==0, "inverse oracle link failed: "+link.stderr.decode(errors="replace")[-12000:])
    inp=fixtures/"inverse-vectors.txt"
    expected=[]
    rng=random.Random(0x415631)
    combos=set()
    with inp.open("w",encoding="ascii",newline="\n") as stream:
        for depth in (8,10,12):
            for size,(w,h) in enumerate(ITX_DIMS):
                side=max(w,h)
                types=range(16) if side<=16 and size!=2 else range(12) if size==2 else (0,9) if side==32 else (0,)
                cases=[(t,0) for t in types]+([(0,1)] if size==0 else [])
                cw,ch=min(w,32),min(h,32)
                n=cw*ch
                for t,loss in cases:
                    combos.add((depth,size,t,loss))
                    # Zero, signed DC/AC impulses at corners and interior,
                    # sparse and dense signed inputs, near-rounding ties.
                    # Moderate magnitude avoids non-conformant overflow tests
                    # in the reference C implementation; boundary rejection
                    # and saturation are separate native tests.
                    patterns=[[0]*n]
                    positions=sorted({0,1,cw-1,cw,min(n-1,cw+1),n//2,
                                      min(n-1,(ch//2)*cw+cw//2),n-cw,n-1})
                    for pos in positions:
                        for amplitude in (257,-257,511,-511):
                            a=[0]*n
                            a[pos]=amplitude
                            patterns.append(a)
                    for k in range(12):
                        a=[rng.randint(-1024,1024) if k>=6 or rng.randrange(8)==0 else 0 for _ in range(n)]
                        patterns.append(a)
                    patterns += [[(i%5)-2 for i in range(n)],
                                 [(-1 if i%2 else 1)*127 for i in range(n)]]
                    for a in patterns:
                        if loss:
                            a=[v*4 for v in a]
                        stream.write(" ".join(map(str,(depth,size,t,loss,*a)))+"\n")
                        expected.append((depth,size,t,loss,w,h))
    require(len(combos)==468,"inverse vector combination count")
    # The oracle uses its unmodified scalar transform dispatch, with the
    # trace hooks observing output before prediction addition and clipping.
    ref=run([oracle,inp],timeout=180,check=False)
    (root/"inverse-vectors-reference.txt").write_bytes(ref.stdout)
    (root/"inverse-oracle-stderr.txt").write_bytes(ref.stderr)
    require(ref.returncode==0,"independent inverse oracle failed: "+ref.stderr.decode(errors="replace")[-12000:])
    native_out=root/"inverse-vectors-native.txt"
    run([build/"av1_inverse_transform_tests","--external-vectors",inp,native_out],timeout=180)
    native=native_out.read_bytes()
    nlines=native.splitlines()
    rlines=ref.stdout.splitlines()
    require(len(nlines)==len(rlines)==len(expected),"inverse vector record count")
    samples=0
    for i,(a,b,meta) in enumerate(zip(nlines,rlines,expected)):
        depth,size,t,loss,w,h=meta
        prefix=["R"+str(max(w,h))]+([str(loss)] if max(w,h)==4 else [])
        a_tokens=a.decode("ascii").split()
        b_tokens=b.decode("ascii").split()
        require(a_tokens[:len(prefix)]==b_tokens[:len(prefix)]==prefix and
                len(a_tokens)==len(b_tokens)==len(prefix)+w*h,
                f"inverse vector header/extent {i}: {meta}")
        if a!=b:
            j=next((j for j,(x,y) in enumerate(zip(a_tokens,b_tokens)) if x!=y),-1)
            raise RuntimeError(f"inverse vector mismatch {i}: {meta}; sample {j-len(prefix)}; "
                               f"native={a_tokens[j]} reference={b_tokens[j]}")
        samples+=w*h
    require(native==ref.stdout,"canonical inverse vector byte parity")
    result={"status":"PASS","combinations":len(combos),"sizes":19,"depths":[8,10,12],
            "blocks":len(expected),"samples":samples,"input_sha256":digest(inp.read_bytes()),
            "output_sha256":digest(native),"oracle_sha256":digest(oracle.read_bytes())}
    print("Strict independent inverse vector qualification PASS",json.dumps(result,sort_keys=True),flush=True)
    return result

def independent_basic_prediction(build,root,fixtures):
    """Compare native prepared-edge predictors to actual pinned dav1d DSP."""
    source=root/"basic-pred-oracle-main.c"
    source.write_text(r"""
#include <stdio.h>
extern int cpv_basic_pred_8(int,int,int,int,int,const int*,const int*);
extern int cpv_basic_pred_16(int,int,int,int,int,const int*,const int*);
int main(int argc,char **argv){
    if(argc!=2)return 1;
    FILE *f=fopen(argv[1],"r");
    if(!f)return 2;
    int d,w,h,m,c,n=0,t[64],l[64];
    while(fscanf(f,"%d",&d)==1){
        if(fscanf(f,"%d%d%d%d",&w,&h,&m,&c)!=4||w<4||w>64||h<4||h>64)return 3;
        for(int i=0;i<w;i++)if(fscanf(f,"%d",t+i)!=1)return 4;
        for(int i=0;i<h;i++)if(fscanf(f,"%d",l+i)!=1)return 4;
        int rc=d==8?cpv_basic_pred_8(d,w,h,m,c,t,l):cpv_basic_pred_16(d,w,h,m,c,t,l);
        if(rc){fprintf(stderr,"prediction case %d: %d\n",n,rc);return 5;}
        n++;
    }
    if(!feof(f)||!n||ferror(stdout))return 6;
    return fclose(f)!=0;
}
""")
    oracle=root/"basic-pred-oracle"
    library=root/"dav1d-build/src/libdav1d.a"
    require(library.is_file(),"prediction reference static library")
    link=run(["cc","-O2",source,library,"-pthread","-lm","-o",oracle],check=False)
    (root/"basic-pred-link.txt").write_bytes(link.stdout+b"\n"+link.stderr)
    require(link.returncode==0,"prediction oracle link: "+link.stderr.decode(errors="replace")[-12000:])
    inp=fixtures/"basic-pred-vectors.txt"
    rng=random.Random(0x50524544)
    meta=[]
    combos=set()
    with inp.open("w",encoding="ascii",newline="\n") as stream:
        for d in (8,10,12):
            mx=(1<<d)-1
            for w,h in ITX_DIMS:
                patterns=[(v,[v]*w,[v]*h) for v in (0,mx//2,mx)]
                patterns.extend([
                    (0,[mx]*w,[0]*h),(mx,[0]*w,[mx]*h),
                    (mx//2,[x*mx//(w-1) for x in range(w)],[y*mx//(h-1) for y in range(h)]),
                    (mx//2,[mx if x%2 else 0 for x in range(w)],[0 if y%2 else mx for y in range(h)]),
                    (mx//2,[mx//2+1]*w,[mx//2-1]*h)])
                for k in range(16):
                    patterns.append((rng.randrange(mx+1),[rng.randrange(mx+1) for _ in range(w)],
                                     [rng.randrange(mx+1) for _ in range(h)]))
                for m in range(10):
                    combos.add((d,w,h,m))
                    for c,t,l in patterns:
                        stream.write(" ".join(map(str,(d,w,h,m,c,*t,*l)))+"\n")
                        meta.append((d,w,h,m))
    require(len(combos)==570 and len(meta)==13680,"basic prediction vector coverage")
    ref=run([oracle,inp],timeout=180,check=False)
    (root/"basic-pred-reference.txt").write_bytes(ref.stdout)
    (root/"basic-pred-reference-error.txt").write_bytes(ref.stderr)
    require(ref.returncode==0,"prediction oracle runtime: "+ref.stderr.decode(errors="replace")[-12000:])
    out=root/"basic-pred-native.txt"
    run([build/"av1_intra_prediction_tests","--external-vectors",inp,out],timeout=180)
    native=out.read_bytes()
    a,b=native.splitlines(),ref.stdout.splitlines()
    require(len(a)==len(b)==len(meta),"prediction vector record count")
    samples=0
    for i,(x,y,case) in enumerate(zip(a,b,meta)):
        d,w,h,m=case
        xt,yt=x.split(),y.split()
        require(len(xt)==len(yt)==1+w*h and xt[0]==yt[0]==b"P",
                f"prediction extent {i}: {case}")
        if x!=y:
            j=next((j for j,(u,v) in enumerate(zip(xt,yt)) if u!=v),-1)
            raise RuntimeError(f"prediction mismatch {i}: {case}; sample {j-1}; native={xt[j]} reference={yt[j]}")
        samples+=w*h
    require(native==ref.stdout,"canonical prediction byte parity")
    result={"status":"PASS","combinations":len(combos),"blocks":len(meta),"samples":samples,
            "sizes":19,"modes":10,"depths":[8,10,12],"input_sha256":digest(inp.read_bytes()),
            "output_sha256":digest(native),"oracle_sha256":digest(oracle.read_bytes())}
    print("Strict independent basic prediction qualification PASS",json.dumps(result,sort_keys=True),flush=True)
    return result

def independent_filter_intra(build,root,fixtures):
    """Compare normative recursive 4x2 Filter Intra to pinned scalar DSP."""
    source=root/"filter-intra-oracle-main.c"
    source.write_text(r"""
#include <stdio.h>
extern int cpv_filter_intra_8(int,int,int,int,int,const int*,const int*);
extern int cpv_filter_intra_16(int,int,int,int,int,const int*,const int*);
int main(int argc,char **argv){
    if(argc!=2)return 1;
    FILE *f=fopen(argv[1],"r");
    if(!f)return 2;
    int d,w,h,m,c,n=0,t[64],l[64];
    while(fscanf(f,"%d",&d)==1){
        if(fscanf(f,"%d%d%d%d",&w,&h,&m,&c)!=4||w<4||w>32||h<4||h>32)return 3;
        for(int i=0;i<w;i++)if(fscanf(f,"%d",t+i)!=1)return 4;
        for(int i=0;i<h;i++)if(fscanf(f,"%d",l+i)!=1)return 4;
        int rc=d==8?cpv_filter_intra_8(d,w,h,m,c,t,l):cpv_filter_intra_16(d,w,h,m,c,t,l);
        if(rc){fprintf(stderr,"prediction case %d: %d\n",n,rc);return 5;}
        n++;
    }
    if(!feof(f)||!n||ferror(stdout))return 6;
    return fclose(f)!=0;
}
""")
    oracle=root/"filter-intra-oracle"
    library=root/"dav1d-build/src/libdav1d.a"
    require(library.is_file(),"prediction reference static library")
    link=run(["cc","-O2",source,library,"-pthread","-lm","-o",oracle],check=False)
    (root/"filter-intra-link.txt").write_bytes(link.stdout+b"\n"+link.stderr)
    require(link.returncode==0,"prediction oracle link: "+link.stderr.decode(errors="replace")[-12000:])
    inp=fixtures/"filter-intra-vectors.txt"
    rng=random.Random(0x46494e54)
    meta=[]
    combos=set()
    with inp.open("w",encoding="ascii",newline="\n") as stream:
        for d in (8,10,12):
            mx=(1<<d)-1
            for w,h in ITX_DIMS:
                if max(w,h)>32:continue
                patterns=[(v,[v]*w,[v]*h) for v in (0,mx//2,mx)]
                patterns.extend([
                    (0,[mx]*w,[0]*h),(mx,[0]*w,[mx]*h),
                    (mx//2,[x*mx//(w-1) for x in range(w)],[y*mx//(h-1) for y in range(h)]),
                    (mx//2,[mx if x%2 else 0 for x in range(w)],[0 if y%2 else mx for y in range(h)]),
                    (mx//2,[mx//2+1]*w,[mx//2-1]*h)])
                for k in range(16):
                    patterns.append((rng.randrange(mx+1),[rng.randrange(mx+1) for _ in range(w)],
                                     [rng.randrange(mx+1) for _ in range(h)]))
                for m in range(5):
                    combos.add((d,w,h,m))
                    for c,t,l in patterns:
                        stream.write(" ".join(map(str,(d,w,h,m,c,*t,*l)))+"\n")
                        meta.append((d,w,h,m))
    require(len(combos)==210 and len(meta)==5040,"basic prediction vector coverage")
    ref=run([oracle,inp],timeout=180,check=False)
    (root/"filter-intra-reference.txt").write_bytes(ref.stdout)
    (root/"filter-intra-reference-error.txt").write_bytes(ref.stderr)
    require(ref.returncode==0,"prediction oracle runtime: "+ref.stderr.decode(errors="replace")[-12000:])
    out=root/"filter-intra-native.txt"
    run([build/"av1_filter_intra_tests","--external-vectors",inp,out],timeout=180)
    native=out.read_bytes()
    a,b=native.splitlines(),ref.stdout.splitlines()
    require(len(a)==len(b)==len(meta),"prediction vector record count")
    samples=0
    for i,(x,y,case) in enumerate(zip(a,b,meta)):
        d,w,h,m=case
        xt,yt=x.split(),y.split()
        require(len(xt)==len(yt)==1+w*h and xt[0]==yt[0]==b"I",
                f"prediction extent {i}: {case}")
        if x!=y:
            j=next((j for j,(u,v) in enumerate(zip(xt,yt)) if u!=v),-1)
            raise RuntimeError(f"prediction mismatch {i}: {case}; sample {j-1}; native={xt[j]} reference={yt[j]}")
        samples+=w*h
    require(native==ref.stdout and samples==1203840,"canonical filter intra byte parity and sample count")
    result={"status":"PASS","combinations":len(combos),"blocks":len(meta),"samples":samples,
            "sizes":14,"modes":5,"depths":[8,10,12],"input_sha256":digest(inp.read_bytes()),
            "output_sha256":digest(native),"oracle_sha256":digest(oracle.read_bytes())}
    print("Strict independent filter intra qualification PASS",json.dumps(result,sort_keys=True),flush=True)
    return result

def independent_directional_prediction(build,root,fixtures):
    source=root/"angle-pred-oracle-main.c"
    source.write_text(r"""
#include <stdio.h>
extern int cpv_angle_pred_8(int,int,int,int,int,const int*,const int*);
extern int cpv_angle_pred_16(int,int,int,int,int,const int*,const int*);
int main(int argc,char **argv){
    if(argc!=2)return 1;
    FILE *f=fopen(argv[1],"r");
    if(!f)return 2;
    int d,w,h,a,c,n=0,t[128],l[128];
    while(fscanf(f,"%d",&d)==1){
        if(fscanf(f,"%d%d%d%d",&w,&h,&a,&c)!=4||w<4||w>64||h<4||h>64)return 3;
        const int ext=w<h?w:h;
        for(int i=0;i<w+ext;i++)if(fscanf(f,"%d",t+i)!=1)return 4;
        for(int i=0;i<h+ext;i++)if(fscanf(f,"%d",l+i)!=1)return 4;
        int rc=d==8?cpv_angle_pred_8(d,w,h,a,c,t,l):cpv_angle_pred_16(d,w,h,a,c,t,l);
        if(rc){fprintf(stderr,"angle case %d: %d\n",n,rc);return 5;}
        n++;
    }
    if(!feof(f)||!n||ferror(stdout))return 6;
    return fclose(f)!=0;
}
""")
    oracle=root/"angle-pred-oracle"
    library=root/"dav1d-build/src/libdav1d.a"
    link=run(["cc","-O2",source,library,"-pthread","-lm","-o",oracle],check=False)
    (root/"angle-pred-link.txt").write_bytes(link.stdout+b"\n"+link.stderr)
    require(link.returncode==0,"angle oracle link: "+link.stderr.decode(errors="replace")[-12000:])
    inp=fixtures/"angle-pred-vectors.txt"
    rng=random.Random(0x414e474c)
    meta=[]
    combos=set()
    angles=sorted({base+3*delta for base in (45,67,90,113,135,157,180,203) for delta in range(-3,4)})
    require(len(angles)==56,"directional angle set")
    with inp.open("w",encoding="ascii",newline="\n") as stream:
        for d in (8,10,12):
            mx=(1<<d)-1
            for w,h in ITX_DIMS:
                nt,nl=w+min(w,h),h+min(w,h)
                patterns=[(0,[0]*nt,[0]*nl),(mx,[mx]*nt,[mx]*nl),
                    (mx//2,[i*mx//(nt-1) for i in range(nt)],[(nl-1-i)*mx//(nl-1) for i in range(nl)]),
                    (mx//2,[mx if i%2 else 0 for i in range(nt)],[0 if i%2 else mx for i in range(nl)])]
                for k in range(2):
                    patterns.append((rng.randrange(mx+1),[rng.randrange(mx+1) for _ in range(nt)],
                                     [rng.randrange(mx+1) for _ in range(nl)]))
                for a in angles:
                    combos.add((d,w,h,a))
                    for c,t,l in patterns:
                        stream.write(" ".join(map(str,(d,w,h,a,c,*t,*l)))+"\n")
                        meta.append((d,w,h,a))
    require(len(combos)==3192 and len(meta)==19152,"directional prediction coverage")
    # Stream reference output to disk instead of retaining all pixels in RAM.
    refout=root/"angle-pred-reference.txt"
    with refout.open("wb") as dest:
        ref=subprocess.run([str(oracle),str(inp)],stdout=dest,stderr=subprocess.PIPE,timeout=180)
    (root/"angle-pred-reference-error.txt").write_bytes(ref.stderr)
    require(ref.returncode==0,"angle oracle runtime: "+ref.stderr.decode(errors="replace")[-12000:])
    out=root/"angle-pred-native.txt"
    run([build/"av1_directional_prediction_tests","--external-vectors",inp,out],timeout=180)
    samples=0
    with out.open("rb") as ns,refout.open("rb") as rs:
        for i,case in enumerate(meta):
            d,w,h,a=case
            x,y=ns.readline(),rs.readline()
            xt,yt=x.split(),y.split()
            require(len(xt)==len(yt)==1+w*h and xt[0]==yt[0]==b"A",
                    f"angle prediction extent {i}: {case}")
            if x!=y:
                j=next((j for j,(u,v) in enumerate(zip(xt,yt)) if u!=v),-1)
                raise RuntimeError(f"angle prediction mismatch {i}: {case}; sample {j-1}; native={xt[j]} reference={yt[j]}")
            samples+=w*h
        require(not ns.read(1) and not rs.read(1),"extra directional records")
    result={"status":"PASS","combinations":len(combos),"blocks":len(meta),"samples":samples,
            "sizes":19,"angles":56,"depths":[8,10,12],"edge_filter":False,
            "input_sha256":digest(inp.read_bytes()),"output_sha256":digest(out.read_bytes()),
            "oracle_sha256":digest(oracle.read_bytes())}
    print("Strict independent directional prediction qualification PASS",json.dumps(result,sort_keys=True),flush=True)
    return result

def independent_filtered_prediction(build,root,fixtures):
    source=root/"filtered-pred-oracle-main.c"
    source.write_text(r"""
#include <stdio.h>
extern int cpv_filtered_pred_8(int,int,int,int,int,int,int,int,const int*,const int*);
extern int cpv_filtered_pred_16(int,int,int,int,int,int,int,int,const int*,const int*);
int main(int argc,char **argv){
    if(argc!=2)return 1;
    FILE *f=fopen(argv[1],"r");
    if(!f)return 2;
    int d,w,h,a,c,sm,mw,mh,n=0,t[128],l[128];
    while(fscanf(f,"%d",&d)==1){
        if(fscanf(f,"%d%d%d%d%d%d%d",&w,&h,&a,&c,&sm,&mw,&mh)!=7||w<4||w>64||h<4||h>64)return 3;
        const int ext=w<h?w:h;
        for(int i=0;i<w+ext;i++)if(fscanf(f,"%d",t+i)!=1)return 4;
        for(int i=0;i<h+ext;i++)if(fscanf(f,"%d",l+i)!=1)return 4;
        int rc=d==8?cpv_filtered_pred_8(d,w,h,a,c,sm,mw,mh,t,l):cpv_filtered_pred_16(d,w,h,a,c,sm,mw,mh,t,l);
        if(rc){fprintf(stderr,"angle case %d: %d\n",n,rc);return 5;}
        n++;
    }
    if(!feof(f)||!n||ferror(stdout))return 6;
    return fclose(f)!=0;
}
""")
    oracle=root/"filtered-pred-oracle"
    library=root/"dav1d-build/src/libdav1d.a"
    link=run(["cc","-O2",source,library,"-pthread","-lm","-o",oracle],check=False)
    (root/"filtered-pred-link.txt").write_bytes(link.stdout+b"\n"+link.stderr)
    require(link.returncode==0,"angle oracle link: "+link.stderr.decode(errors="replace")[-12000:])
    inp=fixtures/"filtered-pred-vectors.txt"
    rng=random.Random(0x46494c54)
    meta=[]
    combos=set()
    angles=sorted({base+3*delta for base in (45,67,90,113,135,157,180,203) for delta in range(-3,4)})
    require(len(angles)==56,"directional angle set")
    with inp.open("w",encoding="ascii",newline="\n") as stream:
        for d in (8,10,12):
            mx=(1<<d)-1
            for w,h in ITX_DIMS:
                nt,nl=w+min(w,h),h+min(w,h)
                patterns=[
                    (mx//2,[i*mx//(nt-1) for i in range(nt)],[(nl-1-i)*mx//(nl-1) for i in range(nl)]),
                    (0,[mx if i%2 else 0 for i in range(nt)],[0 if i%2 else mx for i in range(nl)]),
                    (rng.randrange(mx+1),[rng.randrange(mx+1) for _ in range(nt)],
                     [rng.randrange(mx+1) for _ in range(nl)])]
                for a in angles:
                    for sm in (0,1):
                        for mw,mh in ((w,h),(max(1,w//2),max(1,h//2))):
                            combos.add((d,w,h,a,sm,mw,mh))
                            for c,t,l in patterns:
                                # Nominal partial edges are already prepared;
                                # replicate their last available samples.
                                t1=t[:mw]+[t[mw-1]]*(nt-mw) if mw<w else t
                                l1=l[:mh]+[l[mh-1]]*(nl-mh) if mh<h else l
                                stream.write(" ".join(map(str,(d,w,h,a,c,sm,mw,mh,*t1,*l1)))+"\n")
                                meta.append((d,w,h,a,sm,mw,mh))
    require(len(combos)==12768 and len(meta)==38304,"filtered prediction coverage")
    # Stream reference output to disk instead of retaining all pixels in RAM.
    refout=root/"filtered-pred-reference.txt"
    with refout.open("wb") as dest:
        ref=subprocess.run([str(oracle),str(inp)],stdout=dest,stderr=subprocess.PIPE,timeout=180)
    (root/"filtered-pred-reference-error.txt").write_bytes(ref.stderr)
    require(ref.returncode==0,"angle oracle runtime: "+ref.stderr.decode(errors="replace")[-12000:])
    out=root/"filtered-pred-native.txt"
    run([build/"av1_directional_prediction_tests","--filtered-vectors",inp,out],timeout=180)
    samples=0
    with out.open("rb") as ns,refout.open("rb") as rs:
        for i,case in enumerate(meta):
            d,w,h,a,sm,mw,mh=case
            x,y=ns.readline(),rs.readline()
            xt,yt=x.split(),y.split()
            require(len(xt)==len(yt)==1+w*h and xt[0]==yt[0]==b"F",
                    f"angle prediction extent {i}: {case}")
            if x!=y:
                j=next((j for j,(u,v) in enumerate(zip(xt,yt)) if u!=v),-1)
                raise RuntimeError(f"angle prediction mismatch {i}: {case}; sample {j-1}; native={xt[j]} reference={yt[j]}")
            samples+=w*h
        require(not ns.read(1) and not rs.read(1),"extra directional records")
    result={"status":"PASS","combinations":len(combos),"blocks":len(meta),"samples":samples,
            "sizes":19,"angles":56,"depths":[8,10,12],"edge_filter":True,"smooth_contexts":2,"extent_cases":2,
            "input_sha256":digest(inp.read_bytes()),"output_sha256":digest(out.read_bytes()),
            "oracle_sha256":digest(oracle.read_bytes())}
    print("Strict independent filtered prediction qualification PASS",json.dumps(result,sort_keys=True),flush=True)
    return result

def independent_edge_preparation(build,root,fixtures):
    source=root/"edges-oracle-main.c"
    source.write_text(r"""
#include <stdio.h>
extern int cpv_edges_8(int,int,int,int,int,int,int,int,int,int,int,int,int,const int*,const int*);
extern int cpv_edges_16(int,int,int,int,int,int,int,int,int,int,int,int,int,const int*,const int*);
int main(int argc,char **argv){
    if(argc!=2)return 1;
    FILE *f=fopen(argv[1],"r");
    if(!f)return 2;
    int d,w,h,m,delta,ht,hl,tr,bl,filter,aw,ah,c,n=0,t[128],l[128];
    while(fscanf(f,"%d",&d)==1){
        if(fscanf(f,"%d%d%d%d%d%d%d%d%d%d%d%d",&w,&h,&m,&delta,&ht,&hl,&tr,&bl,&filter,&aw,&ah,&c)!=12||
           aw<4||aw>128||ah<4||ah>128)return 3;
        for(int i=0;i<aw;i++)if(fscanf(f,"%d",t+i)!=1)return 4;
        for(int i=0;i<ah;i++)if(fscanf(f,"%d",l+i)!=1)return 4;
        int rc=d==8?cpv_edges_8(d,w,h,m,delta,ht,hl,tr,bl,filter,aw,ah,c,t,l):
                    cpv_edges_16(d,w,h,m,delta,ht,hl,tr,bl,filter,aw,ah,c,t,l);
        if(rc){fprintf(stderr,"edges case %d: %d\n",n,rc);return 5;}
        n++;
    }
    if(!feof(f)||!n||ferror(stdout))return 6;
    return fclose(f)!=0;
}
""")
    oracle=root/"edges-oracle"
    library=root/"dav1d-build/src/libdav1d.a"
    link=run(["cc","-O2",source,library,"-pthread","-lm","-o",oracle],check=False)
    (root/"edges-link.txt").write_bytes(link.stdout+b"\n"+link.stderr)
    require(link.returncode==0,"edge oracle link: "+link.stderr.decode(errors="replace")[-12000:])
    inp=fixtures/"edge-prep-vectors.txt"
    rng=random.Random(0x45444745)
    meta=[]
    modes=[(0,0)]+[(m,a) for m in range(1,9) for a in range(-3,4)]+[(m,0) for m in range(9,13)]+[(13,a) for a in range(5)]
    require(len(modes)==66,"edge mode coverage")
    with inp.open("w",encoding="ascii",newline="\n") as stream:
        for d in (8,10,12):
            mx=(1<<d)-1
            for w,h in ITX_DIMS:
                # Four top/left states, four extension flag states, two
                # corner-filter states and three actual raster extents.
                extents=((max(4,w//2),max(4,h//2)),(w,h),(2*w,2*h))
                for m,delta in modes:
                    for ht,hl in ((0,0),(0,1),(1,0),(1,1)):
                        for tr,bl in ((0,0),(0,1),(1,0),(1,1)):
                            for filter in (0,1):
                                for aw,ah in extents:
                                    c=rng.randrange(mx+1)
                                    t=[rng.randrange(mx+1) for _ in range(aw)]
                                    l=[rng.randrange(mx+1) for _ in range(ah)]
                                    case=(d,w,h,m,delta,ht,hl,tr,bl,filter,aw,ah)
                                    stream.write(" ".join(map(str,(*case,c,*t,*l)))+"\n")
                                    meta.append(case)
    require(len(meta)==361152,"edge preparation case count")
    refout=root/"edges-reference.txt"
    with refout.open("wb") as dest:
        ref=subprocess.run([str(oracle),str(inp)],stdout=dest,stderr=subprocess.PIPE,timeout=180)
    (root/"edges-reference-error.txt").write_bytes(ref.stderr)
    require(ref.returncode==0,"edge oracle runtime: "+ref.stderr.decode(errors="replace")[-12000:])
    out=root/"edges-native.txt"
    run([build/"av1_intra_edges_tests","--external-vectors",inp,out],timeout=180)
    samples=0
    with out.open("rb") as ns,refout.open("rb") as rs:
        for i,case in enumerate(meta):
            d,w,h,*_=case
            x,y=ns.readline(),rs.readline()
            xt,yt=x.split(),y.split()
            require(len(xt)==len(yt)==4+2*w+2*h and xt[0]==yt[0]==b"E",
                    f"edge extent {i}: {case}")
            if x!=y:
                j=next((j for j,(u,v) in enumerate(zip(xt,yt)) if u!=v),-1)
                raise RuntimeError(f"edge preparation mismatch {i}: {case}; field {j}; native={xt[j]} reference={yt[j]}")
            samples+=1+2*w+2*h
        require(not ns.read(1) and not rs.read(1),"extra edge records")
    result={"status":"PASS","cases":len(meta),"edge_samples":samples,"mode_angle_cases":66,
            "sizes":19,"depths":[8,10,12],"availability_cases":4,"extension_cases":4,
            "filter_cases":2,"extent_cases":3,"input_sha256":digest(inp.read_bytes()),
            "output_sha256":digest(out.read_bytes()),"oracle_sha256":digest(oracle.read_bytes())}
    print("Strict independent edge preparation qualification PASS",json.dumps(result,sort_keys=True),flush=True)
    return result

def independent_raster_prediction(build,root,fixtures):
    source=root/"raster-pred-oracle-main.c"
    source.write_text(r"""
#include <stdio.h>
extern int cpv_raster_pred_8(int,int,int,int,int,int,int,int,unsigned);
extern int cpv_raster_pred_16(int,int,int,int,int,int,int,int,unsigned);
int main(int argc,char **argv){
    if(argc!=2)return 1;
    FILE *f=fopen(argv[1],"r");
    if(!f)return 2;
    int d,w,h,m,delta,k,filter,sm,n=0;
    unsigned seed;
    while(fscanf(f,"%d",&d)==1){
        if(fscanf(f,"%d%d%d%d%d%d%d%u",&w,&h,&m,&delta,&k,&filter,&sm,&seed)!=8)return 3;
        int rc=d==8?cpv_raster_pred_8(d,w,h,m,delta,k,filter,sm,seed):
                    cpv_raster_pred_16(d,w,h,m,delta,k,filter,sm,seed);
        if(rc){fprintf(stderr,"raster case %d: %d\n",n,rc);return 5;}
        n++;
    }
    if(!feof(f)||!n||ferror(stdout))return 6;
    return fclose(f)!=0;
}
""")
    oracle=root/"raster-pred-oracle"
    library=root/"dav1d-build/src/libdav1d.a"
    link=run(["cc","-O2",source,library,"-pthread","-lm","-o",oracle],check=False)
    (root/"raster-pred-link.txt").write_bytes(link.stdout+b"\n"+link.stderr)
    require(link.returncode==0,"raster prediction oracle link: "+link.stderr.decode(errors="replace")[-12000:])
    inp=fixtures/"raster-pred-vectors.txt"
    rng=random.Random(0x52415354)
    meta=[]
    modes=[(0,0)]+[(m,a) for m in range(1,9) for a in range(-3,4)]+[(m,0) for m in range(9,13)]
    require(len(modes)==61,"raster prediction modes")
    with inp.open("w",encoding="ascii",newline="\n") as stream:
        for d in (8,10,12):
            for w,h in ITX_DIMS:
                for m,delta in modes:
                    for k in range(8):
                        for filter in (0,1):
                            sm=(k+filter)%2
                            case=(d,w,h,m,delta,k,filter,sm,rng.randrange(65536))
                            stream.write(" ".join(map(str,case))+"\n")
                            meta.append(case)
    require(len(meta)==55632,"raster prediction case count")
    refout=root/"raster-pred-reference.txt"
    with refout.open("wb") as dest:
        ref=subprocess.run([str(oracle),str(inp)],stdout=dest,stderr=subprocess.PIPE,timeout=180)
    (root/"raster-pred-reference-error.txt").write_bytes(ref.stderr)
    require(ref.returncode==0,"raster prediction oracle runtime: "+ref.stderr.decode(errors="replace")[-12000:])
    out=root/"raster-pred-native.txt"
    run([build/"av1_raster_prediction_tests","--external-vectors",inp,out],timeout=180)
    samples=0
    with out.open("rb") as ns,refout.open("rb") as rs:
        for i,case in enumerate(meta):
            d,w,h,*_=case
            x,y=ns.readline(),rs.readline()
            xt,yt=x.split(),y.split()
            require(len(xt)==len(yt)==3+w*h and xt[0]==yt[0]==b"P",
                    f"raster prediction extent {i}: {case}")
            if x!=y:
                j=next((j for j,(u,v) in enumerate(zip(xt,yt)) if u!=v),-1)
                raise RuntimeError(f"raster prediction mismatch {i}: {case}; field {j}; native={xt[j]} reference={yt[j]}")
            samples+=w*h
        require(not ns.read(1) and not rs.read(1),"extra raster prediction records")
    result={"status":"PASS","cases":len(meta),"samples":samples,"mode_angle_cases":61,
            "sizes":19,"depths":[8,10,12],"raster_cases":8,"filter_cases":2,
            "input_sha256":digest(inp.read_bytes()),"output_sha256":digest(out.read_bytes()),
            "oracle_sha256":digest(oracle.read_bytes())}
    print("Strict independent raster prediction qualification PASS",json.dumps(result,sort_keys=True),flush=True)
    return result

def independent_filter_raster(build,root,fixtures):
    # Reuse the already built independent composed edge/prediction oracle.
    oracle=root/"raster-pred-oracle"
    inp=fixtures/"filter-raster-vectors.txt"
    rng=random.Random(0x46495241)
    meta=[]
    with inp.open("w",encoding="ascii",newline="\n") as stream:
        for d in (8,10,12):
            for w,h in ITX_DIMS:
                if max(w,h)>32:continue
                for mode in range(5):
                    for k in range(8):
                        for flag in (0,1):
                            case=(d,w,h,13,mode,k,flag,(k+flag)%2,rng.randrange(65536))
                            stream.write(" ".join(map(str,case))+"\n")
                            meta.append(case)
    require(len(meta)==3360,"filter raster vector count")
    ref=run([oracle,inp],timeout=180)
    (root/"filter-raster-reference.txt").write_bytes(ref.stdout)
    out=root/"filter-raster-native.txt"
    run([build/"av1_raster_prediction_tests","--external-vectors",inp,out])
    a,b=out.read_bytes().splitlines(),ref.stdout.splitlines()
    require(len(a)==len(b)==len(meta),"filter raster record count")
    samples=0
    for i,(x,y,case) in enumerate(zip(a,b,meta)):
        d,w,h,_,m,*_=case
        require(len(x.split())==len(y.split())==3+w*h and
                x.startswith(f"P 13 {m} ".encode()),"filter raster record extent")
        require(x==y,f"filter raster mismatch {i}: {case}")
        samples+=w*h
    require(samples==802560 and out.read_bytes()==ref.stdout,"filter raster exact sample count")
    result={"status":"PASS","cases":len(meta),"samples":samples,"sizes":14,"modes":5,
            "depths":[8,10,12],"raster_cases":8,"filter_cases":2,
            "input_sha256":digest(inp.read_bytes()),"output_sha256":digest(out.read_bytes()),
            "oracle_sha256":digest(oracle.read_bytes())}
    print("Strict independent filter raster qualification PASS",json.dumps(result,sort_keys=True),flush=True)
    return result

def real_filter_raster(build,root,fixtures,rows,report,save):
    inputs,outputs=[],[]
    modes,depths,sizes,availability=set(),set(),set(),set()
    samples=0
    files=0
    saved_rows=0
    for row in rows:
        raw=(root/(Path(row["file"]).stem+".reference.txt")).read_bytes()
        require(digest(raw)==row["reference_sha256"],"filter replay reference identity")
        fi=filter_mode_records(raw)
        require(row["blocks"]["filter_intra_exact"] and len(fi)==row["blocks"]["filter_intra_calls"],
                "filter replay decoded mode coverage")
        seen=set()
        for line in raw.decode("ascii").splitlines():
            if not line.startswith("FR "):continue
            v=list(map(int,line.split()[1:]))
            require(len(v)>=12,"filter replay header")
            r,c,d,w,h,m,ht,hl,aw,ah,saved,corner=v[:12]
            require((r,c) not in seen and fi.get((r,c))==[w,h,m] and d in (8,10,12) and
                    ht in (0,1) and hl in (0,1) and 4<=aw<=w and 4<=ah<=h and
                    aw%4==ah%4==0 and saved in (0,1) and saved<=ht and
                    0<=corner<(1<<d),"filter replay metadata")
            n=ht*aw+hl*ah
            require(len(v)==12+n+w*h and all(0<=x<(1<<d) for x in v[12:]),
                    "filter replay sample extent/range")
            inputs.append(" ".join(map(str,v[2:12+n]))+"\n")
            outputs.append(" ".join(map(str,("P",13,m,*v[12+n:])))+"\n")
            seen.add((r,c));modes.add(m);depths.add(d);sizes.add((w,h))
            availability.add(ht+2*hl);samples+=w*h;saved_rows+=saved
        require(seen==fi.keys(),"filter replay missing reference pixel records")
        files+=bool(fi)
    result={"status":"COVERAGE_FAIL","corpus":len(rows),"files":files,"cases":len(inputs),
            "samples":samples,"modes":sorted(modes),"depths":sorted(depths),
            "sizes":[list(x) for x in sorted(sizes)],"availability":sorted(availability),
            "saved_top_rows":saved_rows}
    report["real_filter_raster"]=result
    save()
    print("Real filter raster coverage observed",json.dumps(result,sort_keys=True),flush=True)
    require(len(rows)==50 and files>0 and len(inputs)>0 and samples>0,
            "real Filter Intra coverage absent")
    inp=fixtures/"real-filter-raster-vectors.txt"
    inp.write_bytes("".join(inputs).encode("ascii"))
    ref="".join(outputs).encode("ascii")
    (root/"real-filter-raster-reference.txt").write_bytes(ref)
    out=root/"real-filter-raster-native.txt"
    run([build/"av1_raster_prediction_tests","--real-filter",inp,out])
    actual=out.read_bytes()
    require(actual==ref,"real Filter Intra raster prediction mismatch")
    result.update(status="PASS",input_sha256=digest(inp.read_bytes()),output_sha256=digest(actual))
    print("Strict real filter raster qualification PASS",json.dumps(result,sort_keys=True),flush=True)
    return result



def real_superres_frames(build,root,fixtures,exe,manifest,report,save):
    # Test-only independent encoder. Use the C API because FFmpeg's
    # aom-params does not expose the fixed-superres configuration fields.
    ff,_,env=screen_tools(build,manifest["revision"])
    source=root/"superres-encoder.c"
    source.write_text(r"""
#include <aom/aom_encoder.h>
#include <aom/aomcx.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#define TRY(x) do { if((x)!=AOM_CODEC_OK){fprintf(stderr,"%s: %s\n",#x,aom_codec_error(&ctx));return 1;} }while(0)
int main(int argc,char**argv){
    if(argc!=7&&argc!=11&&argc!=14&&argc!=15)return 2;
    unsigned w=atoi(argv[1]),h=atoi(argv[2]),d=atoi(argv[3]),den=atoi(argv[4]),fmt=atoi(argv[5]);
    const int custom=argc>=11,lr=argc>=14?atoi(argv[13]):custom;
    const int pattern=custom?atoi(argv[7]):0,q=custom?atoi(argv[8]):30,speed=custom?atoi(argv[9]):6,seed=custom?atoi(argv[10]):0;
    const int cols=argc>=14?atoi(argv[11]):0,rows=argc>=14?atoi(argv[12]):0;
    const int grain=argc==15?atoi(argv[14]):0;
    aom_codec_ctx_t ctx={0};aom_codec_enc_cfg_t cfg;
    TRY(aom_codec_enc_config_default(aom_codec_av1_cx(),&cfg,AOM_USAGE_GOOD_QUALITY));
    cfg.g_w=w;cfg.g_h=h;cfg.g_timebase.num=1;cfg.g_timebase.den=1;cfg.g_threads=1;
    cfg.g_lag_in_frames=0;cfg.g_limit=1;cfg.g_error_resilient=0;
    cfg.g_profile=fmt==2&&d<12?1:d==12||fmt==1?2:0;
    cfg.g_bit_depth=(aom_bit_depth_t)d;cfg.g_input_bit_depth=d;cfg.monochrome=fmt==3;
    cfg.rc_end_usage=AOM_Q;cfg.rc_min_quantizer=q;cfg.rc_max_quantizer=q;
    cfg.rc_superres_mode=den==8?AOM_SUPERRES_NONE:AOM_SUPERRES_FIXED;cfg.rc_superres_denominator=den;cfg.rc_superres_kf_denominator=den;
    TRY(aom_codec_enc_init(&ctx,aom_codec_av1_cx(),&cfg,d>8?AOM_CODEC_USE_HIGHBITDEPTH:0));
    TRY(aom_codec_control(&ctx,AOME_SET_CPUUSED,speed));
    TRY(aom_codec_control(&ctx,AV1E_SET_ENABLE_SUPERRES,den!=8));
    if(grain)TRY(aom_codec_control(&ctx,AV1E_SET_FILM_GRAIN_TEST_VECTOR,grain));
    TRY(aom_codec_control(&ctx,AV1E_SET_ENABLE_RESTORATION,lr));
    if(lr||cols||rows){TRY(aom_codec_control(&ctx,AV1E_SET_ENABLE_INTRABC,0));TRY(aom_codec_control(&ctx,AV1E_SET_SUPERBLOCK_SIZE,AOM_SUPERBLOCK_SIZE_64X64));}
    TRY(aom_codec_control(&ctx,AV1E_SET_ENABLE_CDEF,1));
    TRY(aom_codec_control(&ctx,AV1E_SET_TILE_COLUMNS,cols));
    TRY(aom_codec_control(&ctx,AV1E_SET_TILE_ROWS,rows));
    TRY(aom_codec_control(&ctx,AOME_SET_CQ_LEVEL,q));
    aom_image_t img;
    const aom_img_fmt_t form=fmt==1?AOM_IMG_FMT_I422:fmt==2?AOM_IMG_FMT_I444:AOM_IMG_FMT_I420;
    if(!aom_img_alloc(&img,form|(d>8?AOM_IMG_FMT_HIGHBITDEPTH:0),w,h,32))return 3;
    img.bit_depth=d;img.monochrome=fmt==3;
    for(unsigned p=0;p<(fmt==3?1:3);p++){
        unsigned pw=(w+(p?img.x_chroma_shift:0))>>(p?img.x_chroma_shift:0);
        unsigned ph=(h+(p?img.y_chroma_shift:0))>>(p?img.y_chroma_shift:0);
        for(unsigned y=0;y<ph;y++)for(unsigned x=0;x<pw;x++){
            unsigned v=(32+((x*3+y*5+((x/13+y/9)%3)*37+p*39)%190))<<(d-8);
            if(lr){
                uint32_t z=(x+1)*UINT32_C(0x9e3779b9)^(y+1)*UINT32_C(0x85ebca6b)^(p+1)*UINT32_C(0xc2b2ae35)^(uint32_t)seed;
                z^=z>>16;z*=UINT32_C(0x7feb352d);z^=z>>15;
                int noise=(int)(z%25)-12;
                int val=pattern==0?85+(int)(75*x/pw)+(int)(45*y/ph)+noise:
                    pattern==1?36+(int)((x/27+2*(y/35)+p)%4)*52+noise:
                    pattern==2?128+((int)((x+y+p*3)%17)-8)*2+noise:
                    105+(int)((x/8+y/8)%2)*18+noise;
                if(val<16)val=16;if(val>235)val=235;
                v=((unsigned)val<<(d-8))+(z&((1u<<(d-8))-1));
            }
            if(d>8)((uint16_t*)(img.planes[p]+y*img.stride[p]))[x]=v;
            else img.planes[p][y*img.stride[p]+x]=v;
        }
    }
    TRY(aom_codec_encode(&ctx,&img,0,1,AOM_EFLAG_FORCE_KF));
    aom_codec_iter_t it=NULL;const aom_codec_cx_pkt_t* pkt;
    FILE*f=fopen(argv[6],"wb");if(!f)return 4;unsigned count=0;
    while((pkt=aom_codec_get_cx_data(&ctx,&it)))if(pkt->kind==AOM_CODEC_CX_FRAME_PKT){
        if(fwrite(pkt->data.frame.buf,1,pkt->data.frame.sz,f)!=pkt->data.frame.sz)return 5;
        count++;
    }
    if(fclose(f))return 6;
    printf("%s\n",aom_codec_version_str());
    aom_img_free(&img);aom_codec_destroy(&ctx);return count==1?0:7;
}
""")
    encoder=root/"superres-encoder"
    enc_env=os.environ.copy()
    link=run(["cc","-O2",source,"-laom","-o",encoder],check=False)
    if link.returncode:
        # Extract reference-only development/runtime packages locally;
        # never modify the runner or link the product against libaom.
        sdk=root/"superres-encoder-sdk";sdk.mkdir()
        run(["apt-get","download","libaom-dev","libaom3"],cwd=sdk,timeout=180)
        packages=sorted(sdk.glob("*.deb"))
        require(len(packages)==2,"superres encoder package count")
        for package in packages:run(["dpkg-deb","-x",package,sdk/"extracted"])
        inc=sdk/"extracted/usr/include";lib=sdk/"extracted/usr/lib/x86_64-linux-gnu"
        enc_env["LD_LIBRARY_PATH"]=str(lib)
        link=run(["cc","-O2","-I",inc,source,"-L",lib,"-laom","-o",encoder],check=False)
    (root/"superres-encoder-link.txt").write_bytes(link.stdout+b"\n"+link.stderr)
    require(link.returncode==0,"superres encoder build: "+link.stderr.decode(errors="replace"))
    result={"status":"MISMATCH","files":0,"samples":0,"dual_oracle_files":0,
            "depths":[],"denominators":[],"layouts":[],"rows":[],"encoder_sha256":digest(encoder.read_bytes())}
    report["real_superres_frames"]=result
    depths=set();denominators=set();layouts=set();versions=set()
    cases=((131,97,8,9,0),(133,99,10,10,0),(135,101,12,11,0),(137,103,8,12,3),
           (139,105,10,13,2),(141,107,12,14,1),(143,109,8,15,1),(145,111,12,16,2))
    for w,h,d,den,fmt in cases:
        name=f"superres-real-{den:02d}.obu";obu=fixtures/name
        versions.add(run([encoder,w,h,d,den,fmt,obu],env=enc_env).stdout.decode().strip())
        payload=obu.read_bytes();ivf=root/f"superres-real-{den:02d}.ivf";yuv=ivf.with_suffix(".yuv")
        ivf.write_bytes(struct.pack("<4sHH4sHHIIII",b"DKIF",0,32,b"AV01",w,h,1,1,1,0)+struct.pack("<IQ",len(payload),0)+payload)
        try:
            seq=json.loads(run([build/"av1_sequence_probe",obu]).stdout)
            frame=json.loads(run([build/"av1_frame_prefix_probe",obu]).stdout)
            grain=json.loads(run([build/"av1_grain_header_probe",obu]).stdout)
            fh=json.loads(run([build/"av1_filter_header_probe",obu]).stdout)
            tiles=json.loads(run([build/"av1_tile_layout_probe",obu]).stdout)
            mono,sx,sy=((0,1,1),(0,1,0),(0,0,0),(1,0,0))[fmt]
            require(seq["superres"] and frame["use_superres"] and frame["superres_denom"]==den and
                    frame["width"]==(w*8+den//2)//den and frame["upscaled_width"]==w and frame["height"]==h and
                    seq["depth"]==d and seq["mono"]==mono and (mono or (seq["sx"],seq["sy"])==(sx,sy)) and
                    not grain["apply"] and not any(fh["restoration_type"]) and
                    len(tiles["col_starts"])==len(tiles["row_starts"])==2,"real superres fixture header "+name)
            # Independent bitstream trace confirms active superres rather
            # than trusting only the encoder or native header parser.
            trace=run([ff,"-hide_banner","-i",ivf,"-c","copy","-bsf:v","trace_headers","-f","null","-"],env=env).stderr.decode(errors="replace")
            require(re.search(r"\buse_superres\s+1\s*=\s*1\b",trace) and
                    re.search(r"\bcoded_denom\s+[01]{3}\s*=\s*"+str(den-9)+r"\b",trace),"independent active superres header "+name)
            run([exe,"--threads","1","--framedelay","1","--demuxer","ivf","--muxer","yuv","--filmgrain","0","-i",ivf,"-o",yuv],timeout=90)
            expected,values=deblocked_reference(yuv.read_bytes(),w,h,d,mono,sx,sy)
            pix=("yuv420p","yuv422p","yuv444p","gray")[fmt]+(str(d)+"le" if d>8 else "")
            aomraw=run([ff,"-v","error","-xerror","-err_detect","explode","-c:v","libaom-av1","-i",ivf,
                        "-frames:v","1","-pix_fmt",pix,"-f","rawvideo","-"],env=env,timeout=90).stdout
            aom,_=deblocked_reference(aomraw,w,h,d,mono,sx,sy)
            require(aom==expected,"superres independent decoder disagreement "+name)
            nr="NR "+" ".join(map(str,[0,seq["profile"],seq["primaries"],seq["transfer"],seq["matrix"],
                                      seq["full_range"],seq["chroma_position"],frame["render_width"],frame["render_height"]]))+"\n"
            expected=nr.encode("ascii")+expected
            native=run([build/"av1_residual_trace_probe",obu,"--native-raster"],timeout=90,check=False)
            stem=root/Path(name).stem
            stem.with_suffix(".reference.txt").write_bytes(expected)
            stem.with_suffix(".native.txt").write_bytes(native.stdout)
            stem.with_suffix(".error.txt").write_bytes(native.stderr)
            entry={"file":name,"sha256":digest(payload),"status":"MISMATCH","exit":native.returncode,
                   "samples":len(values),"width":w,"coded_width":frame["width"],"height":h,"depth":d,
                   "denominator":den,"layout":[mono,sx,sy],"native_sha256":digest(native.stdout),
                   "reference_sha256":digest(expected),"dual_oracle":True,
                   "error":native.stderr.decode(errors="replace")[-2000:]}
            result["rows"].append(entry);save()
            if native.stdout!=expected:
                a,b=native.stdout.splitlines(),expected.splitlines()
                i=next((i for i,(x,y) in enumerate(zip(a,b)) if x!=y),min(len(a),len(b)))
                av=a[i].split() if i<len(a) else [];bv=b[i].split() if i<len(b) else []
                j=next((j for j,(x,y) in enumerate(zip(av,bv)) if x!=y),min(len(av),len(bv)))
                entry["first_difference"]={"line":i,"token":j,"native":[x.decode() for x in av[j:j+1]],
                                           "reference":[x.decode() for x in bv[j:j+1]]};save()
            require(native.returncode==0 and native.stdout==expected,"superres native raster mismatch "+name+" "+str(entry.get("first_difference",entry["error"])))
            require(obu.read_bytes()==payload,"superres source modified")
            entry["status"]="EXACT";result["files"]+=1;result["samples"]+=len(values);result["dual_oracle_files"]+=1
            depths.add(d);denominators.add(den);layouts.add((mono,sx,sy));save()
            print("Native real superres",name,"EXACT",len(values),frame["width"],w,flush=True)
        finally:
            ivf.unlink(missing_ok=True);yuv.unlink(missing_ok=True)
    require(result["files"]==result["dual_oracle_files"]==len(cases)==8 and depths=={8,10,12} and
            denominators==set(range(9,17)) and len(layouts)==4 and len(versions)==1,"real superres coverage")
    result.update(status="PASS",depths=sorted(depths),denominators=sorted(denominators),
                  layouts=[list(x) for x in sorted(layouts)],encoder_version=next(iter(versions)))
    print("Strict real superres frame qualification PASS",json.dumps({k:v for k,v in result.items() if k!="rows"},sort_keys=True),flush=True)
    return result


def real_superres_restoration(build,root,fixtures,exe,manifest,report,save, multi=False):
    ff,_,env=screen_tools(build,manifest["revision"])
    encoder=root/"superres-encoder"
    enc_env=os.environ.copy()
    sdk=root/"superres-encoder-sdk/extracted/usr/lib/x86_64-linux-gnu"
    if sdk.is_dir():enc_env["LD_LIBRARY_PATH"]=str(sdk)
    common=[exe,"--threads","1","--framedelay","1","--demuxer","ivf","--muxer","yuv","--filmgrain","0"]
    result={"status":"MISMATCH","files":0,"samples":0,"dual_oracle_files":0,"wiener_stripes":0,
            "sgr_stripes":0,"wiener_changed":0,"sgr_changed":0,"coverage":[],"attempts":[],"rows":[]}
    report["real_superres_multi" if multi else "real_superres_restoration"]=result
    wanted={"wiener","sgr","depth-8","depth-10","depth-12","saved-top","saved-bottom"}
    if multi:wanted|={"horizontal-tiles","vertical-tiles","grid-tiles","no-lr","active-lr","cross-x","cross-y"}
    result["required_coverage"]=sorted(wanted)
    covered=set()
    cases=[(d,fmt,w,h,den,pattern,q,speed)
           for w,h,den,pattern,q,speed in ((385,193,9,0,32,0),(385,193,13,1,44,0),
                (513,257,11,2,32,0),(385,193,16,3,38,2),(385,193,10,1,22,0),
                (513,257,15,0,44,2),(385,193,12,2,44,0),(513,257,14,3,22,0))
           for d,fmt in ((8,3),(10,0),(12,0),(8,0),(10,2),(12,1))]
    if multi:
        # Fixed no-LR layouts plus bounded active LR search. Use larger coded
        # frames so libaom cannot silently collapse the requested tile grid.
        cases=[(8,0,641,257,9,0,30,6,1,0,0),
               (10,0,385,321,12,0,30,6,0,1,0),
               (12,2,641,321,16,0,30,6,1,1,0)]+[
            (d,fmt,w,h,den,pattern,q,speed,cols,rows,1)
            for w,h,den,pattern,q,speed,cols,rows in (
                (641,321,9,0,32,0,1,1),(641,321,13,1,44,0,1,1),
                (769,385,11,2,32,0,1,0),(641,385,16,3,38,2,0,1),
                (641,321,10,1,22,0,1,1),(769,385,15,0,44,2,1,1),
                (641,321,12,2,44,0,1,1),(769,385,14,3,22,0,1,1))
            for d,fmt in ((8,3),(10,0),(12,0),(8,0),(10,2),(12,1))]
    else:cases=[(*c,0,0,1) for c in cases]
    result["candidate_limit"]=len(cases)
    work=root/("superres-multi-search" if multi else "superres-lr-search");work.mkdir()
    for i,(d,fmt,w,h,den,pattern,q,speed,cols,rows,lr_enabled) in enumerate(cases):
        if wanted<=covered:break
        name=f"superres-{'multi' if multi else 'lr'}-{i:03d}";obu=work/(name+".obu");ivf=work/(name+".ivf")
        raw=work/(name+".yuv");basepath=work/(name+".base.yuv")
        args=[encoder,w,h,d,den,fmt,obu,pattern,q,speed,0x535200+i]
        if multi:args.extend((cols,rows,lr_enabled))
        enc=run(args,env=enc_env,timeout=120,check=False)
        attempt={"name":name,"depth":d,"format":fmt,"width":w,"height":h,"denominator":den,
                 "pattern":pattern,"quantizer":q,"speed":speed,"requested_tiles":[1<<cols,1<<rows],"lr_enabled":lr_enabled};result["attempts"].append(attempt)
        try:
            if enc.returncode:
                attempt.update(status="ENCODER_REJECTED",error=enc.stderr.decode(errors="replace")[-2000:])
                require(not multi or lr_enabled,"mandatory multi-tile no-LR encoding "+name+" "+attempt["error"])
                continue
            payload=obu.read_bytes()
            ivf.write_bytes(struct.pack("<4sHH4sHHIIII",b"DKIF",0,32,b"AV01",w,h,1,1,1,0)+struct.pack("<IQ",len(payload),0)+payload)
            trace=run(common+["-i",ivf,"-o",raw],timeout=120).stdout
            rm=restoration_map_records(trace);sm=sgr_map_records(trace)
            wi={k[1:]:v for k,v in rm.items() if k[0]=="RW"}
            sg={k[1:]:v for k,v in sm.items() if k[0]=="RS"}
            if not (wi or sg) and lr_enabled:attempt["status"]="NO_ACTIVE_RESTORATION";continue
            if not lr_enabled:require(not (wi or sg),"multi-tile LR-disabled dispatch")
            # Active DSP dispatch must be backed by actual entropy records.
            ru={k[1:]:v for k,v in rm.items() if k[0]=="RU"}
            su={k[1:]:v for k,v in sm.items() if k[0]=="SU"}
            require((bool(ru) or not lr_enabled) and bool(wi)==any(v[3]==1 for v in ru.values()) and
                    bool(sg)==bool(su) and su.keys()=={k for k,v in ru.items() if v[3]==2},
                    "superres LR incomplete independent entropy trace "+name)
            attempt["reference_units"]=len(ru)
            run(common+["--inloopfilters","norestoration","-i",ivf,"-o",basepath],timeout=120)
            mono,sx,sy=((0,1,1),(0,1,0),(0,0,0),(1,0,0))[fmt]
            before,bv=deblocked_reference(basepath.read_bytes(),w,h,d,mono,sx,sy)
            expected,fv=deblocked_reference(raw.read_bytes(),w,h,d,mono,sx,sy)
            sizes=[((w+(sx if p else 0))>>(sx if p else 0),(h+(sy if p else 0))>>(sy if p else 0)) for p in range(1 if mono else 3)]
            offsets=[sum(a*b for a,b in sizes[:p]) for p in range(len(sizes))]
            ownership=bytearray(len(bv));changed=[0,0,0];features=set()
            # Independent trace_headers verifies actual tiling and active
            # superres, rather than trusting requested encoder controls.
            tile_info=json.loads(run([build/"av1_tile_layout_probe",obu]).stdout)
            tile_x=tile_info["col_starts"];tile_y=tile_info["row_starts"]
            actual_tiles=[len(tile_x)-1,len(tile_y)-1]
            require(actual_tiles==[1<<cols,1<<rows],"unexpected tile layout "+name+" "+str(actual_tiles))
            if multi:
                header_trace=run([ff,"-hide_banner","-i",ivf,"-c","copy","-bsf:v","trace_headers","-f","null","-"],env=env).stderr.decode(errors="replace")
                require(re.search(r"\buse_superres\s+1\s*=\s*1\b",header_trace) and
                        re.search(r"\bcoded_denom\s+[01]{3}\s*=\s*"+str(den-9)+r"\b",header_trace),
                        "multi-tile independent superres header "+name)
                if cols:features.add("horizontal-tiles")
                if rows:features.add("vertical-tiles")
                if cols and rows:features.add("grid-tiles")
                if not lr_enabled:features.add("no-lr")
                # Tile edge in display coordinates is fractional for many
                # denominators. Compare ownership using integer numerators.
                x_edges=[4*x*den for x in tile_x[1:-1]]
                y_edges=[4*y for y in tile_y[1:-1]]
            for kind,regions in ((1,wi),(2,sg)):
                for p,y,x,sw,sh,e,*_ in regions.values():
                    pw,ph=sizes[p];require(x+sw<=pw and y+sh<=ph,"superres LR stripe extent")
                    local=0
                    for yy in range(y,y+sh):
                        for xx in range(x,x+sw):
                            k=offsets[p]+yy*pw+xx
                            require(not ownership[k],"superres LR ownership overlap")
                            ownership[k]=kind;local+=bv[k]!=fv[k]
                    changed[kind]+=local
                    if local:
                        if e&4:features.add("saved-top")
                        if e&8:features.add("saved-bottom")
                        if multi:
                            px=8<<(sx if p else 0);py=1<<(sy if p else 0)
                            if any(x*px<edge<(x+sw)*px for edge in x_edges):features.add("cross-x")
                            if any(y*py<edge<(y+sh)*py for edge in y_edges):features.add("cross-y")
            require(all(a==b for a,b,t in zip(bv,fv,ownership) if not t),"superres LR NONE changed")
            if changed[1]:features.add("wiener")
            if changed[2]:features.add("sgr")
            if sum(changed):
                features.add("depth-"+str(d))
                if multi:features.add("active-lr")
            attempt.update(wiener_stripes=len(wi),sgr_stripes=len(sg),changed=changed[1:],coverage=sorted(features))
            print("Superres LR candidate",name,len(wi),len(sg),changed[1:],sorted(features),flush=True)
            if not features-covered and (not multi or lr_enabled):attempt["status"]="NO_NEW_COVERAGE";continue
            # Selection is independent of native success; mismatch is fatal.
            seq=json.loads(run([build/"av1_sequence_probe",obu]).stdout)
            frame=json.loads(run([build/"av1_frame_prefix_probe",obu]).stdout)
            tiles=json.loads(run([build/"av1_tile_layout_probe",obu]).stdout)
            grain=json.loads(run([build/"av1_grain_header_probe",obu]).stdout)
            require(seq["depth"]==d and seq["superres"] and frame["use_superres"] and frame["superres_denom"]==den and
                    frame["upscaled_width"]==w and frame["height"]==h and not grain["apply"] and
                    [len(tiles["col_starts"])-1,len(tiles["row_starts"])-1]==actual_tiles,"superres LR fixture header")
            require(seq["mono"]==mono and (mono or (seq["sx"],seq["sy"])==(sx,sy)),"superres LR layout")
            evidence={}
            # Preserve the first selected fixture and independent trace
            # even if a subsequent native comparison fails.
            dst=fixtures/(name+".obu");dst.write_bytes(payload)
            (root/(name+".dispatch-reference.txt")).write_bytes(trace)
            attempt["sha256"]=digest(payload);attempt["status"]="SELECTED";save()
            def compare_records(mode,actual,reference):
                missing=sorted(reference.keys()-actual.keys())
                extra=sorted(actual.keys()-reference.keys())
                different=sorted(k for k in actual.keys()&reference.keys() if actual[k]!=reference[k])
                if missing or extra or different:
                    detail={"mode":mode,"reference_records":len(reference),"native_records":len(actual),
                            "missing":missing[:8],"extra":extra[:8],"different":len(different)}
                    if different:
                        key=different[0];av=actual[key];bv=reference[key]
                        j=next((j for j,(a,b) in enumerate(zip(av,bv)) if a!=b),min(len(av),len(bv)))
                        detail.update(key=key,token=j,native=av[j:j+1],reference=bv[j:j+1])
                    attempt.update(status="MISMATCH",difference=detail);save()
                    raise RuntimeError("superres LR "+name+" "+json.dumps(detail,sort_keys=True))
            for mode,records,parser in (("--restoration-map",rm,restoration_map_records),("--sgr-map",sm,sgr_map_records)):
                p=run([build/"av1_residual_trace_probe",obu,mode],timeout=90,check=False)
                (root/(name+mode+".native.txt")).write_bytes(p.stdout)
                (root/(name+mode+".error.txt")).write_bytes(p.stderr)
                require(p.returncode==0,"superres LR "+mode+" "+name+" "+p.stderr.decode(errors="replace")[-2000:])
                compare_records(mode,parser(p.stdout,True),records)
                evidence[mode]=digest(p.stdout)
            for mode,marker,regions in (("--wiener-halo","RH",wi),("--sgr-halo","SH",sg)):
                refhalo=wiener_halo_records(trace,marker=marker)
                require(refhalo.keys()==regions.keys(),"superres LR reference halo count")
                p=run([build/"av1_residual_trace_probe",obu,mode],timeout=90,check=False)
                (root/(name+mode+".native.txt")).write_bytes(p.stdout)
                (root/(name+mode+".error.txt")).write_bytes(p.stderr)
                require(p.returncode==0,"superres LR "+mode+" "+name+" "+p.stderr.decode(errors="replace")[-2000:])
                compare_records(mode,wiener_halo_records(p.stdout,native=True,marker=marker),refhalo)
                evidence[mode]=digest(p.stdout)
            p=run([build/"av1_residual_trace_probe",obu,"--upscaled-cdef"],timeout=90,check=False)
            (root/(name+"-upscaled-cdef.native.txt")).write_bytes(p.stdout)
            (root/(name+"-upscaled-cdef.reference.txt")).write_bytes(before)
            (root/(name+"-upscaled-cdef.error.txt")).write_bytes(p.stderr)
            require(p.returncode==0 and p.stdout==before,"superres LR CDEF mismatch "+name);evidence["--upscaled-cdef"]=digest(before)
            pix=("yuv420p","yuv422p","yuv444p","gray")[fmt]+(str(d)+"le" if d>8 else "")
            aom=run([ff,"-v","error","-xerror","-err_detect","explode","-c:v","libaom-av1","-i",ivf,
                     "-frames:v","1","-pix_fmt",pix,"-f","rawvideo","-"],env=env,timeout=120).stdout
            aom,_=deblocked_reference(aom,w,h,d,mono,sx,sy)
            require(aom==expected,"superres LR dual oracle mismatch "+name)
            nr="NR "+" ".join(map(str,[0,seq["profile"],seq["primaries"],seq["transfer"],seq["matrix"],
                                      seq["full_range"],seq["chroma_position"],frame["render_width"],frame["render_height"]]))+"\n"
            expected=nr.encode("ascii")+expected
            p=run([build/"av1_residual_trace_probe",obu,"--native-raster"],timeout=90,check=False)
            (root/(name+".reference.txt")).write_bytes(expected)
            (root/(name+".native.txt")).write_bytes(p.stdout)
            (root/(name+".error.txt")).write_bytes(p.stderr)
            require(p.returncode==0 and p.stdout==expected,"superres LR final mismatch "+name+" "+p.stderr.decode(errors="replace")[-2000:])
            require(obu.read_bytes()==payload,"superres LR source modified")
            evidence["--native-raster"]=digest(expected)
            require(dst.read_bytes()==payload,"superres LR preserved fixture identity")
            entry={"file":dst.name,"sha256":digest(payload),"status":"EXACT","samples":len(fv),"depth":d,
                   "denominator":den,"width":w,"height":h,"layout":[mono,sx,sy],"coverage":sorted(features),
                   "tiles":actual_tiles,"lr_enabled":bool(lr_enabled),
                   "wiener_stripes":len(wi),"sgr_stripes":len(sg),"wiener_changed":changed[1],"sgr_changed":changed[2],
                   "dual_oracle":True,"evidence":evidence}
            result["rows"].append(entry);result["files"]+=1;result["dual_oracle_files"]+=1
            for key in ("samples","wiener_stripes","sgr_stripes","wiener_changed","sgr_changed"):result[key]+=entry[key]
            covered|=features;result["coverage"]=sorted(covered);attempt["status"]="EXACT";save()
            print("Native superres LR",name,"EXACT",len(fv),changed[1:],flush=True)
        finally:
            for path in (obu,ivf,raw,basepath):path.unlink(missing_ok=True)
    require(wanted<=covered and result["files"]==result["dual_oracle_files"] and
            result["wiener_changed"]>0 and result["sgr_changed"]>0,"superres LR active coverage "+str(sorted(wanted-covered)))
    result["status"]="PASS"
    print("Strict superres multi qualification PASS" if multi else "Strict superres LR qualification PASS",json.dumps({k:v for k,v in result.items() if k not in ("rows","attempts")},sort_keys=True),flush=True)
    return result


def independent_grain(build,root,fixtures):
    source=root/"grain-oracle.c"
    source.write_text(r"""
#include <stdio.h>
extern void cpv_grain_random_8(unsigned,int,int);
extern void cpv_grain_scale_8(int,int,const int*,const int*);
extern void cpv_grain_scale_16(int,int,const int*,const int*);
extern void cpv_grain_8(int,int,int,int,int,int,int,int,int,const int*,const int*);
extern void cpv_grain_16(int,int,int,int,int,int,int,int,int,const int*,const int*);
int main(int argc,char**argv){
    if(argc!=2)return 1;FILE*f=fopen(argv[1],"r");if(!f)return 2;
    char mode;int count=0;
    while(fscanf(f," %c",&mode)==1){
        int d,n,x[14],y[14],seed,shift,lag,cs,p,sx,sy,yl,cy[24],cu[25];
        if(mode=='R'){
            if(fscanf(f,"%d%d%d",&seed,&d,&n)!=3||seed<0||seed>65535||d<1||d>16||n<1||n>65536)return 3;
            cpv_grain_random_8(seed,d,n);
        }else if(mode=='S'){
            if(fscanf(f,"%d%d",&d,&n)!=2||n<0||n>14||(d!=8&&d!=10&&d!=12))return 4;
            for(int i=0;i<n;i++)if(fscanf(f,"%d%d",x+i,y+i)!=2)return 5;
            (d==8?cpv_grain_scale_8:cpv_grain_scale_16)(d,n,x,y);
        }else if(mode=='G'){
            if(fscanf(f,"%d%d%d%d%d%d%d%d%d",&d,&seed,&shift,&lag,&cs,&p,&sx,&sy,&yl)!=9||
               (d!=8&&d!=10&&d!=12)||lag<0||lag>3||yl<0||yl>1||p<0||p>2)return 6;
            n=2*lag*(lag+1);
            for(int i=0;i<n;i++)if(fscanf(f,"%d",cy+i)!=1)return 7;
            for(int i=0;i<n+yl;i++)if(fscanf(f,"%d",cu+i)!=1)return 8;
            (d==8?cpv_grain_8:cpv_grain_16)(d,seed,shift,lag,cs,p,sx,sy,yl,cy,cu);
        }else return 9;
        count++;
    }
    return !count||!feof(f)||ferror(stdout)||fclose(f);
}
""")
    exe=root/"grain-oracle"
    link=run(["cc","-O2",source,root/"dav1d-build/src/libdav1d.a","-pthread","-lm","-o",exe],check=False)
    (root/"grain-oracle-link.txt").write_bytes(link.stdout+b"\n"+link.stderr)
    require(link.returncode==0,"grain oracle link "+link.stderr.decode(errors="replace")[-4000:])
    inp=fixtures/"grain-vectors.txt";meta=[];rng=random.Random(0x47524149)
    with inp.open("w",encoding="ascii",newline="\n") as f:
        def emit(mode,fields,count):
            f.write(mode+" "+" ".join(map(str,fields))+"\n");meta.append((mode,count,tuple(fields[:9])))
        # Every 16-bit starting state; all output widths, long recurrence.
        for seed in range(65536):emit("R",(seed,11,1),2)
        for seed in (0,1,32768,65535,0x1234):
            for bits in range(1,17):emit("R",(seed,bits,257),258)
        for d in (8,10,12):
            for points in ([],[(0,0)],[(255,255)],[(0,255),(255,0)],[(0,0),(255,255)],
                           [(1,255),(2,0),(254,255)],[(20,17),(100,200),(250,3)]):
                emit("S",(d,len(points),*(v for pair in points for v in pair)),1<<d)
            for n in range(1,15):
                for _ in range(5):
                    x=sorted(rng.sample(range(256),n));y=[rng.randrange(256) for _ in x]
                    emit("S",(d,n,*(v for pair in zip(x,y) for v in pair)),1<<d)
        # Every depth/lag/noise shift/AR shift, all three layouts, Cb/Cr,
        # with and without luma correlation. Signed extreme coefficients.
        for d in (8,10,12):
            for lag in range(4):
                n=2*lag*(lag+1)
                for shift in range(4):
                    for cs in range(6,10):
                        seed=rng.randrange(65536)
                        cy=[rng.randrange(-128,128) for _ in range(n)]
                        emit("G",(d,seed,shift,lag,cs,0,0,0,0,*cy,*([0]*n)),5986)
                        for p in (1,2):
                            for sx,sy in ((0,0),(1,0),(1,1)):
                                for yl in (0,1):
                                    cu=[rng.randrange(-128,128) for _ in range(n+yl)]
                                    emit("G",(d,seed,shift,lag,cs,p,sx,sy,yl,*cy,*cu),
                                         (44 if sx else 82)*(38 if sy else 73))
    expected=run([exe,inp],timeout=240).stdout
    out=root/"grain-native.txt";run([build/"av1_grain_tests","--external-vectors",inp,out],timeout=240)
    actual=out.read_bytes();(root/"grain-reference.txt").write_bytes(expected)
    a,b=actual.splitlines(),expected.splitlines()
    require(len(a)==len(b)==len(meta),"grain vector count")
    counts={"R":0,"S":0,"G":0};samples={"R":0,"S":0,"G":0}
    for i,(x,y,(mode,n,case)) in enumerate(zip(a,b,meta)):
        if x!=y:
            av,bv=x.split(),y.split()
            j=next((j for j,(u,v) in enumerate(zip(av,bv)) if u!=v),min(len(av),len(bv)))
            raise RuntimeError("grain primitive mismatch "+str(i)+" "+str(case)+" token "+str(j)+" native "+str(av[j:j+1])+" reference "+str(bv[j:j+1]))
        require(x.startswith(mode.encode()+b" ") and len(x.split())==n+1,"grain vector extent")
        counts[mode]+=1;samples[mode]+=n
    require(actual==expected and counts=={"R":65616,"S":231,"G":2496},"grain primitive coverage")
    result={"status":"PASS","cases":len(meta),"samples":sum(samples.values()),"counts":counts,"values":samples,
            "depths":[8,10,12],"lags":[0,1,2,3],"gaussian_shifts":[0,1,2,3],"coefficient_shifts":[6,7,8,9],
            "input_sha256":digest(inp.read_bytes()),"output_sha256":digest(actual),"oracle_sha256":digest(exe.read_bytes())}
    print("Strict independent grain primitives PASS",json.dumps(result,sort_keys=True),flush=True)
    return result


def independent_grain_application(build,root,fixtures):
    source=root/"grain-application-oracle.c"
    source.write_text(r"""
#include <stdio.h>
extern void cpv_grain_apply_8(const int*,const int*,const int*,const int*,const int*);
extern void cpv_grain_apply_16(const int*,const int*,const int*,const int*,const int*);
int main(int argc,char**argv){
    if(argc!=2)return 1;
    FILE*f=fopen(argv[1],"r");if(!f)return 2;
    char mode;int count=0;
    while(fscanf(f," %c",&mode)==1){
        int a[15],g[5986],sc[4096],src[128*128],lum[128*128];
        if(mode!='A')return 3;
        for(int i=0;i<15;i++)if(fscanf(f,"%d",a+i)!=1)return 4;
        const int d=a[0],w=a[2],h=a[3],p=a[4],sx=a[5],sy=a[6];
        if((d!=8&&d!=10&&d!=12)||w<1||w>128||h<1||h>128||p<0||p>2||sx<0||sx>1||sy<0||sy>sx)return 5;
        const int gn=(sx?44:82)*(sy?38:73),n=((w+sx)>>sx)*((h+sy)>>sy);
        for(int i=0;i<gn;i++)if(fscanf(f,"%d",g+i)!=1)return 6;
        for(int i=0;i<(1<<d);i++)if(fscanf(f,"%d",sc+i)!=1)return 7;
        for(int i=0;i<n;i++)if(fscanf(f,"%d",src+i)!=1)return 8;
        if(p)for(int i=0;i<w*h;i++)if(fscanf(f,"%d",lum+i)!=1)return 9;
        (d==8?cpv_grain_apply_8:cpv_grain_apply_16)(a,g,sc,src,lum);
        count++;
    }
    return !count||!feof(f)||ferror(stdout)||fclose(f);
}
""")
    exe=root/"grain-application-oracle"
    link=run(["cc","-O2",source,root/"dav1d-build/src/libdav1d.a","-pthread","-lm","-o",exe],check=False)
    require(link.returncode==0,"grain application link "+link.stderr.decode(errors="replace")[-4000:])
    inp=fixtures/"grain-application-vectors.txt";rng=random.Random(0x4150504c);meta=[]
    coverage=set();changed=0;regions={"interior":0,"horizontal":0,"vertical":0,"corner":0}
    dims=((1,1),(31,33),(33,31),(65,67),(97,35),(32,32),(63,64),(2,65),(65,2))
    with inp.open("w",encoding="ascii",newline="\n") as f:
        for d in (8,10,12):
            maxv=(1<<d)-1;bound=128<<(d-8)
            for p,sx,sy,fl in [(0,0,0,0)]+[(p,sx,sy,fl) for p in (1,2) for sx,sy in ((0,0),(1,0),(1,1)) for fl in (0,1)]:
                for overlap in (0,1):
                    for clip in (0,1):
                        for idx,(w,h) in enumerate(dims):
                            seed=(0,1,65535,0x1234,0x8000)[idx%5]
                            shift=8+(idx+clip)%4;identity=idx%2
                            cm,lm,off=((-128,127,-256),(127,-128,255),(64,0,0),(0,64,0),(-17,39,-5))[idx%5]
                            a=(d,seed,w,h,p,sx,sy,shift,overlap,clip,identity,fl,cm,lm,off)
                            pw=(w+sx)>>sx;ph=(h+sy)>>sy
                            g=[rng.randrange(-bound,bound) for _ in range((44 if sx else 82)*(38 if sy else 73))]
                            sc=[(0,255,rng.randrange(256))[i%3] for i in range(1<<d)]
                            src=[(0,maxv,rng.randrange(maxv+1),maxv//2)[i%4] for i in range(pw*ph)]
                            lum=[rng.randrange(maxv+1) for _ in range(w*h)] if p else []
                            f.write("A "+" ".join(map(str,(*a,*g,*sc,*src,*lum)))+"\n")
                            meta.append((a,src))
    expected=run([exe,inp],timeout=240).stdout
    out=root/"grain-application-native.txt";run([build/"av1_grain_tests","--external-vectors",inp,out],timeout=240)
    actual=out.read_bytes();(root/"grain-application-reference.txt").write_bytes(expected)
    aa,bb=actual.splitlines(),expected.splitlines()
    require(len(aa)==len(bb)==len(meta)==1404,"grain application count")
    samples=0
    for i,(x,y,(a,src)) in enumerate(zip(aa,bb,meta)):
        if x!=y:
            av,bv=x.split(),y.split()
            j=next((j for j,(u,v) in enumerate(zip(av,bv)) if u!=v),min(len(av),len(bv)))
            raise RuntimeError("grain application mismatch "+str(i)+" "+str(a)+" token "+str(j)+" native "+str(av[j:j+1])+" reference "+str(bv[j:j+1]))
        v=list(map(int,x.split()[1:]));require(x.startswith(b"A ") and len(v)==len(src),"grain application extent")
        d,seed,w,h,p,sx,sy,shift,ov,clip,identity,fl,cm,lm,off=a
        pw=(w+sx)>>sx;bw=32>>sx;bh=32>>sy
        lo=16<<(d-8) if clip else 0
        hi=(235 if not p or identity else 240)<<(d-8) if clip else (1<<d)-1
        require(all(lo<=z<=hi for z in v),"grain output range")
        for k,(old,new) in enumerate(zip(src,v)):
            if old==new:continue
            changed+=1;xx=k%pw;yy=k//pw
            hor=ov and xx>=bw and xx%bw<(2>>sx)
            ver=ov and yy>=bh and yy%bh<(2>>sy)
            regions["corner" if hor and ver else "horizontal" if hor else "vertical" if ver else "interior"]+=1
        samples+=len(v)
        coverage.update(("depth-"+str(d),"plane-"+str(p),"layout-"+str(sx)+str(sy),"shift-"+str(shift),
                         "overlap-"+str(ov),"clip-"+str(clip),"identity-"+str(identity),"from-luma-"+str(fl)))
    require(actual==expected and all(regions.values()) and changed==sum(regions.values()),"grain application coverage")
    result={"status":"PASS","cases":len(meta),"samples":samples,"changed":changed,"regions":regions,"coverage":sorted(coverage),
            "input_sha256":digest(inp.read_bytes()),"output_sha256":digest(actual),"oracle_sha256":digest(exe.read_bytes())}
    print("Strict independent grain application PASS",json.dumps(result,sort_keys=True),flush=True)
    return result


def real_grain_frames(build,root,fixtures,exe,manifest,report,save):
    ff,_,env=screen_tools(build,manifest["revision"])
    encoder=root/"superres-encoder"
    enc_env=os.environ.copy()
    sdk=root/"superres-encoder-sdk/extracted/usr/lib/x86_64-linux-gnu"
    if sdk.is_dir():enc_env["LD_LIBRARY_PATH"]=str(sdk)
    result={"status":"MISMATCH","files":0,"samples":0,"changed":0,"dual_oracle_files":0,
            "coverage":[],"rows":[],"attempts":[]}
    report["real_grain_frames"]=result
    covered=set()
    # Every previously qualified grain-bearing AVIF must be replayed.
    baseline=[x for x in manifest["real_native_rasters"]["rows"] if x["grain_pending"]]
    require(len(baseline)==manifest["real_native_rasters"]["grain_reference_files"] and baseline,"grain baseline")
    wanted={"baseline","depth-8","depth-10","depth-12","layout-00","layout-10","layout-11","mono",
            "overlap","superres","multi-tile","active-lr","no-superres"}
    # Explicit encoder test vectors (not post-decode noise). The fixed
    # superres C API is the same already qualified reference-only encoder.
    cases=[
        (131,97,8,8,0,0,32,6,0,0,0,1),
        (133,99,10,8,0,0,32,6,0,0,0,1),
        (135,101,12,8,0,0,32,6,0,0,0,1),
        (137,103,8,8,3,0,32,6,0,0,0,1),
        (139,105,10,8,2,0,32,6,0,0,0,1),
        (141,107,12,8,1,0,32,6,0,0,0,1),
        (145,111,12,16,2,0,30,6,0,0,0,2),
        (641,321,8,9,0,0,32,0,1,1,1,1),
        (641,321,10,9,0,0,32,0,1,1,1,2),
        (641,321,12,13,0,1,44,0,1,1,1,3),
        (385,193,8,9,3,0,32,0,0,0,1,1),
        (385,193,12,13,0,1,44,0,0,0,1,4),
    ]
    result["candidate_limit"]=len(cases)
    def qualify(obu,name,prior=None):
        payload=obu.read_bytes()
        seq=json.loads(run([build/"av1_sequence_probe",obu]).stdout)
        frame=json.loads(run([build/"av1_frame_prefix_probe",obu]).stdout)
        grain=json.loads(run([build/"av1_grain_header_probe",obu]).stdout)
        fh=json.loads(run([build/"av1_filter_header_probe",obu]).stdout)
        tiles=json.loads(run([build/"av1_tile_layout_probe",obu]).stdout)
        require(grain["apply"]==1 and seq["film_grain"]==1,"inactive film grain "+name)
        d,mono=seq["depth"],seq["mono"];sx,sy=(0,0) if mono else (seq["sx"],seq["sy"])
        w,h=frame["upscaled_width"],frame["height"]
        fmt=("gray" if mono else {(0,0):"yuv444p",(1,0):"yuv422p",(1,1):"yuv420p"}[(sx,sy)])+(str(d)+"le" if d>8 else "")
        stem=root/Path(name).stem;ivf=stem.with_suffix(".ivf")
        ivf.write_bytes(struct.pack("<4sHH4sHHIIII",b"DKIF",0,32,b"AV01",w,h,1,1,1,0)+struct.pack("<IQ",len(payload),0)+payload)
        trace=run([ff,"-hide_banner","-i",ivf,"-c","copy","-bsf:v","trace_headers","-f","null","-"],env=env).stderr.decode(errors="replace")
        require(re.search(r"\bapply_grain\s+1\s*=\s*1\b",trace) and
                re.search(r"\bgrain_seed\s+[01]{16}\s*=\s*"+str(grain["seed"])+r"\b",trace),"independent grain header "+name)
        raw=[];ref=[];native=[];hashes={}
        for enabled,mode in ((0,"--native-raster-ungrained"),(1,"--native-raster")):
            yuv=stem.with_suffix(".grain"+str(enabled)+".yuv")
            log=run([exe,"--threads","1","--framedelay","1","--demuxer","ivf","--muxer","yuv","--filmgrain",str(enabled),"-i",ivf,"-o",yuv],timeout=120)
            canonical,values=deblocked_reference(yuv.read_bytes(),w,h,d,mono,sx,sy)
            if prior is not None and not enabled:
                require(digest(canonical)==prior["reference_sha256"],"grain prior prefilter identity "+name)
            nr="NR "+" ".join(map(str,[int(not enabled),seq["profile"],seq["primaries"],seq["transfer"],seq["matrix"],
                         seq["full_range"],seq["chroma_position"],frame["render_width"],frame["render_height"]]))+"\n"
            expected=nr.encode("ascii")+canonical
            p=run([build/"av1_residual_trace_probe",obu,mode],timeout=120,check=False)
            stem.with_suffix(".grain"+str(enabled)+".reference.txt").write_bytes(expected)
            stem.with_suffix(".grain"+str(enabled)+".native.txt").write_bytes(p.stdout)
            stem.with_suffix(".grain"+str(enabled)+".error.txt").write_bytes(p.stderr)
            if p.returncode or p.stdout!=expected:
                a,b=p.stdout.splitlines(),expected.splitlines()
                i=next((i for i,(x,y) in enumerate(zip(a,b)) if x!=y),min(len(a),len(b)))
                av=a[i].split() if i<len(a) else [];bv=b[i].split() if i<len(b) else []
                j=next((j for j,(x,y) in enumerate(zip(av,bv)) if x!=y),min(len(av),len(bv)))
                raise RuntimeError("native grain mismatch "+name+" "+mode+" line "+str(i)+" token "+str(j)+" native "+str(av[j:j+1])+" ref "+str(bv[j:j+1])+" "+p.stderr.decode(errors="replace")[-1500:])
            raw.append(values);ref.append(canonical);hashes[mode]=digest(expected)
            # Independent actual restoration dispatch from grain-off trace.
            if not enabled:lr=any(k[0]=="RW" for k in restoration_map_records(log.stdout)) or any(k[0]=="RS" for k in sgr_map_records(log.stdout))
        # A second independent decoder must agree on the displayed grain.
        aomraw=run([ff,"-v","error","-xerror","-err_detect","explode","-c:v","libaom-av1","-i",ivf,
                    "-frames:v","1","-pix_fmt",fmt,"-f","rawvideo","-"],env=env,timeout=120).stdout
        aom,_=deblocked_reference(aomraw,w,h,d,mono,sx,sy)
        require(aom==ref[1],"grain-on independent decoder disagreement "+name)
        changed=sum(a!=b for a,b in zip(*raw))
        require(changed>0 and obu.read_bytes()==payload,"grain inactive output or source modified "+name)
        features={"depth-"+str(d),"mono" if mono else "layout-"+str(sx)+str(sy),
                  "superres" if frame["use_superres"] else "no-superres"}
        if grain["overlap"]:features.add("overlap")
        if (len(tiles["col_starts"])-1)*(len(tiles["row_starts"])-1)>1:features.add("multi-tile")
        if lr:features.add("active-lr")
        if prior is not None:features.add("baseline")
        covered.update(features)
        result["rows"].append({"file":name,"sha256":digest(payload),"status":"EXACT","samples":len(raw[0]),"changed":changed,
                  "depth":d,"layout":[mono,sx,sy],"width":w,"height":h,"grain":grain,"dual_oracle":True,
                  "evidence":hashes,"coverage":sorted(features)})
        result["files"]+=1;result["samples"]+=len(raw[0]);result["changed"]+=changed;result["dual_oracle_files"]+=1
        result["coverage"]=sorted(covered);save()
        print("Native integrated grain",name,"EXACT",len(raw[0]),changed,sorted(features),flush=True)
    prior={x["file"]:x for x in manifest["real_restored_frames"]["rows"]}
    for i,row in enumerate(baseline):
        src=fixtures/row["file"];name=f"grain-real-baseline-{i:02d}.obu";obu=fixtures/name
        require(digest(src.read_bytes())==row["sha256"],"grain original AVIF identity")
        run([build/"avif_container_probe",src,obu])
        require(digest(obu.read_bytes())==row["obu_sha256"],"grain original OBU identity")
        qualify(obu,name,prior[row["file"]])
    for i,(w,h,d,den,fmt,pattern,q,speed,cols,rows,lr,vector) in enumerate(cases):
        name=f"grain-real-{i:02d}.obu";obu=fixtures/name
        seed=0x535200+(3 if i==7 else 4 if i==8 else i)
        p=run([encoder,w,h,d,den,fmt,obu,pattern,q,speed,seed,cols,rows,lr,vector],env=enc_env,timeout=120,check=False)
        attempt={"file":name,"depth":d,"format":fmt,"vector":vector,"denominator":den,"requested_lr":lr}
        result["attempts"].append(attempt)
        if p.returncode:
            attempt.update(status="ENCODER_REJECTED",error=p.stderr.decode(errors="replace")[-2000:]);save();continue
        qualify(obu,name);attempt["status"]="EXACT"
    require(wanted<=covered and result["files"]==result["dual_oracle_files"],"integrated grain coverage missing "+str(sorted(wanted-covered)))
    result.update(status="PASS",required_coverage=sorted(wanted));save()
    print("Strict integrated grain qualification PASS",json.dumps({k:v for k,v in result.items() if k not in ("rows","attempts")},sort_keys=True),flush=True)
    return result


def independent_av1_color(build,root,fixtures,manifest,report,save):
    # Independent exact-rational SDR code-value oracle (H.273 matrix
    # coefficients); no native fixed-point coefficients or interpolation
    # routines imported. The chroma reconstruction policy is explicitly
    # bilinear, centered for unspecified location, with edge replication.
    from fractions import Fraction as F
    rng=random.Random(0x434f4c52)
    inp=fixtures/"av1-color-vectors.txt";out=root/"av1-color-native.bin"
    expected=bytearray();meta=[];coverage=set()
    matrices={1:(F("0.2126"),F("0.0722")),2:(F("0.299"),F("0.114")),
              4:(F("0.30"),F("0.11")),5:(F("0.299"),F("0.114")),
              6:(F("0.299"),F("0.114")),7:(F("0.212"),F("0.087")),
              9:(F("0.2627"),F("0.0593"))}
    def emit(f,a,planes,real=False):
        d,w,h,mono,sx,sy,m,full,loc=a
        maximum=(1<<d)-1;step=1<<(d-8)
        low=0 if full else 16*step;yr=maximum if full else 219*step;cr=maximum if full else 224*step
        def quant(z):
            z=min(F(1),max(F(0),z))*255
            return (2*z.numerator+z.denominator)//(2*z.denominator)
        def chroma(p,x,y):
            pw=(w+sx)>>sx;ph=(h+sy)>>sy
            def axis(v,sub,off,n):
                q=min(F(n-1),max(F(0),(F(v)-off)/2)) if sub else F(v)
                i=q.numerator//q.denominator
                return i,min(i+1,n-1),q-i
            i,j,u=axis(x,sx,F(0) if loc else F(1,2),pw)
            k,l,v=axis(y,sy,F(0) if loc==2 else F(1,2),ph)
            top=planes[p][k*pw+i]*(1-u)+planes[p][k*pw+j]*u
            bottom=planes[p][l*pw+i]*(1-u)+planes[p][l*pw+j]*u
            return (top*(1-v)+bottom*v-(1<<(d-1)))/cr
        begin=len(expected)
        for y in range(h):
            for x in range(w):
                n=y*w+x;Y=F(planes[0][n]-low,yr)
                if mono:b=g=r=Y
                elif m==0:
                    g=Y;b=F(planes[1][n]-low,yr);r=F(planes[2][n]-low,yr)
                else:
                    kr,kb=matrices[m];kg=1-kr-kb
                    U,V=chroma(1,x,y),chroma(2,x,y)
                    b=Y+2*(1-kb)*U;r=Y+2*(1-kr)*V;g=(Y-kr*r-kb*b)/kg
                expected.extend((quant(b),quant(g),quant(r),255))
        f.write(" ".join(map(str,(*a,*(z for plane in planes for z in plane))))+"\n")
        meta.append((a,begin,len(expected),real))
        coverage.update(("depth-"+str(d),"mono" if mono else "layout-"+str(sx)+str(sy),
                         "matrix-"+str(m),"range-"+str(full),"location-"+str(loc)))
    with inp.open("w",encoding="ascii",newline="\n") as f:
        for d in (8,10,12):
            maxv=(1<<d)-1
            for mono,sx,sy in ((1,0,0),(0,0,0),(0,1,0),(0,1,1)):
                for m in (0,1,2,4,5,6,7,9):
                    if m==0 and (mono or sx):continue
                    for full in (0,1):
                        for loc in ((0,1,2) if sx and sy else (0,)):
                            for w,h in ((1,1),(3,5),(17,9)):
                                planes=[]
                                for p in range(1 if mono else 3):
                                    x=sx if p else 0;y=sy if p else 0
                                    n=((w+x)>>x)*((h+y)>>y)
                                    planes.append([(0,maxv,1<<(d-1),rng.randrange(maxv+1))[i%4] for i in range(n)])
                                emit(f,(d,w,h,mono,sx,sy,m,full,loc),planes)
        # Real independently qualified decoded planes (including active
        # grain). Consume the already exact native text, not invented RGB.
        real=manifest["real_grain_frames"]["rows"]
        require(len(real)>=13,"AV1 color real grain corpus")
        for row in real:
            stem=root/Path(row["file"]).stem
            raw=stem.with_suffix(".grain1.native.txt").read_bytes()
            require(digest(raw)==row["evidence"]["--native-raster"],"AV1 color source raster identity")
            lines=raw.decode("ascii").splitlines();nr=list(map(int,lines[0].split()[1:]))
            d,mono,sx,sy,w,h,n=map(int,lines[1].split()[1:])
            require(nr[0]==0 and lines[-1]=="DONE" and (mono,sx,sy)==tuple(row["layout"]),"AV1 color raster framing")
            m,full=nr[4],nr[5];loc=nr[6]
            require(m in matrices or m==0,"AV1 color unsupported real matrix")
            planes=[[] for _ in range(n)]
            for line in lines[2:-1]:
                tag,p,y,*vals=line.split();p=int(p)
                require(tag=="DR","AV1 color row tag");planes[p].extend(map(int,vals))
            emit(f,(d,w,h,mono,sx,sy,m,full,loc),planes,True)
    run([build/"av1_color_tests","--external-vectors",inp,out],timeout=240)
    actual=out.read_bytes();(root/"av1-color-reference.bin").write_bytes(expected)
    require(len(actual)==len(expected),"AV1 color byte extent")
    if actual!=expected:
        i=next(i for i,(a,b) in enumerate(zip(actual,expected)) if a!=b)
        case=next((a,i-b,real) for a,b,e,real in meta if b<=i<e)
        raise RuntimeError("AV1 color mismatch "+str(case)+" native "+str(actual[i])+" reference "+str(expected[i]))
    real_count=sum(real for a,b,e,real in meta)
    require(real_count==len(real) and real_count>=13 and len(meta)>real_count and len(coverage)==20,
            "AV1 color coverage "+str(sorted(coverage)))
    result={"status":"PASS","cases":len(meta),"synthetic":len(meta)-real_count,"real":real_count,
            "pixels":len(actual)//4,"bytes":len(actual),"coverage":sorted(coverage),
            "input_sha256":digest(inp.read_bytes()),"output_sha256":digest(actual)}
    report["av1_color"]=result;save()
    print("Strict AV1 SDR color qualification PASS",json.dumps(result,sort_keys=True),flush=True)
    return result

def independent_superres(build,root,fixtures):
    source=root/"superres-oracle.c"
    source.write_text(r"""
#include <stdio.h>
#include <stdint.h>
extern int cpv_resize_8(int,int,int,int,int,const int*);
extern int cpv_resize_16(int,int,int,int,int,const int*);
int main(int argc,char **argv){
    if(argc!=2&&argc!=3)return 1;
    const int padded=argc==3;
    FILE *f=fopen(argv[1],"r");if(!f)return 2;
    int d,n,w,v[65536],count=0;
    while(fscanf(f,"%d%d%d",&d,&n,&w)==3){
        if((d!=8&&d!=10&&d!=12)||n<1||w<n||w>65536||(!padded&&w==n))return 3;
        int extent=n;
        if(padded&&(fscanf(f,"%d",&extent)!=1||extent<n||extent-n>7||extent>65536))return 3;
        for(int i=0;i<extent;i++)if(fscanf(f,"%d",v+i)!=1||v[i]<0||v[i]>=(1<<d))return 4;
        const int dx=(int)(((int64_t)n*16384+w/2)/w);
        const int64_t err=(int64_t)w*dx-(int64_t)n*16384;
        const int mx=(int)(((-(int64_t)(w-n)*8192+w/2)/w+128-err/2)&16383);
        if(d==8?cpv_resize_8(d,extent,w,dx,mx,v):cpv_resize_16(d,extent,w,dx,mx,v))return 5;
        count++;
    }
    if(!count||!feof(f)||ferror(stdout))return 6;
    return fclose(f)!=0;
}
""")
    exe=root/"superres-oracle"
    link=run(["cc","-O2",source,root/"dav1d-build/src/libdav1d.a","-pthread","-lm","-o",exe],check=False)
    (root/"superres-link.txt").write_bytes(link.stdout+b"\n"+link.stderr)
    require(link.returncode==0,"superres oracle link: "+link.stderr.decode(errors="replace")[-12000:])
    inp=fixtures/"superres-vectors.txt";rng=random.Random(0x5352);meta=[]
    phases=set();ratios=set();depths=set();subsampling=set();odd=0
    # Legal luma widths with per-plane rounding. Wider frames exercise
    # phase wrap and signed rounding; chroma may have no width change.
    widths=(17,31,32,63,64,65,127,128,129,257,385,513,1023,1921,4095,8191)
    with inp.open("w",encoding="ascii",newline="\n") as f:
        for d in (8,10,12):
            mx=(1<<d)-1
            for denom in range(9,17):
                for lw in widths:
                    coded=(lw*8+denom//2)//denom
                    for sub in (0,1):
                        n=(coded+sub)>>sub;w=(lw+sub)>>sub
                        if n>=w:continue
                        dx=(n*16384+w//2)//w
                        trunc=lambda a,b: (abs(a)//b)*(-1 if a<0 else 1)
                        start=(trunc(-(w-n)*8192+w//2,w)+128-trunc(w*dx-n*16384,2))&16383
                        phases.update(((start+x*dx)&16383)>>8 for x in range(w))
                        for pattern in range(5):
                            if pattern==0:v=[0]*n
                            elif pattern==1:v=[mx]*n
                            elif pattern==2:v=[mx if i&1 else 0 for i in range(n)]
                            elif pattern==3:v=[mx if i in (0,n//2,n-1) else 0 for i in range(n)]
                            else:v=[rng.randrange(mx+1) for i in range(n)]
                            f.write(" ".join(map(str,(d,n,w,*v)))+"\n")
                            meta.append((d,n,w,denom,sub,pattern))
                            odd+=bool(w&1);ratios.add(denom);depths.add(d);subsampling.add(sub)
    expected=run([exe,inp],timeout=240).stdout
    out=root/"superres-native.txt";run([build/"av1_superres_tests","--external-vectors",inp,out],timeout=240)
    actual=out.read_bytes();(root/"superres-reference.txt").write_bytes(expected)
    a,b=actual.splitlines(),expected.splitlines()
    require(len(a)==len(b)==len(meta),"superres output count")
    samples=constant=variable=0
    for i,(x,y,case) in enumerate(zip(a,b,meta)):
        d,n,w,denom,sub,pattern=case
        if x!=y:
            av=x.split();bv=y.split()
            j=next((j for j,(u,v) in enumerate(zip(av,bv)) if u!=v),min(len(av),len(bv)))
            raise RuntimeError("superres mismatch "+str(i)+" "+str(case)+" sample "+str(j-1)+" native "+str(av[j:j+1])+" oracle "+str(bv[j:j+1]))
        values=x.split();require(len(values)==w+1 and values[0]==b"U","superres output extent")
        v=list(map(int,values[1:]));require(all(0<=z<(1<<d) for z in v),"superres range")
        if pattern<2:
            require(all(z==((1<<d)-1 if pattern else 0) for z in v),"superres constant preservation")
            constant+=1
        else:
            require(len(set(v))>1,"superres nonconstant coverage");variable+=1
        samples+=w
    require(actual==expected and depths=={8,10,12} and ratios==set(range(9,17)) and
            phases==set(range(64)) and subsampling=={0,1} and len(meta)==3840 and samples==3068160 and
            odd==2400 and constant==1536 and variable==2304,
            "superres exact coverage")
    # Freeze the already independently qualified deterministic corpus for
    # this compiler-only correction; compare native AND oracle each run.
    require(digest(inp.read_bytes())=="636f2d3cd160dd54d2ccd87b8ff07689b328f481177bf53f1973c9be5b191945" and
            digest(actual)=="4e8a451900dcd4576db8a0739f7c3c359e8aa1644aa1af17c285e129dde3fe72",
            "superres previous Linux PASS identity")
    result={"status":"PASS","cases":len(meta),"samples":samples,"constant":constant,"variable":variable,
            "odd_cases":odd,"depths":sorted(depths),"denominators":sorted(ratios),"phases":len(phases),
            "subsampling":sorted(subsampling),"input_sha256":digest(inp.read_bytes()),
            "output_sha256":digest(actual),"oracle_sha256":digest(exe.read_bytes())}
    print("Strict independent superres kernel PASS",json.dumps(result,sort_keys=True),flush=True)
    # Keep the previously frozen visible-row corpus unchanged. New cases
    # separately exercise phase width versus actual MI support width.
    inp2=fixtures/"superres-padded-vectors.txt";control=root/"superres-padded-control.txt"
    meta2=[];pads=set();rng2=random.Random(0x535250)
    with inp2.open("w",encoding="ascii",newline="\n") as a,control.open("w",encoding="ascii",newline="\n") as b:
        for d in (8,10,12):
            mx=(1<<d)-1
            for den in range(9,17):
                for lw in range(17,162):
                    coded=(lw*8+den//2)//den
                    for sub in (0,1):
                        n=(coded+sub)>>sub;w=(lw+sub)>>sub;extent=(8*((coded+7)//8))>>sub
                        if n>=w or extent==n:continue
                        visible=[rng2.randrange(mx+1) for _ in range(n)]
                        v=visible+[mx-visible[-1]]*(extent-n)
                        a.write(" ".join(map(str,(d,n,w,extent,*v)))+"\n")
                        b.write(" ".join(map(str,(d,n,w,*visible)))+"\n")
                        meta2.append((d,n,w,extent,sub));pads.add(extent-n)
    expected2=run([exe,inp2,"padded"],timeout=240).stdout
    baseline=run([exe,control],timeout=240).stdout
    out2=root/"superres-padded-native.txt"
    run([build/"av1_superres_tests","--padded-vectors",inp2,out2],timeout=240)
    actual2=out2.read_bytes();(root/"superres-padded-reference.txt").write_bytes(expected2)
    x,y,z=actual2.splitlines(),expected2.splitlines(),baseline.splitlines()
    require(len(x)==len(y)==len(z)==len(meta2),"padded superres vector count")
    affected=samples2=0
    for index,(native,ref,plain,case) in enumerate(zip(x,y,z,meta2)):
        require(native==ref,"padded superres mismatch "+str(index)+" "+str(case))
        require(len(native.split())==case[2]+1,"padded superres output extent")
        samples2+=case[2];affected+=native!=plain
    require(actual2==expected2 and pads==set(range(1,8)) and affected>0,"padded superres coverage")
    result["padded"]={"status":"PASS","cases":len(meta2),"samples":samples2,"affected":affected,
                      "padding":sorted(pads),"input_sha256":digest(inp2.read_bytes()),"output_sha256":digest(actual2)}
    print("Strict independent padded superres kernel PASS",json.dumps(result["padded"],sort_keys=True),flush=True)
    return result

def independent_sgr(build,root,fixtures):
    source=root/"sgr-oracle.c"
    source.write_text(r"""
#include <stdio.h>
extern int cpv_sgr_case_8(int,int,int,int,int,const int*,const int*);
extern int cpv_sgr_case_16(int,int,int,int,int,const int*,const int*);
int main(int argc,char **argv){
    if(argc!=2)return 1;
    FILE *f=fopen(argv[1],"r");if(!f)return 2;
    int d,w,h,set,e,c[2],v[70*390],n=0;
    while(fscanf(f,"%d%d%d%d%d",&d,&w,&h,&set,&e)==5){
        if((d!=8&&d!=10&&d!=12)||w<1||w>384||h<1||h>64||set<0||set>15||e<0||e>15||((h<6||(h&1))&&(e&8)))return 3;
        for(int i=0;i<2;i++)if(fscanf(f,"%d",c+i)!=1)return 4;
        for(int i=0;i<(w+6)*(h+6);i++)if(fscanf(f,"%d",v+i)!=1)return 5;
        if(d==8?cpv_sgr_case_8(d,w,h,e,set,c,v):cpv_sgr_case_16(d,w,h,e,set,c,v))return 6;
        n++;
    }
    if(!n||!feof(f)||ferror(stdout))return 7;
    return fclose(f)!=0;
}
""")
    exe=root/"sgr-oracle"
    link=run(["cc","-O2",source,root/"dav1d-build/src/libdav1d.a","-pthread","-lm","-o",exe],check=False)
    (root/"sgr-link.txt").write_bytes(link.stdout+b"\n"+link.stderr)
    require(link.returncode==0,"SGR oracle link: "+link.stderr.decode(errors="replace")[-12000:])
    rng=random.Random(0x534752);inp=fixtures/"sgr-vectors.txt";meta=[]
    # AV1 nonfinal restoration stripes have even height (28/32/56/64).
    # The pinned scalar radius-two and mixed kernels' odd exit duplicates
    # the last row and does not consume the saved bottom buffer. An odd
    # height with HAVE_BOTTOM is therefore outside the actual dispatch
    # domain. Keep every odd geometry with all eight terminal masks, add
    # an even 7x10 counterpart and actual 32-row chroma stripes.
    shapes=((4,6),(7,10),(16,28),(64,56),(129,8),(64,64),(383,6),(32,32))
    short_shapes=((1,1),(3,2),(5,3),(7,5))
    odd_shapes=((7,9),(17,27),(33,55))
    geometry_masks=[(w,h,range(16)) for w,h in shapes]+[(w,h,range(8)) for w,h in (*short_shapes,*odd_shapes)]
    with inp.open("w",encoding="ascii",newline="\n") as stream:
        for d in (8,10,12):
            scale=1<<(d-8);mx=(1<<d)-1
            for set_id in range(16):
                for w,h,masks in geometry_masks:
                    for e in masks:
                        for pattern in range(3):
                            c=[-96,-32] if pattern==0 else [31,95] if pattern==1 else [rng.randint(-96,31),rng.randint(-32,95)]
                            if 10<=set_id<14:c[0]=0
                            if set_id>=14:c[1]=95
                            v=[]
                            for y in range(h+6):
                                for x in range(w+6):
                                    z=(0 if (e&1)==0 else 128*scale) if pattern==0 else (
                                        (115+((x//4+y//3)%7)*3+rng.randrange(-7,8))*scale if pattern==1 else
                                        rng.randrange(mx+1) if (x+y)%5==0 else
                                        (80+(x//8+y//6)%4*28+rng.randrange(-4,5))*scale)
                                    v.append(max(0,min(mx,z)))
                            stream.write(" ".join(map(str,(d,w,h,set_id,e,*c,*v)))+"\n")
                            meta.append((d,w,h,set_id,e,pattern))
    expected=run([exe,inp],timeout=240).stdout
    out=root/"sgr-native.txt"
    run([build/"av1_sgr_tests","--external-vectors",inp,out],timeout=240)
    actual=out.read_bytes();(root/"sgr-reference.txt").write_bytes(expected)
    a,b=actual.splitlines(),expected.splitlines()
    require(len(a)==len(b)==len(meta),"SGR vector count")
    changed=unchanged=samples=short_cases=odd_cases=0;depths=set();sets=set();masks=set();geometries=set();changed_sets=set()
    odd_masks=set();odd_geometries=set();full_masks=set()
    with inp.open("r",encoding="ascii") as stream:
        for i,(x,y,case,line) in enumerate(zip(a,b,meta,stream)):
            d,w,h,set_id,e,pattern=case
            require(not ((h<6 or h&1) and e&8),"SGR invalid terminal geometry")
            if h&1:
                odd_cases+=1;odd_masks.add(e);odd_geometries.add((w,h))
            if h>=6 and not h&1:full_masks.add(e)
            if x!=y:
                av=x.split();bv=y.split()
                j=next((j for j,(u,v) in enumerate(zip(av,bv)) if u!=v),min(len(av),len(bv)))
                raise RuntimeError("SGR mismatch "+str(i)+" "+str(case)+" sample "+str(j-1)+" native "+str(av[j:j+1])+" oracle "+str(bv[j:j+1]))
            v=x.split();require(len(v)==1+w*h and v[0]==b"S","SGR output extent")
            got=list(map(int,v[1:]));require(all(0<=z<(1<<d) for z in got),"SGR range")
            raw=list(map(int,line.split()[7:]));center=[raw[(j+3)*(w+6)+k+3] for j in range(h) for k in range(w)]
            if got!=center:
                require(pattern!=0 or (e&1)!=0,"SGR zero fixed point changed")
                changed+=1;changed_sets.add(set_id)
            else:unchanged+=1
            depths.add(d);sets.add(set_id);masks.add(e);geometries.add((w,h))
            samples+=w*h;short_cases+=h<6
    require(actual==expected and len(meta)==26496 and samples==31732992 and short_cases==4608 and changed and unchanged and
            depths=={8,10,12} and sets==set(range(16)) and changed_sets==sets and masks==set(range(16)) and
            len(geometries)==15 and odd_cases==6912 and odd_masks==set(range(8)) and
            odd_geometries=={(w,h) for w,h in (*short_shapes,*odd_shapes) if h&1} and full_masks==set(range(16)),
            "SGR exact coverage")
    result={"status":"PASS","cases":len(meta),"samples":samples,"changed":changed,"unchanged":unchanged,
            "depths":sorted(depths),"sets":sorted(sets),"changed_sets":sorted(changed_sets),"edge_masks":len(masks),
            "geometries":len(geometries),"short_cases":short_cases,"odd_cases":odd_cases,
            "odd_masks":len(odd_masks),"odd_geometries":len(odd_geometries),"full_masks":len(full_masks),
            "input_sha256":digest(inp.read_bytes()),"output_sha256":digest(actual),"oracle_sha256":digest(exe.read_bytes())}
    print("Strict independent SGR kernel PASS",json.dumps(result,sort_keys=True),flush=True)
    return result

def independent_wiener(build,root,fixtures):
    source=root/"wiener-oracle.c"
    source.write_text(r"""
#include <stdio.h>
extern int cpv_wiener_case_8(int,int,int,int,const int*,const int*);
extern int cpv_wiener_case_16(int,int,int,int,const int*,const int*);
int main(int argc,char **argv){
    if(argc!=2)return 1;
    FILE *f=fopen(argv[1],"r");if(!f)return 2;
    int d,w,h,chroma,edges,c[6],v[70*390],n=0;
    while(fscanf(f,"%d%d%d%d%d",&d,&w,&h,&chroma,&edges)==5){
        if((d!=8&&d!=10&&d!=12)||w<1||w>384||h<1||h>64||chroma<0||chroma>1||edges<0||edges>15||(h<6&&(edges&8)))return 3;
        for(int i=0;i<6;i++)if(fscanf(f,"%d",c+i)!=1)return 4;
        for(int i=0;i<(w+6)*(h+6);i++)if(fscanf(f,"%d",v+i)!=1)return 5;
        if(d==8?cpv_wiener_case_8(d,w,h,edges,c,v):cpv_wiener_case_16(d,w,h,edges,c,v))return 6;
        n++;
    }
    if(!n||!feof(f)||ferror(stdout))return 7;
    return fclose(f)!=0;
}
""")
    exe=root/"wiener-oracle"
    link=run(["cc","-O2",source,root/"dav1d-build/src/libdav1d.a","-pthread","-lm","-o",exe],check=False)
    (root/"wiener-link.txt").write_bytes(link.stdout+b"\n"+link.stderr)
    require(link.returncode==0,"Wiener oracle link: "+link.stderr.decode(errors="replace")[-12000:])
    rng=random.Random(0x5749454E);inp=fixtures/"wiener-vectors.txt";meta=[]
    # The scalar oracle's startup/short-stripe exit does not consume bottom
    # saved rows for heights below six when there is no top. Real AV1 never
    # dispatches a non-final stripe that short: first stripes are 56/28 rows,
    # later stripes 64/32. Keep full mask coverage on supported primitive
    # extents; explicitly test short terminal stripes with all 8 legal masks.
    # No production kernel changes and no mismatch exemptions.
    shapes=((1,6),(3,6),(4,6),(5,7),(8,8),(17,9),(32,28),(64,56),(128,64),(256,8),(383,6),(32,32))
    short_shapes=((1,1),(3,2),(4,3),(1,4),(3,5),(4,4),(383,4))
    geometry_masks=[(w,h,range(16)) for w,h in shapes]+[(w,h,range(8)) for w,h in short_shapes]
    with inp.open("w",encoding="ascii",newline="\n") as stream:
        for d in (8,10,12):
            scale=1<<(d-8);mx=(1<<d)-1
            for chroma in (0,1):
                for w,h,edge_masks in geometry_masks:
                    for edges in edge_masks:
                        for pattern in range(5):
                            c=([0]*6 if pattern==0 else [-5,-23,-17,10,8,46] if pattern==1 else
                               [10,8,46,-5,-23,-17] if pattern==2 else
                               [rng.randint(-5,10),rng.randint(-23,8),rng.randint(-17,46),
                                rng.randint(-5,10),rng.randint(-23,8),rng.randint(-17,46)])
                            if chroma:c[0]=c[3]=0
                            values=[]
                            for y in range(h+6):
                                for x in range(w+6):
                                    z=(rng.randrange(mx+1) if pattern==0 or pattern==4 else
                                       mx*((x+y)%2) if pattern==1 else
                                       min(mx,(x*13+y*7)*scale) if pattern==2 else
                                       (128+(x//4+y//3)%12)*scale)
                                    values.append(z)
                            stream.write(" ".join(map(str,(d,w,h,chroma,edges,*c,*values)))+"\n")
                            center=[values[(y+3)*(w+6)+x+3] for y in range(h) for x in range(w)]
                            meta.append((d,w,h,chroma,edges,pattern,center))
    expected=run([exe,inp],timeout=180).stdout
    out=root/"wiener-native.txt"
    run([build/"av1_wiener_tests","--external-vectors",inp,out],timeout=180)
    actual=out.read_bytes();(root/"wiener-reference.txt").write_bytes(expected)
    a,b=actual.splitlines(),expected.splitlines()
    require(len(a)==len(b)==len(meta),"Wiener vector count")
    changed=unchanged=samples=0;depths=set();masks=set();tap_modes=set();geometries=set()
    short_cases=0;short_masks=set();short_geometries=set()
    for i,(x,y,case) in enumerate(zip(a,b,meta)):
        if x!=y:
            av=x.split();bv=y.split()
            j=next((j for j,(u,v) in enumerate(zip(av,bv)) if u!=v),min(len(av),len(bv)))
            raise RuntimeError("Wiener mismatch "+str(i)+" "+str(case[:6])+
                               " sample "+str(j-1)+" native "+str(av[j:j+1])+" oracle "+str(bv[j:j+1]))
        d,w,h,chroma,edges,pattern,center=case
        if h<6:
            require(not edges&8,"invalid short stripe bottom")
            short_cases+=1;short_masks.add(edges);short_geometries.add((w,h))
        v=x.split();require(len(v)==1+w*h and v[0]==b"W","Wiener record extent")
        got=list(map(int,v[1:]));require(all(0<=z<(1<<d) for z in got),"Wiener range")
        if got!=center:
            require(pattern!=0,"Wiener identity changed")
            changed+=1;depths.add(d);masks.add(edges);tap_modes.add(chroma);geometries.add((w,h))
        else:unchanged+=1
        samples+=w*h
    require(actual==expected and len(meta)==7440 and samples==9184800 and changed and unchanged and depths=={8,10,12} and
            len(masks)==16 and tap_modes=={0,1} and len(geometries)==19 and
            short_cases==1680 and short_masks==set(range(8)) and short_geometries==set(short_shapes),
            "Wiener exact coverage")
    result={"status":"PASS","cases":len(meta),"samples":samples,"changed":changed,"unchanged":unchanged,
            "depths":[8,10,12],"edge_masks":16,"tap_modes":2,"geometries":19,
            "short_cases":short_cases,"short_edge_masks":len(short_masks),"short_geometries":len(short_geometries),
            "input_sha256":digest(inp.read_bytes()),"output_sha256":digest(actual),
            "oracle_sha256":digest(exe.read_bytes())}
    print("Strict independent Wiener kernel PASS",json.dumps(result,sort_keys=True),flush=True)
    return result

def independent_cdef(build,root,fixtures):
    source=root/"cdef-oracle.c"
    source.write_text(r"""
#include <stdio.h>
extern int cpv_cdef_case_8(int,int,int,int,int,int,int,int,int,const int*);
extern int cpv_cdef_case_16(int,int,int,int,int,int,int,int,int,const int*);
int main(int argc,char **argv){
    if(argc!=2)return 1;
    FILE *f=fopen(argv[1],"r");if(!f)return 2;
    char kind;int d,w,h,dir,p,s,dam,edges,v[144],n=0;
    while(fscanf(f," %c%d",&kind,&d)==2){
        w=h=8;dir=p=s=dam=edges=0;
        if(kind=='F'){
            if(fscanf(f,"%d%d%d%d%d%d%d",&w,&h,&dir,&p,&s,&dam,&edges)!=7)return 3;
            if((w!=4&&w!=8)||(h!=4&&h!=8))return 4;
        }else if(kind!='D')return 5;
        for(int i=0;i<(kind=='D'?64:(w+4)*(h+4));i++)if(fscanf(f,"%d",v+i)!=1)return 6;
        if(d==8?cpv_cdef_case_8(kind=='F',d,w,h,dir,p,s,dam,edges,v):
                cpv_cdef_case_16(kind=='F',d,w,h,dir,p,s,dam,edges,v))return 7;
        n++;
    }
    if(!n||!feof(f)||ferror(stdout))return 8;
    return fclose(f)!=0;
}
""")
    exe=root/"cdef-oracle"
    link=run(["cc","-O2",source,root/"dav1d-build/src/libdav1d.a","-pthread","-lm","-o",exe],check=False)
    (root/"cdef-link.txt").write_bytes(link.stdout+b"\n"+link.stderr)
    require(link.returncode==0,"CDEF oracle link: "+link.stderr.decode(errors="replace")[-12000:])
    inp=fixtures/"cdef-vectors.txt";rng=random.Random(0x43444546);meta=[]
    with inp.open("w",encoding="ascii",newline="\n") as stream:
        for d in (8,10,12):
            scale=1<<(d-8);mx=(1<<d)-1
            for pattern in range(12):
                for k in range(32):
                    v=[]
                    for y in range(8):
                        for x in range(8):
                            axes=(y+x,y+x//2,y,3+y-x//2,7+y-x,3+x-y//2,x,x+y//2)
                            z=(axes[pattern]*17+k*7)%256 if pattern<8 else (
                                k*8 if pattern==8 else 255*((x+y)%2) if pattern==9 else
                                (x*19+y*37+k*11)%256 if pattern==10 else rng.randrange(256))
                            v.append(min(mx,z*scale+rng.randrange(scale)))
                    stream.write("D "+" ".join(map(str,(d,*v)))+"\n");meta.append(("D",d,pattern,k))
            for w,h in ((8,8),(4,8),(4,4)):
                for direction in range(8):
                    for edges in range(16):
                        for primary,secondary in ((0,0),(0,2),(1,0),(2,1),(7,4),(15,0),(15,4)):
                            # Effective damping is at least log2 of secondary.
                            dam=3+(d-8)+(edges%4)
                            for pattern in range(3):
                                v=[]
                                for y in range(h+4):
                                    for x in range(w+4):
                                        z=(128+(x//2+y//3)*2)*scale if pattern==0 else (
                                            128*scale+rng.randint(-12*scale,12*scale) if pattern==1 else rng.randrange(mx+1))
                                        v.append(max(0,min(mx,z)))
                                stream.write("F "+" ".join(map(str,(d,w,h,direction,primary*scale,secondary*scale,dam,edges,*v)))+"\n")
                                center=[v[(y+2)*(w+4)+x+2] for y in range(h) for x in range(w)]
                                meta.append(("F",d,w,h,direction,edges,primary,secondary,dam,pattern,center))
    expected=run([exe,inp],timeout=180).stdout
    out=root/"cdef-native.txt"
    run([build/"av1_cdef_tests","--external-vectors",inp,out],timeout=180)
    actual=out.read_bytes();(root/"cdef-reference.txt").write_bytes(expected)
    a,b=actual.splitlines(),expected.splitlines()
    require(len(a)==len(b)==len(meta),"CDEF vector count")
    directions=set();shapes=set();depths=set();edge_masks=set();changed=0;unchanged=0;samples=0;nd=0;nf=0
    for i,(x,y,case) in enumerate(zip(a,b,meta)):
        require(x==y,"CDEF mismatch "+str(i)+" "+str(case[:10]))
        v=x.split()
        if case[0]=="D":
            require(len(v)==3 and v[0]==b"D" and 0<=int(v[1])<8 and int(v[2])>=0,"CDEF direction record")
            directions.add(int(v[1]));nd+=1
        else:
            _,d,w,h,direction,edges,p,s,dam,pattern,center=case
            require(len(v)==1+w*h and v[0]==b"F","CDEF filter record")
            got=list(map(int,v[1:]))
            require(all(0<=z<(1<<d) for z in got),"CDEF filter range")
            if got!=center:
                require(p or s,"zero-strength CDEF changed")
                changed+=1;shapes.add((w,h));depths.add(d);edge_masks.add(edges)
            else:unchanged+=1
            samples+=w*h;nf+=1
    require(actual==expected and nd==1152 and nf==24192 and directions==set(range(8)) and
            shapes=={(8,8),(4,8),(4,4)} and depths=={8,10,12} and len(edge_masks)==16 and changed and unchanged,
            "CDEF strict parity/coverage")
    result={"status":"PASS","directions":nd,"filters":nf,"samples":samples,"changed":changed,"unchanged":unchanged,
            "direction_modes":8,"shapes":3,"depths":[8,10,12],"edge_masks":16,
            "input_sha256":digest(inp.read_bytes()),"output_sha256":digest(actual),
            "oracle_sha256":digest(exe.read_bytes())}
    print("Strict independent CDEF kernels PASS",json.dumps(result,sort_keys=True),flush=True)
    return result

def independent_deblock(build,root,fixtures):
    source=root/"deblock-oracle-main.c"
    source.write_text(r"""
#include <stdio.h>
extern int cpv_deblock_8(int,int,int,int,int,const int*);
extern int cpv_deblock_16(int,int,int,int,int,const int*);
int main(int argc,char **argv){
    if(argc!=2)return 1;
    FILE *f=fopen(argv[1],"r");
    if(!f)return 2;
    int d,w,l,s,dir,v[64],n=0;
    while(fscanf(f,"%d",&d)==1){
        if(fscanf(f,"%d%d%d%d",&w,&l,&s,&dir)!=4||
           (w!=4&&w!=6&&w!=8&&w!=16)||l<0||l>63||s<0||s>7||dir<0||dir>1)return 3;
        for(int i=0;i<64;i++)if(fscanf(f,"%d",v+i)!=1)return 4;
        if(d==8?cpv_deblock_8(d,w,l,s,dir,v):cpv_deblock_16(d,w,l,s,dir,v))return 5;
        n++;
    }
    if(!n||!feof(f)||ferror(stdout))return 6;
    return fclose(f)!=0;
}
""")
    oracle=root/"deblock-oracle"
    link=run(["cc","-O2",source,root/"dav1d-build/src/libdav1d.a","-pthread","-lm","-o",oracle],check=False)
    (root/"deblock-link.txt").write_bytes(link.stdout+b"\n"+link.stderr)
    require(link.returncode==0,"Deblock oracle link: "+link.stderr.decode(errors="replace")[-12000:])
    inp=fixtures/"deblock-vectors.txt";rng=random.Random(0x44424c4b)
    levels=(0,1,2,3,7,8,15,16,31,32,47,63)
    meta=[]
    with inp.open("w",encoding="ascii",newline="\n") as stream:
        for d in (8,10,12):
            scale=1<<(d-8);mx=(1<<d)-1
            for w in (4,6,8,16):
                for l in levels:
                    for s in range(8):
                        for direction in (0,1):
                            for pattern in range(8):
                                v=[]
                                for k in range(4):
                                    base=(64+16*k)*scale
                                    step=max(1,l//2)*scale
                                    for j in range(16):
                                        side=0 if j<8 else 1
                                        if pattern==0:z=base
                                        elif pattern==1:z=base+side*step
                                        elif pattern==2:z=base+side*step+(j%3)*scale//2
                                        elif pattern==3:z=base+side*step+((j<5 or j>10)*3*scale)
                                        elif pattern==4:z=base+side*step+(j%2)*max(2,l//3)*scale
                                        elif pattern==5:z=mx if side else 0
                                        elif pattern==6:z=base+side*step+rng.randint(-3*scale,3*scale)
                                        else:z=rng.randrange(mx+1)
                                        v.append(max(0,min(mx,z)))
                                meta.append((d,w,l,s,direction,pattern,v))
                                stream.write(" ".join(map(str,(d,w,l,s,direction,*v)))+"\n")
    require(len(meta)==18432,"Deblock vector count")
    ref=run([oracle,inp],timeout=180)
    (root/"deblock-reference.txt").write_bytes(ref.stdout)
    out=root/"deblock-native.txt"
    run([build/"av1_deblock_tests","--external-vectors",inp,out],timeout=180)
    actual=out.read_bytes();a,b=actual.splitlines(),ref.stdout.splitlines()
    require(len(a)==len(b)==len(meta),"Deblock vector record count")
    changed=0;unchanged=0;active_widths=set();active_depths=set();active_dirs=set()
    for i,(x,y,case) in enumerate(zip(a,b,meta)):
        d,w,l,s,direction,pattern,v=case
        require(len(x.split())==len(y.split())==68 and x.startswith(b"B "),"Deblock record extent")
        require(x==y,f"Deblock mismatch {i}: {case[:6]}")
        got=list(map(int,x.split()[4:]))
        if got!=v:
            require(l>0,"Deblock modified zero-level edge")
            changed+=1;active_widths.add(w);active_depths.add(d);active_dirs.add(direction)
        else:unchanged+=1
    require(actual==ref.stdout and changed>0 and unchanged>0 and
            active_widths=={4,6,8,16} and active_depths=={8,10,12} and active_dirs=={0,1},
            "Deblock strict parity/coverage")
    result={"status":"PASS","cases":len(meta),"samples":64*len(meta),"widths":4,
            "depths":[8,10,12],"levels":len(levels),"sharpness":8,"directions":2,"patterns":8,
            "changed":changed,"unchanged":unchanged,"input_sha256":digest(inp.read_bytes()),
            "output_sha256":digest(actual),"oracle_sha256":digest(oracle.read_bytes())}
    print("Strict independent Deblock kernel PASS",json.dumps(result,sort_keys=True),flush=True)
    return result

def independent_deblock_levels(build,root,fixtures):
    source=root/"deblock-level-oracle.c"
    source.write_text(r"""
#include <stdio.h>
extern int cpv_deblock_levels_case(int,int,int,int,int,const int*);
int main(int argc,char **argv){
    if(argc!=2)return 1;
    FILE *f=fopen(argv[1],"r");if(!f)return 2;
    int mono,disabled,seg,multi,ref_on,v[13],n=0;
    while(fscanf(f,"%d",&mono)==1){
        if(fscanf(f,"%d%d%d%d",&disabled,&seg,&multi,&ref_on)!=4)return 3;
        for(int i=0;i<13;i++)if(fscanf(f,"%d",v+i)!=1)return 4;
        if(cpv_deblock_levels_case(mono,disabled,seg,multi,ref_on,v))return 5;
        n++;
    }
    if(!n||!feof(f)||ferror(stdout))return 6;
    return fclose(f)!=0;
}
""")
    exe=root/"deblock-level-oracle"
    link=run(["cc","-O2",source,root/"dav1d-build/src/libdav1d.a","-pthread","-lm","-o",exe],check=False)
    (root/"deblock-level-link.txt").write_bytes(link.stdout+b"\n"+link.stderr)
    require(link.returncode==0,"Deblock levels oracle link: "+link.stderr.decode(errors="replace")[-12000:])
    inp=fixtures/"deblock-level-vectors.txt";rng=random.Random(0x4c464d50);meta=[]
    with inp.open("w",encoding="ascii",newline="\n") as stream:
        for mono in (0,1):
            for disabled in (0,1):
                for seg in (0,1):
                    for multi in (0,1):
                        for ref_on in (0,1):
                            for base in range(64):
                                for pattern in range(8):
                                    levels=[base,base,base,base] if pattern<3 else [base,rng.randrange(64),rng.randrange(64),rng.randrange(64)]
                                    if mono:levels[2:]=[0,0]
                                    ds=[0]*4 if pattern==0 else [63]*4 if pattern==1 else [-63]*4 if pattern==2 else [rng.randint(-63,63) for _ in range(4)]
                                    ss=[rng.randint(-63,63) for _ in range(4)] if seg else [0]*4
                                    ref=0 if not ref_on else rng.randint(-64,63)
                                    case=(mono,disabled,seg,multi,ref_on,*levels,*ds,*ss,ref)
                                    meta.append(case);stream.write(" ".join(map(str,case))+"\n")
    require(len(meta)==16384,"Deblock level vector count")
    expected=run([exe,inp],timeout=180).stdout
    out=root/"deblock-level-native.txt"
    run([build/"av1_deblock_map_tests","--external-vectors",inp,out],timeout=180)
    actual=out.read_bytes()
    (root/"deblock-level-reference.txt").write_bytes(expected)
    a,b=actual.splitlines(),expected.splitlines()
    require(len(a)==len(b)==len(meta),"Deblock level record count")
    zero=0;active=0
    for i,(x,y,case) in enumerate(zip(a,b,meta)):
        require(x==y and x.startswith(b"L ") and len(x.split())==5,
                "Deblock level mismatch "+str(i)+" "+str(case))
        v=list(map(int,x.split()[1:]))
        require(all(0<=z<=63 for z in v) and (not case[0] or v[2:]==[0,0]) and
                (not case[1] or not any(v)),"Deblock level output range")
        if any(v):active+=1
        else:zero+=1
    require(actual==expected and zero and active,"Deblock level strict parity")
    result={"status":"PASS","cases":len(meta),"values":4*len(meta),"active":active,"zero":zero,
            "input_sha256":digest(inp.read_bytes()),"output_sha256":digest(actual),
            "oracle_sha256":digest(exe.read_bytes())}
    print("Strict independent Deblock levels PASS",json.dumps(result,sort_keys=True),flush=True)
    return result

def independent_intrabc_prediction(build,root,fixtures):
    source=root/"intrabc-pred-oracle-main.c"
    source.write_text(r"""
#include <stdio.h>
extern int cpv_intrabc_pred_8(int,int,int,int,int,const int*);
extern int cpv_intrabc_pred_16(int,int,int,int,int,const int*);
int main(int argc,char **argv){
    if(argc!=2)return 1;
    FILE *f=fopen(argv[1],"r");
    if(!f)return 2;
    int d,w,h,hx,hy,input[129*129],count=0;
    while(fscanf(f,"%d",&d)==1){
        if(fscanf(f,"%d%d%d%d",&w,&h,&hx,&hy)!=4||
           w<4||w>128||h<4||h>128||hx<0||hx>1||hy<0||hy>1)return 3;
        for(int i=0;i<(w+hx)*(h+hy);i++)if(fscanf(f,"%d",input+i)!=1)return 4;
        int rc=d==8?cpv_intrabc_pred_8(d,w,h,hx,hy,input):
                    cpv_intrabc_pred_16(d,w,h,hx,hy,input);
        if(rc)return 5;
        count++;
    }
    if(!feof(f)||!count||ferror(stdout))return 6;
    return fclose(f)!=0;
}
""")
    oracle=root/"intrabc-pred-oracle"
    link=run(["cc","-O2",source,root/"dav1d-build/src/libdav1d.a","-pthread","-lm","-o",oracle],check=False)
    (root/"intrabc-pred-link.txt").write_bytes(link.stdout+b"\n"+link.stderr)
    require(link.returncode==0,"IntraBC prediction oracle link: "+link.stderr.decode(errors="replace")[-12000:])
    inp=fixtures/"intrabc-pred-vectors.txt"
    rng=random.Random(0x49424350)
    shapes=((4,4),(4,8),(8,4),(8,8),(8,16),(16,8),(16,16),(16,32),(32,16),(32,32),
            (32,64),(64,32),(64,64),(64,128),(128,64),(128,128),(4,16),(16,4),(8,32),(32,8),(16,64),(64,16))
    meta=[]
    with inp.open("w",encoding="ascii",newline="\n") as stream:
        for d in (8,10,12):
            mx=(1<<d)-1
            for w,h in shapes:
                for hx,hy in ((0,0),(1,0),(0,1),(1,1)):
                    for k in range(6):
                        a=[(0 if k==0 else mx if k==1 else mx*((x+y)%2) if k==2 else
                            (x*73+y*151+x*y*17)%(mx+1) if k==3 else
                            ((mx//2+x+3*y)% (mx+1)) if k==4 else rng.randrange(mx+1))
                           for y in range(h+hy) for x in range(w+hx)]
                        stream.write(" ".join(map(str,(d,w,h,hx,hy,*a)))+"\n")
                        meta.append((d,w,h,hx,hy,k))
    require(len(meta)==1584,"IntraBC vector count")
    ref=run([oracle,inp],timeout=180)
    (root/"intrabc-pred-reference.txt").write_bytes(ref.stdout)
    out=root/"intrabc-pred-native.txt"
    run([build/"av1_intrabc_prediction_tests","--external-vectors",inp,out],timeout=180)
    actual=out.read_bytes()
    a,b=actual.splitlines(),ref.stdout.splitlines()
    require(len(a)==len(b)==len(meta),"IntraBC vector record count")
    samples=0
    for i,(x,y,case) in enumerate(zip(a,b,meta)):
        _,w,h,*_=case
        require(len(x.split())==len(y.split())==1+w*h and x.startswith(b"B "),"IntraBC output extent")
        require(x==y,f"IntraBC prediction mismatch {i}: {case}")
        samples+=w*h
    require(actual==ref.stdout,"IntraBC prediction byte parity")
    result={"status":"PASS","cases":len(meta),"samples":samples,"sizes":22,"depths":[8,10,12],
            "phases":4,"patterns":6,"input_sha256":digest(inp.read_bytes()),
            "output_sha256":digest(actual),"oracle_sha256":digest(oracle.read_bytes())}
    print("Strict independent IntraBC prediction PASS",json.dumps(result,sort_keys=True),flush=True)
    return result

def independent_cfl_prediction(build,root,fixtures):
    source=root/"cfl-oracle-main.c"
    source.write_text(r"""
#include <stdio.h>
extern int cpv_cfl_8(int,int,int,int,int,int,int,int,int,const int*,const int*,const int*);
extern int cpv_cfl_16(int,int,int,int,int,int,int,int,int,const int*,const int*,const int*);
int main(int argc,char **argv){
    if(argc!=2)return 1;
    FILE *f=fopen(argv[1],"r");
    if(!f)return 2;
    int d,sx,sy,w,h,vw,vh,mode,alpha,y[4096],top[32],left[32],count=0;
    while(fscanf(f,"%d",&d)==1){
        if(fscanf(f,"%d%d%d%d%d%d%d%d",&sx,&sy,&w,&h,&vw,&vh,&mode,&alpha)!=8||
           sx<0||sx>1||sy<0||sy>sx||w<4||w>32||h<4||h>32||
           vw<4||vw>w||vh<4||vh>h||mode<0||mode>3||alpha<-16||alpha>16)return 3;
        for(int i=0;i<(vw<<sx)*(vh<<sy);i++)if(fscanf(f,"%d",y+i)!=1)return 4;
        for(int i=0;i<w;i++)if(fscanf(f,"%d",top+i)!=1)return 4;
        for(int i=0;i<h;i++)if(fscanf(f,"%d",left+i)!=1)return 4;
        int rc=d==8?cpv_cfl_8(d,sx,sy,w,h,vw,vh,mode,alpha,y,top,left):
                    cpv_cfl_16(d,sx,sy,w,h,vw,vh,mode,alpha,y,top,left);
        if(rc)return 5;
        count++;
    }
    if(!feof(f)||!count||ferror(stdout))return 6;
    return fclose(f)!=0;
}
""")
    oracle=root/"cfl-oracle"
    link=run(["cc","-O2",source,root/"dav1d-build/src/libdav1d.a","-pthread","-lm","-o",oracle],check=False)
    (root/"cfl-link.txt").write_bytes(link.stdout+b"\n"+link.stderr)
    require(link.returncode==0,"CfL oracle link: "+link.stderr.decode(errors="replace")[-12000:])
    inp=fixtures/"cfl-vectors.txt"
    rng=random.Random(0x43464c)
    meta=[]
    core=(-16,-15,-8,-1,0,1,8,15,16)
    with inp.open("w",encoding="ascii",newline="\n") as stream:
        for d in (8,10,12):
            mx=(1<<d)-1
            for sx,sy in ((1,1),(1,0),(0,0)):
                for w,h in ITX_DIMS:
                    if max(w,h)>32: continue
                    for mode in range(4):
                        alphas=range(-16,17) if (w,h)==(4,4) else core
                        for k,alpha in enumerate(alphas):
                            vw=max(4,w//2) if k%4 in (1,3) else w
                            vh=max(4,h//2) if k%4 in (2,3) else h
                            lw,lh=vw<<sx,vh<<sy
                            pattern=(k+mode)%6
                            y=[(0 if pattern==0 else mx if pattern==1 else
                                mx*((x+r)%2) if pattern==2 else
                                (x*71+r*53)%(mx+1) if pattern==3 else
                                (mx if x==0 and r==0 else 0) if pattern==4 else rng.randrange(mx+1))
                               for r in range(lh) for x in range(lw)]
                            top=[rng.randrange(mx+1) for _ in range(w)]
                            left=[rng.randrange(mx+1) for _ in range(h)]
                            stream.write(" ".join(map(str,(d,sx,sy,w,h,vw,vh,mode,alpha,*y,*top,*left)))+"\n")
                            meta.append((d,sx,sy,w,h,vw,vh,mode,alpha))
    require(len(meta)==5400,"CfL case count")
    ref=run([oracle,inp],timeout=180)
    (root/"cfl-reference.txt").write_bytes(ref.stdout)
    out=root/"cfl-native.txt"
    run([build/"av1_cfl_prediction_tests","--external-vectors",inp,out],timeout=180)
    actual=out.read_bytes()
    a,b=actual.splitlines(),ref.stdout.splitlines()
    require(len(a)==len(b)==len(meta),"CfL record count")
    samples=0
    for i,(x,y,case) in enumerate(zip(a,b,meta)):
        _,_,_,w,h,*_=case
        require(len(x.split())==len(y.split())==1+2*w*h and x.startswith(b"C "),"CfL record extent")
        require(x==y,f"CfL mismatch {i}: {case}")
        samples+=w*h
    require(actual==ref.stdout,"CfL byte parity")
    result={"status":"PASS","cases":len(meta),"ac_samples":samples,"prediction_samples":samples,
            "sizes":14,"depths":[8,10,12],"layouts":["420","422","444"],"alpha_values":33,"dc_modes":4,
            "input_sha256":digest(inp.read_bytes()),"output_sha256":digest(actual),"oracle_sha256":digest(oracle.read_bytes())}
    print("Strict independent CfL prediction PASS",json.dumps(result,sort_keys=True),flush=True)
    return result

def independent_palette_prediction(build,root,fixtures):
    source=root/"palette-pred-oracle-main.c"
    source.write_text(r"""
#include <stdio.h>
extern int cpv_palette_pred_8(int,int,int,int,const int*,const int*);
extern int cpv_palette_pred_16(int,int,int,int,const int*,const int*);
int main(int argc,char **argv){
    if(argc!=2)return 1;
    FILE *f=fopen(argv[1],"r");
    if(!f)return 2;
    int d,w,h,vw,vh,n,colors[8],idx[4096],count=0;
    while(fscanf(f,"%d",&d)==1){
        if(fscanf(f,"%d%d%d%d%d",&w,&h,&vw,&vh,&n)!=5||
           w<4||w>64||h<4||h>64||n<2||n>8)return 3;
        for(int i=0;i<n;i++)if(fscanf(f,"%d",colors+i)!=1)return 4;
        for(int i=0;i<w*h;i++)if(fscanf(f,"%d",idx+i)!=1||idx[i]<0||idx[i]>=n)return 4;
        int rc=d==8?cpv_palette_pred_8(d,w,h,n,colors,idx):cpv_palette_pred_16(d,w,h,n,colors,idx);
        if(rc)return 5;
        count++;
    }
    if(!feof(f)||!count||ferror(stdout))return 6;
    return fclose(f)!=0;
}
""")
    oracle=root/"palette-pred-oracle"
    library=root/"dav1d-build/src/libdav1d.a"
    link=run(["cc","-O2",source,library,"-pthread","-lm","-o",oracle],check=False)
    (root/"palette-pred-link.txt").write_bytes(link.stdout+b"\n"+link.stderr)
    require(link.returncode==0,"palette prediction oracle link: "+link.stderr.decode(errors="replace")[-12000:])
    inp=fixtures/"palette-pred-vectors.txt"
    rng=random.Random(0x50414c50)
    meta=[]
    with inp.open("w",encoding="ascii",newline="\n") as stream:
        for d in (8,10,12):
            for w,h in ITX_DIMS:
                for n in range(2,9):
                    for k in range(4):
                        vw=w if k<2 else max(4,w//2)
                        vh=h if k<2 else max(4,h//2)
                        colors=[(n-1-i)*((1<<d)-1)//(n-1) for i in range(n)] if k%2==0 else [rng.randrange(1<<d) for _ in range(n)]
                        visible=[(x+y*3)%n if k%2==0 else rng.randrange(n)
                                 for y in range(vh) for x in range(vw)]
                        idx=[visible[min(y,vh-1)*vw+min(x,vw-1)] for y in range(h) for x in range(w)]
                        stream.write(" ".join(map(str,(d,w,h,vw,vh,n,*colors,*idx)))+"\n")
                        meta.append((d,w,h,n,k))
    require(len(meta)==1596,"palette prediction case count")
    ref=run([oracle,inp],timeout=180)
    (root/"palette-pred-reference.txt").write_bytes(ref.stdout)
    out=root/"palette-pred-native.txt"
    run([build/"av1_palette_prediction_tests","--external-vectors",inp,out],timeout=180)
    actual=out.read_bytes()
    a,b=actual.splitlines(),ref.stdout.splitlines()
    require(len(a)==len(b)==len(meta),"palette prediction record count")
    samples=0
    for i,(x,y,case) in enumerate(zip(a,b,meta)):
        _,w,h,*_=case
        require(len(x.split())==len(y.split())==1+w*h and x.startswith(b"P "),
                "palette prediction record extent")
        require(x==y,f"palette prediction mismatch {i}: {case}")
        samples+=w*h
    require(actual==ref.stdout,"palette prediction byte parity")
    result={"status":"PASS","cases":len(meta),"samples":samples,"sizes":19,
            "palette_sizes":list(range(2,9)),"depths":[8,10,12],"patterns":4,
            "input_sha256":digest(inp.read_bytes()),"output_sha256":digest(actual),
            "oracle_sha256":digest(oracle.read_bytes())}
    print("Strict independent palette prediction PASS",json.dumps(result,sort_keys=True),flush=True)
    return result

def palette_pixel_records(raw):
    out={}
    for line in raw.decode("ascii").splitlines():
        if not line.startswith("PP "):continue
        v=list(map(int,line.split()[1:]))
        require(len(v)>=6,"palette pixel header")
        p,r,c,d,w,h=v[:6]
        require(0<=p<=2 and r>=0 and c>=0 and d in (8,10,12) and
                w in (4,8,16,32,64) and h in (4,8,16,32,64) and
                len(v)==6+w*h and all(0<=x<(1<<d) for x in v[6:]),"palette pixel fields")
        require((p,r,c) not in out,"duplicate palette pixel record")
        out[p,r,c]=v[3:]
    return out

def cfl_records(raw):
    out={}
    for line in raw.decode("ascii").splitlines():
        if not line.startswith("CF "):continue
        v=list(map(int,line.split()[1:]))
        require(len(v)==22,"CfL metadata extent")
        key=tuple(v[:3])
        require(key not in out,"duplicate CfL predictor")
        out[key]=v
    return out

def real_cfl_raster(build,root,fixtures,rows,report,save):
    inputs,outputs=[],[]
    planes,depths,layouts,alphas,sizes,availability=set(),set(),set(),set(),set(),set()
    result={"status":"COVERAGE_FAIL","corpus":len(rows),"files":0,"cases":0,"samples":0,
            "padded":0,"shared_luma":0,"saved_top_rows":0}
    report["real_cfl_raster"]=result
    for row in rows:
        stem=root/Path(row["file"]).stem
        native=stem.with_suffix(".native.txt").read_bytes()
        raw=stem.with_suffix(".reference.txt").read_bytes()
        require(digest(native)==row["native_sha256"] and digest(raw)==row["reference_sha256"],
                "CfL trace identity")
        a,b=cfl_records(native),cfl_records(raw)
        require(a==b,"CfL decoded geometry/alpha mismatch: "+row["file"]+" "+
                str(next((k for k in a.keys()|b.keys() if a.get(k)!=b.get(k)),None)))
        seen=set()
        for line in raw.decode("ascii").splitlines():
            if not line.startswith("CR "):continue
            v=list(map(int,line.split()[1:]));key=tuple(v[:3])
            require(key in b and key not in seen,"CfL replay key")
            p,r,c,d,sx,sy,w,h,vw,vh,aw,ah,alpha,pw,ph,pvw,pvh,tw,th,ht,hl,saved=b[key]
            require(p in (1,2) and d in (8,10,12) and (sx,sy) in ((0,0),(1,0),(1,1)) and
                    (w,h) in ITX_DIMS and max(w,h)<=32 and 4<=vw<=w and 4<=vh<=h and
                    4<=aw<=w and 4<=ah<=h and not((vw|vh|aw|ah)%4) and
                    -16<=alpha<=16 and alpha!=0 and ht in (0,1) and hl in (0,1) and saved in (0,1) and saved<=ht,
                    "CfL replay metadata")
            count=(vw<<sx)*(vh<<sy)+ht*aw+hl*ah
            require(len(v)==3+count+2*w*h and all(0<=x<(1<<d) for x in v[3:3+count]) and
                    all(-8*((1<<d)-1)<=x<=8*((1<<d)-1) for x in v[3+count:3+count+w*h]) and
                    all(0<=x<(1<<d) for x in v[3+count+w*h:]),"CfL replay samples")
            inputs.append(" ".join(map(str,(*b[key],*v[3:3+count])))+"\n")
            outputs.append(" ".join(map(str,("C",*v[3+count:])))+"\n")
            seen.add(key);planes.add(p);depths.add(d);layouts.add((sx,sy));alphas.add(alpha)
            sizes.add((w,h));availability.add(ht+2*hl)
            result["samples"]+=w*h;result["padded"]+=bool(vw<w or vh<h)
            result["shared_luma"]+=bool((r&sy) or (c&sx));result["saved_top_rows"]+=saved
        require(seen==b.keys(),"missing CfL replay records")
        result["files"]+=bool(b);result["cases"]+=len(seen)
    result.update(planes=sorted(planes),depths=sorted(depths),layouts=[list(x) for x in sorted(layouts)],
                  alphas=sorted(alphas),sizes=[list(x) for x in sorted(sizes)],availability=sorted(availability))
    save()
    print("Real CfL raster coverage observed",json.dumps(result,sort_keys=True),flush=True)
    require(len(rows)==50 and result["files"]>0 and result["cases"]>0 and result["samples"]>0 and
            planes=={1,2} and min(alphas)<0<max(alphas),"real CfL U/V and signed alpha coverage")
    inp=fixtures/"real-cfl-vectors.txt";inp.write_bytes("".join(inputs).encode("ascii"))
    ref="".join(outputs).encode("ascii");(root/"real-cfl-reference.txt").write_bytes(ref)
    out=root/"real-cfl-native.txt"
    run([build/"av1_cfl_prediction_tests","--real-cfl",inp,out])
    actual=out.read_bytes()
    require(actual==ref,"real CfL AC/pixel parity")
    result.update(status="PASS",input_sha256=digest(inp.read_bytes()),output_sha256=digest(actual))
    print("Strict real CfL raster qualification PASS",json.dumps(result,sort_keys=True),flush=True)
    return result

def intrabc_records(raw,tag):
    out={}
    for line in raw.decode("ascii").splitlines():
        if not line.startswith(tag+" "):continue
        v=list(map(int,line.split()[1:]))
        require(len(v)>=3 and tuple(v[:3]) not in out,"duplicate "+tag+" record")
        out[tuple(v[:3])]=v
    return out

def intrabc_fractional_targets(build,root,fixtures,manifest,exe,report,save):
    ff,fp,env=screen_tools(build,manifest["revision"])
    work=root/"intrabc-fractional-search";work.mkdir()
    attempts=[];selected=[];observed=set()
    result={"status":"TESTING","attempts":attempts,"selected":selected}
    report["intrabc_fractional_search"]=result
    # Exact luma repetition at odd offsets; constant or low-amplitude
    # chroma avoids penalizing the desired half-chroma displacement.
    # Keep the original 50-file corpus untouched.
    periods=((64,65),(65,64),(65,65),(127,63),(129,65),(63,127))
    cases=[(px,py,pattern,speed,crf) for speed in (2,0) for crf in (22,10)
           for px,py in periods for pattern in (0,1)]
    result["candidate_limit"]=len(cases)
    for num,(px,py,pattern,speed,crf) in enumerate(cases):
        if observed:break
        w,h=512,256
        name=f"intrabc-half-{num:03d}"
        raw=work/(name+".yuv");src=work/(name+".avif")
        obu=work/(name+".obu");ivf=work/(name+".ivf")
        rng=random.Random(0x494243+num)
        base=[rng.randrange(24,232) if pattern==0 else
              40+((x//4+3*(y//4))%4)*48+rng.randrange(-7,8)
              for y in range(py) for x in range(px)]
        data=bytearray(base[(y%py)*px+x%px] for y in range(h) for x in range(w))
        for p in range(2):
            data.extend((96+64*p if pattern==0 else
                         96+64*p+((x//32+y//32)%3)*4)
                        for y in range(h//2) for x in range(w//2))
        raw.write_bytes(data)
        cmd=[ff,"-v","error","-y","-f","rawvideo","-pixel_format","yuv420p",
             "-video_size",f"{w}x{h}","-framerate","1","-i",raw,
             "-frames:v","1","-pix_fmt","yuv420p","-c:v","libaom-av1","-usage","allintra",
             "-cpu-used",str(speed),"-threads","1","-tiles","1x1","-still-picture","1",
             "-crf",str(crf),"-b:v","0","-aom-params","tune-content=screen:enable-intrabc=1",
             "-f","avif",src]
        attempt={"case":name,"period":[px,py],"pattern":pattern,"speed":speed,"crf":crf,
                 "source_sha256":digest(data),"encoder_command":[str(v) for v in cmd]}
        attempts.append(attempt)
        try:
            enc=run(cmd,env=env,timeout=120,check=False)
            if enc.returncode:
                attempt.update(status="ENCODER_REJECTED",error=enc.stderr.decode(errors="replace")[-8000:])
                continue
            coded=src.read_bytes()
            info=json.loads(run([fp,"-v","error","-select_streams","v:0","-show_streams",
                                 "-show_packets","-show_data_hash","sha256","-of","json",src],env=env).stdout)
            require(len(info["streams"])==len(info["packets"])==1,"half-chroma single packet")
            st,pkt=info["streams"][0],info["packets"][0]
            require(st["codec_name"]=="av1" and st["pix_fmt"]=="yuv420p" and
                    (st["width"],st["height"])==(w,h),"half-chroma format")
            pos,size=int(pkt["pos"]),int(pkt["size"])
            payload=coded[pos:pos+size]
            require(len(payload)==size and pkt["data_hash"].lower()=="sha256:"+digest(payload),
                    "half-chroma packet hash")
            ivf.write_bytes(struct.pack("<4sHH4sHHIIII",b"DKIF",0,32,b"AV01",w,h,1,1,1,0)
                            +struct.pack("<IQ",len(payload),0)+payload)
            oracle=run([exe,"--threads","1","--framedelay","1","--demuxer","ivf",
                        "--muxer","null","-i",ivf,"-o","/dev/null"],timeout=90)
            ib=intrabc_records(oracle.stdout,"IB")
            require(all(len(v)==14 for v in ib.values()),"half-chroma reference metadata")
            phases={tuple(v[12:14]) for v in ib.values() if v[0] in (1,2) and any(v[12:14])}
            attempt.update(active=len(ib),fractional=sum(v[0] in (1,2) and any(v[12:14]) for v in ib.values()),
                           phases=[list(v) for v in sorted(phases)])
            print("IntraBC half-chroma candidate",name,attempt["active"],attempt["fractional"],attempt["phases"],flush=True)
            if not phases:
                attempt["status"]="NO_FRACTIONAL_COVERAGE"
                continue
            # Independent coverage selects the fixture before the native run.
            # A native failure must not cause a qualifying input to be discarded.
            dst=fixtures/src.name;dst.write_bytes(coded)
            (root/(name+".reference.txt")).write_bytes(oracle.stdout)
            run([build/"avif_container_probe",dst,obu])
            require(obu.read_bytes()==payload and dst.read_bytes()==coded,"half-chroma native payload")
            native=run([build/"av1_residual_trace_probe",obu],timeout=90,check=False)
            (root/(name+".native.txt")).write_bytes(native.stdout)
            (root/(name+".native-error.txt")).write_bytes(native.stderr)
            entry={"file":dst.name,"sha256":digest(coded),"obu_sha256":digest(payload),
                   "native_sha256":digest(native.stdout),"reference_sha256":digest(oracle.stdout),
                   "exit":native.returncode,"status":"MISMATCH","fractional":attempt["fractional"],
                   "phases":attempt["phases"]}
            selected.append(entry);attempt["status"]="SELECTED";save()
            require(native.returncode==0 and native.stdout.rstrip().endswith(b"DONE"),
                    "half-chroma native completion: "+name)
            entry["blocks"]=block_compare(native.stdout,oracle.stdout,strict_edges=True)
            entry["coverage"]=native_coverage(native.stdout,1,True)
            entry["palettes"]=palette_compare(native.stdout,oracle.stdout)
            entry["coefficients"]=compare(trace(native.stdout),trace(oracle.stdout,True))
            entry["dequant"]=dequant_compare(native.stdout,oracle.stdout)
            for side,fn in ((4,inverse4_compare),(8,inverse8_compare),(16,inverse16_compare),
                            (32,inverse32_compare),(64,inverse64_compare)):
                entry[f"inverse{side}"]=fn(native.stdout,oracle.stdout)
            require(entry["blocks"]["exact"] and entry["palettes"]["exact"] and
                    entry["coverage"]["leaves"]==entry["blocks"]["reference_leaves"] and
                    entry["coverage"]["skipped_leaves"]==entry["blocks"]["skipped"] and
                    all(entry[k]["first_difference"] is None and
                        entry[k]["exact"]==entry[k]["reference_transforms"]==entry[k]["native_transforms"]
                        for k in ("coefficients","dequant","inverse4","inverse8","inverse16","inverse32","inverse64")),
                    "half-chroma strict syntax/residual parity: "+name)
            entry["status"]="EXACT";observed.update(phases)
        except Exception as e:
            attempt.update(status="FAIL",error=str(e));save();raise
        finally:
            for p in (raw,src,obu,ivf):p.unlink(missing_ok=True)
            save()
    result.update(status="PASS" if observed else "COVERAGE_FAIL",
                  files=len(selected),phases=[list(v) for v in sorted(observed)])
    save()
    print("IntraBC fractional search",result["status"],len(attempts),"attempts",result["phases"],flush=True)
    require(observed,"targeted real half-chroma IntraBC coverage missing")
    manifest["intrabc_fractional_search"]={"status":"PASS","files":len(selected),
        "attempts":len(attempts),"phases":result["phases"],"selected":selected}
    return selected

def real_intrabc_raster(build,root,fixtures,rows,report,save,extra=()):
    inputs,outputs=[],[]
    planes,depths,layouts,phases,sizes=set(),set(),set(),set(),set()
    result={"status":"COVERAGE_FAIL","corpus":len(rows),"files":0,"cases":0,
            "samples":0,"integer":0,"fractional":0,"skip":0,"coded":0,"cross_sb_row":0,
            "shared_chroma":0}
    result["targeted_files"]=len(extra)
    report["real_intrabc_raster"]=result
    for row in [*rows,*extra]:
        stem=root/Path(row["file"]).stem
        native=stem.with_suffix(".native.txt").read_bytes()
        raw=stem.with_suffix(".reference.txt").read_bytes()
        require(digest(native)==row["native_sha256"] and digest(raw)==row["reference_sha256"],"IntraBC trace identity")
        a,b=intrabc_records(native,"IB"),intrabc_records(raw,"IB")
        leaf=intrabc_records(native,"IL")
        src=intrabc_records(raw,"IS");pred=intrabc_records(raw,"IP")
        require(a==b and a.keys()==leaf.keys()==src.keys()==pred.keys(),
                "IntraBC geometry/source record mismatch: "+row["file"]+" "+
                str(next((k for k in a.keys()|b.keys() if a.get(k)!=b.get(k)),None)))
        blocks=block_records(native)
        ordered=list(blocks)
        # Every active decoded luma block must have exactly one actual MC call.
        require({(r,c) for p,r,c in a if p==0}=={k for k,v in blocks.items() if v[3]},
                "IntraBC active luma coverage")
        order={key:i for i,key in enumerate(ordered)}
        for key,v in a.items():
            require(len(v)==14 and len(leaf[key])==15,"IntraBC metadata extent")
            p,r,c,d,sx,sy,x,y,w,h,rx,ry,hx,hy=v
            _,_,_,ssx,ssy,sb,bw,bh,ch,dy,dx,x0,y0,x1,y1=leaf[key]
            require(p in (0,1,2) and d in (8,10,12) and (ssx,ssy) in ((0,0),(1,0),(1,1)) and
                    (sx,sy)==((ssx,ssy) if p else (0,0)) and hx in (0,1) and hy in (0,1) and
                    w in (4,8,16,32,64,128) and h in (4,8,16,32,64,128) and
                    x0<=rx and y0<=ry and rx+w+hx<=x1 and ry+h+hy<=y1 and
                    blocks[(r,c)][:2]==[bw,bh] and blocks[(r,c)][3:]==[1,dy,dx],
                    "IntraBC replay metadata")
            require({k[0] for k in a if k[1:]==(r,c)}==({0,1,2} if ch else {0}),
                    "IntraBC chroma call coverage")
            # Source readiness from preceding native leaves, not the oracle's
            # predicted output. Shared chroma is owned only by its legal leaf.
            needed={(j,i) for j in range(ry//4,(ry+h+hy-1)//4+1)
                           for i in range(rx//4,(rx+w+hx-1)//4+1)}
            for pr,pc in ordered[:order[(r,c)]]:
                pw,ph=blocks[(pr,pc)][:2]
                if p and ((pw<=sx and not(pc&1)) or (ph<=sy and not(pr&1))):continue
                px,py=pc>>sx,pr>>sy
                if not (x0//4<=px<x1//4 and y0//4<=py<y1//4):continue
                needed.difference_update((j,i) for j in range(py,min(y1//4,py+((ph+sy)>>sy)))
                                               for i in range(px,min(x1//4,px+((pw+sx)>>sx))))
                if not needed:break
            require(not needed,"IntraBC source not covered by prior native leaves: "+row["file"]+" "+str(key))
            samples=src[key][3:];expected=pred[key][3:]
            require(len(samples)==(w+hx)*(h+hy) and len(expected)==w*h and
                    all(0<=i<(1<<d) for i in samples+expected),"IntraBC sample extent")
            inputs.append(" ".join(map(str,(*v,*leaf[key][3:],*samples)))+"\n")
            outputs.append(" ".join(map(str,("B",*expected)))+"\n")
            planes.add(p);depths.add(d);layouts.add((ssx,ssy));phases.add((hx,hy));sizes.add((w,h))
            result["samples"]+=w*h;result["integer"]+=not(hx or hy);result["fractional"]+=bool(hx or hy)
            skip=blocks[(r,c)][2];result["skip"]+=skip;result["coded"]+=1-skip
            result["cross_sb_row"]+=((ry<<sy)//(128 if sb else 64)<(r*4)//(128 if sb else 64))
            result["shared_chroma"]+=bool(p and ((r&sy) or (c&sx)))
        result["files"]+=bool(a);result["cases"]+=len(a)
    result.update(planes=sorted(planes),depths=sorted(depths),layouts=[list(x) for x in sorted(layouts)],
                  phases=[list(x) for x in sorted(phases)],sizes=[list(x) for x in sorted(sizes)])
    save()
    print("Real IntraBC raster coverage observed",json.dumps(result,sort_keys=True),flush=True)
    require(len(rows)==50 and result["files"]>=5 and planes=={0,1,2} and
            all(result[k]>0 for k in ("samples","integer","skip","coded","cross_sb_row")),
            "real IntraBC coverage")
    inp=fixtures/"real-intrabc-vectors.txt";inp.write_bytes("".join(inputs).encode("ascii"))
    ref="".join(outputs).encode("ascii");(root/"real-intrabc-reference.txt").write_bytes(ref)
    out=root/"real-intrabc-native.txt"
    run([build/"av1_intrabc_prediction_tests","--real-intrabc",inp,out],timeout=180)
    actual=out.read_bytes()
    require(actual==ref,"real IntraBC predicted pixel parity")
    # Missing fractional coverage requires targeted real fixture qualification,
    # not a silent substitution by the independent synthetic vectors.
    require(result["fractional"]>0,"real half-chroma IntraBC coverage missing")
    result.update(status="PASS",input_sha256=digest(inp.read_bytes()),output_sha256=digest(actual))
    print("Strict real IntraBC raster qualification PASS",json.dumps(result,sort_keys=True),flush=True)
    return result

def reconstruction_records(raw,native=False):
    out={}
    lines=raw.decode("ascii").splitlines()
    if native:require(lines and lines[-1]=="DONE","native reconstruction completion")
    for line in lines:
        if not line.startswith("PX "):
            if native:require(line=="DONE","native reconstruction marker")
            continue
        v=list(map(int,line.split()[1:]))
        require(len(v)>=5,"reconstructed leaf header")
        p,r,c,w,h=v[:5];key=(p,r,c)
        require(p in (0,1,2) and r>=0 and c>=0 and 0<w<=128 and 0<h<=128 and
                not((w|h)%4) and len(v)==5+w*h and key not in out and
                all(0<=x<=4095 for x in v[5:]),"reconstructed leaf fields")
        out[key]=v
    require(out,"empty reconstruction trace")
    return out

def reconstruction_identity(row):
    # All corpus sources must carry the original container and OBU hashes,
    # not a recomputed substitute that could mask a changed fixture.
    name=row.get("file")
    require(isinstance(name,str) and Path(name).name==name and name.endswith(".avif"),
            "reconstruction fixture name")
    for k in ("sha256","obu_sha256","reference_sha256"):
        v=row.get(k)
        require(isinstance(v,str) and len(v)==64 and all(c in "0123456789abcdef" for c in v),
                "reconstruction fixture identity missing or invalid: "+name+" "+k)
    return name

def real_reconstruction(build,root,fixtures,rows,report,save):
    result={"status":"MISMATCH","corpus":len(rows),"files":0,"blocks":0,"samples":0,"rows":[]}
    report["real_reconstruction"]=result
    require(len(rows)>=51,"reconstruction corpus extent")
    names=[reconstruction_identity(row) for row in rows]
    require(len(set(names))==len(names),"duplicate reconstruction fixture")
    for row in rows:
        src=fixtures/row["file"];stem=root/src.stem
        reference=stem.with_suffix(".reference.txt").read_bytes()
        require(digest(reference)==row["reference_sha256"] and digest(src.read_bytes())==row["sha256"],
                "reconstruction fixture identity")
        expected=reconstruction_records(reference)
        obu=stem.with_suffix(".reconstruct.obu")
        run([build/"avif_container_probe",src,obu])
        require(digest(obu.read_bytes())==row["obu_sha256"],"reconstruction payload identity")
        native=run([build/"av1_residual_trace_probe",obu,"--reconstruct"],timeout=90,check=False)
        obu.unlink()
        stem.with_suffix(".reconstructed.txt").write_bytes(native.stdout)
        stem.with_suffix(".reconstruct-error.txt").write_bytes(native.stderr)
        entry={"file":row["file"],"sha256":row["sha256"],"obu_sha256":row["obu_sha256"],
               "status":"MISMATCH","exit":native.returncode,"error":native.stderr.decode(errors="replace")[-2000:],
               "native_sha256":digest(native.stdout),"blocks":len(expected),
               "samples":sum(v[3]*v[4] for v in expected.values())}
        result["rows"].append(entry);save()
        require(native.returncode==0,"native reconstruction failed: "+row["file"]+" "+entry["error"])
        got=reconstruction_records(native.stdout,True)
        require(got.keys()==expected.keys(),"reconstructed leaf coverage: "+row["file"])
        for key,v in expected.items():
            a=got[key]
            if a!=v:
                index=next((i for i,(x,y) in enumerate(zip(a,v)) if x!=y),min(len(a),len(v)))
                entry["first_difference"]={"key":key,"index":index,"native":a[index:index+1],"reference":v[index:index+1]}
                save()
                raise RuntimeError("reconstructed pixel mismatch: "+row["file"]+" "+str(entry["first_difference"]))
        entry["status"]="EXACT";result["files"]+=1;result["blocks"]+=entry["blocks"];result["samples"]+=entry["samples"]
        save()
        print("Native prefilter reconstruction",row["file"],"EXACT",entry["blocks"],entry["samples"],flush=True)
    result["status"]="PASS"
    print("Strict native prefilter reconstruction PASS",result["files"],result["blocks"],result["samples"],flush=True)
    return result

def prefilter_reference(records,w,h,d,mono,sx,sy):
    # Independent frame assembly from completed oracle leaves. Coordinates
    # and extents are checked against external stream metadata, not native
    # frame output. Every padded MI sample must be owned exactly once.
    require(w>0 and h>0 and d in (8,10,12) and mono in (0,1) and
            (sx,sy) in ((0,0),(1,0),(1,1)),"prefilter reference geometry")
    n=1 if mono else 3
    lines=[f"PF {d} {mono} {sx} {sy} {w} {h} {n}\n"]
    total=visible=0
    require({key[0] for key in records}==set(range(n)),"prefilter plane coverage")
    for p in range(n):
        px,py=(sx,sy) if p else (0,0)
        vw=(w+(1<<px)-1)>>px;vh=(h+(1<<py)-1)>>py
        pw=(8*((w+7)//8))>>px;ph=(8*((h+7)//8))>>py
        raster=[65535]*(pw*ph)
        for (pl,r,c),v in records.items():
            if pl!=p:continue
            _,_,_,bw,bh=v[:5]
            x=4*(c>>px);y=4*(r>>py)
            require(x+bw<=pw and y+bh<=ph,"prefilter oracle leaf bounds")
            for j in range(bh):
                start=(y+j)*pw+x
                samples=v[5+j*bw:5+(j+1)*bw]
                require(all(z==65535 for z in raster[start:start+bw]) and
                        all(0<=z<(1<<d) for z in samples),"prefilter overlap or sample range")
                raster[start:start+bw]=samples
        require(65535 not in raster,"prefilter oracle missing sample")
        lines.append(f"PL {p} {vw} {vh} {pw} {ph}\n")
        lines.extend(f"PR {p} {y} "+" ".join(map(str,raster[y*pw:(y+1)*pw]))+"\n" for y in range(ph))
        total+=pw*ph;visible+=vw*vh
    return "".join(lines+["DONE\n"]).encode("ascii"),total,visible

def deblock_map_records(raw,native=False):
    records={}
    lines=raw.decode("ascii").splitlines()
    if native:require(lines and lines[-1]=="DONE" and lines.count("DONE")==1,"Deblock map completion")
    for line in lines:
        if not line.startswith("LF "):
            if native:require(line=="DONE","Deblock map unexpected marker")
            continue
        v=tuple(map(int,line.split()[1:]))
        require(len(v)==6,"Deblock map record size")
        p,d,y,x,w,l=v
        require(p in (0,1,2) and d in (0,1) and min(x,y)>=0 and (x|y)%4==0 and
                (y if d else x)>0 and w in ((4,6) if p else (4,8,16)) and 1<=l<=63,
                "Deblock map record geometry")
        key=v[:4]
        require(key not in records,"Deblock map duplicate edge "+str(key))
        records[key]=v
    return records

def cdef_map_records(raw,native=False):
    records={}
    lines=raw.decode("ascii").splitlines()
    if native:require(lines and lines[-1]=="DONE" and lines.count("DONE")==1,"CDEF map completion")
    for line in lines:
        if not line.startswith("CM "):
            if native:require(line=="DONE","CDEF map marker")
            continue
        v=tuple(map(int,line.split()[1:]))
        require(len(v)==8,"CDEF map record extent")
        y,x,i,yp,ys,up,us,dam=v
        require(min(y,x)>=0 and (y|x)%8==0 and 0<=i<8 and
                0<=yp<=240 and 0<=up<=240 and 0<=ys<=64 and 0<=us<=64 and
                3<=dam<=10 and (yp or ys or up or us),"CDEF map record values")
        require(v[:2] not in records,"CDEF map duplicate "+str(v[:2]))
        records[v[:2]]=v
    return records

def real_cdef_map(build,root,fixtures,manifest,rows,report,save):
    result={"status":"MISMATCH","corpus":len(rows),"files":0,"active_files":0,"inactive_files":0,
            "blocks":0,"y_blocks":0,"uv_blocks":0,"multi_tile_active":0,"indices":[],"damping":[],"rows":[]}
    report["real_cdef_map"]=result
    require(len(rows)==51 and len({reconstruction_identity(r) for r in rows})==len(rows),"CDEF map corpus")
    pre={r["file"]:r for r in manifest["real_prefilter_frames"]["rows"]}
    indices=set();dampings=set();active_depths=set();active_formats=set()
    for row in rows:
        src=fixtures/reconstruction_identity(row);stem=root/src.stem
        raw=stem.with_suffix(".reference.txt").read_bytes()
        require(digest(raw)==row["reference_sha256"] and digest(src.read_bytes())==row["sha256"],"CDEF map fixture identity")
        ref=cdef_map_records(raw)
        canonical=("".join("CM "+" ".join(map(str,v))+"\n" for _,v in sorted(ref.items()))+"DONE\n").encode("ascii")
        obu=stem.with_suffix(".cdef-map.obu")
        run([build/"avif_container_probe",src,obu])
        require(digest(obu.read_bytes())==row["obu_sha256"],"CDEF map OBU identity")
        native=run([build/"av1_residual_trace_probe",obu,"--cdef-map"],timeout=90,check=False);obu.unlink()
        stem.with_suffix(".cdef-map-reference.txt").write_bytes(canonical)
        stem.with_suffix(".cdef-map-native.txt").write_bytes(native.stdout)
        stem.with_suffix(".cdef-map-error.txt").write_bytes(native.stderr)
        entry={"file":src.name,"sha256":row["sha256"],"obu_sha256":row["obu_sha256"],
               "status":"MISMATCH","exit":native.returncode,"blocks":len(ref),
               "native_sha256":digest(native.stdout),"reference_sha256":digest(canonical),
               "error":native.stderr.decode(errors="replace")[-2000:]}
        result["rows"].append(entry);save()
        require(native.returncode==0,"native CDEF map failed: "+src.name+" "+entry["error"])
        got=cdef_map_records(native.stdout,True)
        if got!=ref or native.stdout!=canonical:
            key=next((k for k in sorted(set(got)|set(ref)) if got.get(k)!=ref.get(k)),None)
            entry["first_difference"]={"key":key,"native":got.get(key),"reference":ref.get(key),
                                       "native_count":len(got),"reference_count":len(ref)}
            save();raise RuntimeError("CDEF map mismatch: "+src.name+" "+str(entry["first_difference"]))
        entry["status"]="EXACT";result["files"]+=1;result["blocks"]+=len(ref)
        result["active_files"]+=bool(ref);result["inactive_files"]+=not ref
        result["multi_tile_active"]+=bool(ref) and row["coverage"]["tiles"]>1
        if ref:
            fmt=pre[src.name]["format"]
            depth=12 if fmt.endswith("12le") else 10 if fmt.endswith("10le") else 8
            active_depths.add(depth);active_formats.add(fmt)
        for y,x,i,yp,ys,up,us,dam in ref.values():
            require(y<pre[src.name]["height"] and x<pre[src.name]["width"],"CDEF outside coded picture")
            result["y_blocks"]+=bool(yp or ys);result["uv_blocks"]+=bool(up or us)
            indices.add(i);dampings.add(dam)
        save()
        print("Native real CDEF map",src.name,"EXACT",len(ref),flush=True)
    result.update(indices=sorted(indices),damping=sorted(dampings),active_depths=sorted(active_depths),
                  active_formats=sorted(active_formats))
    save()
    require(result["files"]==len(rows) and result["active_files"]>0 and result["inactive_files"]>0 and
            result["y_blocks"]>0 and result["uv_blocks"]>0 and result["multi_tile_active"]>0 and indices,
            "CDEF map real coverage")
    result["status"]="PASS"
    print("Strict real CDEF map qualification PASS",json.dumps({k:v for k,v in result.items() if k!="rows"},sort_keys=True),flush=True)
    return result

def cdef_parameter_records(raw,native=False):
    records={}
    lines=raw.decode("ascii").splitlines()
    if native:require(lines and lines[-1]=="DONE" and lines.count("DONE")==1,"CDEF params completion")
    for line in lines:
        if not line.startswith("CA "):
            if native:require(line=="DONE","CDEF params marker")
            continue
        v=tuple(map(int,line.split()[1:]))
        require(len(v)==72,"CDEF params extent")
        y,x,d,var,pri,yd,ud,edges=v[:8]
        require(min(y,x)>=0 and (y|x)%8==0 and all(0<=z<8 for z in (d,yd,ud)) and
                var>=0 and 0<=pri<=240 and 0<=edges<16 and all(0<=z<=4095 for z in v[8:]),
                "CDEF params range")
        require(v[:2] not in records,"CDEF params duplicate "+str(v[:2]))
        records[v[:2]]=v
    return records

def real_cdef_params(build,root,fixtures,manifest,rows,report,save):
    result={"status":"MISMATCH","corpus":len(rows),"files":0,"blocks":0,"samples":0,
            "active_files":0,"inactive_files":0,"padded_samples":0,"adjusted":0,"zero_variance":0,
            "direction_modes":[],"edge_masks":[],"rows":[]}
    report["real_cdef_params"]=result
    require(len(rows)==51 and len({reconstruction_identity(r) for r in rows})==len(rows),"CDEF params corpus")
    pre={r["file"]:r for r in manifest["real_prefilter_frames"]["rows"]}
    maps={r["file"]:r for r in manifest["real_cdef_map"]["rows"]}
    directions=set();masks=set()
    for row in rows:
        src=fixtures/reconstruction_identity(row);stem=root/src.stem
        raw=stem.with_suffix(".reference.txt").read_bytes()
        require(digest(raw)==row["reference_sha256"] and digest(src.read_bytes())==row["sha256"],"CDEF params fixture identity")
        ref=cdef_parameter_records(raw);cm=cdef_map_records(raw)
        require(ref.keys()==cm.keys() and len(ref)==maps[src.name]["blocks"],"CDEF params map identity")
        canonical=("".join("CA "+" ".join(map(str,v))+"\n" for _,v in sorted(ref.items()))+"DONE\n").encode("ascii")
        obu=stem.with_suffix(".cdef-params.obu")
        run([build/"avif_container_probe",src,obu])
        require(digest(obu.read_bytes())==row["obu_sha256"],"CDEF params OBU identity")
        native=run([build/"av1_residual_trace_probe",obu,"--cdef-params"],timeout=90,check=False);obu.unlink()
        stem.with_suffix(".cdef-params-reference.txt").write_bytes(canonical)
        stem.with_suffix(".cdef-params-native.txt").write_bytes(native.stdout)
        stem.with_suffix(".cdef-params-error.txt").write_bytes(native.stderr)
        entry={"file":src.name,"sha256":row["sha256"],"obu_sha256":row["obu_sha256"],
               "status":"MISMATCH","exit":native.returncode,"blocks":len(ref),"samples":64*len(ref),
               "native_sha256":digest(native.stdout),"reference_sha256":digest(canonical),
               "error":native.stderr.decode(errors="replace")[-2000:]}
        result["rows"].append(entry);save()
        require(native.returncode==0,"native CDEF params failed: "+src.name+" "+entry["error"])
        got=cdef_parameter_records(native.stdout,True)
        if got!=ref or native.stdout!=canonical:
            key=next((k for k in sorted(set(got)|set(ref)) if got.get(k)!=ref.get(k)),None)
            a=got.get(key);b=ref.get(key)
            idx=next((i for i,(u,v) in enumerate(zip(a,b)) if u!=v),None) if a and b else None
            entry["first_difference"]={"key":key,"field":idx,"native":a,"reference":b}
            save();raise RuntimeError("CDEF params mismatch: "+src.name+" "+str(entry["first_difference"]))
        w,h,fmt=pre[src.name]["width"],pre[src.name]["height"],pre[src.name]["format"]
        depth=12 if fmt.endswith("12le") else 10 if fmt.endswith("10le") else 8
        for key,v in ref.items():
            y,x,d,var,pri,yd,ud,edges=v[:8]
            yp,up=cm[key][3],cm[key][5]
            require(all(z<(1<<depth) for z in v[8:]) and pri<=yp and
                    (yp or yd==0) and (up or ud==0),"CDEF params depth/strength")
            result["padded_samples"]+=64-min(8,w-x)*min(8,h-y)
            result["adjusted"]+=pri!=yp;result["zero_variance"]+=var==0
            if yp or up:directions.add(d)
            masks.add(edges)
        entry["status"]="EXACT";result["files"]+=1;result["blocks"]+=len(ref)
        result["samples"]+=64*len(ref);result["active_files"]+=bool(ref);result["inactive_files"]+=not ref
        save()
        print("Native real CDEF parameters",src.name,"EXACT",len(ref),flush=True)
    result.update(direction_modes=sorted(directions),edge_masks=sorted(masks))
    save()
    require(result["files"]==len(rows) and result["blocks"]==manifest["real_cdef_map"]["blocks"] and
            result["samples"]==64*result["blocks"] and result["active_files"]==manifest["real_cdef_map"]["active_files"] and
            result["inactive_files"]==manifest["real_cdef_map"]["inactive_files"] and
            result["padded_samples"]>0 and result["adjusted"]>0 and directions==set(range(8)) and len(masks)>1,
            "CDEF adaptive real coverage")
    result["status"]="PASS"
    print("Strict real CDEF parameters qualification PASS",json.dumps({k:v for k,v in result.items() if k!="rows"},sort_keys=True),flush=True)
    return result

def restoration_map_records(raw,native=False):
    records={}
    lines=raw.decode("ascii").splitlines()
    if native:require(lines and lines[-1]=="DONE" and lines.count("DONE")==1,"restoration map completion")
    for line in lines:
        if not line.startswith(("RU ","RW ")):
            if native:require(line=="DONE","restoration map marker")
            continue
        tag,*v=line.split();v=tuple(map(int,v))
        require(len(v)==(10 if tag=="RU" else 12),"restoration map extent")
        p,y,x=v[:3]
        require(0<=p<3 and min(y,x)>=0,"restoration map location")
        if tag=="RU":require(0<=v[3]<=2,"restoration map unit type")
        else:require(0<v[3]<=384 and 0<v[4]<=64 and 0<=v[5]<16,"Wiener stripe geometry")
        key=(tag,p,y,x)
        require(key not in records,"restoration map duplicate "+str(key))
        records[key]=v
    return records

def sgr_map_records(raw,native=False):
    records={}
    lines=raw.decode("ascii").splitlines()
    if native:require(lines and lines[-1]=="DONE" and lines.count("DONE")==1,"SGR map completion")
    for line in lines:
        if not line.startswith(("RS ","SU ")):
            if native:require(line=="DONE","SGR map marker")
            continue
        tag,*v=line.split();v=tuple(map(int,v))
        require(len(v)==(6 if tag=="SU" else 10),"SGR map extent")
        p,y,x=v[:3]
        require(0<=p<3 and min(y,x)>=0,"SGR map location")
        if tag=="SU":set_id,w0,w1=v[3:]
        else:
            w,h,e,set_id,w0,w1,projection=v[3:]
            require(0<w<=384 and 0<h<=64 and 0<=e<16 and not(h&1 and e&8) and
                    projection==128-w0-w1,"SGR stripe geometry/projection")
        require(0<=set_id<16 and -96<=w0<=31 and -32<=w1<=95 and
                (not 10<=set_id<14 or w0==0) and (set_id<14 or w1==95),"SGR parameters")
        k=(tag,p,y,x);require(k not in records,"SGR map duplicate")
        records[k]=v
    return records

def real_sgr_map(build,root,fixtures,manifest,rows,report,save):
    targets=manifest["wiener_extended_targets"]["rows"]
    result={"status":"MISMATCH","corpus":len(rows)+len(targets),"files":0,"units":0,"stripes":0,
            "samples":0,"active_files":0,"inactive_files":0,"sets":[],"planes":[],"depths":[],"masks":[],"rows":[]}
    report["real_sgr_map"]=result
    pre={x["file"]:x for x in manifest["real_prefilter_frames"]["rows"]}
    maps={x["file"]:x for x in manifest["real_restoration_map"]["rows"]}
    sets=set();planes=set();depths=set();masks=set()
    require(len(rows)==len(pre)==len(maps)==51 and len(targets)>0,"SGR map corpus")
    for row in [*rows,*targets]:
        target=row["file"] not in pre
        src=fixtures/row["file"];stem=root/src.stem
        raw=stem.with_suffix(".reference.txt").read_bytes()
        require(digest(src.read_bytes())==row["sha256"] and
                digest(raw)==row["reference_trace_sha256" if target else "reference_sha256"],"SGR map fixture identity")
        rm=restoration_map_records(raw);ref=sgr_map_records(raw)
        units={k[1:]:v for k,v in ref.items() if k[0]=="SU"}
        stripes=[v for k,v in ref.items() if k[0]=="RS"]
        require(units.keys()=={k[1:] for k,v in rm.items() if k[0]=="RU" and v[3]==2},"SGR unit identity")
        if not target:require(maps[src.name]["status"]=="EXACT" and maps[src.name]["sgr_units"]==len(units),"SGR prior map")
        else:require(row["status"]=="EXACT","SGR target identity")
        require(bool(units)==bool(stripes),"SGR stripe coverage")
        canonical=("".join(k[0]+" "+" ".join(map(str,v))+"\n" for k,v in sorted(ref.items()))+"DONE\n").encode("ascii")
        obu=stem.with_suffix(".sgr-map.obu")
        run([build/"avif_container_probe",src,obu])
        require(digest(obu.read_bytes())==row["obu_sha256"],"SGR map OBU identity")
        native=run([build/"av1_residual_trace_probe",obu,"--sgr-map"],timeout=90,check=False);obu.unlink()
        stem.with_suffix(".sgr-map-reference.txt").write_bytes(canonical)
        stem.with_suffix(".sgr-map-native.txt").write_bytes(native.stdout)
        stem.with_suffix(".sgr-map-error.txt").write_bytes(native.stderr)
        entry={"file":src.name,"sha256":row["sha256"],"obu_sha256":row["obu_sha256"],"status":"MISMATCH",
               "exit":native.returncode,"units":len(units),"stripes":len(stripes),
               "samples":sum(v[3]*v[4] for v in stripes),"native_sha256":digest(native.stdout),
               "reference_sha256":digest(canonical),"error":native.stderr.decode(errors="replace")[-2000:]}
        result["rows"].append(entry);save()
        require(native.returncode==0,"native SGR map failed: "+src.name+" "+entry["error"])
        got=sgr_map_records(native.stdout,True)
        if got!=ref or native.stdout!=canonical:
            k=next((k for k in sorted(set(got)|set(ref)) if got.get(k)!=ref.get(k)),None)
            entry["first_difference"]={"key":k,"native":got.get(k),"reference":ref.get(k)}
            save();raise RuntimeError("SGR map mismatch: "+src.name+" "+str(entry["first_difference"]))
        entry["status"]="EXACT";result["files"]+=1
        for k in ("units","stripes","samples"):result[k]+=entry[k]
        result["active_files"]+=bool(stripes);result["inactive_files"]+=not stripes
        if stripes:
            fmt=row["format"] if target else pre[src.name]["format"]
            depths.add(12 if fmt.endswith("12le") else 10 if fmt.endswith("10le") else 8)
            for v in stripes:planes.add(v[0]);sets.add(v[6]);masks.add(v[5])
        save()
        print("Native real SGR map",src.name,"EXACT",entry["units"],entry["stripes"],flush=True)
    result.update(sets=sorted(sets),planes=sorted(planes),depths=sorted(depths),masks=sorted(masks))
    save()
    require(result["files"]==result["corpus"] and result["units"]>=manifest["real_restoration_map"]["sgr_units"]>0 and
            result["stripes"]>0 and result["samples"]>0 and result["active_files"]>0 and result["inactive_files"]>0 and
            result["active_files"]==manifest["real_wiener_frames"]["sgr_deferred_files"],
            "SGR map real coverage")
    result["status"]="PASS"
    print("Strict real SGR map qualification PASS",json.dumps({k:v for k,v in result.items() if k!="rows"},sort_keys=True),flush=True)
    return result

def real_sgr_halo(build,root,fixtures,manifest,rows,report,save):
    targets=manifest["wiener_extended_targets"]["rows"]
    pre={x["file"]:x for x in manifest["real_prefilter_frames"]["rows"]}
    maps={x["file"]:x for x in manifest["real_sgr_map"]["rows"]}
    result={"status":"MISMATCH","corpus":len(rows)+len(targets),"files":0,"active_files":0,"inactive_files":0,
            "stripes":0,"samples":0,"center_samples":0,"saved_rows_samples":0,"edge_replication_samples":0,
            "planes":[],"depths":[],"masks":[],"sets":[],"rows":[]}
    report["real_sgr_halo"]=result
    require(len(rows)==len(pre)==51 and len(maps)==result["corpus"],"SGR halo corpus")
    planes=set();depths=set();masks=set();sets=set()
    for row in [*rows,*targets]:
        src=fixtures/row["file"];stem=root/src.stem;target=src.name not in pre
        raw=stem.with_suffix(".reference.txt").read_bytes()
        require(digest(src.read_bytes())==row["sha256"] and
                digest(raw)==row["reference_trace_sha256" if target else "reference_sha256"] and
                maps[src.name]["status"]=="EXACT","SGR halo fixture identity")
        ref=wiener_halo_records(raw,marker="SH")
        stripes={k[1:]:v for k,v in sgr_map_records(raw).items() if k[0]=="RS"}
        require(ref.keys()==stripes.keys() and len(ref)==maps[src.name]["stripes"] and
                all(v[:6]==stripes[k][:6] for k,v in ref.items()),"SGR halo stripe identity")
        canonical=("".join("SH "+" ".join(map(str,v))+"\n" for _,v in sorted(ref.items()))+"DONE\n").encode("ascii")
        obu=stem.with_suffix(".sgr-halo.obu")
        run([build/"avif_container_probe",src,obu])
        require(digest(obu.read_bytes())==row["obu_sha256"],"SGR halo OBU identity")
        native=run([build/"av1_residual_trace_probe",obu,"--sgr-halo"],timeout=90,check=False);obu.unlink()
        stem.with_suffix(".sgr-halo-reference.txt").write_bytes(canonical)
        stem.with_suffix(".sgr-halo-native.txt").write_bytes(native.stdout)
        stem.with_suffix(".sgr-halo-error.txt").write_bytes(native.stderr)
        entry={"file":src.name,"sha256":row["sha256"],"obu_sha256":row["obu_sha256"],"status":"MISMATCH",
               "exit":native.returncode,"stripes":len(ref),"samples":sum(len(v)-6 for v in ref.values()),
               "native_sha256":digest(native.stdout),"reference_sha256":digest(canonical),
               "error":native.stderr.decode(errors="replace")[-2000:]}
        result["rows"].append(entry);save()
        require(native.returncode==0,"native SGR halo failed: "+src.name+" "+entry["error"])
        got=wiener_halo_records(native.stdout,True,"SH")
        if got!=ref or native.stdout!=canonical:
            k=next((k for k in sorted(set(got)|set(ref)) if got.get(k)!=ref.get(k)),None)
            a,b=got.get(k),ref.get(k)
            i=next((i for i,(u,v) in enumerate(zip(a,b)) if u!=v),None) if a and b else None
            entry["first_difference"]={"key":k,"token":i,"native":a[i:i+1] if a and i is not None else None,
                                       "reference":b[i:i+1] if b and i is not None else None}
            save();raise RuntimeError("SGR halo mismatch: "+src.name+" "+str(entry["first_difference"]))
        fmt=row["format"] if target else pre[src.name]["format"]
        d=12 if fmt.endswith("12le") else 10 if fmt.endswith("10le") else 8
        for k,v in ref.items():
            p,y,x,w,h,e,*samples=v
            require(all(0<=n<(1<<d) for n in samples),"SGR halo sample range")
            planes.add(p);depths.add(d);masks.add(e);sets.add(stripes[k][6])
            result["center_samples"]+=w*h
            result["saved_rows_samples"]+=3*(w+6)*(bool(e&4)+bool(e&8))
            result["edge_replication_samples"]+=sum(
                (j<0 and not e&4) or (j>=h and not e&8) or
                (i<0 and not e&1) or (i>=w and not e&2)
                for j in range(-3,h+3) for i in range(-3,w+3))
        entry["status"]="EXACT";result["files"]+=1;result["stripes"]+=len(ref);result["samples"]+=entry["samples"]
        result["active_files"]+=bool(ref);result["inactive_files"]+=not ref
        save()
        print("Native real SGR halo",src.name,"EXACT",entry["stripes"],entry["samples"],flush=True)
    result.update(planes=sorted(planes),depths=sorted(depths),masks=sorted(masks),sets=sorted(sets))
    save()
    sm=manifest["real_sgr_map"]
    require(result["files"]==result["corpus"]==sm["files"] and result["stripes"]==sm["stripes"] and
            result["center_samples"]==sm["samples"] and result["active_files"]==sm["active_files"] and
            result["inactive_files"]==sm["inactive_files"] and result["samples"]>result["center_samples"]>0 and
            result["saved_rows_samples"]>0 and result["edge_replication_samples"]>0 and
            all(result[k]==sm[k] for k in ("planes","depths","masks","sets")),"SGR halo real coverage")
    result["status"]="PASS"
    print("Strict real SGR halo qualification PASS",json.dumps({k:v for k,v in result.items() if k!="rows"},sort_keys=True),flush=True)
    return result


def sgr_extended_targets(build,root,fixtures,manifest,exe,report,save):
    # Independent decoded dispatch determines selection; a native mismatch
    # in a selected case is fatal, never a reason to try a different file.
    ff,fp,env=screen_tools(build,manifest["revision"])
    work=root/"sgr-target-search";work.mkdir()
    wanted={"depth-8","depth-10","depth-12","plane-0","plane-1","plane-2",
            "radius-both","radius-1","radius-2","left","right","horizontal-pair",
            "saved-top","saved-bottom","odd-terminal"}
    result={"status":"MISMATCH","attempts":[],"rows":[],"files":0,"units":0,
            "stripes":0,"center_samples":0,"halo_samples":0,"coverage":[],
            "required_coverage":sorted(wanted),"sets":[]}
    report["sgr_extended_targets"]=result
    covered=set();sets=set();identities=set()
    # Interleave depth and chroma, including odd sizes wider than a nominal
    # restoration unit plus its half-unit threshold. No injected syntax.
    cases=[(d,layout,w,h,pattern,crf,speed,usage)
           for w,h,pattern,crf,speed,usage in (
               (385,193,0,32,0,"allintra"),(385,193,1,44,0,"allintra"),
               (513,257,2,32,0,"good"),(385,193,2,44,2,"allintra"),
               (513,257,0,22,0,"good"),(513,257,1,32,2,"allintra"),
               (385,193,3,38,0,"good"),(513,257,3,48,0,"allintra"),
               (513,257,0,44,2,"good"),(385,193,2,22,0,"allintra"))
           for d in (8,10,12) for layout in ("420","444","422","gray")]
    result["candidate_limit"]=len(cases)
    for i,(d,layout,w,h,pattern,crf,speed,usage) in enumerate(cases):
        if wanted<=covered and len(sets)>=3:break
        fmt=("gray" if layout=="gray" else "yuv"+layout+"p")
        if d>8:fmt+=str(d)+"le"
        name=f"sgr-target-{i:03d}";src=work/(name+".avif");raw=work/(name+".yuv")
        obu=work/(name+".obu");ivf=work/(name+".ivf")
        rng=random.Random(0x53475200+i)
        data=bytearray()
        for p in range(1 if layout=="gray" else 3):
            pw=(w+1)//2 if p and layout in ("420","422") else w
            ph=(h+1)//2 if p and layout=="420" else h
            coarse=[[rng.randrange(-32,33) for _ in range((pw+15)//16+1)]
                    for _ in range((ph+15)//16+1)]
            for y in range(ph):
                for x in range(pw):
                    gx,gy=x//16,y//16;fx,fy=x%16,y%16
                    a=coarse[gy][gx]*(16-fx)+coarse[gy][gx+1]*fx
                    b=coarse[gy+1][gx]*(16-fx)+coarse[gy+1][gx+1]*fx
                    t=(a*(16-fy)+b*fy)//256
                    if pattern==0:z=85+x*75//pw+y*45//ph+t+rng.randrange(-9,10)
                    elif pattern==1:z=36+((x//27+2*(y//35)+p)%4)*52+t//2+rng.randrange(-12,13)
                    elif pattern==2:z=128+t+((x+y+p*3)%17-8)*2+rng.randrange(-18,19)
                    else:z=110+t*2+rng.randrange(-5,6)+((x//8+y//8)%2)*18
                    v=max(16,min(235,z))<<(d-8)
                    if d>8:v+=rng.randrange(1<<(d-8))
                    data.append(v&255)
                    if d>8:data.append(v>>8)
        raw.write_bytes(data)
        cmd=[ff,"-v","error","-y","-f","rawvideo","-pixel_format",fmt,
             "-video_size",f"{w}x{h}","-framerate","1","-i",raw,
             "-frames:v","1","-pix_fmt",fmt,"-c:v","libaom-av1","-usage",usage,
             "-cpu-used",str(speed),"-threads","1","-tiles","1x1","-still-picture","1",
             "-crf",str(crf),"-b:v","0","-aom-params","enable-restoration=1:enable-intrabc=0:sb-size=64"]
        if usage=="good":cmd.extend(("-lag-in-frames","0","-g","1"))
        cmd.extend(("-f","avif",src))
        attempt={"case":name,"format":fmt,"depth":d,"width":w,"height":h,
                 "pattern":pattern,"crf":crf,"speed":speed,"usage":usage,
                 "source_sha256":digest(data),"encoder_command":[str(v) for v in cmd]}
        result["attempts"].append(attempt)
        try:
            enc=run(cmd,env=env,timeout=120,check=False)
            if enc.returncode:
                attempt.update(status="ENCODER_REJECTED",error=enc.stderr.decode(errors="replace")[-4000:])
                continue
            coded=src.read_bytes()
            info=json.loads(run([fp,"-v","error","-select_streams","v:0","-show_streams",
                                 "-show_packets","-show_data_hash","sha256","-of","json",src],env=env).stdout)
            require(len(info["streams"])==len(info["packets"])==1,"SGR target single packet")
            st,pkt=info["streams"][0],info["packets"][0]
            require(st["codec_name"]=="av1" and st["pix_fmt"]==fmt and
                    (st["width"],st["height"])==(w,h),"SGR target format")
            pos,size=int(pkt["pos"]),int(pkt["size"]);payload=coded[pos:pos+size]
            require(pos>=0 and size>0 and len(payload)==size and
                    pkt["data_hash"].lower()=="sha256:"+digest(payload),"SGR target packet hash")
            ivf.write_bytes(struct.pack("<4sHH4sHHIIII",b"DKIF",0,32,b"AV01",w,h,1,1,1,0)
                            +struct.pack("<IQ",len(payload),0)+payload)
            oracle=run([exe,"--threads","1","--framedelay","1","--demuxer","ivf",
                        "--muxer","null","-i",ivf,"-o","/dev/null"],timeout=90)
            rm=restoration_map_records(oracle.stdout);sm=sgr_map_records(oracle.stdout)
            sh=wiener_halo_records(oracle.stdout,marker="SH")
            units={k[1:] for k in sm if k[0]=="SU"}
            stripes={k[1:]:v for k,v in sm.items() if k[0]=="RS"}
            require(units=={k[1:] for k,v in rm.items() if k[0]=="RU" and v[3]==2} and
                    bool(units)==bool(stripes) and sh.keys()==stripes.keys() and
                    all(v[:6]==stripes[k][:6] for k,v in sh.items()),"SGR target oracle identity")
            features=set();case_sets=set()
            if stripes:features.add("depth-"+str(d))
            for (p,y,x),v in stripes.items():
                _,_,_,sw,hh,e,si,*_=v
                features.update(("plane-"+str(p),"radius-both" if si<10 else "radius-1" if si<14 else "radius-2"))
                case_sets.add(si)
                if e&1:features.add("left")
                if e&2:features.add("right")
                if e&2 and (p,y,x+sw) in stripes:features.add("horizontal-pair")
                if e&4:features.add("saved-top")
                if e&8:features.add("saved-bottom")
                if hh&1 and not e&8:features.add("odd-terminal")
                require(all(0<=n<(1<<d) for n in sh[p,y,x][6:]),"SGR target halo range")
            attempt.update(units=len(units),stripes=len(stripes),coverage=sorted(features),sets=sorted(case_sets))
            print("SGR target candidate",name,fmt,len(stripes),sorted(features),sorted(case_sets),flush=True)
            if not (features-covered or (len(sets)<3 and case_sets-sets)):
                attempt["status"]="NO_NEW_COVERAGE";continue
            require(digest(coded) not in identities,"duplicate SGR target")
            identities.add(digest(coded))
            dst=fixtures/src.name;dst.write_bytes(coded)
            (root/(name+".reference.txt")).write_bytes(oracle.stdout)
            entry={"file":dst.name,"sha256":digest(coded),"obu_sha256":digest(payload),
                   "reference_trace_sha256":digest(oracle.stdout),"format":fmt,"depth":d,
                   "width":w,"height":h,"status":"MISMATCH","coverage":sorted(features),
                   "sets":sorted(case_sets),"units":len(units),"stripes":len(stripes),
                   "center_samples":sum(v[3]*v[4] for v in stripes.values()),
                   "halo_samples":sum(len(v)-6 for v in sh.values()),"probes":{}}
            result["rows"].append(entry);attempt["status"]="SELECTED";save()
            run([build/"avif_container_probe",dst,obu])
            require(obu.read_bytes()==payload and dst.read_bytes()==coded,"SGR target native payload")
            expected_map=("".join(k[0]+" "+" ".join(map(str,v))+"\n" for k,v in sorted(rm.items()))+"DONE\n").encode("ascii")
            expected_sgr=("".join(k[0]+" "+" ".join(map(str,v))+"\n" for k,v in sorted(sm.items()))+"DONE\n").encode("ascii")
            expected_halo=("".join("SH "+" ".join(map(str,v))+"\n" for _,v in sorted(sh.items()))+"DONE\n").encode("ascii")
            for mode,expected in (("restoration-map",expected_map),("sgr-map",expected_sgr),("sgr-halo",expected_halo)):
                native=run([build/"av1_residual_trace_probe",obu,"--"+mode],timeout=90,check=False)
                (root/(name+"."+mode+"-reference.txt")).write_bytes(expected)
                (root/(name+"."+mode+"-native.txt")).write_bytes(native.stdout)
                (root/(name+"."+mode+"-error.txt")).write_bytes(native.stderr)
                pr={"exit":native.returncode,"native_sha256":digest(native.stdout),
                    "reference_sha256":digest(expected),"status":"MISMATCH",
                    "error":native.stderr.decode(errors="replace")[-2000:]}
                entry["probes"][mode.replace("-","_")]=pr;save()
                require(native.returncode==0,"SGR target native failed: "+name+" "+mode+" "+pr["error"])
                if native.stdout!=expected:
                    aa=native.stdout.splitlines();bb=expected.splitlines()
                    j=next((j for j,(a,b) in enumerate(zip(aa,bb)) if a!=b),min(len(aa),len(bb)))
                    av=aa[j].split() if j<len(aa) else [];bv=bb[j].split() if j<len(bb) else []
                    k=next((k for k,(a,b) in enumerate(zip(av,bv)) if a!=b),min(len(av),len(bv)))
                    pr["first_difference"]={"line":j,"token":k,"native":[v.decode() for v in av[k:k+1]],
                                            "reference":[v.decode() for v in bv[k:k+1]]};save()
                    raise RuntimeError("SGR target mismatch: "+name+" "+mode+" "+str(pr["first_difference"]))
                pr["status"]="EXACT";save()
            require(dst.read_bytes()==coded,"SGR target source modified")
            entry["status"]="EXACT";result["files"]+=1
            for k in ("units","stripes","center_samples","halo_samples"):result[k]+=entry[k]
            covered.update(features);sets.update(case_sets)
            result.update(coverage=sorted(covered),sets=sorted(sets));save()
        finally:
            for p in (src,raw,obu,ivf):p.unlink(missing_ok=True)
            save()
    require(wanted<=covered and len(sets)>=3 and result["files"]==len(result["rows"]) and
            result["files"]>=3 and result["halo_samples"]>result["center_samples"]>0,
            "SGR extended coverage exhausted: "+str(sorted(wanted-covered))+" sets="+str(sorted(sets)))
    result["status"]="PASS"
    print("Strict extended real SGR coverage PASS",json.dumps({k:v for k,v in result.items() if k not in ("rows","attempts")},sort_keys=True),flush=True)
    return result

def real_restoration_map(build,root,fixtures,manifest,rows,report,save):
    result={"status":"MISMATCH","corpus":len(rows),"files":0,"units":0,"wiener_units":0,"sgr_units":0,
            "none_units":0,"stripes":0,"samples":0,"active_files":0,"inactive_files":0,
            "wiener_files":0,"planes":[],"depths":[],"edge_masks":[],"rows":[]}
    report["real_restoration_map"]=result
    require(len(rows)==51 and len({reconstruction_identity(r) for r in rows})==len(rows),"restoration map corpus")
    pre={r["file"]:r for r in manifest["real_prefilter_frames"]["rows"]}
    planes=set();depths=set();masks=set()
    for row in rows:
        src=fixtures/reconstruction_identity(row);stem=root/src.stem
        raw=stem.with_suffix(".reference.txt").read_bytes()
        require(digest(raw)==row["reference_sha256"] and digest(src.read_bytes())==row["sha256"],"restoration map fixture identity")
        ref=restoration_map_records(raw)
        canonical=("".join(k[0]+" "+" ".join(map(str,v))+"\n" for k,v in sorted(ref.items()))+"DONE\n").encode("ascii")
        obu=stem.with_suffix(".restoration-map.obu")
        run([build/"avif_container_probe",src,obu])
        require(digest(obu.read_bytes())==row["obu_sha256"],"restoration map OBU identity")
        native=run([build/"av1_residual_trace_probe",obu,"--restoration-map"],timeout=90,check=False);obu.unlink()
        stem.with_suffix(".restoration-map-reference.txt").write_bytes(canonical)
        stem.with_suffix(".restoration-map-native.txt").write_bytes(native.stdout)
        stem.with_suffix(".restoration-map-error.txt").write_bytes(native.stderr)
        entry={"file":src.name,"sha256":row["sha256"],"obu_sha256":row["obu_sha256"],
               "status":"MISMATCH","exit":native.returncode,
               "native_sha256":digest(native.stdout),"reference_sha256":digest(canonical),
               "error":native.stderr.decode(errors="replace")[-2000:]}
        result["rows"].append(entry);save()
        require(native.returncode==0,"native restoration map failed: "+src.name+" "+entry["error"])
        got=restoration_map_records(native.stdout,True)
        if got!=ref or native.stdout!=canonical:
            key=next((k for k in sorted(set(got)|set(ref)) if got.get(k)!=ref.get(k)),None)
            entry["first_difference"]={"key":key,"native":got.get(key),"reference":ref.get(key)}
            save();raise RuntimeError("restoration map mismatch: "+src.name+" "+str(entry["first_difference"]))
        units=[v for k,v in ref.items() if k[0]=="RU"]
        stripes=[v for k,v in ref.items() if k[0]=="RW"]
        nw=sum(v[3]==1 for v in units);ns=sum(v[3]==2 for v in units)
        entry.update(status="EXACT",units=len(units),wiener_units=nw,sgr_units=ns,stripes=len(stripes))
        result["files"]+=1;result["units"]+=len(units);result["wiener_units"]+=nw
        result["sgr_units"]+=ns;result["none_units"]+=len(units)-nw-ns
        result["stripes"]+=len(stripes);result["samples"]+=sum(v[3]*v[4] for v in stripes)
        result["active_files"]+=bool(units);result["inactive_files"]+=not units;result["wiener_files"]+=bool(stripes)
        if stripes:
            fmt=pre[src.name]["format"];depths.add(12 if fmt.endswith("12le") else 10 if fmt.endswith("10le") else 8)
            planes.update(v[0] for v in stripes);masks.update(v[5] for v in stripes)
        save()
        print("Native real restoration map",src.name,"EXACT",len(units),len(stripes),flush=True)
    result.update(planes=sorted(planes),depths=sorted(depths),edge_masks=sorted(masks))
    save()
    require(result["files"]==len(rows) and result["wiener_units"]>0 and result["stripes"]>0 and
            result["samples"]>0 and result["wiener_files"]>0 and result["inactive_files"]>0,
            "restoration map real coverage; targeted Wiener corpus required if absent")
    result["status"]="PASS"
    print("Strict real restoration map qualification PASS",json.dumps({k:v for k,v in result.items() if k!="rows"},sort_keys=True),flush=True)
    return result

def wiener_halo_records(raw,native=False,marker="RH"):
    records={}
    lines=raw.decode("ascii").splitlines()
    if native:require(lines and lines[-1]=="DONE" and lines.count("DONE")==1,"Wiener halo completion")
    for line in lines:
        if not line.startswith(marker+" "):
            if native:require(line=="DONE","Wiener halo marker")
            continue
        v=tuple(map(int,line.split()[1:]))
        require(len(v)>=6,"Wiener halo extent")
        p,y,x,w,h,e=v[:6]
        require(0<=p<3 and min(y,x)>=0 and 0<w<=384 and 0<h<=64 and 0<=e<16 and
                len(v)==6+(w+6)*(h+6),"Wiener halo geometry")
        require(v[:3] not in records,"Wiener halo duplicate")
        records[v[:3]]=v
    return records

def real_wiener_halo(build,root,fixtures,manifest,rows,report,save):
    result={"status":"MISMATCH","corpus":len(rows),"files":0,"active_files":0,"inactive_files":0,
            "stripes":0,"samples":0,"center_samples":0,"saved_rows_samples":0,"edge_replication_samples":0,
            "planes":[],"depths":[],"masks":[],"rows":[]}
    report["real_wiener_halo"]=result
    pre={r["file"]:r for r in manifest["real_prefilter_frames"]["rows"]}
    maps={r["file"]:r for r in manifest["real_restoration_map"]["rows"]}
    require(len(rows)==len(pre)==len(maps)==51,"Wiener halo corpus identity")
    planes=set();depths=set();masks=set()
    for row in rows:
        src=fixtures/reconstruction_identity(row);stem=root/src.stem
        raw=stem.with_suffix(".reference.txt").read_bytes()
        require(digest(raw)==row["reference_sha256"] and digest(src.read_bytes())==row["sha256"] and
                maps[src.name]["status"]=="EXACT","Wiener halo fixture identity")
        ref=wiener_halo_records(raw)
        stripes={k[1:]:v for k,v in restoration_map_records(raw).items() if k[0]=="RW"}
        require(ref.keys()==stripes.keys() and len(ref)==maps[src.name]["stripes"] and
                all(v[:6]==stripes[k][:6] for k,v in ref.items()),"Wiener halo stripe identity")
        canonical=("".join("RH "+" ".join(map(str,v))+"\n" for _,v in sorted(ref.items()))+"DONE\n").encode("ascii")
        obu=stem.with_suffix(".wiener-halo.obu")
        run([build/"avif_container_probe",src,obu])
        require(digest(obu.read_bytes())==row["obu_sha256"],"Wiener halo OBU identity")
        native=run([build/"av1_residual_trace_probe",obu,"--wiener-halo"],timeout=90,check=False);obu.unlink()
        stem.with_suffix(".wiener-halo-reference.txt").write_bytes(canonical)
        stem.with_suffix(".wiener-halo-native.txt").write_bytes(native.stdout)
        stem.with_suffix(".wiener-halo-error.txt").write_bytes(native.stderr)
        entry={"file":src.name,"sha256":row["sha256"],"obu_sha256":row["obu_sha256"],
               "status":"MISMATCH","exit":native.returncode,"stripes":len(ref),"samples":sum(len(v)-6 for v in ref.values()),
               "native_sha256":digest(native.stdout),"reference_sha256":digest(canonical),
               "error":native.stderr.decode(errors="replace")[-2000:]}
        result["rows"].append(entry);save()
        require(native.returncode==0,"native Wiener halo failed: "+src.name+" "+entry["error"])
        got=wiener_halo_records(native.stdout,True)
        if got!=ref or native.stdout!=canonical:
            k=next((k for k in sorted(set(got)|set(ref)) if got.get(k)!=ref.get(k)),None)
            a,b=got.get(k),ref.get(k)
            i=next((i for i,(u,v) in enumerate(zip(a,b)) if u!=v),None) if a and b else None
            entry["first_difference"]={"key":k,"token":i,"native":a[i:i+1] if a and i is not None else None,
                                       "reference":b[i:i+1] if b and i is not None else None}
            save();raise RuntimeError("Wiener halo mismatch: "+src.name+" "+str(entry["first_difference"]))
        fmt=pre[src.name]["format"];d=12 if fmt.endswith("12le") else 10 if fmt.endswith("10le") else 8
        for p,y,x,w,h,e,*v in ref.values():
            require(all(0<=n<(1<<d) for n in v),"Wiener halo sample range")
            planes.add(p);depths.add(d);masks.add(e)
            result["center_samples"]+=w*h
            result["saved_rows_samples"]+=3*(w+6)*(bool(e&4)+bool(e&8))
            # Count replicated edge positions once, not separate axes.
            result["edge_replication_samples"]+=sum(
                (j<0 and not e&4) or (j>=h and not e&8) or
                (i<0 and not e&1) or (i>=w and not e&2)
                for j in range(-3,h+3) for i in range(-3,w+3))
        entry["status"]="EXACT";result["files"]+=1;result["stripes"]+=len(ref);result["samples"]+=entry["samples"]
        result["active_files"]+=bool(ref);result["inactive_files"]+=not ref
        save()
        print("Native real Wiener halo",src.name,"EXACT",entry["stripes"],entry["samples"],flush=True)
    result.update(planes=sorted(planes),depths=sorted(depths),masks=sorted(masks))
    save()
    require(result["files"]==len(rows) and result["stripes"]==manifest["real_restoration_map"]["stripes"] and
            result["center_samples"]==manifest["real_restoration_map"]["samples"] and
            result["active_files"]==manifest["real_restoration_map"]["wiener_files"] and
            result["samples"]>result["center_samples"]>0 and result["saved_rows_samples"]>0 and
            result["edge_replication_samples"]>0 and depths=={8,10,12} and {1,2}<=planes,
            "Wiener halo real coverage")
    result["status"]="PASS"
    print("Strict real Wiener halo qualification PASS",json.dumps({k:v for k,v in result.items() if k!="rows"},sort_keys=True),flush=True)
    return result

def wiener_extended_targets(build,root,fixtures,manifest,exe,report,save):
    # Keep the established 51-file gates unchanged. Selection is based
    # exclusively on independent decoded Wiener dispatch, never native PASS.
    ff,fp,env=screen_tools(build,manifest["revision"])
    work=root/"wiener-target-search";work.mkdir()
    result={"status":"MISMATCH","attempts":[],"rows":[],"files":0,"units":0,"stripes":0,
            "halo_samples":0,"center_samples":0,"y_stripes":0,"y_left":0,"y_right":0,
            "y_internal":0,"horizontal_pairs":0,"coverage":[]}
    report["wiener_extended_targets"]=result
    wanted={"y","y-left","y-right","y-horizontal-pair"}
    covered=set();identities=set()
    # Wider than the largest nominal unit plus its half-size threshold.
    # Deterministic natural-like correlated texture, edges and noise;
    # vary RD speed and quantization instead of assuming encoder decisions.
    cases=[(w,h,pattern,crf,speed,usage) for usage,speed in (("allintra",0),("allintra",2),("good",0))
           for w,h in ((385,193),(513,257))
           for crf in (32,44,22)
           for pattern in (0,1,2)]
    result["candidate_limit"]=len(cases)
    for i,(w,h,pattern,crf,speed,usage) in enumerate(cases):
        if wanted<=covered:break
        name=f"wiener-target-{i:03d}";src=work/(name+".avif");raw=work/(name+".yuv")
        obu=work/(name+".obu");ivf=work/(name+".ivf")
        rng=random.Random(0x57494e52+i)
        # Same seed and integer source generation on each run.
        coarse=[[rng.randrange(-24,25) for x in range((w+15)//16+1)] for y in range((h+15)//16+1)]
        data=bytearray()
        for y in range(h):
            for x in range(w):
                gx,gy=x//16,y//16;fx,fy=x%16,y%16
                a=coarse[gy][gx]*(16-fx)+coarse[gy][gx+1]*fx
                b=coarse[gy+1][gx]*(16-fx)+coarse[gy+1][gx+1]*fx
                texture=(a*(16-fy)+b*fy)//256
                if pattern==0:
                    z=100+(x*83//w)+(y*39//h)+texture+rng.randrange(-7,8)
                elif pattern==1:
                    z=35+((x//27+2*(y//35))%4)*53+texture//3+rng.randrange(-10,11)
                else:
                    z=128+texture+((x+y)%17-8)*2+rng.randrange(-18,19)
                data.append(max(16,min(235,z)))
        raw.write_bytes(data)
        cmd=[ff,"-v","error","-y","-f","rawvideo","-pixel_format","gray",
             "-video_size",f"{w}x{h}","-framerate","1","-i",raw,
             "-frames:v","1","-pix_fmt","gray","-c:v","libaom-av1","-usage",usage,
             "-cpu-used",str(speed),"-threads","1","-tiles","1x1","-still-picture","1",
             "-crf",str(crf),"-b:v","0","-aom-params","enable-restoration=1:enable-intrabc=0:sb-size=64"]
        if usage=="good":cmd.extend(("-lag-in-frames","0","-g","1"))
        cmd.extend(("-f","avif",src))
        attempt={"case":name,"width":w,"height":h,"pattern":pattern,"crf":crf,"speed":speed,"usage":usage,
                 "source_sha256":digest(data),"encoder_command":[str(v) for v in cmd]}
        result["attempts"].append(attempt)
        try:
            enc=run(cmd,env=env,timeout=120,check=False)
            if enc.returncode:
                attempt.update(status="ENCODER_REJECTED",error=enc.stderr.decode(errors="replace")[-4000:])
                continue
            coded=src.read_bytes()
            info=json.loads(run([fp,"-v","error","-select_streams","v:0","-show_streams",
                                 "-show_packets","-show_data_hash","sha256","-of","json",src],env=env).stdout)
            require(len(info["streams"])==len(info["packets"])==1,"Wiener target single packet")
            st,pkt=info["streams"][0],info["packets"][0]
            require(st["codec_name"]=="av1" and st["pix_fmt"]=="gray" and
                    (st["width"],st["height"])==(w,h),"Wiener target format")
            pos,size=int(pkt["pos"]),int(pkt["size"]);payload=coded[pos:pos+size]
            require(len(payload)==size and pkt["data_hash"].lower()=="sha256:"+digest(payload),
                    "Wiener target packet hash")
            ivf.write_bytes(struct.pack("<4sHH4sHHIIII",b"DKIF",0,32,b"AV01",w,h,1,1,1,0)
                            +struct.pack("<IQ",len(payload),0)+payload)
            oracle=run([exe,"--threads","1","--framedelay","1","--demuxer","ivf",
                        "--muxer","null","-i",ivf,"-o","/dev/null"],timeout=90)
            rm=restoration_map_records(oracle.stdout);rh=wiener_halo_records(oracle.stdout)
            stripes={k[1:]:v for k,v in rm.items() if k[0]=="RW"}
            require(rh.keys()==stripes.keys() and all(v[:6]==stripes[k][:6] for k,v in rh.items()),
                    "Wiener target oracle stripe/halo identity")
            ys=[v for v in stripes.values() if v[0]==0]
            pairs=sum((0,v[1],v[2]+v[3]) in stripes for v in ys if v[5]&2)
            features=set()
            if ys:features.add("y")
            if any(v[5]&1 for v in ys):features.add("y-left")
            if any(v[5]&2 for v in ys):features.add("y-right")
            if pairs:features.add("y-horizontal-pair")
            attempt.update(wiener_stripes=len(stripes),y_stripes=len(ys),horizontal_pairs=pairs,
                           coverage=sorted(features))
            print("Wiener target candidate",name,len(stripes),sorted(features),flush=True)
            if not (features-covered):
                attempt["status"]="NO_NEW_COVERAGE";continue
            require(digest(coded) not in identities,"duplicate selected Wiener target")
            identities.add(digest(coded))
            dst=fixtures/src.name;dst.write_bytes(coded)
            (root/(name+".reference.txt")).write_bytes(oracle.stdout)
            entry={"file":dst.name,"sha256":digest(coded),"obu_sha256":digest(payload),
                   "reference_trace_sha256":digest(oracle.stdout),"format":"gray","width":w,"height":h,
                   "status":"MISMATCH","coverage":sorted(features),"probes":{}}
            result["rows"].append(entry);attempt["status"]="SELECTED";save()
            run([build/"avif_container_probe",dst,obu])
            require(obu.read_bytes()==payload and dst.read_bytes()==coded,"Wiener target native payload")
            # Strict reconstruction/filter pipeline is exercised by the halo
            # probe. Compare both independent decoded maps and actual inputs.
            expected_map=("".join(k[0]+" "+" ".join(map(str,v))+"\n" for k,v in sorted(rm.items()))+"DONE\n").encode("ascii")
            expected_halo=("".join("RH "+" ".join(map(str,v))+"\n" for _,v in sorted(rh.items()))+"DONE\n").encode("ascii")
            for mode,expected in (("restoration-map",expected_map),("wiener-halo",expected_halo)):
                native=run([build/"av1_residual_trace_probe",obu,"--"+mode],timeout=90,check=False)
                (root/(name+"."+mode+"-reference.txt")).write_bytes(expected)
                (root/(name+"."+mode+"-native.txt")).write_bytes(native.stdout)
                (root/(name+"."+mode+"-error.txt")).write_bytes(native.stderr)
                pr={"mode":mode,"exit":native.returncode,"native_sha256":digest(native.stdout),
                    "reference_sha256":digest(expected),"status":"MISMATCH",
                    "error":native.stderr.decode(errors="replace")[-2000:]}
                entry["probes"][mode.replace("-","_")]=pr;save()
                require(native.returncode==0,"Wiener target native failed: "+name+" "+mode+" "+pr["error"])
                if native.stdout!=expected:
                    aa=native.stdout.splitlines();bb=expected.splitlines()
                    j=next((j for j,(x,y) in enumerate(zip(aa,bb)) if x!=y),min(len(aa),len(bb)))
                    av=aa[j].split() if j<len(aa) else [];bv=bb[j].split() if j<len(bb) else []
                    k=next((k for k,(x,y) in enumerate(zip(av,bv)) if x!=y),min(len(av),len(bv)))
                    pr["first_difference"]={"line":j,"token":k,"native":[x.decode() for x in av[k:k+1]],
                                            "reference":[x.decode() for x in bv[k:k+1]]};save()
                    raise RuntimeError("Wiener target mismatch: "+name+" "+mode+" "+str(pr["first_difference"]))
                pr["status"]="EXACT";save()
            entry.update(status="EXACT",units=sum(k[0]=="RU" for k in rm),stripes=len(stripes),
                         halo_samples=sum(len(v)-6 for v in rh.values()),center_samples=sum(v[3]*v[4] for v in stripes.values()),
                         y_stripes=len(ys),y_left=sum(bool(v[5]&1) for v in ys),y_right=sum(bool(v[5]&2) for v in ys),
                         y_internal=sum((v[5]&3)==3 for v in ys),horizontal_pairs=pairs)
            for k in ("units","stripes","halo_samples","center_samples","y_stripes","y_left","y_right","y_internal","horizontal_pairs"):
                result[k]+=entry[k]
            result["files"]+=1;covered.update(features);result["coverage"]=sorted(covered);save()
        finally:
            for p in (src,raw,obu,ivf):p.unlink(missing_ok=True)
            save()
    require(wanted<=covered and result["files"]==len(result["rows"]) and result["y_stripes"]>0 and
            result["y_left"]>0 and result["y_right"]>0 and result["horizontal_pairs"]>0 and
            result["halo_samples"]>result["center_samples"]>0,
            "Wiener extended coverage exhausted: "+str(sorted(wanted-covered)))
    result["status"]="PASS"
    print("Strict extended real Wiener coverage PASS",json.dumps({k:v for k,v in result.items() if k not in ("rows","attempts")},sort_keys=True),flush=True)
    return result

def real_deblock_map(build,root,fixtures,rows,report,save):
    result={"status":"MISMATCH","corpus":len(rows),"files":0,"active_files":0,"inactive_files":0,
            "edges":0,"multi_tile_active":0,"planes":[],"directions":[],"widths":[],"levels":[],"rows":[]}
    report["real_deblock_map"]=result
    require(len(rows)>=51 and len({reconstruction_identity(row) for row in rows})==len(rows),"Deblock map corpus")
    planes=set();directions=set();widths=set();levels=set()
    for row in rows:
        src=fixtures/row["file"];stem=root/src.stem
        raw=stem.with_suffix(".reference.txt").read_bytes()
        require(digest(raw)==row["reference_sha256"] and digest(src.read_bytes())==row["sha256"],
                "Deblock map fixture identity")
        ref=deblock_map_records(raw)
        canonical=("".join("LF "+" ".join(map(str,v))+"\n" for _,v in sorted(ref.items()))+"DONE\n").encode("ascii")
        obu=stem.with_suffix(".deblock-map.obu")
        run([build/"avif_container_probe",src,obu])
        require(digest(obu.read_bytes())==row["obu_sha256"],"Deblock map payload identity")
        native=run([build/"av1_residual_trace_probe",obu,"--deblock-map"],timeout=90,check=False)
        obu.unlink()
        stem.with_suffix(".deblock-map-reference.txt").write_bytes(canonical)
        stem.with_suffix(".deblock-map-native.txt").write_bytes(native.stdout)
        stem.with_suffix(".deblock-map-error.txt").write_bytes(native.stderr)
        entry={"file":src.name,"sha256":row["sha256"],"obu_sha256":row["obu_sha256"],
               "status":"MISMATCH","exit":native.returncode,"edges":len(ref),
               "native_sha256":digest(native.stdout),"reference_sha256":digest(canonical),
               "error":native.stderr.decode(errors="replace")[-2000:]}
        result["rows"].append(entry);save()
        require(native.returncode==0,"native Deblock map failed: "+src.name+" "+entry["error"])
        got=deblock_map_records(native.stdout,True)
        if got!=ref or native.stdout!=canonical:
            keys=sorted(set(got)|set(ref))
            key=next((k for k in keys if got.get(k)!=ref.get(k)),None)
            entry["first_difference"]={"key":key,"native":got.get(key),"reference":ref.get(key),
                "native_count":len(got),"reference_count":len(ref)}
            save()
            raise RuntimeError("Deblock map mismatch: "+src.name+" "+str(entry["first_difference"]))
        entry["status"]="EXACT";result["files"]+=1;result["edges"]+=len(ref)
        result["active_files"]+=bool(ref);result["inactive_files"]+=not ref
        result["multi_tile_active"]+=bool(ref) and row["coverage"]["tiles"]>1
        for p,d,y,x,w,l in ref.values():
            planes.add(p);directions.add(d);widths.add(w);levels.add(l)
        save()
        print("Native real Deblock map",src.name,"EXACT",len(ref),flush=True)
    result.update(planes=sorted(planes),directions=sorted(directions),widths=sorted(widths),levels=sorted(levels))
    save()
    require(result["files"]==len(rows) and result["active_files"]>0 and result["inactive_files"]>0 and
            result["multi_tile_active"]>0 and planes=={0,1,2} and directions=={0,1} and
            widths=={4,6,8,16} and len(levels)>1,"Deblock map real coverage")
    result["status"]="PASS"
    print("Strict real Deblock map qualification PASS",json.dumps({k:v for k,v in result.items() if k!="rows"},sort_keys=True),flush=True)
    return result

def deblocked_reference(raw,w,h,d,mono,sx,sy):
    n=1 if mono else 3
    sizes=[((w+(1<<(sx if p else 0))-1)>>(sx if p else 0),
            (h+(1<<(sy if p else 0))-1)>>(sy if p else 0)) for p in range(n)]
    samples=sum(a*b for a,b in sizes)
    require(len(raw)==samples*(1 if d==8 else 2),"Deblock independent YUV extent")
    values=list(raw) if d==8 else list(struct.unpack("<"+"H"*samples,raw))
    require(all(0<=v<(1<<d) for v in values),"Deblock independent sample range")
    lines=[f"DF {d} {mono} {sx} {sy} {w} {h} {n}\n"];offset=0
    for p,(vw,vh) in enumerate(sizes):
        for y in range(vh):
            lines.append(f"DR {p} {y} "+" ".join(map(str,values[offset:offset+vw]))+"\n")
            offset+=vw
    return "".join(lines+["DONE\n"]).encode("ascii"),values

def real_deblocked_frames(build,root,fixtures,exe,manifest,rows,report,save):
    result={"status":"MISMATCH","corpus":len(rows),"files":0,"samples":0,"changed_samples":0,
            "changed_files":0,"unchanged_files":0,"active_files":0,"inactive_files":0,
            "multi_tile_changed":0,"depths":[],"layouts":[],"rows":[]}
    report["real_deblocked_frames"]=result
    pf={x["file"]:x for x in manifest["real_prefilter_frames"]["rows"]}
    dm={x["file"]:x for x in manifest["real_deblock_map"]["rows"]}
    require(len(rows)==len(pf)==len(dm)==51,"Deblock frame corpus identity")
    depths=set();layouts=set()
    for row in rows:
        src=fixtures/reconstruction_identity(row);stem=root/src.stem
        pre=pf[src.name];edge=dm[src.name]
        require(pre["status"]==edge["status"]=="EXACT" and
                pre["sha256"]==edge["sha256"]==row["sha256"]==digest(src.read_bytes()) and
                pre["obu_sha256"]==edge["obu_sha256"]==row["obu_sha256"],"Deblock original identity")
        w,h,fmt=pre["width"],pre["height"],pre["format"]
        d=12 if fmt.endswith("12le") else 10 if fmt.endswith("10le") else 8
        formats={"gray":(1,0,0),"yuv420p":(0,1,1),"yuv422p":(0,1,0),"yuv444p":(0,0,0)}
        mono,sx,sy=formats[fmt[:-4] if d!=8 else fmt]
        obu=stem.with_suffix(".deblocked.obu");ivf=stem.with_suffix(".deblocked.ivf")
        run([build/"avif_container_probe",src,obu]);payload=obu.read_bytes()
        require(digest(payload)==row["obu_sha256"],"Deblock frame payload identity")
        ivf.write_bytes(struct.pack("<4sHH4sHHIIII",b"DKIF",0,32,b"AV01",w,h,1,1,1,0)+
                        struct.pack("<IQ",len(payload),0)+payload)
        # Independently decoded visible YUV, with grain disabled and only
        # Deblock enabled. Verify the filters-off baseline independently too.
        refs=[]
        for mode in ("none","deblock"):
            yuv=stem.with_suffix("."+mode+".yuv")
            run([exe,"--threads","1","--framedelay","1","--demuxer","ivf","--muxer","yuv",
                 "--filmgrain","0","--inloopfilters",mode,"-i",ivf,"-o",yuv],timeout=90)
            refs.append(deblocked_reference(yuv.read_bytes(),w,h,d,mono,sx,sy));yuv.unlink()
        before,base=refs[0];expected,after=refs[1]
        raw=stem.with_suffix(".prefilter-reference.txt").read_bytes()
        require(digest(raw)==pre["reference_sha256"],"Deblock prefilter trace identity")
        visible=[];dims={}
        for line in raw.decode("ascii").splitlines():
            v=line.split()
            if v[0]=="PL":p,vw,vh,_,_=map(int,v[1:]);dims[p]=(vw,vh)
            elif v[0]=="PR":
                p,y=map(int,v[1:3]);vw,vh=dims[p]
                if y<vh:visible.extend(map(int,v[3:3+vw]))
        require(visible==base and len(base)==pre["visible_samples"],"independent unfiltered YUV mismatch: "+src.name)
        changed=sum(x!=y for x,y in zip(base,after))
        require(edge["edges"] or not changed,"inactive Deblock oracle changed samples")
        native=run([build/"av1_residual_trace_probe",obu,"--deblocked-frame"],timeout=90,check=False)
        obu.unlink();ivf.unlink()
        stem.with_suffix(".deblocked-reference.txt").write_bytes(expected)
        stem.with_suffix(".deblocked-native.txt").write_bytes(native.stdout)
        stem.with_suffix(".deblocked-error.txt").write_bytes(native.stderr)
        entry={"file":src.name,"sha256":row["sha256"],"obu_sha256":row["obu_sha256"],"status":"MISMATCH",
               "exit":native.returncode,"samples":len(after),"changed_samples":changed,"edges":edge["edges"],
               "native_sha256":digest(native.stdout),"reference_sha256":digest(expected),
               "unfiltered_sha256":digest(before),"error":native.stderr.decode(errors="replace")[-2000:]}
        result["rows"].append(entry);save()
        require(native.returncode==0,"native Deblock frame failed: "+src.name+" "+entry["error"])
        if native.stdout!=expected:
            a=native.stdout.decode("ascii").splitlines();b=expected.decode("ascii").splitlines()
            i=next((i for i,(x,y) in enumerate(zip(a,b)) if x!=y),min(len(a),len(b)))
            av=a[i].split() if i<len(a) else [];bv=b[i].split() if i<len(b) else []
            j=next((j for j,(x,y) in enumerate(zip(av,bv)) if x!=y),min(len(av),len(bv)))
            entry["first_difference"]={"line":i,"plane_row":bv[:3],"token":j,"native":av[j:j+1],"reference":bv[j:j+1]}
            save();raise RuntimeError("Deblock frame mismatch: "+src.name+" "+str(entry["first_difference"]))
        entry["status"]="EXACT";result["files"]+=1;result["samples"]+=len(after)
        result["changed_samples"]+=changed;result["changed_files"]+=bool(changed)
        result["unchanged_files"]+=not changed;result["active_files"]+=bool(edge["edges"])
        result["inactive_files"]+=not edge["edges"];result["multi_tile_changed"]+=bool(changed) and row["coverage"]["tiles"]>1
        depths.add(d);layouts.add((mono,sx,sy));save()
        print("Native integrated Deblock",src.name,"EXACT",len(after),changed,flush=True)
    result.update(depths=sorted(depths),layouts=[list(x) for x in sorted(layouts)])
    require(result["files"]==len(rows) and result["samples"]==manifest["real_prefilter_frames"]["visible_samples"] and
            result["active_files"]==manifest["real_deblock_map"]["active_files"] and
            result["inactive_files"]==manifest["real_deblock_map"]["inactive_files"] and
            result["changed_files"]>0 and result["unchanged_files"]>0 and result["changed_samples"]>0 and
            result["multi_tile_changed"]>0 and depths=={8,10,12} and len(layouts)==4,"Deblock integrated coverage")
    result["status"]="PASS"
    print("Strict integrated Deblock frame qualification PASS",json.dumps({k:v for k,v in result.items() if k!="rows"},sort_keys=True),flush=True)
    return result

def real_cdef_frames(build,root,fixtures,exe,manifest,rows,report,save):
    result={"status":"MISMATCH","corpus":len(rows),"files":0,"samples":0,"changed_samples":0,
            "changed_files":0,"unchanged_files":0,"active_files":0,"inactive_files":0,
            "multi_tile_changed":0,"depths":[],"layouts":[],"plane_changed":[0,0,0],"rows":[]}
    report["real_cdef_frames"]=result
    pf={x["file"]:x for x in manifest["real_prefilter_frames"]["rows"]}
    df={x["file"]:x for x in manifest["real_deblocked_frames"]["rows"]}
    cm={x["file"]:x for x in manifest["real_cdef_map"]["rows"]}
    ca={x["file"]:x for x in manifest["real_cdef_params"]["rows"]}
    require(len(rows)==len(pf)==len(df)==len(cm)==len(ca)==51,"CDEF frame corpus identity")
    depths=set();layouts=set()
    for row in rows:
        src=fixtures/reconstruction_identity(row);stem=root/src.stem
        pre,deb,edge,params=pf[src.name],df[src.name],cm[src.name],ca[src.name]
        require(all(x["status"]=="EXACT" and x["sha256"]==row["sha256"] and
                    x["obu_sha256"]==row["obu_sha256"] for x in (pre,deb,edge,params)) and
                edge["blocks"]==params["blocks"] and digest(src.read_bytes())==row["sha256"],
                "CDEF frame source identity")
        w,h,fmt=pre["width"],pre["height"],pre["format"]
        d=12 if fmt.endswith("12le") else 10 if fmt.endswith("10le") else 8
        formats={"gray":(1,0,0),"yuv420p":(0,1,1),"yuv422p":(0,1,0),"yuv444p":(0,0,0)}
        mono,sx,sy=formats[fmt[:-4] if d!=8 else fmt]
        obu=stem.with_suffix(".cdef-frame.obu");ivf=stem.with_suffix(".cdef-frame.ivf")
        run([build/"avif_container_probe",src,obu]);payload=obu.read_bytes()
        require(digest(payload)==row["obu_sha256"],"CDEF frame payload identity")
        ivf.write_bytes(struct.pack("<4sHH4sHHIIII",b"DKIF",0,32,b"AV01",w,h,1,1,1,0)+
                        struct.pack("<IQ",len(payload),0)+payload)
        # norestoration enables both Deblock and CDEF; the existing
        # independently qualified Deblock-only raster is the baseline.
        yuv=stem.with_suffix(".cdef-frame.yuv")
        run([exe,"--threads","1","--framedelay","1","--demuxer","ivf","--muxer","yuv",
             "--filmgrain","0","--inloopfilters","norestoration","-i",ivf,"-o",yuv],timeout=90)
        expected,after=deblocked_reference(yuv.read_bytes(),w,h,d,mono,sx,sy);yuv.unlink()
        raw=stem.with_suffix(".deblocked-reference.txt").read_bytes()
        require(digest(raw)==deb["reference_sha256"],"CDEF independent Deblock baseline identity")
        base=[];plane_changed=[0,0,0]
        for line in raw.decode("ascii").splitlines():
            v=line.split()
            if v[0]=="DR":
                p=int(v[1]);old=list(map(int,v[3:]));offset=len(base)
                plane_changed[p]+=sum(x!=y for x,y in zip(old,after[offset:offset+len(old)]))
                base.extend(old)
        require(len(base)==len(after)==pre["visible_samples"],"CDEF frame baseline extent")
        changed=sum(plane_changed)
        require(edge["blocks"] or not changed,"inactive CDEF oracle changed samples")
        native=run([build/"av1_residual_trace_probe",obu,"--cdef-frame"],timeout=90,check=False)
        obu.unlink();ivf.unlink()
        stem.with_suffix(".cdef-frame-reference.txt").write_bytes(expected)
        stem.with_suffix(".cdef-frame-native.txt").write_bytes(native.stdout)
        stem.with_suffix(".cdef-frame-error.txt").write_bytes(native.stderr)
        entry={"file":src.name,"sha256":row["sha256"],"obu_sha256":row["obu_sha256"],"status":"MISMATCH",
               "exit":native.returncode,"samples":len(after),"changed_samples":changed,
               "plane_changed":plane_changed,"blocks":edge["blocks"],
               "native_sha256":digest(native.stdout),"reference_sha256":digest(expected),
               "deblocked_sha256":digest(raw),"error":native.stderr.decode(errors="replace")[-2000:]}
        result["rows"].append(entry);save()
        require(native.returncode==0,"native CDEF frame failed: "+src.name+" "+entry["error"])
        if native.stdout!=expected:
            a=native.stdout.decode("ascii").splitlines();b=expected.decode("ascii").splitlines()
            i=next((i for i,(x,y) in enumerate(zip(a,b)) if x!=y),min(len(a),len(b)))
            av=a[i].split() if i<len(a) else [];bv=b[i].split() if i<len(b) else []
            j=next((j for j,(x,y) in enumerate(zip(av,bv)) if x!=y),min(len(av),len(bv)))
            entry["first_difference"]={"line":i,"plane_row":bv[:3],"token":j,"native":av[j:j+1],"reference":bv[j:j+1]}
            save();raise RuntimeError("CDEF frame mismatch: "+src.name+" "+str(entry["first_difference"]))
        entry["status"]="EXACT";result["files"]+=1;result["samples"]+=len(after)
        result["changed_samples"]+=changed;result["changed_files"]+=bool(changed)
        result["unchanged_files"]+=not changed;result["active_files"]+=bool(edge["blocks"])
        result["inactive_files"]+=not edge["blocks"];result["multi_tile_changed"]+=bool(changed) and row["coverage"]["tiles"]>1
        result["plane_changed"]=[a+b for a,b in zip(result["plane_changed"],plane_changed)]
        depths.add(d);layouts.add((mono,sx,sy));save()
        print("Native integrated CDEF",src.name,"EXACT",len(after),changed,flush=True)
    result.update(depths=sorted(depths),layouts=[list(x) for x in sorted(layouts)])
    require(result["files"]==len(rows) and result["samples"]==manifest["real_prefilter_frames"]["visible_samples"] and
            result["active_files"]==manifest["real_cdef_map"]["active_files"] and
            result["inactive_files"]==manifest["real_cdef_map"]["inactive_files"] and
            result["changed_files"]>0 and result["unchanged_files"]>0 and result["changed_samples"]>0 and
            result["multi_tile_changed"]>0 and all(x>0 for x in result["plane_changed"]) and
            depths=={8,10,12} and len(layouts)==4,"CDEF integrated coverage")
    result["status"]="PASS"
    print("Strict integrated CDEF frame qualification PASS",json.dumps({k:v for k,v in result.items() if k!="rows"},sort_keys=True),flush=True)
    return result

def real_wiener_frames(build,root,fixtures,exe,manifest,rows,report,save):
    targets=manifest["wiener_extended_targets"]["rows"]
    result={"status":"MISMATCH","corpus":len(rows)+len(targets),"files":0,"samples":0,
            "stripes":0,"filtered_samples":0,"changed_samples":0,"changed_files":0,
            "unchanged_files":0,"active_files":0,"inactive_files":0,"sgr_deferred_files":0,
            "full_oracle_files":0,"plane_changed":[0,0,0],"depths":[],"layouts":[],"rows":[]}
    report["real_wiener_frames"]=result
    pf={x["file"]:x for x in manifest["real_prefilter_frames"]["rows"]}
    cf={x["file"]:x for x in manifest["real_cdef_frames"]["rows"]}
    maps={x["file"]:x for x in manifest["real_restoration_map"]["rows"]}
    require(len(rows)==len(pf)==len(cf)==len(maps)==51 and len(targets)>0,"Wiener frame corpus")
    depths=set();layouts=set()
    for row in [*rows,*targets]:
        target=row["file"] not in pf
        src=fixtures/row["file"];stem=root/src.stem
        pre=row if target else pf[src.name]
        require(digest(src.read_bytes())==row["sha256"],"Wiener frame fixture identity")
        raw=stem.with_suffix(".reference.txt").read_bytes()
        require(digest(raw)==row["reference_trace_sha256" if target else "reference_sha256"],
                "Wiener frame original trace identity")
        rm=restoration_map_records(raw)
        stripes={k[1:]:v for k,v in rm.items() if k[0]=="RW"}
        sgr=sum(v[3]==2 for k,v in rm.items() if k[0]=="RU")
        if target:
            require(row["status"]=="EXACT" and row["stripes"]==len(stripes),"Wiener target identity")
        else:
            require(maps[src.name]["status"]=="EXACT" and maps[src.name]["stripes"]==len(stripes) and
                    maps[src.name]["sgr_units"]==sgr,"Wiener map identity")
        out={}
        for line in raw.decode("ascii").splitlines():
            if not line.startswith("RO "):continue
            v=tuple(map(int,line.split()[1:]))
            require(len(v)>=6 and v[:3] not in out,"Wiener output trace duplicate")
            out[v[:3]]=v
        require(out.keys()==stripes.keys() and all(v[:6]==stripes[k][:6] and
                len(v)==6+v[3]*v[4] for k,v in out.items()),"Wiener output trace identity")
        w,h,fmt=pre["width"],pre["height"],pre["format"]
        d=12 if fmt.endswith("12le") else 10 if fmt.endswith("10le") else 8
        formats={"gray":(1,0,0),"yuv420p":(0,1,1),"yuv422p":(0,1,0),"yuv444p":(0,0,0)}
        mono,sx,sy=formats[fmt[:-4] if d!=8 else fmt]
        obu=stem.with_suffix(".wiener-frame.obu");ivf=stem.with_suffix(".wiener-frame.ivf")
        run([build/"avif_container_probe",src,obu]);payload=obu.read_bytes()
        require(digest(payload)==row["obu_sha256"],"Wiener frame OBU identity")
        ivf.write_bytes(struct.pack("<4sHH4sHHIIII",b"DKIF",0,32,b"AV01",w,h,1,1,1,0)+
                        struct.pack("<IQ",len(payload),0)+payload)
        # Independent CDEF-only visible raster, then overlay the actual
        # independently filtered Wiener outputs (never SGR outputs).
        yuv=stem.with_suffix(".wiener-base.yuv")
        run([exe,"--threads","1","--framedelay","1","--demuxer","ivf","--muxer","yuv",
             "--filmgrain","0","--inloopfilters","norestoration","-i",ivf,"-o",yuv],timeout=90)
        before,base=deblocked_reference(yuv.read_bytes(),w,h,d,mono,sx,sy);yuv.unlink()
        if not target:require(digest(before)==cf[src.name]["reference_sha256"],"Wiener CDEF baseline identity")
        sizes=[((w+(sx if p else 0))>>(sx if p else 0),
                (h+(sy if p else 0))>>(sy if p else 0)) for p in range(1 if mono else 3)]
        offsets=[sum(a*b for a,b in sizes[:p]) for p in range(len(sizes))]
        after=base.copy();seen=bytearray(len(base));plane_changed=[0,0,0]
        for p,y,x,sw,sh,e,*v in out.values():
            require(0<=p<len(sizes),"Wiener output plane")
            pw,ph=sizes[p]
            require(min(x,y)>=0 and sw>0 and sh>0 and x+sw<=pw and y+sh<=ph and
                    all(0<=n<(1<<d) for n in v),"Wiener output bounds")
            for j in range(sh):
                for i in range(sw):
                    k=offsets[p]+(y+j)*pw+x+i
                    require(not seen[k],"Wiener output overlap")
                    seen[k]=1;after[k]=v[j*sw+i];plane_changed[p]+=after[k]!=base[k]
        packed=bytes(after) if d==8 else struct.pack("<"+"H"*len(after),*after)
        expected,_=deblocked_reference(packed,w,h,d,mono,sx,sy)
        # A second independent full output check for every frame without
        # SGR; SGR frames use the explicit Wiener-only composition above.
        if not sgr:
            yuv=stem.with_suffix(".wiener-full.yuv")
            run([exe,"--threads","1","--framedelay","1","--demuxer","ivf","--muxer","yuv",
                 "--filmgrain","0","-i",ivf,"-o",yuv],timeout=90)
            require(yuv.read_bytes()==packed,"Wiener independent full YUV mismatch: "+src.name);yuv.unlink()
            result["full_oracle_files"]+=1
        native=run([build/"av1_residual_trace_probe",obu,"--wiener-frame"],timeout=90,check=False)
        obu.unlink();ivf.unlink()
        stem.with_suffix(".wiener-frame-reference.txt").write_bytes(expected)
        stem.with_suffix(".wiener-frame-native.txt").write_bytes(native.stdout)
        stem.with_suffix(".wiener-frame-error.txt").write_bytes(native.stderr)
        entry={"file":src.name,"sha256":row["sha256"],"obu_sha256":row["obu_sha256"],"status":"MISMATCH",
               "exit":native.returncode,"samples":len(after),"stripes":len(stripes),"filtered_samples":sum(seen),
               "changed_samples":sum(plane_changed),"plane_changed":plane_changed,"sgr_units":sgr,
               "native_sha256":digest(native.stdout),"reference_sha256":digest(expected),
               "cdef_sha256":digest(before),"error":native.stderr.decode(errors="replace")[-2000:]}
        result["rows"].append(entry);save()
        require(native.returncode==0,"native Wiener frame failed: "+src.name+" "+entry["error"])
        if native.stdout!=expected:
            a=native.stdout.splitlines();b=expected.splitlines()
            i=next((i for i,(x,y) in enumerate(zip(a,b)) if x!=y),min(len(a),len(b)))
            av=a[i].split() if i<len(a) else [];bv=b[i].split() if i<len(b) else []
            j=next((j for j,(x,y) in enumerate(zip(av,bv)) if x!=y),min(len(av),len(bv)))
            entry["first_difference"]={"line":i,"token":j,"native":[v.decode() for v in av[j:j+1]],
                                       "reference":[v.decode() for v in bv[j:j+1]]}
            save();raise RuntimeError("Wiener frame mismatch: "+src.name+" "+str(entry["first_difference"]))
        entry["status"]="EXACT";result["files"]+=1
        for k in ("samples","stripes","filtered_samples","changed_samples"):result[k]+=entry[k]
        result["active_files"]+=bool(stripes);result["inactive_files"]+=not stripes
        result["changed_files"]+=bool(entry["changed_samples"]);result["unchanged_files"]+=not entry["changed_samples"]
        result["sgr_deferred_files"]+=bool(sgr)
        result["plane_changed"]=[a+b for a,b in zip(result["plane_changed"],plane_changed)]
        depths.add(d);layouts.add((mono,sx,sy));save()
        print("Native integrated Wiener",src.name,"EXACT",entry["samples"],entry["changed_samples"],flush=True)
    result.update(depths=sorted(depths),layouts=[list(v) for v in sorted(layouts)])
    m=manifest["real_restoration_map"];t=manifest["wiener_extended_targets"]
    require(result["files"]==result["corpus"] and result["samples"]==manifest["real_prefilter_frames"]["visible_samples"]+
            sum(r["width"]*r["height"] for r in targets) and result["stripes"]==m["stripes"]+t["stripes"] and
            result["filtered_samples"]==m["samples"]+t["center_samples"] and
            result["active_files"]==m["wiener_files"]+t["files"] and result["inactive_files"]==51-m["wiener_files"] and
            result["full_oracle_files"]+result["sgr_deferred_files"]==result["files"] and
            result["changed_samples"]>0 and result["changed_files"]>0 and result["unchanged_files"]>0 and
            all(v>0 for v in result["plane_changed"]) and depths=={8,10,12} and len(layouts)==4,
            "Wiener frame exact coverage")
    result["status"]="PASS"
    print("Strict integrated Wiener frame qualification PASS",json.dumps({k:v for k,v in result.items() if k!="rows"},sort_keys=True),flush=True)
    return result


def real_sgr_frames(build,root,fixtures,exe,manifest,rows,report,save):
    # Independently decode full YUV and CDEF-only YUV, then project only
    # verified SGR-owned regions into the latter. This tests the entire
    # SGR-only raster without using the native kernel as its own oracle.
    targets=manifest["wiener_extended_targets"]["rows"]+manifest["sgr_extended_targets"]["rows"]
    pf={r["file"]:r for r in manifest["real_prefilter_frames"]["rows"]}
    cf={r["file"]:r for r in manifest["real_cdef_frames"]["rows"]}
    old={r["file"]:r for r in manifest["real_sgr_map"]["rows"]}
    result={"status":"MISMATCH","corpus":len(rows)+len(targets),"files":0,
            "samples":0,"units":0,"stripes":0,"filtered_samples":0,"changed_samples":0,
            "active_files":0,"inactive_files":0,"changed_files":0,"unchanged_files":0,
            "full_oracle_files":0,"wiener_deferred_files":0,"mixed_files":0,
            "plane_changed":[0,0,0],"depths":[],"layouts":[],"active_depths":[],"rows":[]}
    report["real_sgr_frames"]=result
    require(len(rows)==len(pf)==len(cf)==51 and len(old)==manifest["real_sgr_map"]["files"] and
            len({r["file"] for r in [*rows,*targets]})==result["corpus"],"SGR frame corpus")
    depths=set();layouts=set();active_depths=set()
    for row in [*rows,*targets]:
        src=fixtures/row["file"];stem=root/src.stem;target=src.name not in pf
        pre=row if target else pf[src.name]
        coded=src.read_bytes();raw=stem.with_suffix(".reference.txt").read_bytes()
        require(digest(coded)==row["sha256"] and
                digest(raw)==row["reference_trace_sha256" if target else "reference_sha256"],
                "SGR frame fixture identity")
        rm=restoration_map_records(raw);sm=sgr_map_records(raw)
        sh=wiener_halo_records(raw,marker="SH")
        units={k[1:] for k in sm if k[0]=="SU"}
        sgr={k[1:]:v for k,v in sm.items() if k[0]=="RS"}
        wiener={k[1:]:v for k,v in rm.items() if k[0]=="RW"}
        require(units=={k[1:] for k,v in rm.items() if k[0]=="RU" and v[3]==2} and
                bool(units)==bool(sgr) and sh.keys()==sgr.keys() and
                all(v[:6]==sgr[k][:6] for k,v in sh.items()),"SGR frame map identity")
        previous=old.get(src.name,row)
        require(previous["status"]=="EXACT" and previous["units"]==len(units) and
                previous["stripes"]==len(sgr),"SGR frame previous qualification")
        w,h,fmt=pre["width"],pre["height"],pre["format"]
        d=12 if fmt.endswith("12le") else 10 if fmt.endswith("10le") else 8
        mono,sx,sy={"gray":(1,0,0),"yuv420p":(0,1,1),"yuv422p":(0,1,0),"yuv444p":(0,0,0)}[fmt[:-4] if d!=8 else fmt]
        obu=stem.with_suffix(".sgr-frame.obu");ivf=stem.with_suffix(".sgr-frame.ivf")
        basepath=stem.with_suffix(".sgr-base.yuv");fullpath=stem.with_suffix(".sgr-full.yuv")
        run([build/"avif_container_probe",src,obu]);payload=obu.read_bytes()
        require(digest(payload)==row["obu_sha256"],"SGR frame OBU identity")
        ivf.write_bytes(struct.pack("<4sHH4sHHIIII",b"DKIF",0,32,b"AV01",w,h,1,1,1,0)+
                        struct.pack("<IQ",len(payload),0)+payload)
        try:
            common=[exe,"--threads","1","--framedelay","1","--demuxer","ivf","--muxer","yuv","--filmgrain","0"]
            run(common+["--inloopfilters","norestoration","-i",ivf,"-o",basepath],timeout=90)
            run(common+["-i",ivf,"-o",fullpath],timeout=90)
            before,base=deblocked_reference(basepath.read_bytes(),w,h,d,mono,sx,sy)
            full,final=deblocked_reference(fullpath.read_bytes(),w,h,d,mono,sx,sy)
            if not target:require(digest(before)==cf[src.name]["reference_sha256"],"SGR CDEF baseline identity")
            sizes=[((w+(sx if p else 0))>>(sx if p else 0),
                    (h+(sy if p else 0))>>(sy if p else 0)) for p in range(1 if mono else 3)]
            offsets=[sum(a*b for a,b in sizes[:p]) for p in range(len(sizes))]
            ownership=bytearray(len(base));after=base.copy();plane_changed=[0,0,0]
            for kind,regions in ((1,wiener),(2,sgr)):
                for p,y,x,sw,hh,e,*_ in regions.values():
                    require(0<=p<len(sizes),"SGR frame plane")
                    pw,ph=sizes[p]
                    require(min(x,y)>=0 and sw>0 and hh>0 and x+sw<=pw and y+hh<=ph,"SGR frame stripe bounds")
                    for j in range(hh):
                        for i in range(sw):
                            k=offsets[p]+(y+j)*pw+x+i
                            require(not ownership[k],"SGR frame overlapping restoration ownership")
                            ownership[k]=kind
                            if kind==2:
                                after[k]=final[k];plane_changed[p]+=after[k]!=base[k]
            require(all(a==b for a,b,t in zip(base,final,ownership) if not t),"SGR NONE region changed in oracle")
            packed=bytes(after) if d==8 else struct.pack("<"+"H"*len(after),*after)
            expected,_=deblocked_reference(packed,w,h,d,mono,sx,sy)
            if not wiener:require(expected==full,"SGR independent full YUV mismatch")
            native=run([build/"av1_residual_trace_probe",obu,"--sgr-frame"],timeout=90,check=False)
            stem.with_suffix(".sgr-frame-reference.txt").write_bytes(expected)
            stem.with_suffix(".sgr-frame-native.txt").write_bytes(native.stdout)
            stem.with_suffix(".sgr-frame-error.txt").write_bytes(native.stderr)
            entry={"file":src.name,"sha256":row["sha256"],"obu_sha256":row["obu_sha256"],"status":"MISMATCH",
                   "exit":native.returncode,"samples":len(after),"units":len(units),"stripes":len(sgr),
                   "filtered_samples":ownership.count(2),"changed_samples":sum(plane_changed),
                   "plane_changed":plane_changed,"wiener_stripes":len(wiener),"depth":d,
                   "native_sha256":digest(native.stdout),"reference_sha256":digest(expected),
                   "cdef_sha256":digest(before),"full_sha256":digest(full),
                   "error":native.stderr.decode(errors="replace")[-2000:]}
            result["rows"].append(entry);save()
            require(native.returncode==0,"native SGR frame failed: "+src.name+" "+entry["error"])
            if native.stdout!=expected:
                aa=native.stdout.splitlines();bb=expected.splitlines()
                i=next((i for i,(a,b) in enumerate(zip(aa,bb)) if a!=b),min(len(aa),len(bb)))
                av=aa[i].split() if i<len(aa) else [];bv=bb[i].split() if i<len(bb) else []
                j=next((j for j,(a,b) in enumerate(zip(av,bv)) if a!=b),min(len(av),len(bv)))
                entry["first_difference"]={"line":i,"token":j,"native":[v.decode() for v in av[j:j+1]],
                                           "reference":[v.decode() for v in bv[j:j+1]]}
                save();raise RuntimeError("SGR frame mismatch: "+src.name+" "+str(entry["first_difference"]))
            require(src.read_bytes()==coded,"SGR frame source modified")
            entry["status"]="EXACT";result["files"]+=1
            for key in ("samples","units","stripes","filtered_samples","changed_samples"):result[key]+=entry[key]
            result["active_files"]+=bool(sgr);result["inactive_files"]+=not sgr
            result["changed_files"]+=bool(entry["changed_samples"]);result["unchanged_files"]+=not entry["changed_samples"]
            result["full_oracle_files"]+=not wiener;result["wiener_deferred_files"]+=bool(wiener)
            result["mixed_files"]+=bool(wiener and sgr)
            result["plane_changed"]=[a+b for a,b in zip(result["plane_changed"],plane_changed)]
            depths.add(d);layouts.add((mono,sx,sy))
            if sgr:active_depths.add(d)
            save()
            print("Native integrated SGR",src.name,"EXACT",entry["samples"],entry["changed_samples"],flush=True)
        finally:
            for p in (obu,ivf,basepath,fullpath):p.unlink(missing_ok=True)
    result.update(depths=sorted(depths),layouts=[list(v) for v in sorted(layouts)],active_depths=sorted(active_depths))
    m=manifest["real_sgr_map"];t=manifest["sgr_extended_targets"]
    require(result["files"]==result["corpus"]==m["files"]+t["files"] and
            result["units"]==m["units"]+t["units"] and result["stripes"]==m["stripes"]+t["stripes"] and
            result["filtered_samples"]==m["samples"]+t["center_samples"] and
            result["active_files"]==m["active_files"]+t["files"] and result["inactive_files"]==m["inactive_files"] and
            result["full_oracle_files"]+result["wiener_deferred_files"]==result["files"] and
            result["changed_samples"]>0 and result["changed_files"]>0 and result["unchanged_files"]>0 and
            all(v>0 for v in result["plane_changed"]) and depths==active_depths=={8,10,12} and len(layouts)==4,
            "SGR integrated frame coverage")
    result["status"]="PASS"
    print("Strict integrated SGR frame qualification PASS",json.dumps({k:v for k,v in result.items() if k!="rows"},sort_keys=True),flush=True)
    return result


def real_restored_frames(build,root,fixtures,exe,manifest,rows,report,save):
    targets=manifest["wiener_extended_targets"]["rows"]+manifest["sgr_extended_targets"]["rows"]
    pf={r["file"]:r for r in manifest["real_prefilter_frames"]["rows"]}
    sg={r["file"]:r for r in manifest["real_sgr_frames"]["rows"]}
    wi={r["file"]:r for r in manifest["real_wiener_frames"]["rows"]}
    allrows=[*rows,*targets]
    result={"status":"MISMATCH","corpus":len(allrows),"files":0,"samples":0,
            "wiener_stripes":0,"sgr_stripes":0,"wiener_samples":0,"sgr_samples":0,
            "wiener_changed":0,"sgr_changed":0,"changed_samples":0,
            "active_files":0,"inactive_files":0,"changed_files":0,"unchanged_files":0,
            "mixed_files":0,"wiener_only_files":0,"sgr_only_files":0,
            "plane_changed":[0,0,0],"depths":[],"layouts":[],"rows":[]}
    report["real_restored_frames"]=result
    require(len(allrows)==len(sg)==len({r["file"] for r in allrows}) and len(pf)==51,
            "full restoration corpus")
    depths=set();layouts=set()
    for row in allrows:
        src=fixtures/row["file"];stem=root/src.stem;target=src.name not in pf
        pre=row if target else pf[src.name];prior=sg[src.name]
        coded=src.read_bytes();raw=stem.with_suffix(".reference.txt").read_bytes()
        require(prior["status"]=="EXACT" and prior["sha256"]==row["sha256"]==digest(coded) and
                digest(raw)==row["reference_trace_sha256" if target else "reference_sha256"],
                "full restoration fixture identity")
        rm=restoration_map_records(raw);sm=sgr_map_records(raw)
        wiener={k[1:]:v for k,v in rm.items() if k[0]=="RW"}
        sgr={k[1:]:v for k,v in sm.items() if k[0]=="RS"}
        require(len(wiener)==prior["wiener_stripes"] and len(sgr)==prior["stripes"],
                "full restoration prior map identity")
        w,h,fmt=pre["width"],pre["height"],pre["format"]
        d=12 if fmt.endswith("12le") else 10 if fmt.endswith("10le") else 8
        mono,sx,sy={"gray":(1,0,0),"yuv420p":(0,1,1),"yuv422p":(0,1,0),"yuv444p":(0,0,0)}[fmt[:-4] if d!=8 else fmt]
        obu=stem.with_suffix(".restored-frame.obu");ivf=stem.with_suffix(".restored-frame.ivf")
        basepath=stem.with_suffix(".restored-base.yuv");fullpath=stem.with_suffix(".restored-full.yuv")
        run([build/"avif_container_probe",src,obu]);payload=obu.read_bytes()
        require(digest(payload)==row["obu_sha256"]==prior["obu_sha256"],"full restoration OBU identity")
        ivf.write_bytes(struct.pack("<4sHH4sHHIIII",b"DKIF",0,32,b"AV01",w,h,1,1,1,0)+
                        struct.pack("<IQ",len(payload),0)+payload)
        try:
            common=[exe,"--threads","1","--framedelay","1","--demuxer","ivf","--muxer","yuv","--filmgrain","0"]
            run(common+["--inloopfilters","norestoration","-i",ivf,"-o",basepath],timeout=90)
            run(common+["-i",ivf,"-o",fullpath],timeout=90)
            before,base=deblocked_reference(basepath.read_bytes(),w,h,d,mono,sx,sy)
            expected,final=deblocked_reference(fullpath.read_bytes(),w,h,d,mono,sx,sy)
            require(digest(before)==prior["cdef_sha256"] and digest(expected)==prior["full_sha256"] and
                    len(final)==prior["samples"],"full restoration independent YUV identity")
            sizes=[((w+(sx if p else 0))>>(sx if p else 0),
                    (h+(sy if p else 0))>>(sy if p else 0)) for p in range(1 if mono else 3)]
            offsets=[sum(a*b for a,b in sizes[:p]) for p in range(len(sizes))]
            ownership=bytearray(len(base));changed=[0,0,0];plane_changed=[0,0,0]
            for kind,regions in ((1,wiener),(2,sgr)):
                for p,y,x,sw,hh,e,*_ in regions.values():
                    require(0<=p<len(sizes),"full restoration plane")
                    pw,ph=sizes[p]
                    require(min(x,y)>=0 and sw>0 and hh>0 and x+sw<=pw and y+hh<=ph,"full restoration stripe bounds")
                    for j in range(hh):
                        for i in range(sw):
                            k=offsets[p]+(y+j)*pw+x+i
                            require(not ownership[k],"full restoration ownership overlap")
                            ownership[k]=kind
                            changed[kind]+=base[k]!=final[k]
                            plane_changed[p]+=base[k]!=final[k]
            require(all(a==b for a,b,t in zip(base,final,ownership) if not t),"full restoration NONE changed")
            require(ownership.count(2)==prior["filtered_samples"] and changed[2]==prior["changed_samples"],
                    "full restoration SGR count identity")
            if src.name in wi:
                prev=wi[src.name]
                require(prev["status"]=="EXACT" and ownership.count(1)==prev["filtered_samples"] and
                        changed[1]==prev["changed_samples"],"full restoration Wiener count identity")
            native=run([build/"av1_residual_trace_probe",obu,"--restored-frame"],timeout=90,check=False)
            stem.with_suffix(".restored-frame-reference.txt").write_bytes(expected)
            stem.with_suffix(".restored-frame-native.txt").write_bytes(native.stdout)
            stem.with_suffix(".restored-frame-error.txt").write_bytes(native.stderr)
            entry={"file":src.name,"sha256":row["sha256"],"obu_sha256":row["obu_sha256"],"status":"MISMATCH",
                   "exit":native.returncode,"samples":len(final),"wiener_stripes":len(wiener),"sgr_stripes":len(sgr),
                   "wiener_samples":ownership.count(1),"sgr_samples":ownership.count(2),
                   "wiener_changed":changed[1],"sgr_changed":changed[2],"changed_samples":sum(changed),
                   "plane_changed":plane_changed,"depth":d,
                   "native_sha256":digest(native.stdout),"reference_sha256":digest(expected),
                   "cdef_sha256":digest(before),"error":native.stderr.decode(errors="replace")[-2000:]}
            result["rows"].append(entry);save()
            require(native.returncode==0,"native full restoration failed: "+src.name+" "+entry["error"])
            if native.stdout!=expected:
                aa=native.stdout.splitlines();bb=expected.splitlines()
                i=next((i for i,(a,b) in enumerate(zip(aa,bb)) if a!=b),min(len(aa),len(bb)))
                av=aa[i].split() if i<len(aa) else [];bv=bb[i].split() if i<len(bb) else []
                j=next((j for j,(a,b) in enumerate(zip(av,bv)) if a!=b),min(len(av),len(bv)))
                entry["first_difference"]={"line":i,"token":j,"native":[v.decode() for v in av[j:j+1]],
                                           "reference":[v.decode() for v in bv[j:j+1]]}
                save();raise RuntimeError("full restoration mismatch: "+src.name+" "+str(entry["first_difference"]))
            require(src.read_bytes()==coded,"full restoration source modified")
            entry["status"]="EXACT";result["files"]+=1
            for key in ("samples","wiener_stripes","sgr_stripes","wiener_samples","sgr_samples",
                        "wiener_changed","sgr_changed","changed_samples"):result[key]+=entry[key]
            result["active_files"]+=bool(wiener or sgr);result["inactive_files"]+=not(wiener or sgr)
            result["mixed_files"]+=bool(wiener and sgr)
            result["wiener_only_files"]+=bool(wiener and not sgr);result["sgr_only_files"]+=bool(sgr and not wiener)
            result["changed_files"]+=bool(entry["changed_samples"]);result["unchanged_files"]+=not entry["changed_samples"]
            result["plane_changed"]=[a+b for a,b in zip(result["plane_changed"],plane_changed)]
            depths.add(d);layouts.add((mono,sx,sy));save()
            print("Native full restoration",src.name,"EXACT",entry["samples"],entry["wiener_changed"],entry["sgr_changed"],flush=True)
        finally:
            for p in (obu,ivf,basepath,fullpath):p.unlink(missing_ok=True)
    result.update(depths=sorted(depths),layouts=[list(v) for v in sorted(layouts)])
    s=manifest["real_sgr_frames"];w=manifest["real_wiener_frames"]
    require(result["files"]==result["corpus"]==s["files"] and result["samples"]==s["samples"] and
            result["sgr_stripes"]==s["stripes"] and result["sgr_samples"]==s["filtered_samples"] and
            result["sgr_changed"]==s["changed_samples"] and result["wiener_stripes"]>=w["stripes"] and
            result["wiener_samples"]>=w["filtered_samples"] and result["wiener_changed"]>=w["changed_samples"] and
            result["mixed_files"]==s["mixed_files"]>0 and result["wiener_only_files"]>0 and result["sgr_only_files"]>0 and
            result["active_files"]+result["inactive_files"]==result["files"] and
            result["changed_files"]+result["unchanged_files"]==result["files"] and
            result["inactive_files"]>0 and result["changed_samples"]==result["wiener_changed"]+result["sgr_changed"] and
            all(v>0 for v in result["plane_changed"]) and depths=={8,10,12} and len(layouts)==4,
            "full restoration coverage")
    result["status"]="PASS"
    print("Strict full restoration frame qualification PASS",json.dumps({k:v for k,v in result.items() if k!="rows"},sort_keys=True),flush=True)
    return result


def real_native_rasters(build,root,fixtures,manifest,rows,report,save):
    ff,_,env=screen_tools(build,manifest["revision"])
    targets=manifest["wiener_extended_targets"]["rows"]+manifest["sgr_extended_targets"]["rows"]
    prior={r["file"]:r for r in manifest["real_restored_frames"]["rows"]}
    pf={r["file"]:r for r in manifest["real_prefilter_frames"]["rows"]}
    headers={r["file"]:r for r in manifest["positive"]}
    allrows=[*rows,*targets]
    result={"status":"MISMATCH","corpus":len(allrows),"files":0,"samples":0,
            "display_files":0,"grain_reference_files":0,"dual_oracle_files":0,"independent_headers":0,"rows":[]}
    report["real_native_rasters"]=result
    require(len(allrows)==len(prior)==len({r["file"] for r in allrows}),"native raster corpus")
    for row in allrows:
        src=fixtures/row["file"];stem=root/src.stem;old=prior[src.name];pre=pf.get(src.name,row)
        coded=src.read_bytes()
        require(old["status"]=="EXACT" and digest(coded)==row["sha256"]==old["sha256"],"native raster fixture identity")
        w,h,fmt=pre["width"],pre["height"],pre["format"]
        d=12 if fmt.endswith("12le") else 10 if fmt.endswith("10le") else 8
        mono,sx,sy={"gray":(1,0,0),"yuv420p":(0,1,1),"yuv422p":(0,1,0),"yuv444p":(0,0,0)}[fmt[:-4] if d!=8 else fmt]
        obu=stem.with_suffix(".native-raster.obu")
        run([build/"avif_container_probe",src,obu])
        try:
            require(digest(obu.read_bytes())==row["obu_sha256"]==old["obu_sha256"],"native raster OBU identity")
            seq=json.loads(run([build/"av1_sequence_probe",obu]).stdout)
            frame=json.loads(run([build/"av1_frame_prefix_probe",obu]).stdout)
            grain=json.loads(run([build/"av1_grain_header_probe",obu]).stdout)
            require((seq["depth"],seq["mono"])==(d,mono) and
                    (mono or (seq["sx"],seq["sy"])==(sx,sy)) and
                    (frame["width"],frame["height"])==(w,h) and not frame["use_superres"],"native raster header identity")
            if src.name in headers:
                ref=headers[src.name]
                require(seq==ref["sequence_expected"] and frame==ref["frame_prefix_expected"] and grain==ref["grain_expected"],
                        "native raster independent header identity")
                result["independent_headers"]+=1
            active=bool(grain["apply"])
            # The full restored reference from the prior gate was directly
            # decoded by pinned dav1d with film grain disabled.
            expected=stem.with_suffix(".restored-frame-reference.txt").read_bytes()
            require(digest(expected)==old["reference_sha256"],"native raster prior oracle identity")
            nr="NR "+" ".join(map(str,[int(active),seq["profile"],seq["primaries"],seq["transfer"],seq["matrix"],
                                        seq["full_range"],seq["chroma_position"],frame["render_width"],frame["render_height"]]))+"\n"
            expected=nr.encode("ascii")+expected
            mode="--native-raster-ungrained" if active else "--native-raster"
            native=run([build/"av1_residual_trace_probe",obu,mode],timeout=90,check=False)
            stem.with_suffix(".native-raster-reference.txt").write_bytes(expected)
            stem.with_suffix(".native-raster-native.txt").write_bytes(native.stdout)
            stem.with_suffix(".native-raster-error.txt").write_bytes(native.stderr)
            entry={"file":src.name,"sha256":row["sha256"],"obu_sha256":row["obu_sha256"],"status":"MISMATCH",
                   "exit":native.returncode,"samples":old["samples"],"grain_pending":active,"mode":mode,
                   "native_sha256":digest(native.stdout),"reference_sha256":digest(expected),"strict_exit":0,
                   "dual_oracle":False,"independent_header":src.name in headers,
                   "error":native.stderr.decode(errors="replace")[-2000:]}
            result["rows"].append(entry);save()
            require(native.returncode==0 and native.stdout==expected,"native raster exact mismatch: "+src.name)
            if active:
                # Full grain-on display is now a separate mandatory dual-oracle
                # gate below; retain the exact pre-grain check here.
                result["grain_reference_files"]+=1
            else:
                # No active grain: a second independent decoder must
                # match the complete dav1d raster, not just native hashes.
                raw=run([ff,"-v","error","-xerror","-err_detect","explode","-c:v","libaom-av1",
                         "-i",src,"-frames:v","1","-pix_fmt",fmt,"-f","rawvideo","-"],env=env,timeout=90).stdout
                aom,_=deblocked_reference(raw,w,h,d,mono,sx,sy)
                entry["libaom_sha256"]=digest(aom)
                require(digest(aom)==old["reference_sha256"],"native raster independent libaom disagreement: "+src.name)
                entry["dual_oracle"]=True;result["dual_oracle_files"]+=1;result["display_files"]+=1
            require(src.read_bytes()==coded,"native raster source modified")
            entry["status"]="EXACT";result["files"]+=1;result["samples"]+=entry["samples"];save()
            print("Native compact raster",src.name,"EXACT",entry["samples"],mode,flush=True)
        finally:
            obu.unlink(missing_ok=True)
    require(result["files"]==result["corpus"]==manifest["real_restored_frames"]["files"] and
            result["samples"]==manifest["real_restored_frames"]["samples"] and
            result["grain_reference_files"]>0 and result["display_files"]==result["dual_oracle_files"] and
            result["display_files"]+result["grain_reference_files"]==result["files"] and result["independent_headers"]==len(headers),
            "native raster coverage")
    result["status"]="PASS"
    print("Strict native compact raster qualification PASS",json.dumps({k:v for k,v in result.items() if k!="rows"},sort_keys=True),flush=True)
    return result

def real_prefilter_frames(build,root,fixtures,manifest,rows,report,save):
    _,fp,env=screen_tools(build,manifest["revision"])
    result={"status":"MISMATCH","corpus":len(rows),"files":0,"samples":0,
            "visible_samples":0,"padding_samples":0,"odd_dimensions":0,
            "multi_tile":0,"depths":[],"layouts":[],"rows":[]}
    report["real_prefilter_frames"]=result
    require(len(rows)>=51 and len({reconstruction_identity(row) for row in rows})==len(rows),
            "prefilter corpus extent")
    depths=set();layouts=set()
    for row in rows:
        src=fixtures/row["file"];stem=root/src.stem
        raw=stem.with_suffix(".reference.txt").read_bytes()
        require(digest(raw)==row["reference_sha256"] and digest(src.read_bytes())==row["sha256"],
                "prefilter original fixture identity")
        info=json.loads(run([fp,"-v","error","-select_streams","v:0","-show_streams","-of","json",src],env=env).stdout)
        require(len(info["streams"])==1,"prefilter independent stream")
        st=info["streams"][0];fmt=st["pix_fmt"]
        formats={"gray":(1,0,0),"yuv420p":(0,1,1),"yuv422p":(0,1,0),"yuv444p":(0,0,0)}
        d=12 if fmt.endswith("12le") else 10 if fmt.endswith("10le") else 8
        base=fmt[:-4] if d!=8 else fmt
        require(st["codec_name"]=="av1" and base in formats,"prefilter independent pixel format")
        mono,sx,sy=formats[base];w,h=st["width"],st["height"]
        expected,total,visible=prefilter_reference(reconstruction_records(raw),w,h,d,mono,sx,sy)
        obu=stem.with_suffix(".prefilter.obu")
        run([build/"avif_container_probe",src,obu])
        require(digest(obu.read_bytes())==row["obu_sha256"],"prefilter OBU identity")
        native=run([build/"av1_residual_trace_probe",obu,"--prefilter-frame"],timeout=90,check=False)
        obu.unlink()
        stem.with_suffix(".prefilter-reference.txt").write_bytes(expected)
        stem.with_suffix(".prefilter-native.txt").write_bytes(native.stdout)
        stem.with_suffix(".prefilter-error.txt").write_bytes(native.stderr)
        entry={"file":src.name,"sha256":row["sha256"],"obu_sha256":row["obu_sha256"],
               "status":"MISMATCH","exit":native.returncode,"width":w,"height":h,"format":fmt,
               "samples":total,"visible_samples":visible,"padding_samples":total-visible,
               "native_sha256":digest(native.stdout),"reference_sha256":digest(expected),
               "error":native.stderr.decode(errors="replace")[-2000:]}
        result["rows"].append(entry);save()
        require(native.returncode==0,"native prefilter frame failed: "+src.name+" "+entry["error"])
        if native.stdout!=expected:
            a=native.stdout.splitlines();b=expected.splitlines()
            i=next((i for i,(x,y) in enumerate(zip(a,b)) if x!=y),min(len(a),len(b)))
            entry["first_difference"]={"line":i,"native":a[i:i+1][0][:160].decode(errors="replace") if i<len(a) else "",
                                       "reference":b[i:i+1][0][:160].decode(errors="replace") if i<len(b) else ""}
            save()
            raise RuntimeError("native prefilter frame mismatch: "+src.name+" "+str(entry["first_difference"]))
        entry["status"]="EXACT";result["files"]+=1;result["samples"]+=total
        result["visible_samples"]+=visible;result["padding_samples"]+=total-visible
        result["odd_dimensions"]+=bool(w%2 or h%2)
        result["multi_tile"]+=row["coverage"]["tiles"]>1
        depths.add(d);layouts.add((mono,sx,sy));save()
        print("Native complete prefilter frame",src.name,"EXACT",w,h,total,visible,flush=True)
    result.update(depths=sorted(depths),layouts=[list(x) for x in sorted(layouts)])
    require(result["files"]==len(rows) and depths=={8,10,12} and len(layouts)==4 and
            result["odd_dimensions"]>0 and result["multi_tile"]>=4 and result["padding_samples"]>0,
            "prefilter full-frame coverage")
    result["status"]="PASS"
    print("Strict complete prefilter frame qualification PASS",json.dumps({k:v for k,v in result.items() if k!="rows"},sort_keys=True),flush=True)
    return result

def real_palette_prediction(root,rows,report,save):
    result={"status":"MISMATCH","corpus":len(rows),"files":0,"blocks":0,"samples":0,
            "visible_samples":0,"padded_samples":0,"tx":0}
    planes,depths,sizes=set(),set(),set()
    report["real_palette_prediction"]=result
    for row in rows:
        stem=root/Path(row["file"]).stem
        native=stem.with_suffix(".native.txt").read_bytes()
        reference=stem.with_suffix(".reference.txt").read_bytes()
        require(digest(native)==row["native_sha256"] and digest(reference)==row["reference_sha256"],
                "palette prediction trace identity")
        a,b=palette_pixel_records(native),palette_pixel_records(reference)
        colors,maps=palettes(reference)
        require(a.keys()==b.keys()==colors.keys(),"palette predictor block coverage: "+row["file"])
        result["files"]+=bool(b)
        coverage={}
        for key,v in b.items():
            p,r,c=key
            d,w,h=v[:3]
            require(a[key]==v,"palette prediction pixel mismatch: "+row["file"]+" "+str(key))
            vw,vh=maps[min(p,1),r,c][:2]
            require(vw<=w and vh<=h,"palette predictor visible extent")
            coverage[key]=[vw,vh,set()]
            result["blocks"]+=1;result["samples"]+=w*h
            result["visible_samples"]+=vw*vh;result["padded_samples"]+=w*h-vw*vh
            planes.add(p);depths.add(d);sizes.add(colors[key][0])
        for line in native.decode("ascii").splitlines():
            if not line.startswith("PT "):continue
            p,r,c,x,y,w,h,vw,vh=map(int,line.split()[1:])
            key=(p,r,c)
            require(key in coverage,"palette TX without block")
            bw,bh,seen=coverage[key]
            _,nw,nh=b[key][:3]
            require(x>=0 and y>=0 and x<bw and y<bh and (w,h) in ITX_DIMS and
                    x+w<=nw and y+h<=nh and vw==min(w,bw-x) and vh==min(h,bh-y),
                    "palette TX geometry")
            region={(xx,yy) for yy in range(y,y+vh) for xx in range(x,x+vw)}
            require(not (region&seen),"overlapping palette TX")
            seen.update(region);result["tx"]+=1
        require(all(len(seen)==vw*vh for vw,vh,seen in coverage.values()),"palette TX visible coverage")
        save()
    result.update(planes=sorted(planes),depths=sorted(depths),palette_sizes=sorted(sizes))
    save()
    print("Real palette prediction coverage observed",json.dumps(result,sort_keys=True),flush=True)
    require(len(rows)==50 and result["files"]>0 and result["blocks"]>0 and
            result["samples"]>=result["visible_samples"]>0 and result["tx"]>0 and
            result["planes"]==[0,1,2],"real palette prediction coverage")
    result["status"]="PASS"
    print("Strict real palette prediction PASS",json.dumps(result,sort_keys=True),flush=True)
    return result

def trace(raw, reference=False, kind="TX"):
    rows = []
    for line in raw.decode("ascii").splitlines():
        if line.startswith(("PAL ", "MAP ", "PP ", "PT ", "BLOCK ", "EDGE ", "PE ", "FI ", "FR ", "CF ", "CR ", "IB ", "IL ", "IS ", "IP ", "PX ", "LF ", "CM ", "CA ", "RU ", "RW ", "RH ", "RO ", "SU ", "RS ", "SH ", "R4 ", "R8 ", "R16 ", "R32 ", "R64 ")):
            continue
        if line.startswith(("TX ", "DQ ")) and not line.startswith(kind + " "):
            continue
        if not line.startswith(kind + " "):
            if reference:
                raise RuntimeError("unexpected reference stdout: " + line[:120])
            require(line.startswith(("TILE ", "LEAF ", "END ")) or line == "DONE", "native trace format")
            continue
        vals = list(map(int, line.split()[1:]))
        require(len(vals) >= 7, "trace header")
        p, r, c, w, h, t, eob = vals[:7]
        require(0 <= p <= 2 and r >= 0 and c >= 0 and w in (4,8,16,32,64) and h in (4,8,16,32,64)
                and 0 <= t <= 15 and 0 <= eob <= min(w,32)*min(h,32), "trace bounds")
        require(len(vals) == 7 + min(w,32)*min(h,32), "coefficient extent")
        lo, hi = (-524288, 524287) if kind == "DQ" else (-1048575, 1048575)
        require(all(lo <= v <= hi for v in vals[7:]), "coefficient magnitude")
        rows.append(vals)
    return rows

def compare(native, reference):
    def keyed(rows):
        out = {}
        for v in rows:
            k = tuple(v[:3])
            require(k not in out, "duplicate transform location: " + str(k))
            out[k] = v
        return out
    a, b = keyed(native), keyed(reference)
    match = sum(b.get(k) == v for k, v in a.items())
    first = None
    for k, v in a.items():
        want = b.get(k)
        if want != v:
            first = {"location": k, "native_header": v[:7], "reference_header": want[:7] if want else None}
            if want and v[:7] == want[:7]:
                i = next(i for i, (x,y) in enumerate(zip(v[7:],want[7:])) if x != y)
                first.update({"coefficient_index": i, "native": v[7+i], "reference": want[7+i]})
            break
    if first is None and len(a) != len(b):
        k = next(k for k in b if k not in a)
        first = {"location": k, "native_header": None, "reference_header": b[k][:7]}
    return {"native_transforms": len(a), "reference_transforms": len(b), "exact": match,
            "first_difference": first, "native_only": len(a.keys()-b.keys()),
            "reference_only": len(b.keys()-a.keys())}

def dequant_compare(native, reference):
    n, r = trace(native, kind="DQ"), trace(reference, True, "DQ")
    for raw, dq, is_ref in ((native,n,False),(reference,r,True)):
        signed = trace(raw, is_ref)
        require([v[:7] for v in signed] == [v[:7] for v in dq],
                "missing, extra or reordered dequant transform")
    result = compare(n,r)
    result["coefficient_slots"] = sum(len(v)-7 for v in r)
    result["nonzero"] = sum(x != 0 for v in r for x in v[7:])
    return result

def inverse4_records(raw):
    # Pinned one-thread/one-frame-delay decoder emits DQ before the actual
    # transform; insist on one R4 for each coded 4x4 and no orphan markers.
    rows = []
    pending = None
    zero = 0
    for line in raw.decode("ascii").splitlines():
        if line.startswith("DQ "):
            require(pending is None,"missing 4x4 inverse output before next DQ")
            v = list(map(int,line.split()[1:]))
            if v[3:5] == [4,4]:
                if v[6]:
                    pending = v[:7]
                else:
                    require(not any(v[7:]),"nonzero DQ in all-zero transform")
                    zero += 1
        elif line.startswith("R4 "):
            v = list(map(int,line.split()[1:]))
            require(pending is not None and len(v)==17 and v[0] in (0,1),
                    "orphan or malformed 4x4 inverse output")
            require(not v[0] or pending[5]==0,"lossless transform type")
            require(all(-4194304 <= x <= 4194304 for x in v[1:]),
                    "4x4 residual range")
            rows.append(pending+v)
            pending = None
    require(pending is None,"missing final 4x4 inverse output")
    return rows,zero

def inverse4_compare(native,reference):
    a,za = inverse4_records(native)
    b,zb = inverse4_records(reference)
    require(za==zb,"all-zero 4x4 count mismatch")
    result = compare(a,b)
    result.update({"all_zero":zb,"samples":16*len(b),
                   "nonzero":sum(x!=0 for v in b for x in v[8:]),
                   "lossless":sum(v[7] for v in b),
                   "types":sorted({v[5] for v in b if not v[7]}),
                   "planes":sorted({v[0] for v in b})})
    return result

def inverse8_records(raw):
    rows,zero=[],0
    pending=None
    for line in raw.decode("ascii").splitlines():
        if line.startswith("DQ "):
            require(pending is None,"missing small inverse output before next DQ")
            v=list(map(int,line.split()[1:]))
            if tuple(v[3:5]) in ((8,8),(4,8),(8,4)):
                if v[6]:
                    pending=v[:7]
                else:
                    require(not any(v[7:]),"nonzero DQ in all-zero small TX")
                    zero+=1
        elif line.startswith("R8 ") or line=="R8":
            v=list(map(int,line.split()[1:]))
            require(pending is not None and len(v)==pending[3]*pending[4],
                    "orphan or malformed small inverse output")
            require(all(-4194304 <= x <= 4194304 for x in v),"small residual range")
            rows.append(pending+v)
            pending=None
    require(pending is None,"missing final small inverse output")
    return rows,zero

def inverse8_compare(native,reference):
    a,za=inverse8_records(native)
    b,zb=inverse8_records(reference)
    require(za==zb,"all-zero small TX count mismatch")
    result=compare(a,b)
    result.update({"all_zero":zb,"samples":sum(v[3]*v[4] for v in b),
                   "nonzero":sum(x!=0 for v in b for x in v[7:]),
                   "sizes":{f"{w}x{h}":sum(v[3:5]==[w,h] for v in b)
                            for w,h in ((8,8),(4,8),(8,4))},
                   "types":sorted({v[5] for v in b}),"planes":sorted({v[0] for v in b})})
    return result

def inverse16_records(raw):
    rows,zero=[],0
    pending=None
    for line in raw.decode("ascii").splitlines():
        if line.startswith("DQ "):
            require(pending is None,"missing medium inverse output before next DQ")
            v=list(map(int,line.split()[1:]))
            if tuple(v[3:5]) in ((16,16),(8,16),(16,8),(4,16),(16,4)):
                if v[6]:
                    pending=v[:7]
                else:
                    require(not any(v[7:]),"nonzero DQ in all-zero medium TX")
                    zero+=1
        elif line.startswith("R16 ") or line=="R16":
            v=list(map(int,line.split()[1:]))
            require(pending is not None and len(v)==pending[3]*pending[4],
                    "orphan or malformed medium inverse output")
            require(all(-4194304 <= x <= 4194304 for x in v),"medium residual range")
            rows.append(pending+v)
            pending=None
    require(pending is None,"missing final medium inverse output")
    return rows,zero

def inverse16_compare(native,reference):
    a,za=inverse16_records(native)
    b,zb=inverse16_records(reference)
    require(za==zb,"all-zero medium TX count mismatch")
    result=compare(a,b)
    result.update({"all_zero":zb,"samples":sum(v[3]*v[4] for v in b),
                   "nonzero":sum(x!=0 for v in b for x in v[7:]),
                   "sizes":{f"{w}x{h}":sum(v[3:5]==[w,h] for v in b)
                            for w,h in ((16,16),(8,16),(16,8),(4,16),(16,4))},
                   "types":sorted({v[5] for v in b}),"planes":sorted({v[0] for v in b})})
    return result

def inverse32_records(raw):
    rows,zero=[],0
    pending=None
    for line in raw.decode("ascii").splitlines():
        if line.startswith("DQ "):
            require(pending is None,"missing large inverse output before next DQ")
            v=list(map(int,line.split()[1:]))
            if tuple(v[3:5]) in ((32,32),(16,32),(32,16),(8,32),(32,8)):
                if v[6]:
                    pending=v[:7]
                else:
                    require(not any(v[7:]),"nonzero DQ in all-zero large TX")
                    zero+=1
        elif line.startswith("R32 ") or line=="R32":
            v=list(map(int,line.split()[1:]))
            require(pending is not None and len(v)==pending[3]*pending[4],
                    "orphan or malformed large inverse output")
            require(all(-4194304 <= x <= 4194304 for x in v),"large residual range")
            rows.append(pending+v)
            pending=None
    require(pending is None,"missing final large inverse output")
    return rows,zero

def inverse32_compare(native,reference):
    a,za=inverse32_records(native)
    b,zb=inverse32_records(reference)
    require(za==zb,"all-zero large TX count mismatch")
    result=compare(a,b)
    result.update({"all_zero":zb,"samples":sum(v[3]*v[4] for v in b),
                   "nonzero":sum(x!=0 for v in b for x in v[7:]),
                   "sizes":{f"{w}x{h}":sum(v[3:5]==[w,h] for v in b)
                            for w,h in ((32,32),(16,32),(32,16),(8,32),(32,8))},
                   "types":sorted({v[5] for v in b}),"planes":sorted({v[0] for v in b})})
    return result

def inverse64_records(raw):
    rows,zero=[],0
    pending=None
    for line in raw.decode("ascii").splitlines():
        if line.startswith("DQ "):
            require(pending is None,"missing 64-side inverse output before next DQ")
            v=list(map(int,line.split()[1:]))
            if tuple(v[3:5]) in ((64,64),(32,64),(64,32),(16,64),(64,16)):
                if v[6]:
                    pending=v[:7]
                else:
                    require(not any(v[7:]),"nonzero DQ in all-zero 64-side TX")
                    zero+=1
        elif line.startswith("R64 ") or line=="R64":
            v=list(map(int,line.split()[1:]))
            require(pending is not None and len(v)==pending[3]*pending[4],
                    "orphan or malformed 64-side inverse output")
            require(all(-4194304 <= x <= 4194304 for x in v),"64-side residual range")
            rows.append(pending+v)
            pending=None
    require(pending is None,"missing final 64-side inverse output")
    return rows,zero

def inverse64_compare(native,reference):
    a,za=inverse64_records(native)
    b,zb=inverse64_records(reference)
    require(za==zb,"all-zero 64-side TX count mismatch")
    result=compare(a,b)
    result.update({"all_zero":zb,"samples":sum(v[3]*v[4] for v in b),
                   "nonzero":sum(x!=0 for v in b for x in v[7:]),
                   "sizes":{f"{w}x{h}":sum(v[3:5]==[w,h] for v in b)
                            for w,h in ((64,64),(32,64),(64,32),(16,64),(64,16))},
                   "types":sorted({v[5] for v in b}),"planes":sorted({v[0] for v in b})})
    return result

def native_coverage(raw, expected_tiles, complete):
    """Validate ordered native tile/leaf markers, separately from coefficient equality."""
    seen = []
    active = None
    leaves = set()
    counts = {"tiles": 0, "leaves": 0, "skipped_leaves": 0,
              "y_palettes": 0, "uv_palettes": 0,
              "later_y_palettes": 0, "later_uv_palettes": 0}
    done = False
    for line in raw.decode("ascii").splitlines():
        require(not done, "data after native DONE")
        fields = line.split()
        require(fields, "empty native trace row")
        kind = fields[0]
        if kind == "TILE":
            require(len(fields) == 2 and active is None, "tile begin")
            active = int(fields[1])
            require(active not in seen, "duplicate tile")
            seen.append(active)
            leaves = set()
        elif kind == "LEAF":
            require(active is not None and len(fields) == 8, "leaf marker")
            row, col, w, h, skip, ny, nu = map(int, fields[1:])
            require(row >= 0 and col >= 0 and w in (1,2,4,8,16,32)
                    and h in (1,2,4,8,16,32) and skip in (0,1)
                    and ny in (0,2,3,4,5,6,7,8) and nu in (0,2,3,4,5,6,7,8),
                    "leaf fields")
            require((row,col) not in leaves, "duplicate leaf")
            counts["later_y_palettes"] += bool(leaves and ny)
            counts["later_uv_palettes"] += bool(leaves and nu)
            leaves.add((row,col))
            counts["leaves"] += 1
            counts["skipped_leaves"] += skip
            counts["y_palettes"] += bool(ny)
            counts["uv_palettes"] += bool(nu)
        elif kind in ("TX", "DQ", "R4", "R8", "R16", "R32", "R64", "PAL", "MAP", "PP", "PT", "BLOCK", "EDGE", "PE", "FI", "CF"):
            require(active is not None and leaves, "transform or palette outside leaf")
        elif kind in ("IB", "IL"):
            require(active is not None and leaves and len(fields)==(15 if kind=="IB" else 16),
                    "IntraBC native marker extent or placement")
            v=list(map(int,fields[1:]))
            require(v[0] in (0,1,2) and tuple(v[1:3]) in leaves,
                    "IntraBC native marker leaf")
        elif kind == "END":
            require(active is not None and len(fields) == 5, "tile end")
            tile, n, sbs, symbols = map(int, fields[1:])
            require(tile == active and n == len(leaves) and n > 0 and sbs > 0
                    and symbols > 0, "tile end counts")
            counts["tiles"] += 1
            active = None
        elif kind == "DONE":
            require(len(fields) == 1 and active is None, "tile completion")
            done = True
        else:
            raise RuntimeError("unknown trace marker: " + kind)
    if complete:
        require(done and seen == list(range(expected_tiles))
                and counts["tiles"] == expected_tiles, "incomplete tile coverage")
    else:
        require(not done, "failed trace marked complete")
    return counts

def palettes(raw):
    colors, maps = {}, {}
    for line in raw.decode("ascii").splitlines():
        fields = line.split()
        if not fields or fields[0] not in ("PAL","MAP"):
            continue
        vals = list(map(int, fields[1:]))
        require(len(vals) >= 5, "palette record")
        p,r,c = vals[:3]
        key = (p,r,c)
        require(0 <= p <= 2 and r >= 0 and c >= 0, "palette coordinates")
        if fields[0] == "PAL":
            n, cache, used = vals[3:6]
            require(2 <= n <= 8 and 0 <= used <= min(cache,n) and cache <= 16
                    and len(vals) == 6+n and all(0 <= x <= 4095 for x in vals[6:]),
                    "palette values/cache")
            require(p != 2 or cache == used == 0, "V cache")
            require(key not in colors, "duplicate palette")
            colors[key] = vals[3:]
        else:
            w,h = vals[3:5]
            require(p < 2 and 0 < w <= 64 and 0 < h <= 64
                    and len(vals) == 5+w*h, "palette map extent")
            require(key not in maps, "duplicate palette map")
            maps[key] = vals[3:]
    require(set(maps) == {k for k in colors if k[0] < 2}, "palette map presence")
    require({(1,r,c) for p,r,c in colors if p == 2} ==
            {k for k in colors if k[0] == 1}, "UV palette presence")
    for k,v in maps.items():
        require(all(0 <= i < colors[k][0] for i in v[2:]), "palette index bounds")
    for p,r,c in colors:
        if p == 1:
            require(colors[(2,r,c)][0] == colors[(1,r,c)][0], "UV palette size")
    return colors,maps

def palette_compare(native, reference):
    a,b = palettes(native),palettes(reference)
    first = None
    for label,aa,bb in zip(("colors","indices"),a,b):
        for key in sorted(aa.keys() | bb.keys()):
            if aa.get(key) != bb.get(key):
                x,y = aa.get(key),bb.get(key)
                index = next((i for i,(v,w) in enumerate(zip(x,y)) if v!=w),None) if x is not None and y is not None else None
                first = {"kind":label,"location":key,"index":index,
                         "native":x[index] if index is not None else None,
                         "reference":y[index] if index is not None else None,
                         "native_length":len(x) if x is not None else None,
                         "reference_length":len(y) if y is not None else None}
                break
        if first is not None:
            break
    return {"exact":first is None,"first_difference":first,
            "color_records":len(b[0]),"maps":len(b[1]),
            "indices":sum(len(x)-2 for x in b[1].values()),
            "y_cache_used":sum(v[2] for k,v in b[0].items() if k[0]==0),
            "u_cache_used":sum(v[2] for k,v in b[0].items() if k[0]==1),
            "y_cache_only":sum(v[2]==v[0] for k,v in b[0].items() if k[0]==0),
            "u_cache_only":sum(v[2]==v[0] for k,v in b[0].items() if k[0]==1)}

def block_records(raw):
    blocks = {}
    for line in raw.decode("ascii").splitlines():
        if not line.startswith("BLOCK "):
            continue
        vals = list(map(int,line.split()[1:]))
        require(len(vals)==8,"block record length")
        r,c,w,h,skip,ibc,dy,dx = vals
        require(r>=0 and c>=0 and w in (1,2,4,8,16,32) and h in (1,2,4,8,16,32)
                and skip in (0,1) and ibc in (0,1), "block record fields")
        require((ibc and (dy or dx) and dy%8==dx%8==0) or
                (not ibc and dy==dx==0), "block displacement")
        require((r,c) not in blocks, "duplicate block")
        blocks[(r,c)] = vals[2:]
    return blocks

def edge_records(raw):
    out={}
    for line in raw.decode("ascii").splitlines():
        if not line.startswith("EDGE "):continue
        v=list(map(int,line.split()[1:]))
        require(len(v)==3 and v[0]>=0 and v[1]>=0 and 0<=v[2]<64,"partition edge record")
        key=tuple(v[:2])
        require(key not in out,"duplicate partition edge")
        out[key]=v[2]
    return out

def prediction_edge_records(raw):
    out={}
    for line in raw.decode("ascii").splitlines():
        if not line.startswith("PE "):continue
        v=list(map(int,line.split()[1:]))
        require(len(v)==12 and 0<=v[0]<=2 and v[1]>=0 and v[2]>=0 and
                v[3] in (4,8,16,32,64) and v[4] in (4,8,16,32,64) and
                all(x in (0,1) for x in v[5:]),"prediction edge fields")
        key=tuple(v[:3])
        require(key not in out,"duplicate prediction edge")
        out[key]=v[3:]
    return out

def filter_mode_records(raw):
    out={}
    for line in raw.decode("ascii").splitlines():
        if not line.startswith("FI "):continue
        r,c,w,h,m=map(int,line.split()[1:])
        require(r>=0 and c>=0 and (w,h) in ITX_DIMS and max(w,h)<=32 and 0<=m<5,
                "filter intra mode fields")
        require((r,c) not in out,"duplicate filter intra mode")
        out[r,c]=[w,h,m]
    return out

def block_compare(native, reference, strict_edges=False):
    a,b=block_records(native),block_records(reference)
    first=next(({"location":k,"native":a.get(k),"reference":b.get(k)}
                for k in sorted(a.keys()|b.keys()) if a.get(k)!=b.get(k)),None)
    ea,eb=edge_records(native),edge_records(reference)
    edge_first=next(({"location":k,"native":ea.get(k),"reference":eb.get(k)}
                     for k in sorted(ea.keys()|eb.keys()) if ea.get(k)!=eb.get(k)),None)
    edge_exact=edge_first is None and (not strict_edges or (ea.keys()==a.keys() and eb.keys()==b.keys()))
    pa,pb=prediction_edge_records(native),prediction_edge_records(reference)
    pred_first=next(({"location":k,"native":pa.get(k),"reference":pb.get(k)}
                     for k in sorted(pa.keys()|pb.keys()) if pa.get(k)!=pb.get(k)),None)
    fa,fb=filter_mode_records(native),filter_mode_records(reference)
    fi_first=next(({"location":k,"native":fa.get(k),"reference":fb.get(k)}
                   for k in sorted(fa.keys()|fb.keys()) if fa.get(k)!=fb.get(k)),None)
    return {"exact":first is None and edge_exact and pred_first is None and fi_first is None,
            "filter_intra_exact":fi_first is None,"filter_intra_first_difference":fi_first,
            "filter_intra_calls":len(fb),"filter_intra_modes":sorted({v[2] for v in fb.values()}),"first_difference":first,"reference_leaves":len(b),
            "prediction_edge_exact":pred_first is None,"prediction_edge_first_difference":pred_first,
            "prediction_edges":len(pb),"prediction_edge_planes":sorted({k[0] for k in pb}),
            "prediction_edge_skipped":sum(v[-1] for v in pb.values()),
            "prediction_smooth":sum(v[6] for v in pb.values()),
            "prediction_smooth_planes":sorted({k[0] for k,v in pb.items() if v[6]}),
            "prediction_filtered":sum(v[7] for v in pb.values()),
            "prediction_smooth_filtered":sum(v[6] and v[7] for v in pb.values()),
            "prediction_edge_pairs":sorted({v[2]+2*v[3] for v in pb.values()}),
            "prediction_edge_availability":sorted({v[4]+2*v[5] for v in pb.values()}),
            "edge_exact":edge_exact,"edge_first_difference":edge_first,
            "edge_records":len(eb),"edge_masks":sorted(set(eb.values())),
            "native_leaves":len(a),"intrabc":sum(v[3] for v in b.values()),
            "skipped":sum(v[2] for v in b.values()),
            "intrabc_skipped":sum(v[2] and v[3] for v in b.values()),
            "intrabc_coded":sum(not v[2] and v[3] for v in b.values()),
            "intrabc_nonzero_row":sum(v[3] and v[4]!=0 for v in b.values())}

def screen_tools(build,revision):
    """Reuse the exact extracted SDK from the prior workflow step, not host PATH.
    Scope its loader environment to FFmpeg/ffprobe subprocesses only.
    """
    sdk=build/"avif-reference-sdk"
    extracted=(sdk/"extracted").resolve()
    baseline=json.loads((build/"avif-real/report.json").read_text())
    require(baseline["revision"]==revision and baseline["status"]=="PASS",
            "screen SDK baseline qualification")
    loader=(sdk/"loader-path.txt").read_text().strip()
    require(loader and all(Path(p).is_absolute() and Path(p).resolve().is_relative_to(extracted)
                           for p in loader.split(os.pathsep)), "screen SDK loader paths")
    env=os.environ.copy()
    env["PATH"]=str(extracted/"usr/bin")+os.pathsep+env.get("PATH","")
    env["LD_LIBRARY_PATH"]=loader
    env["LC_ALL"]="C"
    tools=[]
    for name in ("ffmpeg","ffprobe"):
        exe=(extracted/"usr/bin"/name).resolve()
        record=baseline["tools"][name]
        require(exe.is_relative_to(extracted) and exe.is_file() and os.access(exe,os.X_OK)
                and exe==Path(record["path"]).resolve() and digest(exe.read_bytes())==record["sha256"],
                "screen SDK executable identity: "+name)
        require(run([exe,"-version"],env=env).stdout.decode()==record["version"],
                "screen SDK version: "+name)
        # Verify the same selected codec libraries actually resolve with this
        # process environment, rather than merely checking recorded files.
        deps=run(["ldd",exe],env=env).stdout.decode()
        require("not found" not in deps,"screen SDK dependency resolution: "+name)
        resolved={str(Path(line.split("=>",1)[1].strip().split()[0]).resolve())
                  for line in deps.splitlines() if "=>" in line}
        for path,sha in record["linked_libraries"].items():
            require(path in resolved and digest(Path(path).read_bytes())==sha,
                    "screen SDK library identity: "+path)
        tools.append(exe)
    print("Screen diagnostic: verified extracted FFmpeg/ffprobe SDK",flush=True)
    return (*tools,env)

def screen_cross_rows(raw,sb):
    require(sb in (64,128),"screen superblock size")
    # Coordinates are MI units and displacement is in eighth-pixel units.
    # Count references whose entire nominal source block ends before the
    # destination superblock row; a negative vertical vector alone is not enough.
    return sum(ibc and (r*4+dy//8+h*4 <= (r*4//sb)*sb)
               for (r,c),(w,h,skip,ibc,dy,dx) in block_records(raw).items())

def screen_gate(rows):
    require(len(rows)==5 and len({v["file"] for v in rows})==5,"screen qualification fixture count")
    require(all(v["status"]=="EXACT" and v["exit"]==0 and
                v["coverage"]["tiles"]==1 and v["blocks"]["intrabc"]>0 and
                v["blocks"]["exact"] and v["coefficients"]["reference_transforms"]>0 and
                v["coefficients"]["exact"]==v["coefficients"]["reference_transforms"] and
                v["palettes"]["exact"] for v in rows),"strict screen coefficient/block/palette parity")
    for fmt in ("gray","yuv420p"):
        subset=[v for v in rows if v["format"]==fmt]
        require(subset and all(sum(v["blocks"][k] for v in subset)>0 for k in
                    ("intrabc","intrabc_skipped","intrabc_coded","cross_sb_row")),
                "screen active coded/skip/cross-row coverage: "+fmt)

def targeted(build,root,fixtures,manifest,exe,report,save):
    """Strict separate screen corpus; preserve mismatch reports before rejecting.
    Existing 31-file baseline is unchanged.
    """
    ff,fp,ff_env=screen_tools(build,manifest["revision"])
    cases=[("mono-repeat", "gray",1,20,0),("mono-lossless","gray",1,0,0),
           ("mono-edited","gray",0,20,1),("color-repeat","yuv420p",1,20,0),
           ("color-edited","yuv420p",0,26,1)]
    manifest["intrabc_qualification"]=[]
    report["intrabc_qualification"]=[]
    for name,fmt,still,crf,edited in cases:
        w,h=512,256
        rng=random.Random(42)
        tile=bytes(rng.randrange(16,240) for _ in range(128*64))
        y=bytearray(tile[(j%64)*128+i%128] for j in range(h) for i in range(w))
        if edited:
            for j in range(64,h,64):
                for i in range(128,w,128):
                    for yy in range(j,j+12):
                        for xx in range(i,i+16):
                            k=yy*w+xx
                            y[k]=min(235,y[k]+12)
        if fmt!="gray":
            for p in range(2):
                chroma=bytes(rng.randrange(32,224) for _ in range(64*32))
                y.extend(chroma[(j%32)*64+i%64] for j in range(h//2) for i in range(w//2))
        raw=root/(name+".yuv")
        raw.write_bytes(y)
        src=fixtures/("intrabc-"+name+".avif")
        cmd=[ff,"-v","error","-y","-f","rawvideo","-pixel_format",fmt,
             "-video_size",f"{w}x{h}","-framerate","1","-i",raw,
             "-frames:v","1","-pix_fmt",fmt,"-c:v","libaom-av1","-usage","allintra",
             "-cpu-used","2","-threads","1","-tiles","1x1","-still-picture",str(still),
             "-crf",str(crf),"-b:v","0","-aom-params",
             "tune-content=screen:enable-intrabc=1"+(":lossless=1" if not crf else ""),
             "-f","avif",src]
        run(cmd,env=ff_env,timeout=180)
        raw.unlink()
        data=src.read_bytes()
        info=json.loads(run([fp,"-v","error","-select_streams","v:0","-show_streams",
                             "-show_packets","-show_data_hash","sha256","-of","json",src],env=ff_env).stdout)
        require(len(info["streams"])==len(info["packets"])==1,"screen single packet")
        stream,packet=info["streams"][0],info["packets"][0]
        require(stream["codec_name"]=="av1" and stream["pix_fmt"]==fmt and
                (stream["width"],stream["height"])==(w,h),"screen format")
        # Independently check the coded sequence superblock flag and frame
        # permission, not just the encoder options or native parser result.
        header=run([ff,"-hide_banner","-loglevel","info","-i",src,"-map","0:v:0",
                    "-c:v","copy","-bsf:v","trace_headers","-f","null","-"],
                   env=ff_env).stderr.decode(errors="replace")
        flags=set(re.findall(r"\buse_128x128_superblock\s+[01]+\s*=\s*([01])\s*$",header,re.M))
        permission=set(re.findall(r"\ballow_intrabc\s+[01]+\s*=\s*([01])\s*$",header,re.M))
        require(len(flags)==1 and permission=={"1"},"screen header coverage: "+src.name)
        sb=128 if flags=={"1"} else 64
        pos,size=int(packet["pos"]),int(packet["size"])
        payload=data[pos:pos+size]
        require(len(payload)==size and packet["data_hash"].lower()=="sha256:"+digest(payload),"screen packet hash")
        stem=root/src.stem
        obu=stem.with_suffix(".obu")
        run([build/"avif_container_probe",src,obu])
        require(obu.read_bytes()==payload and src.read_bytes()==data,"screen native payload")
        ivf=stem.with_suffix(".ivf")
        ivf.write_bytes(struct.pack("<4sHH4sHHIIII",b"DKIF",0,32,b"AV01",w,h,1,1,1,0)
                        +struct.pack("<IQ",len(payload),0)+payload)
        ref=run([exe,"--threads","1","--framedelay","1","--demuxer","ivf",
                 "--muxer","null","-i",ivf,"-o","/dev/null"],timeout=90)
        native=run([build/"av1_residual_trace_probe",obu],check=False,timeout=90)
        require(native.returncode in (0,2,3),"screen native crash")
        require((native.stdout.rstrip().endswith(b"DONE"))==(native.returncode==0),"screen completion")
        stem.with_suffix(".native.txt").write_bytes(native.stdout)
        stem.with_suffix(".reference.txt").write_bytes(ref.stdout)
        stem.with_suffix(".native-error.txt").write_bytes(native.stderr)
        # Parse partial traces only where structurally valid, preserving output and error.
        entry={"file":src.name,"format":fmt,"sb":sb,"sha256":digest(data),"obu_sha256":digest(payload),
               "native_sha256":digest(native.stdout),"reference_sha256":digest(ref.stdout),
               "exit":native.returncode,"native_error":native.stderr.decode(errors="replace")[-1000:],
               "encoder_command":[str(v) for v in cmd]}
        blocks=block_compare(native.stdout,ref.stdout,strict_edges=True)
        blocks["cross_sb_row"]=screen_cross_rows(ref.stdout,sb)
        require(blocks["reference_leaves"]>0,"empty screen reference")
        entry["blocks"]=blocks
        try:
            entry["coefficients"]=compare(trace(native.stdout),trace(ref.stdout,True))
            entry["dequant"]=dequant_compare(native.stdout,ref.stdout)
            entry["inverse4"]=inverse4_compare(native.stdout,ref.stdout)
            entry["inverse8"]=inverse8_compare(native.stdout,ref.stdout)
            entry["inverse16"]=inverse16_compare(native.stdout,ref.stdout)
            entry["inverse32"]=inverse32_compare(native.stdout,ref.stdout)
            entry["inverse64"]=inverse64_compare(native.stdout,ref.stdout)
            entry["palettes"]=palette_compare(native.stdout,ref.stdout)
            entry["coverage"]=native_coverage(native.stdout,1,native.returncode==0)
            exact=(native.returncode==0 and blocks["exact"] and
                   entry["coverage"]["leaves"]==blocks["reference_leaves"] and
                   entry["coverage"]["skipped_leaves"]==blocks["skipped"] and
                   entry["coefficients"]["first_difference"] is None and
                   entry["dequant"]["first_difference"] is None and entry["inverse4"]["first_difference"] is None and entry["inverse8"]["first_difference"] is None and entry["inverse16"]["first_difference"] is None and entry["inverse32"]["first_difference"] is None and entry["inverse64"]["first_difference"] is None and entry["palettes"]["exact"])
        except RuntimeError as e:
            if native.returncode==0:
                raise
            entry["partial_trace_error"]=str(e)
            exact=False
        entry["status"]="EXACT" if exact else "MISMATCH"
        report["intrabc_qualification"].append(entry)
        manifest["intrabc_qualification"].append({k:entry[k] for k in
            ("file","format","sb","sha256","obu_sha256","native_sha256","exit","status","blocks","dequant","inverse4","inverse8","inverse16","inverse32","inverse64")})
        obu.unlink()
        ivf.unlink()
        save()
        print("Screen qualification:",src.name,entry["status"],json.dumps(blocks,sort_keys=True),
              "native error:",entry["native_error"],flush=True)
    rows=report["intrabc_qualification"]
    counts={k:sum(v["blocks"][k] for v in rows) for k in
            ("intrabc","skipped","intrabc_skipped","intrabc_coded","intrabc_nonzero_row","cross_sb_row")}
    report["intrabc_coverage"]=counts
    report["intrabc_status"]="FAIL"
    report["intrabc_exact_files"]=sum(v["status"]=="EXACT" for v in rows)
    report["intrabc_exact_transforms"]=sum(v.get("coefficients",{}).get("exact",0) for v in rows)
    report["intrabc_reference_transforms"]=sum(v.get("coefficients",{}).get("reference_transforms",0) for v in rows)
    save()
    print("Screen qualification summary:",json.dumps(counts,sort_keys=True),
          report["intrabc_exact_files"],"/",len(rows),"exact files;",
          report["intrabc_exact_transforms"],"/",report["intrabc_reference_transforms"],"exact transforms",flush=True)
    screen_gate(rows)
    require(all(v["dequant"]["first_difference"] is None and
                v["dequant"]["exact"]==v["coefficients"]["reference_transforms"] and
                v["dequant"]["nonzero"]>0 for v in rows), "strict screen dequant parity")
    report["intrabc_status"]="PASS"
    manifest["intrabc_status"]="PASS"
    manifest["intrabc_coverage"]=counts
    print("Strict real IntraBC / Skip qualification: 5/5 PASS",flush=True)

# Missing real coded geometries after the immutable 36-file baseline.
# The IDTX kernel is legal for 32-side inter transforms (including IntraBC);
# normal intra 32-side transforms are DCT-only. Require actual decoded
# IDTX evidence, not merely a requested encoder setting.
TARGET_SHAPES={(4,16),(16,4),(8,32),(32,8),(16,64),(64,16),(32,64),(64,32)}
TARGET_IDTX={(8,32),(32,8),(16,32),(32,16),(32,32)}

def inverse_target_keys(rows):
    return ({(v[3],v[4]) for v in rows if v[6]>0 and any(v[7:])} & TARGET_SHAPES,
            {(v[3],v[4]) for v in rows if v[5]==9 and v[6]>0 and any(v[7:])} & TARGET_IDTX)

def inverse_real_targets(build,root,fixtures,manifest,exe,report,save):
    ff,fp,env=screen_tools(build,manifest["revision"])
    work=root/"inverse-target-search"
    work.mkdir()
    attempts=[]
    selected=[]
    covered=set()
    identity=set()
    report["inverse_target_search"]={"status":"TESTING","attempts":attempts,"selected":selected}
    cases=[]
    for w,h in sorted(TARGET_SHAPES):
        # Exact slender frames and a repeated wider frame; three distinct
        # textures from smooth gradients to structured high-frequency bands.
        for scale in (1,2):
            for pattern in (0,1,2):
                cases.append((w*scale,h*scale,pattern,False,18 if pattern==2 else 30))
    # IntraBC-enabled content with correlated repeated blocks and sparse
    # edits. Probe IDTX independently rather than assuming encoder choice.
    for w,h in ((256,128),(256,256),(512,256)):
        for pattern in (0,1,2):
            for crf in (12,28):
                cases.append((w,h,pattern,True,crf))
    # Reproduce the first 66 cases with their original numbers/seeds/settings.
    # Extend with slow RD at two supported speed settings and 1:4 partitions.
    extra=[]
    common="enable-rect-partitions=1:enable-1to4-partitions=1:enable-rect-tx=1:sb-size=64:max-partition-size=64"
    for vertical in (True,False):
        for short,long in ((16,64),(32,128),(64,64),(128,128)):
            w,h=(short,long) if vertical else (long,short)
            for texture in (3,4,5):
                for speed in (0,1):
                    extra.append((w,h,texture,False,18 if texture==5 else 34,
                                  "enable-intrabc=0:enable-tx64=1:"+common,
                                  speed,"allintra",
                                  (16,64) if vertical else (64,16)))
    # Spatially sparse, stronger residuals in repeated blocks favor IDTX.
    # Vary transform search, quality and usage; no claim that the encoder
    # will actually emit the requested geometry/type until dav1d sees it.
    for bw,bh in sorted(TARGET_IDTX):
        for crf in (8,22,38):
            for speed in (0,1):
                for usage in ("allintra","good"):
                    extra.append((256,192,6,True,crf,
                                  "tune-content=screen:enable-intrabc=1:enable-flip-idtx=1:"
                                  "use-inter-dct-only=0:use-intra-dct-only=0:use-intra-default-tx-only=0:"
                                  "reduced-tx-type-set=0:enable-tx64=0:"+common,
                                  speed,usage,(bw,bh)))
    cases=[(*case,None,2,"allintra",None) for case in cases]+extra
    report["inverse_target_search"]["candidate_limit"]=len(cases)

    def encoder_command(raw,src,w,h,crf,params,speed,usage):
        cmd=[ff,"-v","error","-y","-f","rawvideo","-pixel_format","gray",
             "-video_size",f"{w}x{h}","-framerate","1","-i",raw,
             "-frames:v","1","-pix_fmt","gray","-c:v","libaom-av1","-usage",usage,
             "-cpu-used",str(speed),"-threads","1","-tiles","1x1","-still-picture","1",
             "-crf",str(crf),"-b:v","0","-aom-params",params]
        if usage=="good":
            cmd.extend(("-lag-in-frames","0","-g","1"))
        return cmd+["-f","avif",src]

    # Validate all extended option/usage/speed groups on the actual SDK.
    # aomenc CLI options and FFmpeg's aom_codec_set_option API may differ.
    preflight=[]
    report["inverse_target_search"]["encoder_preflight"]=preflight
    groups=sorted({(params,speed,usage) for _,_,_,_,_,params,speed,usage,_ in extra})
    require(len(groups)==6,"unexpected extended encoder option groups")
    probe_raw=work/"encoder-preflight.yuv"
    probe_raw.write_bytes(bytes(48+((x//4+y//4)%4)*48 for y in range(64) for x in range(64)))
    try:
        for i,(params,speed,usage) in enumerate(groups):
            probe=work/f"encoder-preflight-{i}.avif"
            cmd=encoder_command(probe_raw,probe,64,64,28,params,speed,usage)
            result=run(cmd,env=env,timeout=90,check=False)
            entry={"params":params,"speed":speed,"usage":usage,"exit":result.returncode,
                   "error":result.stderr.decode(errors="replace")[-8000:],
                   "bytes":probe.stat().st_size if probe.is_file() else 0}
            preflight.append(entry)
            probe.unlink(missing_ok=True)
            save()
            print("Target encoder preflight",i+1,"/6",json.dumps(entry,sort_keys=True),flush=True)
            require(entry["exit"]==0 and entry["bytes"]>0,
                    "target encoder preflight failed; actual SDK option group rejected")
    finally:
        probe_raw.unlink(missing_ok=True)
    print("Target encoder preflight: 6/6 PASS",flush=True)
    for num,(w,h,pattern,screen,crf,overrides,speed,usage,goal) in enumerate(cases):
        if covered==TARGET_SHAPES and identity==TARGET_IDTX:
            break
        name=f"itx-target-{num:03d}"
        src=work/(name+".avif")
        raw=work/(name+".yuv")
        obu=work/(name+".obu")
        ivf=work/(name+".ivf")
        rng=random.Random(0x495458+num)
        if pattern==6:
            bw,bh=goal
            # Build a strong repeated source across superblock rows, with
            # matching 64x64 patches and localized non-DC changes. Alternate
            # stripe textures, sparse impulses and small dense edits.
            base=[]
            for y in range(64):
                for x in range(64):
                    base.append(64+((x//bw+y//bh)%3)*48+
                                rng.randrange(-14,15))
            data=bytearray(base[(y%64)*64+x%64] for y in range(h) for x in range(w))
            for by in range(64,h,64):
                for bx in range(0,w,64):
                    for oy in range(0,64,bh):
                        for ox in range(0,64,bw):
                            mode=(bx//64+by//64+ox//bw+oy//bh)%3
                            if mode==0:
                                points=[(bw//2,bh//2),(1,1),(bw-2,bh-2)]
                            elif mode==1:
                                points=[(rng.randrange(bw),rng.randrange(bh)) for _ in range(8)]
                            else:
                                points=[(xx,yy) for yy in range(0,bh,4) for xx in range(0,bw,4)]
                            for xx,yy in points:
                                p=(by+oy+yy)*w+bx+ox+xx
                                data[p]=max(4,min(251,data[p]+(96 if rng.randrange(2) else -96)))
        elif pattern>=3:
            # 16-wide/16-high bands aligned with 4:1 partition boundaries.
            # Long-axis smooth gradients or low-frequency waves; abrupt
            # differences across stripes make square partitions less useful.
            vertical=goal==(16,64)
            data=bytearray()
            for y in range(h):
                for x in range(w):
                    u,v=(x,y) if vertical else (y,x)
                    band=u//16
                    if pattern==3:
                        z=40+(band%4)*44+(v%64)//4
                    elif pattern==4:
                        z=48+(band%3)*56+abs((v%64)-32)
                    else:
                        z=48+(band%4)*43+(v%64)//4+rng.randrange(-5,6)
                    data.append(z)
        elif screen:
            tw,th=64,64
            base=[rng.randrange(32,224) if pattern==2 else
                  48+((x//(4 if pattern==0 else 8)+y//8)%4)*48
                  for y in range(th) for x in range(tw)]
            data=bytearray(base[(y%th)*tw+x%tw] for y in range(h) for x in range(w))
            for by in range(0,h,th):
                for bx in range(0,w,tw):
                    if bx==0 and by==0:continue
                    # Change one localized stripe in repeated regions.
                    bw,bh=((8,32),(32,8),(32,32))[pattern]
                    for y in range(by,min(h,by+bh)):
                        for x in range(bx,min(w,bx+bw)):
                            p=y*w+x
                            data[p]=min(250,max(5,data[p]+(12 if (bx+by)%128 else -12)))
        else:
            data=bytearray()
            for y in range(h):
                for x in range(w):
                    if pattern==0:
                        v=48+(x*96//max(1,w-1))+(y*64//max(1,h-1))
                    elif pattern==1:
                        v=40+((x//max(1,w//4)+y//max(1,h//4))%4)*55
                    else:
                        v=96+(x*31//max(1,w-1))+(y*31//max(1,h-1))+rng.randrange(-24,25)
                    data.append(v)
        raw.write_bytes(data)
        params=overrides if overrides is not None else (
            "tune-content=screen:enable-intrabc=1" if screen else "enable-intrabc=0")
        cmd=encoder_command(raw,src,w,h,crf,params,speed,usage)
        attempt={"case":name,"width":w,"height":h,"pattern":pattern,"screen":screen,"crf":crf,
                 "encoder_command":[str(x) for x in cmd],
                 "goal":list(goal) if goal else None,"speed":speed,"usage":usage}
        attempts.append(attempt)
        try:
            enc=run(cmd,env=env,timeout=90,check=False)
            if enc.returncode:
                attempt.update(status="ENCODER_REJECTED",error=enc.stderr.decode(errors="replace")[-8000:])
                print("Target encoder rejected",name,attempt["error"],flush=True)
                continue
            data=src.read_bytes()
            info=json.loads(run([fp,"-v","error","-select_streams","v:0","-show_streams",
                                 "-show_packets","-show_data_hash","sha256","-of","json",src],env=env).stdout)
            require(len(info["streams"])==len(info["packets"])==1,"target single packet")
            st,pkt=info["streams"][0],info["packets"][0]
            require(st["codec_name"]=="av1" and st["pix_fmt"]=="gray" and
                    (st["width"],st["height"])==(w,h),"target coded dimensions")
            pos,size=int(pkt["pos"]),int(pkt["size"])
            payload=data[pos:pos+size]
            require(len(payload)==size and pkt["data_hash"].lower()=="sha256:"+digest(payload),
                    "target independent packet hash")
            ivf.write_bytes(struct.pack("<4sHH4sHHIIII",b"DKIF",0,32,b"AV01",w,h,1,1,1,0)
                            +struct.pack("<IQ",len(payload),0)+payload)
            ref=run([exe,"--threads","1","--framedelay","1","--demuxer","ivf",
                     "--muxer","null","-i",ivf,"-o","/dev/null"],timeout=90)
            ref_dq=trace(ref.stdout,True,"DQ")
            # Preserve all actual nonzero shape/type evidence, including
            # small IDTX and IntraBC usage, even for unselected candidates.
            histogram={}
            for v in ref_dq:
                if v[6]>0 and any(v[7:]):
                    key=f"{v[3]}x{v[4]}:type{v[5]}"
                    histogram[key]=histogram.get(key,0)+1
            attempt["coded_histogram"]=histogram
            attempt["intrabc_blocks"]=sum(ibc for w0,h0,skip,ibc,dy,dx in block_records(ref.stdout).values())
            shape_hits,id_hits=inverse_target_keys(ref_dq)
            attempt["coded_shapes"]=[f"{a}x{b}" for a,b in sorted(shape_hits)]
            attempt["idtx_shapes"]=[f"{a}x{b}" for a,b in sorted(id_hits)]
            if not (shape_hits-covered or id_hits-identity):
                attempt["status"]="NO_NEW_COVERAGE"
                continue
            # Select exclusively by independent reference coverage, BEFORE
            # running the native decoder. A native mismatch cannot discard
            # an otherwise qualifying fixture.
            dst=fixtures/src.name
            dst.write_bytes(data)
            (root/(name+".reference.txt")).write_bytes(ref.stdout)
            run([build/"avif_container_probe",dst,obu])
            require(obu.read_bytes()==payload and dst.read_bytes()==data,"target native payload")
            native=run([build/"av1_residual_trace_probe",obu],timeout=90,check=False)
            (root/(name+".native.txt")).write_bytes(native.stdout)
            (root/(name+".native-error.txt")).write_bytes(native.stderr)
            entry={"file":dst.name,"sha256":digest(data),"obu_sha256":digest(payload),
                   "native_sha256":digest(native.stdout),"reference_sha256":digest(ref.stdout),
                   "exit":native.returncode,"status":"MISMATCH",
                   "coded_shapes":attempt["coded_shapes"],"idtx_shapes":attempt["idtx_shapes"]}
            selected.append(entry)
            attempt["status"]="SELECTED"
            save()
            require(native.returncode==0 and native.stdout.rstrip().endswith(b"DONE"),
                    "target native completion: "+name)
            entry["coefficients"]=compare(trace(native.stdout),trace(ref.stdout,True))
            entry["dequant"]=dequant_compare(native.stdout,ref.stdout)
            entry["blocks"]=block_compare(native.stdout,ref.stdout,strict_edges=True)
            entry["palettes"]=palette_compare(native.stdout,ref.stdout)
            entry["coverage"]=native_coverage(native.stdout,1,True)
            for side,fn in ((4,inverse4_compare),(8,inverse8_compare),(16,inverse16_compare),
                            (32,inverse32_compare),(64,inverse64_compare)):
                entry[f"inverse{side}"]=fn(native.stdout,ref.stdout)
            save()
            require(entry["coefficients"]["first_difference"] is None and
                    entry["dequant"]["first_difference"] is None and entry["blocks"]["exact"] and
                    entry["palettes"]["exact"] and entry["coverage"]["leaves"]==entry["blocks"]["reference_leaves"] and
                    entry["coverage"]["skipped_leaves"]==entry["blocks"]["skipped"] and
                    all(entry[f"inverse{side}"]["first_difference"] is None for side in (4,8,16,32,64)),
                    "target strict parity: "+name)
            groups=[entry[f"inverse{side}"] for side in (4,8,16,32,64)]
            require(sum(x["exact"]+x["all_zero"] for x in groups)==entry["dequant"]["exact"],
                    "target transform accounting: "+name)
            entry["status"]="EXACT"
            covered.update(shape_hits)
            identity.update(id_hits)
            print("Target inverse fixture:",dst.name,"EXACT",entry["coded_shapes"],entry["idtx_shapes"],flush=True)
        except Exception as e:
            attempt["status"]="FAIL"
            attempt["error"]=str(e)
            save()
            raise
        finally:
            for p in (raw,src,obu,ivf):
                p.unlink(missing_ok=True)
            save()
        # Periodic diagnostics without dumping every full trace.
        if (num+1)%12==0:
            print("Target inverse search progress",num+1,"/",len(cases),
                  "shapes",len(covered),"/8 IDTX",len(identity),"/5",flush=True)
    result={"status":"PASS" if covered==TARGET_SHAPES and identity==TARGET_IDTX else "COVERAGE_FAIL",
            "attempts":len(attempts),"files":len(selected),
            "coded_shapes":[f"{a}x{b}" for a,b in sorted(covered)],
            "idtx_shapes":[f"{a}x{b}" for a,b in sorted(identity)],
            "missing_shapes":[f"{a}x{b}" for a,b in sorted(TARGET_SHAPES-covered)],
            "missing_idtx":[f"{a}x{b}" for a,b in sorted(TARGET_IDTX-identity)],
            "exact_transforms":sum(x["dequant"]["exact"] for x in selected),
            "coded_transforms":sum(x[f"inverse{side}"]["exact"] for x in selected for side in (4,8,16,32,64)),
            "samples":sum(x[f"inverse{side}"]["samples"] for x in selected for side in (4,8,16,32,64))}
    result["encoder_rejected"]=sum(a["status"]=="ENCODER_REJECTED" for a in attempts)
    result["screen_attempts_with_intrabc"]=sum(a.get("intrabc_blocks",0)>0 for a in attempts)
    result["all_observed_idtx_shapes"]=sorted({key.split(":")[0] for a in attempts
                            for key in a.get("coded_histogram",{}) if key.endswith(":type9")})
    report["inverse_target_search"]["status"]=result["status"]
    report["inverse_targets"]=result
    manifest["inverse_targets"]=result
    manifest["inverse_target_files"]=selected
    save()
    print("Target inverse qualification",json.dumps(result,sort_keys=True),flush=True)
    require(result["status"]=="PASS","target real coverage incomplete (see exact missing shapes and IDTX)")

def ordinary_intra_skip_qualification(build,root,fixtures,manifest,exe,report,save):
    """Two fixed, purpose-built conforming AVIF bitstreams, not encoder guesses.

    Container and sequence/frame header templates generated with FFmpeg 7.1.5
    / libaom on constant 64x64 gray and yuv420p, lossless, 64 SB, reduced still
    header, no screen tools/filter-intra/CDEF/restoration. The tile payload
    was replaced using the normative arithmetic intervals for PARTITION_NONE,
    skip=1, DC luma (and DC chroma for 420), followed by exit_one/zero padding.
    Original container lengths are unchanged. Both locally decode with
    FFmpeg's dav1d and libaom; exact neutral 128 raster with dav1d.
    The pinned CI decoder, not the construction assumption, must confirm
    actual ordinary skip, complete predictor coordinates and no residual.
    """
    cases=[
        ("intra-skip-gray.avif","gray",256,
         "00000020667479706176696600000000617669666d6966316d6961664d413141"
         "000000f76d657461000000000000002f68646c72000000000000000070696374"
         "0000000000000000000000005069637475726548616e646c6572000000000e70"
         "69746d0000000000010000001e696c6f63000000004400000100010000000100"
         "00011f0000000e0000002869696e660000000000010000001a696e6665020000"
         "000001000061763031436f6c6f72000000006869707270000000496970636f00"
         "000014697370650000000000000040000000400000000e706978690000000001"
         "080000000c6176314381001c0000000013636f6c726e636c7800020002000280"
         "0000001769706d61000000000000000100010401028304000000166d646174"
         "0a0618157ffc8540320410009900",
         "0a0618157ffc8540320410009900",
         "1b57f66ca9d60f533f0d0c6546b394f44636b0608fda06d494e2b0c2631da708"),
        ("intra-skip-yuv420p.avif","yuv420p",384,
         "00000020667479706176696600000000617669666d6966316d6961664d413142"
         "000000f96d657461000000000000002f68646c72000000000000000070696374"
         "0000000000000000000000005069637475726548616e646c6572000000000e70"
         "69746d0000000000010000001e696c6f63000000004400000100010000000100"
         "000121000000110000002869696e660000000000010000001a696e6665020000"
         "000001000061763031436f6c6f72000000006a697072700000004b6970636f00"
         "0000146973706500000000000000400000004000000010706978690000000003"
         "0808080000000c6176314381000c0000000013636f6c726e636c780002000200"
         "02000000001769706d61000000000000000100010401028304000000196d646174"
         "0a0618157ffc8008320710000098800000",
         "0a0618157ffc8008320710000098800000",
         "5222394f7685bcd423258071039fdaddd9cb90d73f436d7b9a3bfd242c79059e")]
    ff,fp,env=screen_tools(build,manifest["revision"])
    rows=[]
    report["ordinary_intra_skip"]=rows
    for name,fmt,count,hexdata,hexobu,sha in cases:
        data,payload=bytes.fromhex(hexdata),bytes.fromhex(hexobu)
        require(digest(data)==sha and data.endswith(payload),"fixed intra skip fixture hash")
        src=fixtures/name
        src.write_bytes(data)
        stem=root/src.stem
        obu=stem.with_suffix(".obu")
        ivf=stem.with_suffix(".ivf")
        info=json.loads(run([fp,"-v","error","-select_streams","v:0","-show_streams",
                             "-show_packets","-show_data_hash","sha256","-of","json",src],env=env).stdout)
        require(len(info["streams"])==len(info["packets"])==1,"intra skip single packet")
        st,pkt=info["streams"][0],info["packets"][0]
        require(st["codec_name"]=="av1" and st["pix_fmt"]==fmt and
                (st["width"],st["height"])==(64,64),"intra skip independent format")
        pos,size=int(pkt["pos"]),int(pkt["size"])
        require(data[pos:pos+size]==payload and pkt["data_hash"].lower()=="sha256:"+digest(payload),
                "intra skip independent payload")
        # Independently decode actual samples, not a fabricated trace.
        pixels=run([ff,"-v","error","-xerror","-err_detect","explode","-c:v","libdav1d",
                    "-i",src,"-frames:v","1","-pix_fmt",fmt,"-f","rawvideo","-"],env=env).stdout
        require(pixels==bytes([128])*(4096 if fmt=="gray" else 6144),
                "intra skip neutral reference raster")
        run([build/"avif_container_probe",src,obu])
        require(obu.read_bytes()==payload,"intra skip native container payload")
        ivf.write_bytes(struct.pack("<4sHH4sHHIIII",b"DKIF",0,32,b"AV01",64,64,1,1,1,0)
                        +struct.pack("<IQ",len(payload),0)+payload)
        ref=run([exe,"--threads","1","--framedelay","1","--demuxer","ivf",
                 "--muxer","null","-i",ivf,"-o","/dev/null"],timeout=90)
        native=run([build/"av1_residual_trace_probe",obu],timeout=90,check=False)
        stem.with_suffix(".reference.txt").write_bytes(ref.stdout)
        stem.with_suffix(".native.txt").write_bytes(native.stdout)
        stem.with_suffix(".native-error.txt").write_bytes(native.stderr)
        entry={"file":name,"format":fmt,"sha256":sha,"obu_sha256":digest(payload),
               "native_sha256":digest(native.stdout),"reference_sha256":digest(ref.stdout),
               "pixel_sha256":digest(pixels),"exit":native.returncode,"status":"MISMATCH",
               "expected_predictions":count}
        rows.append(entry)
        save()
        require(native.returncode==0 and native.stdout.rstrip().endswith(b"DONE"),
                "intra skip native completion: "+name)
        entry["blocks"]=block_compare(native.stdout,ref.stdout,strict_edges=True)
        entry["coverage"]=native_coverage(native.stdout,1,True)
        entry["coefficients"]=compare(trace(native.stdout),trace(ref.stdout,True))
        entry["dequant"]=dequant_compare(native.stdout,ref.stdout)
        entry["palettes"]=palette_compare(native.stdout,ref.stdout)
        for side,fn in ((4,inverse4_compare),(8,inverse8_compare),(16,inverse16_compare),
                        (32,inverse32_compare),(64,inverse64_compare)):
            entry[f"inverse{side}"]=fn(native.stdout,ref.stdout)
        save()
        require(block_records(ref.stdout)=={(0,0):[16,16,1,0,0,0]},
                "fixture did not decode as one ordinary skipped intra leaf: "+name)
        pe=prediction_edge_records(ref.stdout)
        expected={(p,r,c) for p in range(1 if fmt=="gray" else 3)
                  for r in range(16 if p==0 else 8)
                  for c in range(16 if p==0 else 8)}
        require(len(pe)==count and set(pe)==expected and
                all(v[:2]==[4,4] and v[-1]==1 for v in pe.values()),
                "fixture actual skipped prediction coverage: "+name)
        require(entry["blocks"]["exact"] and entry["blocks"]["edge_records"]==1 and
                entry["blocks"]["prediction_edges"]==entry["blocks"]["prediction_edge_skipped"]==count and
                entry["coverage"]["leaves"]==entry["coverage"]["skipped_leaves"]==1 and
                entry["coefficients"]["exact"]==entry["coefficients"]["native_transforms"]==entry["coefficients"]["reference_transforms"]==0 and
                entry["dequant"]["exact"]==entry["dequant"]["native_transforms"]==entry["dequant"]["reference_transforms"]==0 and
                entry["palettes"]["exact"] and entry["palettes"]["color_records"]==entry["palettes"]["maps"]==0 and
                all(entry[f"inverse{side}"]["first_difference"] is None and
                    entry[f"inverse{side}"]["exact"]==entry[f"inverse{side}"]["all_zero"]==0 for side in (4,8,16,32,64)),
                "strict ordinary intra skip parity: "+name)
        entry["status"]="EXACT"
        obu.unlink()
        ivf.unlink()
        save()
        print("Ordinary intra skip fixture:",name,count,"predictions EXACT",flush=True)
    require(len(rows)==2 and sum(x["blocks"]["prediction_edge_skipped"] for x in rows)==640,
            "ordinary intra skip coverage incomplete")
    manifest["ordinary_intra_skip"]=rows
    return rows

def edge_filter_disabled_qualification(build,root,fixtures,manifest,exe,report,save):
    """Paired one-bit sequence-header variant of an already qualified coded AVIF.

    Fixed parent hash and packet coordinates are intentional: never silently
    mutate a guessed bit in a different encoder output. FFmpeg trace_headers
    independently identifies bit 73 of the sequence OBU (including OBU
    header and size) as enable_intra_edge_filter. No tile bytes are changed.
    Both independent decoders must decode the modified AVIF and agree on
    the full raster, as verified locally with the same source hash.
    """
    parent=next(x for x in report["intrabc_qualification"]
                if x["file"]=="intrabc-color-edited.avif")
    original=(fixtures/parent["file"]).read_bytes()
    require(parent["status"]=="EXACT" and parent["blocks"]["prediction_edges"]==62 and
            parent["blocks"]["prediction_smooth"]==8 and
            parent["blocks"]["prediction_smooth_planes"]==[0,1,2] and
            parent["blocks"]["prediction_filtered"]==62 and
            digest(original)==parent["sha256"]==
            "c1e6d81b69de91a24884a2c8f63a676cad9301c97daedf841d336dd5e52f7243",
            "edge-filter-off parent identity/coverage")
    ff,fp,env=screen_tools(build,manifest["revision"])
    def packet_info(src,data):
        info=json.loads(run([fp,"-v","error","-select_streams","v:0","-show_streams",
                             "-show_packets","-show_data_hash","sha256","-of","json",src],env=env).stdout)
        require(len(info["streams"])==len(info["packets"])==1,"filter variant single packet")
        st,pkt=info["streams"][0],info["packets"][0]
        require(st["codec_name"]=="av1" and st["pix_fmt"]=="yuv420p" and
                (st["width"],st["height"])==(512,256),"filter variant format")
        pos,size=int(pkt["pos"]),int(pkt["size"])
        require(pos==289 and size==19399 and pos+size==len(data),"filter variant packet bounds")
        payload=data[pos:pos+size]
        require(pkt["data_hash"].lower()=="sha256:"+digest(payload),"filter variant packet hash")
        return payload
    def header(src):
        log=run([ff,"-hide_banner","-loglevel","info","-i",src,"-map","0:v:0",
                 "-c:v","copy","-bsf:v","trace_headers","-f","null","-"],env=env).stderr.decode(errors="replace")
        return set(re.findall(r"\]\s*(\d+)\s+enable_intra_edge_filter\s+[01]+\s*=\s*([01])\s*$",log,re.M))
    payload=packet_info(fixtures/parent["file"],original)
    require(digest(payload)==parent["obu_sha256"]==
            "b5eb52bde568cbe85282114700c8d66bec64d39f221abaa2d67fd954f8518951" and
            payload[:13]==bytes.fromhex("0a0b000000043ffffcfff88040") and
            header(fixtures/parent["file"])=={("73","1")},"filter variant exact source header")
    # av1C has only its four-byte configuration record, no duplicate sequence OBU.
    require(original[:289].count(b"av1C")==1,"filter variant av1C count")
    config=original.index(b"av1C")
    require(original[config-4:config+8]==bytes.fromhex("0000000c6176314381000c00"),
            "filter variant av1C identity")
    bit=73
    offset=289+bit//8
    mask=1<<(7-bit%8)
    require(original[offset]&mask,"filter variant flag initially enabled")
    data=bytearray(original)
    data[offset]^=mask
    data=bytes(data)
    require(sum((a^b).bit_count() for a,b in zip(original,data))==1 and len(data)==len(original) and
            digest(data)=="350fcd4c1344f1e99b19dbee0634ffcf8a0a308c99947b38bafe5124ffcdabfc",
            "filter variant fixed one-bit hash")
    src=fixtures/"intra-edge-filter-off.avif"
    src.write_bytes(data)
    payload=packet_info(src,data)
    require(digest(payload)=="6d891dd29b3e6a12893d16a3644078a471e67d0e6225efa5b4c92227632086f5" and
            header(src)=={("73","0")},"filter variant independent disabled header")
    decoded={}
    for codec in ("libdav1d","libaom-av1"):
        pixels=run([ff,"-v","error","-xerror","-err_detect","explode","-c:v",codec,
                    "-i",src,"-frames:v","1","-pix_fmt","yuv420p","-f","rawvideo","-"],env=env).stdout
        require(len(pixels)==512*256*3//2,"filter variant decoded raster extent")
        decoded[codec]=digest(pixels)
    require(set(decoded.values())=={"a73ac266945e5a920f5df3d2ad0f0ac60d18354a43747c70d35de8c30d0adfd6"},
            "filter variant independent decoder pixel parity")
    stem=root/src.stem
    obu=stem.with_suffix(".obu")
    ivf=stem.with_suffix(".ivf")
    run([build/"avif_container_probe",src,obu])
    require(obu.read_bytes()==payload and src.read_bytes()==data,"filter variant native payload")
    ivf.write_bytes(struct.pack("<4sHH4sHHIIII",b"DKIF",0,32,b"AV01",512,256,1,1,1,0)
                    +struct.pack("<IQ",len(payload),0)+payload)
    ref=run([exe,"--threads","1","--framedelay","1","--demuxer","ivf",
             "--muxer","null","-i",ivf,"-o","/dev/null"],timeout=90)
    native=run([build/"av1_residual_trace_probe",obu],timeout=90,check=False)
    stem.with_suffix(".reference.txt").write_bytes(ref.stdout)
    stem.with_suffix(".native.txt").write_bytes(native.stdout)
    stem.with_suffix(".native-error.txt").write_bytes(native.stderr)
    entry={"file":src.name,"format":"yuv420p","sha256":digest(data),"obu_sha256":digest(payload),
           "parent":parent["file"],"parent_sha256":parent["sha256"],"changed_bits":1,
           "sequence_flag":0,"pixel_sha256":decoded,"native_sha256":digest(native.stdout),
           "reference_sha256":digest(ref.stdout),"exit":native.returncode,"status":"MISMATCH"}
    report["edge_filter_disabled"]=[entry]
    save()
    require(native.returncode==0 and native.stdout.rstrip().endswith(b"DONE"),"filter variant native completion")
    entry["blocks"]=block_compare(native.stdout,ref.stdout,strict_edges=True)
    entry["coverage"]=native_coverage(native.stdout,1,True)
    entry["coefficients"]=compare(trace(native.stdout),trace(ref.stdout,True))
    entry["dequant"]=dequant_compare(native.stdout,ref.stdout)
    entry["palettes"]=palette_compare(native.stdout,ref.stdout)
    for side,fn in ((4,inverse4_compare),(8,inverse8_compare),(16,inverse16_compare),
                    (32,inverse32_compare),(64,inverse64_compare)):
        entry[f"inverse{side}"]=fn(native.stdout,ref.stdout)
    save()
    prior=(root/Path(parent["file"]).stem).with_suffix(".reference.txt").read_bytes()
    require(digest(prior)==parent["reference_sha256"],"filter variant parent reference identity")
    pe=prediction_edge_records(ref.stdout)
    expected={k:v[:7]+[0]+v[8:] for k,v in prediction_edge_records(prior).items()}
    require(pe==expected and len(pe)==62,"filter variant exact paired prediction metadata")
    b=entry["blocks"]
    require(b["exact"] and b["prediction_filtered"]==0 and b["prediction_smooth"]==8 and
            b["prediction_smooth_filtered"]==0 and b["prediction_smooth_planes"]==[0,1,2] and
            b["reference_leaves"]==entry["coverage"]["leaves"]==parent["blocks"]["reference_leaves"] and
            b["skipped"]==entry["coverage"]["skipped_leaves"] and
            entry["coefficients"]["reference_transforms"]==parent["coefficients"]["reference_transforms"]>0 and
            entry["coefficients"]["first_difference"] is None and
            entry["dequant"]["first_difference"] is None and
            entry["palettes"]["exact"] and
            all(entry[f"inverse{side}"]["first_difference"] is None for side in (4,8,16,32,64)),
            "strict disabled edge filter parity")
    entry["status"]="EXACT"
    manifest["edge_filter_disabled"]=[entry]
    obu.unlink()
    ivf.unlink()
    save()
    print("Strict edge filter disabled fixture PASS: 62 predictions, 8 smooth, Y/U/V, dual decoder raster SHA256",flush=True)
    return [entry]

def comparator_self_test():
    hits,ids=inverse_target_keys([[0,0,0,4,16,0,1,1],[0,0,0,8,32,9,1,-1],
                                   [0,0,0,64,16,0,0,0],[0,0,0,32,8,9,1,0]])
    require(hits=={(4,16),(8,32)} and ids=={(8,32)},"target coverage must be actual nonzero coded blocks")
    blk=b"BLOCK 0 16 4 4 1 1 0 -512\n"
    require(block_compare(blk,blk)["exact"],"block comparator exact")
    edge=blk+b"EDGE 0 16 7\n"
    require(block_compare(edge,edge,True)["exact"],"edge comparator exact")
    require(not block_compare(edge,edge.replace(b"16 7\n",b"16 0\n"),True)["exact"],"edge comparator mismatch")
    require(not block_compare(blk,blk,True)["exact"],"edge comparator missing coverage")
    pe=edge+b"PE 0 0 16 4 4 1 0 0 1 1 1 1\n"
    require(block_compare(pe,pe,True)["exact"],"prediction edge comparator exact")
    require(not block_compare(pe,edge,True)["exact"],"prediction edge comparator missing")
    fi=pe+b"FI 0 16 4 4 2\n"
    require(block_compare(fi,fi,True)["exact"],"filter mode comparator exact")
    require(not block_compare(fi,pe,True)["exact"],"filter mode comparator missing")
    require(not block_compare(fi,fi.replace(b"4 4 2\n",b"4 4 3\n"),True)["exact"],"filter mode comparator mismatch")
    require(not block_compare(pe,pe.replace(b"0 1 1 1 1\n",b"0 1 0 1 1\n"),True)["exact"],"smooth context comparator mismatch")
    require(not block_compare(pe,pe.replace(b"4 4 1 0",b"4 4 0 0"),True)["exact"],"prediction edge comparator mismatch")
    require(not block_compare(blk,blk.replace(b"-512",b"-520"))["exact"],"block comparator vector")
    require(not block_compare(blk,blk.replace(b"4 4 1 1",b"4 4 0 1"))["exact"],"block comparator skip")
    cross=b"BLOCK 16 0 4 4 1 1 -512 0\nBLOCK 24 0 4 4 1 1 -128 0\n"
    require(screen_cross_rows(cross,64)==1 and screen_cross_rows(cross,128)==0,
            "cross-superblock-row coverage")
    gate_rows=[]
    for i in range(5):
        gate_rows.append({"file":str(i),"format":"gray" if i<3 else "yuv420p",
                          "status":"EXACT","exit":0,"coverage":{"tiles":1},
                          "blocks":{"intrabc":2,"intrabc_skipped":1,"intrabc_coded":1,"cross_sb_row":1,"exact":True},
                          "coefficients":{"reference_transforms":1,"exact":1},"palettes":{"exact":True}})
    screen_gate(gate_rows)
    for key,value in (("status","MISMATCH"),("exit",2)):
        bad=[dict(v) for v in gate_rows]
        bad[0][key]=value
        try:
            screen_gate(bad)
        except RuntimeError:
            pass
        else:
            raise RuntimeError("strict screen gate accepted "+key)
    sample = b"PAL 0 0 0 2 2 1 10 20\nMAP 0 0 0 2 1 0 1\n"
    require(palette_compare(sample,sample)["exact"], "palette comparator exact")
    require(not palette_compare(sample,sample.replace(b"10 20",b"10 21"))["exact"], "palette comparator colors")
    require(not palette_compare(sample,sample.replace(b"2 1 0 1",b"2 1 1 0"))["exact"], "palette comparator indices")
    require(not palette_compare(sample,sample.replace(b"2 2 1 10",b"2 2 2 10"))["exact"], "palette comparator cache")
    a = [0,0,0,4,4,0,1,1] + [0]*15
    b = a.copy()
    b[7] = -1
    require(compare([a],[a])["first_difference"] is None, "comparator exact")
    require(compare([a],[b])["first_difference"]["coefficient_index"] == 0,
            "comparator coefficient mismatch")
    require(compare([], [a])["reference_only"] == 1, "comparator missing transform")
    require(compare([a], [])["native_only"] == 1, "comparator extra transform")
    try:
        compare([a,a],[a])
    except RuntimeError:
        pass
    else:
        raise RuntimeError("comparator accepted duplicate")
    tx = ("TX " + " ".join(map(str,a)) + "\n").encode()
    dq = tx.replace(b"TX ",b"DQ ",1)
    require(dequant_compare(tx+dq,tx+dq)["exact"]==1,"dequant comparator exact")
    different = ("DQ " + " ".join(map(str,b)) + "\n").encode()
    require(dequant_compare(tx+dq,tx+different)["first_difference"] is not None,"dequant comparator mismatch")
    try:
        dequant_compare(tx,tx+dq)
    except RuntimeError:
        pass
    else:
        raise RuntimeError("dequant comparator accepted missing transform")
    r4 = b"R4 0 " + b"1 "*15 + b"1\n"
    require(inverse4_compare(dq+r4,dq+r4)["exact"]==1,"inverse4 comparator exact")
    require(inverse4_compare(dq+r4,dq+r4.replace(b"1\n",b"2\n"))["first_difference"] is not None,
            "inverse4 sample mismatch")
    for bad in (dq, r4, dq+r4+r4):
        try:
            inverse4_records(bad)
        except RuntimeError:
            pass
        else:
            raise RuntimeError("inverse4 accepted missing/orphan/duplicate record")
    dq8=b"DQ 0 0 0 4 8 0 1 1 "+b"0 "*31+b"\n"
    r8=b"R8 "+b"1 "*32+b"\n"
    require(inverse8_compare(dq8+r8,dq8+r8)["exact"]==1,"inverse8 comparator exact")
    require(inverse8_compare(dq8+r8,dq8+r8.replace(b"1 ",b"2 ",1))["first_difference"] is not None,
            "inverse8 comparator mismatch")
    for bad in (dq8,r8,dq8+r8+r8):
        try:
            inverse8_records(bad)
        except RuntimeError:
            pass
        else:
            raise RuntimeError("inverse8 accepted missing/orphan/duplicate")
    dq16=b"DQ 0 0 0 4 16 0 1 1 "+b"0 "*63+b"\n"
    r16=b"R16 "+b"1 "*64+b"\n"
    require(inverse16_compare(dq16+r16,dq16+r16)["exact"]==1,"inverse16 comparator exact")
    require(inverse16_compare(dq16+r16,dq16+r16.replace(b"1 ",b"2 ",1))["first_difference"] is not None,
            "inverse16 comparator mismatch")
    for bad in (dq16,r16,dq16+r16+r16):
        try:
            inverse16_records(bad)
        except RuntimeError:
            pass
        else:
            raise RuntimeError("inverse16 accepted missing/orphan/duplicate")
    dq32=b"DQ 0 0 0 8 32 0 1 1 "+b"0 "*255+b"\n"
    r32=b"R32 "+b"1 "*256+b"\n"
    require(inverse32_compare(dq32+r32,dq32+r32)["exact"]==1,"inverse32 comparator exact")
    require(inverse32_compare(dq32+r32,dq32+r32.replace(b"1 ",b"2 ",1))["first_difference"] is not None,
            "inverse32 comparator mismatch")
    for bad in (dq32,r32,dq32+r32+r32):
        try:
            inverse32_records(bad)
        except RuntimeError:
            pass
        else:
            raise RuntimeError("inverse32 accepted missing/orphan/duplicate")
    dq64=b"DQ 0 0 0 16 64 0 1 1 "+b"0 "*511+b"\n"
    r64=b"R64 "+b"1 "*1024+b"\n"
    require(inverse64_compare(dq64+r64,dq64+r64)["exact"]==1,"inverse64 comparator exact")
    require(inverse64_compare(dq64+r64,dq64+r64.replace(b"1 ",b"2 ",1))["first_difference"] is not None,
            "inverse64 comparator mismatch")
    for bad in (dq64,r64,dq64+r64+r64):
        try:
            inverse64_records(bad)
        except RuntimeError:
            pass
        else:
            raise RuntimeError("inverse64 accepted missing/orphan/duplicate")
    good = b"TILE 0\nLEAF 0 0 1 1 1 0 0\nEND 0 1 1 2\nDONE\n"
    require(native_coverage(good,1,True)["tiles"] == 1, "coverage self-test")
    ib=b"IB 0 0 0 8 0 0 0 0 4 4 0 0 0 0\n"
    il=b"IL 0 0 0 0 0 0 1 1 0 -512 0 0 0 512 256\n"
    source=b"IS 0 0 0 "+b"1 "*15+b"1\n"
    pred=source.replace(b"IS ",b"IP ",1)
    extended=good.replace(b"END ",ib+il+b"END ",1)
    require(native_coverage(extended,1,True)==native_coverage(good,1,True),
            "IntraBC marker coverage regression")
    for kind,record in (("IB",ib),("IL",il),("IS",source),("IP",pred)):
        require(len(intrabc_records(record,kind))==1,"IntraBC marker parser self-test")
        try:
            intrabc_records(record+record,kind)
        except RuntimeError:
            pass
        else:
            raise RuntimeError("duplicate IntraBC marker accepted")
    for tag in ("TX","DQ"):
        coeff=tx if tag=="TX" else dq
        require(trace(extended.replace(b"END ",coeff+b"END ",1),kind=tag)==trace(coeff,kind=tag),
                "native coefficient reader rejects IntraBC marker")
        require(trace(ib+source+pred+coeff,True,kind=tag)==trace(coeff,True,kind=tag),
                "reference coefficient reader rejects IntraBC marker")
    for bad in (extended.replace(ib,b"IB 0 0 0\n"),extended.replace(il,b"IL 0 1 1\n"),
                good.replace(b"END ",b"UNKNOWN 0\nEND ",1),ib+good):
        try:
            native_coverage(bad,1,True)
        except RuntimeError:
            pass
        else:
            raise RuntimeError("coverage accepted malformed IntraBC marker")
    # Independent assembly tests include odd dimensions, MI padding and
    # rejection of holes/overlaps. A real frame never uses the sentinel.
    tiny={(0,0,0):[0,0,0,8,8]+[17]*64}
    raw,total,visible=prefilter_reference(tiny,5,7,8,1,0,0)
    require(total==64 and visible==35 and raw.startswith(b"PF 8 1 0 0 5 7 1\nPL 0 5 7 8 8\n"),"prefilter assembly self-test")
    for bad in ({},dict(tiny,**{}) | {(0,0,1):[0,0,1,4,4]+[17]*16},
                {(0,0,0):[0,0,0,4,4]+[17]*16}):
        try:
            prefilter_reference(bad,5,7,8,1,0,0)
        except RuntimeError:
            pass
        else:
            raise RuntimeError("prefilter assembly accepted bad coverage")
    identity={"file":"fixture.avif","sha256":"a"*64,"obu_sha256":"b"*64,"reference_sha256":"c"*64}
    require(reconstruction_identity(identity)=="fixture.avif","reconstruction identity self-test")
    for k in ("sha256","obu_sha256","reference_sha256"):
        for missing in (True,False):
            bad=dict(identity)
            if missing:del bad[k]
            else:bad[k]="invalid"
            try:
                reconstruction_identity(bad)
            except RuntimeError:
                pass
            else:
                raise RuntimeError("reconstruction identity accepted "+k)
    for ref_mode in (False,True):
        try:
            trace(b"UNKNOWN 0\n",ref_mode)
        except RuntimeError:
            pass
        else:
            raise RuntimeError("coefficient trace accepted unknown marker")
    for bad in (good.replace(b"END 0 1", b"END 0 2"),
                good.replace(b"END 0 1 1 2\n", b""),
                good.replace(b"TILE 0", b"TILE 1"),
                good + b"DONE\n"):
        try:
            native_coverage(bad,1,True)
        except RuntimeError:
            pass
        else:
            raise RuntimeError("coverage accepted malformed trace")

def main():
    comparator_self_test()
    if sys.argv[1:] == ["--self-test"]:
        print("Residual audit comparator and trace marker self-test PASS")
        return
    build = Path(sys.argv[1]).resolve()
    root = build / "av1-residual-audit"
    root.mkdir()
    fixtures = build / "avif-real/fixtures"
    manifest_path = fixtures / "manifest.json"
    manifest = json.loads(manifest_path.read_text())
    require(len(manifest["positive"]) == 31, "fixture count")
    report = {"status": "INFRASTRUCTURE_FAIL", "revision": manifest["revision"], "rows": []}
    def save():
        (root / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    try:
        exe, report["reference"] = build_reference(root)
        for item in manifest["positive"]:
            name = item["file"]
            require(Path(name).name == name and name.endswith(".avif"), "fixture name")
            src = fixtures / name
            require(digest(src.read_bytes()) == item["sha256"], "fixture hash")
            stem = root / src.stem
            obu = stem.with_suffix(".obu")
            run([build/"avif_container_probe", src, obu])
            payload = obu.read_bytes()
            require(digest(payload) == item["obu_sha256"], "OBU hash")
            ivf = stem.with_suffix(".ivf")
            w, h = item["expected"]["width"], item["expected"]["height"]
            ivf.write_bytes(struct.pack("<4sHH4sHHIIII", b"DKIF",0,32,b"AV01",w,h,1,1,1,0)
                            + struct.pack("<IQ",len(payload),0) + payload)
            ref = run([exe,"--threads","1","--framedelay","1","--demuxer","ivf",
                       "--muxer","null","-i",ivf,"-o","/dev/null"], timeout=90)
            reference = trace(ref.stdout, True)
            require(reference, "empty independent reference trace: " + name)
            native = run([build/"av1_residual_trace_probe",obu], check=False, timeout=90)
            require(native.returncode in (0,2,3), "native probe crash: " + name)
            require((native.stdout.rstrip().endswith(b"DONE")) == (native.returncode == 0), "native completion flag")
            nrows = trace(native.stdout)
            result = compare(nrows,reference)
            result["dequant"] = dequant_compare(native.stdout,ref.stdout)
            result["inverse4"] = inverse4_compare(native.stdout,ref.stdout)
            result["inverse8"] = inverse8_compare(native.stdout,ref.stdout)
            result["inverse16"] = inverse16_compare(native.stdout,ref.stdout)
            result["inverse32"] = inverse32_compare(native.stdout,ref.stdout)
            result["inverse64"] = inverse64_compare(native.stdout,ref.stdout)
            # Existing first-origin trace supplies the independently modeled tile count.
            expected_tiles = len(item["tx_expected"]["tx"])
            result["coverage"] = native_coverage(native.stdout, expected_tiles, native.returncode == 0)
            result.update({"file":name,"sha256":item["sha256"],"obu_sha256":item["obu_sha256"],
                           "native_exit":native.returncode,
                           "native_error":native.stderr.decode(errors="replace")[-1000:],
                           "native_sha256":digest(native.stdout),
                           "reference_sha256":digest(ref.stdout)})
            result["palette"] = palette_compare(native.stdout,ref.stdout)
            result["blocks"] = block_compare(native.stdout,ref.stdout,strict_edges=True)
            require(result["blocks"]["reference_leaves"]>0,"empty reference block trace")
            result["status"] = "EXACT" if native.returncode == 0 and result["first_difference"] is None and result["dequant"]["first_difference"] is None and result["inverse4"]["first_difference"] is None and result["inverse8"]["first_difference"] is None and result["inverse16"]["first_difference"] is None and result["inverse32"]["first_difference"] is None and result["inverse64"]["first_difference"] is None and result["palette"]["exact"] and result["blocks"]["exact"] else "MISMATCH"
            item["residual_audit"] = {"exit":native.returncode,"sha256":result["native_sha256"],"status":result["status"],
                                      "transforms":result["exact"],"coverage":result["coverage"],"dequant":result["dequant"],"inverse4":result["inverse4"],"inverse8":result["inverse8"],"inverse16":result["inverse16"],"inverse32":result["inverse32"],"inverse64":result["inverse64"]}
            report["rows"].append(result)
            stem.with_suffix(".native.txt").write_bytes(native.stdout)
            stem.with_suffix(".reference.txt").write_bytes(ref.stdout)
            stem.with_suffix(".native-error.txt").write_bytes(native.stderr)
            obu.unlink()
            ivf.unlink()
            save()
            print(name, result["status"], result["exact"], "/", result["reference_transforms"], flush=True)
        require(len(report["rows"]) == 31, "incomplete audit")
        report["exact_files"] = sum(x["status"] == "EXACT" for x in report["rows"])
        report["exact_transforms"] = sum(x["exact"] for x in report["rows"])
        report["reference_transforms"] = sum(x["reference_transforms"] for x in report["rows"])
        report["coverage"] = {k:sum(x["coverage"][k] for x in report["rows"])
                              for k in report["rows"][0]["coverage"]}
        report["palette"] = {k:sum(x["palette"][k] for x in report["rows"])
                             for k in ("color_records","maps","indices","y_cache_used","u_cache_used","y_cache_only","u_cache_only")}
        report["status"] = "MISMATCH"
        save()
        print("Independent palette qualification:",json.dumps(report["palette"],sort_keys=True),flush=True)
        print("Residual qualification coverage:", json.dumps(report["coverage"],sort_keys=True), flush=True)
        print("Residual qualification:", report["exact_files"], "/31 exact files;",
              report["exact_transforms"], "/", report["reference_transforms"], "exact transforms", flush=True)
        require(report["exact_files"] == 31 and
                report["exact_transforms"] == report["reference_transforms"] and
                report["reference_transforms"] > 0, "strict real residual parity")
        require(report["coverage"]["tiles"] == sum(len(x["tx_expected"]["tx"]) for x in manifest["positive"]),
                "tile termination coverage")
        require(report["coverage"]["y_palettes"] > 0 and report["coverage"]["uv_palettes"] > 0,
                "real palette coverage")
        require(report["palette"]["y_cache_used"] > 0 and report["palette"]["u_cache_used"] > 0,
                "real palette cache selection coverage")
        require(report["palette"]["maps"] == report["coverage"]["y_palettes"] + report["coverage"]["uv_palettes"],
                "palette map count")
        targeted(build,root,fixtures,manifest,exe,report,save)
        all_dq = [x["dequant"] for x in report["rows"] + report["intrabc_qualification"]]
        require(len(all_dq)==36 and all(x["first_difference"] is None and
                x["exact"]==x["reference_transforms"]==x["native_transforms"] and
                x["reference_transforms"]>0 for x in all_dq),"strict real dequant coverage")
        for mode in ("segqm","lossless"):
            selected=[x for x in report["rows"] if x["file"].endswith("-"+mode+".avif")]
            require(len(selected)==1 and selected[0]["dequant"]["nonzero"]>0,
                    "real dequant mode coverage: "+mode)
        report["dequant"] = {"files":len(all_dq), **{k:sum(v[k] for v in all_dq)
            for k in ("exact","reference_transforms","coefficient_slots","nonzero")}}
        require(report["dequant"]["exact"]==report["exact_transforms"]+report["intrabc_exact_transforms"],
                "signed/dequant transform count mismatch")
        manifest["dequant_status"]="PASS"
        manifest["dequant"]=report["dequant"]
        print("Strict real dequant qualification: 36/36 PASS",json.dumps(report["dequant"],sort_keys=True),flush=True)
        all_i4 = [x["inverse4"] for x in report["rows"]+report["intrabc_qualification"]]
        require(len(all_i4)==36 and all(v["first_difference"] is None and
                v["exact"]==v["reference_transforms"]==v["native_transforms"] for v in all_i4),
                "strict 4x4 inverse parity")
        summary = {k:sum(v[k] for v in all_i4) for k in
                   ("exact","reference_transforms","samples","nonzero","lossless","all_zero")}
        summary["types"]=sorted({t for v in all_i4 for t in v["types"]})
        summary["planes"]=sorted({p for v in all_i4 for p in v["planes"]})
        summary["files_with_coded_4x4"]=sum(v["exact"]>0 for v in all_i4)
        require(summary["exact"]>0 and summary["nonzero"]>0 and summary["lossless"]>0
                and summary["all_zero"]>0 and len(summary["types"])>1
                and summary["planes"]==[0,1,2],"mandatory real 4x4 coverage")
        report["inverse4"]=summary
        manifest["inverse4_status"]="PASS"
        manifest["inverse4"]=summary
        print("Strict real inverse 4x4 qualification PASS",json.dumps(summary,sort_keys=True),flush=True)
        all_i8=[x["inverse8"] for x in report["rows"]+report["intrabc_qualification"]]
        require(len(all_i8)==36 and all(v["first_difference"] is None and
                v["exact"]==v["reference_transforms"]==v["native_transforms"] for v in all_i8),
                "strict small inverse parity")
        small={k:sum(v[k] for v in all_i8) for k in
               ("exact","reference_transforms","samples","nonzero","all_zero")}
        small["sizes"]={k:sum(v["sizes"][k] for v in all_i8) for k in ("8x8","4x8","8x4")}
        small["types"]=sorted({t for v in all_i8 for t in v["types"]})
        small["planes"]=sorted({p for v in all_i8 for p in v["planes"]})
        small["files_with_coded_small"]=sum(v["exact"]>0 for v in all_i8)
        require(small["nonzero"]>0 and all(small["sizes"].values()) and
                len(small["types"])>1 and small["planes"]==[0,1,2],
                "mandatory real small inverse coverage")
        report["inverse8"]=small
        manifest["inverse8_status"]="PASS"
        manifest["inverse8"]=small
        print("Strict real inverse 8x8/4x8/8x4 qualification PASS",json.dumps(small,sort_keys=True),flush=True)
        all_i16=[x["inverse16"] for x in report["rows"]+report["intrabc_qualification"]]
        require(len(all_i16)==36 and all(v["first_difference"] is None and
                v["exact"]==v["reference_transforms"]==v["native_transforms"] for v in all_i16),
                "strict medium inverse parity")
        medium={k:sum(v[k] for v in all_i16) for k in
               ("exact","reference_transforms","samples","nonzero","all_zero")}
        medium["sizes"]={k:sum(v["sizes"][k] for v in all_i16)
                         for k in ("16x16","8x16","16x8","4x16","16x4")}
        medium["types"]=sorted({t for v in all_i16 for t in v["types"]})
        medium["planes"]=sorted({p for v in all_i16 for p in v["planes"]})
        medium["files_with_coded_medium"]=sum(v["exact"]>0 for v in all_i16)
        medium["missing_real_sizes"]=[k for k,v in medium["sizes"].items() if not v]
        require(medium["nonzero"]>0 and medium["sizes"]["16x16"]>0,
                "mandatory real medium inverse coverage")
        report["inverse16"]=medium
        manifest["inverse16_status"]="PASS"
        manifest["inverse16"]=medium
        print("Strict real inverse medium qualification PASS",json.dumps(medium,sort_keys=True),flush=True)
        all_i32=[x["inverse32"] for x in report["rows"]+report["intrabc_qualification"]]
        require(len(all_i32)==36 and all(v["first_difference"] is None and
                v["exact"]==v["reference_transforms"]==v["native_transforms"] for v in all_i32),
                "strict large inverse parity")
        large={k:sum(v[k] for v in all_i32) for k in
               ("exact","reference_transforms","samples","nonzero","all_zero")}
        large["sizes"]={k:sum(v["sizes"][k] for v in all_i32)
                         for k in ("32x32","16x32","32x16","8x32","32x8")}
        large["types"]=sorted({t for v in all_i32 for t in v["types"]})
        large["planes"]=sorted({p for v in all_i32 for p in v["planes"]})
        large["files_with_coded_large"]=sum(v["exact"]>0 for v in all_i32)
        large["missing_real_sizes"]=[k for k,v in large["sizes"].items() if not v]
        require(large["nonzero"]>0 and large["sizes"]["32x32"]>0,
                "mandatory real large inverse coverage")
        report["inverse32"]=large
        manifest["inverse32_status"]="PASS"
        manifest["inverse32"]=large
        print("Strict real inverse large qualification PASS",json.dumps(large,sort_keys=True),flush=True)
        all_i64=[x["inverse64"] for x in report["rows"]+report["intrabc_qualification"]]
        require(len(all_i64)==36 and all(v["first_difference"] is None and
                v["exact"]==v["reference_transforms"]==v["native_transforms"] for v in all_i64),
                "strict 64-side inverse parity")
        full={k:sum(v[k] for v in all_i64) for k in
               ("exact","reference_transforms","samples","nonzero","all_zero")}
        full["sizes"]={k:sum(v["sizes"][k] for v in all_i64)
                         for k in ("64x64","32x64","64x32","16x64","64x16")}
        full["types"]=sorted({t for v in all_i64 for t in v["types"]})
        full["planes"]=sorted({p for v in all_i64 for p in v["planes"]})
        full["files_with_coded_64"]=sum(v["exact"]>0 for v in all_i64)
        full["missing_real_sizes"]=[k for k,v in full["sizes"].items() if not v]
        require(full["nonzero"]>0 and full["sizes"]["64x64"]>0 and full["types"]==[0],
                "mandatory real 64-side inverse coverage")
        # All coefficient records now belong to exactly one qualified size group.
        groups=[report[k] for k in ("inverse4","inverse8","inverse16","inverse32")]+[full]
        require(sum(v["exact"]+v["all_zero"] for v in groups)==report["dequant"]["exact"],
                "inverse coverage does not account for every dequant transform")
        report["inverse64"]=full
        manifest["inverse64_status"]="PASS"
        manifest["inverse64"]=full
        print("Strict real inverse 64-side qualification PASS",json.dumps(full,sort_keys=True),flush=True)
        report["inverse_vectors"]=independent_inverse_vectors(build,root,fixtures)
        manifest["inverse_vectors"]=report["inverse_vectors"]
        inverse_real_targets(build,root,fixtures,manifest,exe,report,save)
        report["basic_prediction"]=independent_basic_prediction(build,root,fixtures)
        manifest["basic_prediction"]=report["basic_prediction"]
        report["filter_intra"]=independent_filter_intra(build,root,fixtures)
        manifest["filter_intra"]=report["filter_intra"]
        report["directional_prediction"]=independent_directional_prediction(build,root,fixtures)
        manifest["directional_prediction"]=report["directional_prediction"]
        report["filtered_prediction"]=independent_filtered_prediction(build,root,fixtures)
        manifest["filtered_prediction"]=report["filtered_prediction"]
        report["edge_preparation"]=independent_edge_preparation(build,root,fixtures)
        manifest["edge_preparation"]=report["edge_preparation"]
        report["raster_prediction"]=independent_raster_prediction(build,root,fixtures)
        manifest["raster_prediction"]=report["raster_prediction"]
        report["filter_raster"]=independent_filter_raster(build,root,fixtures)
        manifest["filter_raster"]=report["filter_raster"]
        report["palette_prediction"]=independent_palette_prediction(build,root,fixtures)
        manifest["palette_prediction"]=report["palette_prediction"]
        report["cfl_prediction"]=independent_cfl_prediction(build,root,fixtures)
        manifest["cfl_prediction"]=report["cfl_prediction"]
        report["intrabc_prediction"]=independent_intrabc_prediction(build,root,fixtures)
        manifest["intrabc_prediction"]=report["intrabc_prediction"]
        edge_rows=report["rows"]+report["intrabc_qualification"]+report["inverse_target_search"]["selected"]
        require(len(edge_rows)==47 and all(x["blocks"]["edge_exact"] and
                x["blocks"]["edge_records"]==x["blocks"]["reference_leaves"]>0 for x in edge_rows),
                "strict real partition edge coverage")
        edge_summary={"status":"PASS","files":len(edge_rows),
                      "leaves":sum(x["blocks"]["edge_records"] for x in edge_rows),
                      "masks":sorted({m for x in edge_rows for m in x["blocks"]["edge_masks"]})}
        require(edge_summary["leaves"]>0 and len(edge_summary["masks"])>=4,"partition edge mask diversity")
        report["partition_edges"]=manifest["partition_edges"]=edge_summary
        print("Strict real partition edge qualification PASS",json.dumps(edge_summary,sort_keys=True),flush=True)
        skip_rows=ordinary_intra_skip_qualification(build,root,fixtures,manifest,exe,report,save)
        edge_rows=edge_rows+skip_rows
        off_rows=edge_filter_disabled_qualification(build,root,fixtures,manifest,exe,report,save)
        edge_rows=edge_rows+off_rows
        require(len(edge_rows)==50 and all(x["blocks"]["prediction_edge_exact"] for x in edge_rows),
                "strict real prediction edge coverage")
        pred_summary={"status":"PASS","files":len(edge_rows),
                      "files_with_prediction":sum(x["blocks"]["prediction_edges"]>0 for x in edge_rows),
                      "transforms":sum(x["blocks"]["prediction_edges"] for x in edge_rows),
                      "skipped":sum(x["blocks"]["prediction_edge_skipped"] for x in edge_rows),
                      "planes":sorted({p for x in edge_rows for p in x["blocks"]["prediction_edge_planes"]}),
                      "extension_pairs":sorted({p for x in edge_rows for p in x["blocks"]["prediction_edge_pairs"]}),
                      "availability_pairs":sorted({p for x in edge_rows for p in x["blocks"]["prediction_edge_availability"]})}
        pred_summary["ordinary_skip_files"]=len(skip_rows)
        pred_summary["edge_filter_disabled_files"]=len(off_rows)
        report["prediction_edges"]=pred_summary
        save()
        print("Transform edge coverage observed",json.dumps(pred_summary,sort_keys=True),flush=True)
        require(pred_summary["files_with_prediction"]>0 and pred_summary["transforms"]>pred_summary["skipped"]>=640
                and pred_summary["planes"]==[0,1,2] and pred_summary["extension_pairs"]==[0,1,2,3]
                and pred_summary["availability_pairs"]==[0,1,2,3],"prediction edge coverage diversity")
        report["prediction_edges"]=manifest["prediction_edges"]=pred_summary
        print("Strict real transform edge qualification PASS",json.dumps(pred_summary,sort_keys=True),flush=True)
        smooth_summary={"status":"COVERAGE_FAIL","files":len(edge_rows),"predictions":pred_summary["transforms"],
                        "smooth":sum(x["blocks"]["prediction_smooth"] for x in edge_rows),
                        "filtered":sum(x["blocks"]["prediction_filtered"] for x in edge_rows),
                        "smooth_filtered":sum(x["blocks"]["prediction_smooth_filtered"] for x in edge_rows),
                        "unfiltered":sum(x["blocks"]["prediction_edges"]-x["blocks"]["prediction_filtered"] for x in edge_rows),
                        "smooth_unfiltered":sum(x["blocks"]["prediction_smooth"]-x["blocks"]["prediction_smooth_filtered"] for x in edge_rows),
                        "smooth_planes":sorted({p for x in edge_rows for p in x["blocks"]["prediction_smooth_planes"]})}
        report["smooth_context"]=smooth_summary
        save()
        print("Smooth context coverage observed",json.dumps(smooth_summary,sort_keys=True),flush=True)
        require(smooth_summary["predictions"]>smooth_summary["smooth"]>0 and
                smooth_summary["predictions"]>smooth_summary["filtered"]>0 and
                smooth_summary["smooth_filtered"]>0 and smooth_summary["unfiltered"]==62 and
                smooth_summary["smooth_unfiltered"]==8 and smooth_summary["smooth_planes"]==[0,1,2],
                "smooth context coverage diversity")
        smooth_summary["status"]="PASS"
        manifest["smooth_context"]=smooth_summary
        print("Strict real smooth neighbor qualification PASS",json.dumps(smooth_summary,sort_keys=True),flush=True)
        manifest["real_filter_raster"]=real_filter_raster(build,root,fixtures,edge_rows,report,save)
        manifest["real_palette_prediction"]=real_palette_prediction(root,edge_rows,report,save)
        manifest["real_cfl_raster"]=real_cfl_raster(build,root,fixtures,edge_rows,report,save)
        half_rows=intrabc_fractional_targets(build,root,fixtures,manifest,exe,report,save)
        manifest["real_intrabc_raster"]=real_intrabc_raster(build,root,fixtures,edge_rows,report,save,half_rows)
        manifest["real_reconstruction"]=real_reconstruction(build,root,fixtures,[*edge_rows,*half_rows],report,save)
        manifest["real_prefilter_frames"]=real_prefilter_frames(build,root,fixtures,manifest,[*edge_rows,*half_rows],report,save)
        report["deblock_kernel"]=manifest["deblock_kernel"]=independent_deblock(build,root,fixtures)
        report["deblock_levels"]=manifest["deblock_levels"]=independent_deblock_levels(build,root,fixtures)
        manifest["real_deblock_map"]=real_deblock_map(build,root,fixtures,[*edge_rows,*half_rows],report,save)
        manifest["real_deblocked_frames"]=real_deblocked_frames(build,root,fixtures,exe,manifest,[*edge_rows,*half_rows],report,save)
        report["cdef_kernels"]=manifest["cdef_kernels"]=independent_cdef(build,root,fixtures)
        manifest["real_cdef_map"]=real_cdef_map(build,root,fixtures,manifest,[*edge_rows,*half_rows],report,save)
        manifest["real_cdef_params"]=real_cdef_params(build,root,fixtures,manifest,[*edge_rows,*half_rows],report,save)
        manifest["real_cdef_frames"]=real_cdef_frames(build,root,fixtures,exe,manifest,[*edge_rows,*half_rows],report,save)
        report["wiener_kernel"]=manifest["wiener_kernel"]=independent_wiener(build,root,fixtures)
        manifest["real_restoration_map"]=real_restoration_map(build,root,fixtures,manifest,[*edge_rows,*half_rows],report,save)
        manifest["real_wiener_halo"]=real_wiener_halo(build,root,fixtures,manifest,[*edge_rows,*half_rows],report,save)
        manifest["wiener_extended_targets"]=wiener_extended_targets(build,root,fixtures,manifest,exe,report,save)
        manifest["real_wiener_frames"]=real_wiener_frames(build,root,fixtures,exe,manifest,[*edge_rows,*half_rows],report,save)
        report["sgr_kernel"]=manifest["sgr_kernel"]=independent_sgr(build,root,fixtures)
        manifest["real_sgr_map"]=real_sgr_map(build,root,fixtures,manifest,[*edge_rows,*half_rows],report,save)
        manifest["real_sgr_halo"]=real_sgr_halo(build,root,fixtures,manifest,[*edge_rows,*half_rows],report,save)
        manifest["sgr_extended_targets"]=sgr_extended_targets(build,root,fixtures,manifest,exe,report,save)
        manifest["real_sgr_frames"]=real_sgr_frames(build,root,fixtures,exe,manifest,[*edge_rows,*half_rows],report,save)
        manifest["real_restored_frames"]=real_restored_frames(build,root,fixtures,exe,manifest,[*edge_rows,*half_rows],report,save)
        manifest["real_native_rasters"]=real_native_rasters(build,root,fixtures,manifest,[*edge_rows,*half_rows],report,save)
        report["grain_primitives"]=manifest["grain_primitives"]=independent_grain(build,root,fixtures)
        report["grain_application"]=manifest["grain_application"]=independent_grain_application(build,root,fixtures)
        report["superres_kernel"]=manifest["superres_kernel"]=independent_superres(build,root,fixtures)
        manifest["real_superres_frames"]=real_superres_frames(build,root,fixtures,exe,manifest,report,save)
        manifest["real_superres_restoration"]=real_superres_restoration(build,root,fixtures,exe,manifest,report,save)
        manifest["real_superres_multi"]=real_superres_restoration(build,root,fixtures,exe,manifest,report,save,multi=True)
        manifest["real_grain_frames"]=real_grain_frames(build,root,fixtures,exe,manifest,report,save)
        manifest["av1_color"]=independent_av1_color(build,root,fixtures,manifest,report,save)
        from avif_direct_qualification import qualify as qualify_avif_direct
        direct_ff,_,direct_env=screen_tools(build,manifest["revision"])
        manifest["avif_direct"]=qualify_avif_direct(build,root,fixtures,manifest,report,save,direct_ff,direct_env)
        from avif_raster_qualification import qualify as qualify_avif_raster
        manifest["avif_raster"]=qualify_avif_raster(build,root,fixtures,manifest,report,save,direct_ff,direct_env)
        report["status"] = "PASS"  # strict real corpus, inverse vectors, targeted coverage and prediction
        manifest_path.write_text(json.dumps(manifest,indent=2)+"\n")
        print("Strict real residual parity and tile termination PASS", flush=True)
    except Exception as e:
        report["error"] = str(e)
        raise
    finally:
        save()

if __name__ == "__main__":
    main()
