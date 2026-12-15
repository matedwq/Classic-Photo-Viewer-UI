#!/usr/bin/env python3
"""Test-only independent AVIF encoder/demuxer/decoder oracle (not a native pixel test)."""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

def require(ok, message):
    if not ok:
        raise RuntimeError(message)

def sha(b):
    return hashlib.sha256(b).hexdigest()

def run(args):
    p = subprocess.run([str(x) for x in args], capture_output=True, timeout=90)
    require(p.returncode == 0, f"{args}: {p.returncode}: {p.stderr.decode(errors='replace')[-4000:]}")
    return p.stdout

def fingerprint(name):
    exe = shutil.which(name)
    require(exe, f"Required test-only tool {name} missing; no skip or installation")
    exe = Path(exe).resolve()
    version = run([exe, "-version"]).decode()
    deps = re.sub(r"\s+\(0x[0-9a-fA-F]+\)", "", run(["ldd", exe]).decode())
    require("not found" not in deps, f"{name}: missing dependency")
    libraries = {}
    for line in deps.splitlines():
        match = re.search(r"=>\s+(/\S+)(?:\s|$)", line)
        if match and re.search(r"lib(?:aom|dav1d|avcodec|avformat|avutil|swscale)\.", line):
            p = Path(match.group(1)).resolve()
            libraries[str(p)] = sha(p.read_bytes())
    return {"path": str(exe), "sha256": sha(exe.read_bytes()), "version": version,
            "linked_libraries": libraries, "ldd": deps}

def boxes(data, start, end):
    # Independent, limited walker for FFmpeg-authored single-primary fixtures.
    while start < end:
        require(end-start >= 8, "oracle box header")
        n = int.from_bytes(data[start:start+4], "big")
        kind = data[start+4:start+8]
        require(n >= 8 and n <= end-start, "oracle fixture box size")
        yield kind, start+8, start+n
        start += n

def one(data, start, end, kind):
    found = [(p,e) for k,p,e in boxes(data,start,end) if k == kind]
    require(len(found)==1, f"oracle expected one {kind!r}")
    return found[0]

def config_location(data):
    m,e = one(data,0,len(data),b"meta")
    p,e = one(data,m+4,e,b"iprp")
    p,e = one(data,p,e,b"ipco")
    return one(data,p,e,b"av1C")

def obus(data):
    rows = []
    pos = 0
    while pos < len(data):
        start = pos
        h = data[pos]
        pos += 1
        require(h & 0x83 == 2, "oracle OBU flags")
        if h & 4:
            require(pos < len(data) and data[pos] == 0, "oracle OBU extension")
            pos += 1
        chunks = []
        for _ in range(8):
            require(pos < len(data), "oracle OBU size truncation")
            v = data[pos]
            pos += 1
            chunks.append(v & 127)
            if v < 128:
                break
        else:
            raise RuntimeError("oracle OBU unterminated length")
        size = sum(v * 128**i for i,v in enumerate(chunks))
        require(size <= min(len(data)-pos, 0xffffffff), "oracle OBU payload bounds")
        rows.append([(h >> 3) & 15, start, pos, size])
        pos += size
    return rows

def primary_id(data):
    m,e = one(data,0,len(data),b"meta")
    p,e = one(data,m+4,e,b"pitm")
    raw = data[p:e]
    require(len(raw)>=4 and raw[1:4]==b"\0\0\0", "oracle pitm flags")
    require((raw[0]==0 and len(raw)==6) or (raw[0]==1 and len(raw)==8), "oracle pitm version/size")
    item = int.from_bytes(raw[4:],"big")
    require(item>0,"oracle pitm id")
    return item

def trace_sequence(ff, src, log, still, conf, fmt, profile):
    # Compare against the independent FFmpeg coded-bitstream reader, not
    # its demuxer's potentially synthesized codec extradata.
    cmd = [ff,"-hide_banner","-loglevel","info","-i",str(src),"-map","0:v:0",
           "-c:v","copy","-bsf:v","trace_headers","-f","null","-"]
    result = subprocess.run(cmd,capture_output=True,timeout=90)
    trace = result.stderr.decode(errors="replace")
    log.write_text(trace)
    require(result.returncode==0,src.name+" trace_headers failed")
    fields = {}
    for k,v in re.findall(r"\]\s+\d+\s+(\w+(?:\[\d+\])?)\s+[01]+\s*=\s*(\d+)\s*$",trace,re.M):
        fields.setdefault(k,set()).add(int(v))
    def exact(key, value, default=None):
        actual=fields.get(key,{default} if default is not None else set())
        require(actual=={value},f"{src.name} trace {key}: {actual} != {value}")
    depth,mono,sx,sy = pixel_format(fmt)
    require(len(conf)>=4 and conf[0]==0x81,src.name+" av1C marker/version")
    require(conf[1]>>5==profile,src.name+" av1C profile vs decoder")
    require(((conf[2]>>4)&1,(conf[2]>>3)&1,(conf[2]>>2)&1)==(mono,sx,sy),
            src.name+" av1C monochrome/subsampling vs decoder")
    require(((conf[2]>>6)&1,(conf[2]>>5)&1)==(int(depth>8),int(depth==12)),
            src.name+" av1C depth vs decoder")
    require(conf[3]&0xe0==0 and (conf[3]&0x10 or not conf[3]&15),
            src.name+" av1C delay/reserved bits")
    exact("seq_profile",profile)
    exact("seq_level_idx[0]",conf[1]&31)
    exact("seq_tier[0]",conf[2]>>7,0)
    exact("high_bitdepth",int(depth>8))
    exact("twelve_bit",int(depth==12),0)
    exact("mono_chrome",mono,0 if profile==1 else None)
    exact("subsampling_x",sx,sx) # omitted where implied by profile/color config
    exact("subsampling_y",sy,sy)
    exact("chroma_sample_position",conf[2]&3,0)
    exact("reduced_still_picture_header",still)
    if still:
        exact("still_picture",1)
    return {k:sorted(v) for k,v in fields.items() if k in {
        "seq_profile","seq_level_idx[0]","seq_tier[0]","high_bitdepth","twelve_bit",
        "mono_chrome","subsampling_x","subsampling_y","chroma_sample_position",
        "still_picture","reduced_still_picture_header"}}

def native_sequence_expected(log, conf, fmt, profile, still):
    # Independent trace, only sequence-header records (not frame fields).
    fields={}
    active=False
    for line in log.read_text().splitlines():
        if "Sequence Header" in line:
            active=True
        elif any(marker in line for marker in ("Frame Header","Temporal Delimiter","Tile Group","Metadata OBU","Padding OBU")):
            active=False
        if active:
            match=re.search(r"\]\s+\d+\s+(\w+(?:\[\d+\])?)\s+[01]+\s*=\s*(\d+)\s*$",line)
            if match:
                k,v=match.groups()
                fields.setdefault(k,set()).add(int(v))
    def value(name,default=None):
        v=fields.get(name)
        if v is None:
            require(default is not None,"missing sequence trace field "+name)
            return default
        require(len(v)==1,"ambiguous sequence trace field "+name)
        return next(iter(v))
    depth,mono,sx,sy=pixel_format(fmt)
    reduced=value("reduced_still_picture_header")
    require(reduced==still,"sequence reduced flag")
    if not reduced:
        require(value("timing_info_present_flag")==0 and value("operating_points_cnt_minus_1")==0 and value("operating_point_idc[0]")==0,"sequence oracle scope")
    frame_id=value("frame_id_numbers_present_flag",0 if reduced else None)
    delta=value("delta_frame_id_length_minus_2")+2 if frame_id else 0
    length=delta+value("additional_frame_id_length_minus_1")+1 if frame_id else 0
    order=value("enable_order_hint",0 if reduced else None)
    screen=2 if reduced or value("seq_choose_screen_content_tools") else value("seq_force_screen_content_tools")
    integer=2 if reduced or not screen or value("seq_choose_integer_mv") else value("seq_force_integer_mv")
    desc=value("color_description_present_flag")
    cp,tc,mc=(value("color_primaries"),value("transfer_characteristics"),value("matrix_coefficients")) if desc else (2,2,2)
    rgb=(not mono and (cp,tc,mc)==(1,13,0))
    delay=value("initial_display_delay_present_for_this_op[0]",0)
    return dict(profile=profile,level=value("seq_level_idx[0]"),tier=value("seq_tier[0]",0),
        still_picture=value("still_picture"),reduced=reduced,width_bits=value("frame_width_bits_minus_1")+1,
        height_bits=value("frame_height_bits_minus_1")+1,max_width=value("max_frame_width_minus_1")+1,
        max_height=value("max_frame_height_minus_1")+1,initial_delay_present=delay,
        initial_delay_minus_one=value("initial_display_delay_minus_1[0]") if delay else 0,
        frame_id_present=frame_id,delta_frame_id_length=delta,frame_id_length=length,
        sb128=value("use_128x128_superblock"),filter_intra=value("enable_filter_intra"),
        intra_edge_filter=value("enable_intra_edge_filter"),interintra=value("enable_interintra_compound",0 if reduced else None),
        masked_compound=value("enable_masked_compound",0 if reduced else None),
        warped_motion=value("enable_warped_motion",0 if reduced else None),dual_filter=value("enable_dual_filter",0 if reduced else None),
        order_hint=order,jnt_comp=value("enable_jnt_comp",0 if not order else None),
        ref_frame_mvs=value("enable_ref_frame_mvs",0 if not order else None),screen_tools=screen,integer_mv=integer,
        order_hint_bits=value("order_hint_bits_minus_1")+1 if order else 0,superres=value("enable_superres"),
        cdef=value("enable_cdef"),restoration=value("enable_restoration"),depth=depth,mono=mono,
        color_description=desc,primaries=cp,transfer=tc,matrix=mc,full_range=1 if rgb else value("color_range"),
        sx=sx,sy=sy,chroma_position=conf[2]&3,separate_uv_delta_q=0 if mono else value("separate_uv_delta_q"),
        film_grain=value("film_grain_params_present"))

def native_frame_prefix_expected(log, seq, payload):
    # FFmpeg trace bit positions are relative to the start of this OBU.
    # The difference from the first frame field to uniform_tile_spacing_flag
    # is an independent exact bit cursor, irrespective of header/LEB size.
    fields={}
    active=False
    headers=0
    for line in log.read_text().splitlines():
        if re.search(r"\]\s+Frame Header\s*$",line):
            active=True
            headers+=1
        elif re.search(r"\]\s+(Sequence Header|Tile Group|Temporal Delimiter|Metadata OBU|Padding OBU)\s*$",line):
            active=False
        if active:
            m=re.search(r"\]\s+(\d+)\s+(\w+)\s+[01]+\s*=\s*(\d+)\s*$",line)
            if m:
                offset,k,v=m.groups()
                if k=="uniform_tile_spacing_flag":
                    fields[k]=(int(offset),int(v))
                    active=False
                else:
                    require(k not in fields,"duplicate frame prefix trace "+k)
                    fields[k]=(int(offset),int(v))
    require(headers==1,"one independent frame header trace required")
    def value(k, default=None):
        if k in fields:return fields[k][1]
        require(default is not None,"missing frame trace field "+k)
        return default
    reduced=seq["reduced"]
    show_existing=value("show_existing_frame",0 if reduced else None)
    frame_type=value("frame_type",0 if reduced else None)
    show=value("show_frame",1 if reduced else None)
    require((show_existing,frame_type,show)==(0,0,1),"reference shown keyframe")
    disable=value("disable_cdf_update")
    screen=value("allow_screen_content_tools") if seq["screen_tools"]==2 else seq["screen_tools"]
    integer=(value("force_integer_mv") if seq["integer_mv"]==2 else seq["integer_mv"]) if screen else 0
    override=value("frame_size_override_flag",0 if reduced else None)
    upscaled=value("frame_width_minus_1")+1 if override else seq["max_width"]
    height=value("frame_height_minus_1")+1 if override else seq["max_height"]
    superres=value("use_superres") if seq["superres"] else 0
    denom=value("coded_denom")+9 if superres else 8
    width=(upscaled*8+denom//2)//denom
    render=value("render_and_frame_size_different")
    rw=value("render_width_minus_1")+1 if render else upscaled
    rh=value("render_height_minus_1")+1 if render else height
    intrabc=value("allow_intrabc") if screen and upscaled==width else 0
    end_cdf=1 if reduced or disable else value("disable_frame_end_update_cdf")
    start="disable_cdf_update" if reduced else "show_existing_frame"
    require(start in fields and "uniform_tile_spacing_flag" in fields,"frame bit boundary missing")
    frames=[row for row in obus(payload) if row[0] in (3,6)]
    require(len(frames)==1,"one frame OBU expected")
    kind,offset,pos,size=frames[0]
    require(fields[start][0]==8*(pos-offset),"reference first bit vs OBU payload offset")
    prefix=fields["uniform_tile_spacing_flag"][0]-fields[start][0]
    require(0<prefix<size*8,"reference tile info boundary")
    return dict(show_existing=show_existing,frame_type=frame_type,show_frame=show,showable=0,error_resilient=1,
        disable_cdf=disable,screen_tools=screen,integer_mv_signaled=integer,integer_mv=1,
        current_frame_id=value("current_frame_id") if seq["frame_id_present"] else 0,size_override=override,
        order_hint=value("order_hint") if seq["order_hint_bits"] else 0,primary_ref=7,refresh_flags=255,
        upscaled_width=upscaled,width=width,height=height,use_superres=superres,superres_denom=denom,
        render_different=render,render_width=rw,render_height=rh,mi_cols=2*((width+7)//8),mi_rows=2*((height+7)//8),
        intrabc=intrabc,disable_end_cdf=end_cdf,tile_info_bit_offset=prefix)

def native_tile_expected(log, seq, frame):
    fields={}
    active=False
    for line in log.read_text().splitlines():
        m=re.search(r"\]\s+(\d+)\s+(\w+(?:\[\d+\])?)\s+[01]+\s*=\s*(\d+)\s*$",line)
        if not m:continue
        offset,k,v=m.groups()
        if k=="uniform_tile_spacing_flag":active=True
        if active:
            require(k not in fields,"duplicate tile trace "+k)
            fields[k]=(int(offset),int(v))
            if k=="base_q_idx":break
    def value(k,default=None):
        if k in fields:return fields[k][1]
        require(default is not None,"missing tile trace "+k)
        return default
    uniform=value("uniform_tile_spacing_flag")
    unit=32 if seq["sb128"] else 16
    cols=(frame["mi_cols"]+unit-1)//unit
    rows=(frame["mi_rows"]+unit-1)//unit
    def axis(n,mi,key,stem):
        if uniform:
            log2=value(key,0 if n==1 else None)
            size=(n+(1<<log2)-1)>>log2
            return log2,[i*unit for i in range(0,n,size)]+[mi]
        starts=[0]
        i=0
        total=0
        while total<n:
            # ns(1) has zero coded bits and may not produce a trace row.
            name=f"{stem}[{i}]"
            if name not in fields:
                require(n-total==1,"missing nonuniform tile trace "+name)
            total+=value(name,0)+1
            require(total<=n and i<64,"reference tile extent")
            starts.append(mi if total==n else total*unit)
            i+=1
        return (i-1).bit_length(),starts
    cl,cs=axis(cols,frame["mi_cols"],"tile_cols_log2","width_in_sbs_minus_1")
    rl,rs=axis(rows,frame["mi_rows"],"tile_rows_log2","height_in_sbs_minus_1")
    cid=value("context_update_tile_id") if cl+rl else 0
    size=value("tile_size_bytes_minus1")+1 if cl+rl else 0
    require(cid<(len(cs)-1)*(len(rs)-1),"reference context tile ID")
    require("base_q_idx" in fields,"reference quant boundary")
    return dict(uniform=uniform,sb_cols=cols,sb_rows=rows,cols_log2=cl,rows_log2=rl,context_id=cid,size_bytes=size,
        col_starts=cs,row_starts=rs,quant_bit_offset=frame["tile_info_bit_offset"]+fields["base_q_idx"][0]-fields["uniform_tile_spacing_flag"][0])

def native_quant_expected(log, seq, frame, tile):
    fields={}
    active=False
    boundary=None
    for line in log.read_text().splitlines():
        m=re.search(r"\]\s+(\d+)\s+([\w.\[\]]+)\s+[01]+\s*=\s*(-?\d+)\s*$",line)
        if not m:continue
        off,k,v=m.groups()
        if k=="base_q_idx":active=True
        if not active:continue
        if not (k in {"base_q_idx","diff_uv_delta","using_qmatrix","qm_y","qm_u","qm_v","segmentation_enabled",
                     "delta_q_present","delta_q_res","delta_lf_present","delta_lf_res","delta_lf_multi"}
                or re.fullmatch(r"delta_q_[yuv]_[da]c\.(delta_coded|delta_q)",k)
                or re.fullmatch(r"feature_(enabled|value)\[\d+\]\[\d+\]",k)):
            boundary=int(off)
            break
        require(k not in fields,"duplicate quantization trace "+k)
        fields[k]=(int(off),int(v))
    def val(k,default=None):
        if k in fields:return fields[k][1]
        require(default is not None,"missing quantization trace "+k)
        return default
    def delta(k):
        return val(k+".delta_q") if val(k+".delta_coded") else 0
    base=val("base_q_idx")
    y=delta("delta_q_y_dc")
    diff=val("diff_uv_delta") if not seq["mono"] and seq["separate_uv_delta_q"] else 0
    u_dc=delta("delta_q_u_dc") if not seq["mono"] else 0
    u_ac=delta("delta_q_u_ac") if not seq["mono"] else 0
    v_dc=delta("delta_q_v_dc") if diff else u_dc
    v_ac=delta("delta_q_v_ac") if diff else u_ac
    matrix=val("using_qmatrix")
    my=val("qm_y") if matrix else 0
    mu=val("qm_u") if matrix else 0
    mv=val("qm_v") if matrix and seq["separate_uv_delta_q"] else mu
    seg=val("segmentation_enabled")
    enabled=[];data=[]
    limits=[255,63,63,63,63,7,0,0]
    for i in range(8):
        for j in range(8):
            e=val(f"feature_enabled[{i}][{j}]") if seg else 0
            raw=val(f"feature_value[{i}][{j}]") if e and j<6 else 0
            enabled.append(e);data.append(max(-limits[j] if j<5 else 0,min(limits[j],raw)))
    dq=val("delta_q_present") if base else 0
    dqr=val("delta_q_res") if dq else 0
    lf=val("delta_lf_present") if dq and not frame["intrabc"] else 0
    lfr=val("delta_lf_res") if lf else 0
    lfm=val("delta_lf_multi") if lf else 0
    sq=[max(0,min(255,base+data[i*8])) for i in range(8)]
    loss=[int(not(q or y or u_dc or u_ac or v_dc or v_ac)) for q in sq]
    coded=int(all(loss))
    require(boundary is not None and boundary>fields["base_q_idx"][0],"missing next header bit boundary")
    return dict(base_q=base,diff_uv=diff,using_qmatrix=matrix,qm_y=my,qm_u=mu,qm_v=mv,
        y_dc=y,u_dc=u_dc,u_ac=u_ac,v_dc=v_dc,v_ac=v_ac,segmentation=seg,update_map=seg,temporal_update=0,update_data=seg,
        pre_skip=int(any(e and k%8>=5 for k,e in enumerate(enabled))),
        last_active=max([k//8 for k,e in enumerate(enabled) if e]+[0]),feature_enabled=enabled,feature_data=data,
        delta_q_present=dq,delta_q_res=dqr,delta_lf_present=lf,delta_lf_res=lfr,delta_lf_multi=lfm,
        segment_q=sq,lossless=loss,coded_lossless=coded,all_lossless=int(coded and frame["width"]==frame["upscaled_width"]),
        filter_bit_offset=tile["quant_bit_offset"]+boundary-fields["base_q_idx"][0])

def native_filter_expected(log, seq, frame, quant, payload):
    fields={}
    frames=[row for row in obus(payload) if row[0] in (3,6)]
    require(len(frames)==1,"one frame OBU for filter reference")
    kind,offset,pos,size=frames[0]
    start=8*(pos-offset)+quant["filter_bit_offset"]
    # Read reference trace fields between independent quant boundary and reduced_tx_set.
    in_frame=False
    for line in log.read_text().splitlines():
        if re.search(r"\]\s+Frame Header\s*$",line):in_frame=True
        if not in_frame:continue
        m=re.search(r"\]\s+(\d+)\s+([\w.\[\]]+)\s+[01]+\s*=\s*(-?\d+)\s*$",line)
        if not m:continue
        off,key,value=m.groups()
        off=int(off)
        if off<start:continue
        require(key not in fields,"duplicate filter trace "+key)
        fields[key]=(off,int(value))
        if key=="reduced_tx_set":break
    require(fields and next(iter(fields.values()))[0]==start,"reference filter start bit")
    def val(k,default=None):
        if k in fields:return fields[k][1]
        require(default is not None,"missing filter trace "+k)
        return default
    coded=quant["coded_lossless"]
    all_lossless=quant["all_lossless"]
    intrabc=frame["intrabc"]
    mono=seq["mono"]
    levels=[0]*4
    sharp=enabled=update=0
    ru=[0]*8;rd=[1,0,0,0,-1,0,-1,-1]
    mu=[0]*2;md=[0]*2
    if not coded and not intrabc:
        levels[:2]=[val(f"loop_filter_level[{i}]") for i in range(2)]
        if not mono and any(levels[:2]):levels[2:]=[val(f"loop_filter_level[{i}]") for i in range(2,4)]
        sharp=val("loop_filter_sharpness")
        enabled=val("loop_filter_delta_enabled")
        update=val("loop_filter_delta_update") if enabled else 0
        if update:
            for i in range(8):
                ru[i]=val(f"update_ref_delta[{i}]")
                if ru[i]:rd[i]=val(f"loop_filter_ref_deltas[{i}]")
            for i in range(2):
                mu[i]=val(f"update_mode_delta[{i}]")
                if mu[i]:md[i]=val(f"loop_filter_mode_deltas[{i}]")
    damping=3;bits=0
    yp=[0]*8;ys=[0]*8;up=[0]*8;us=[0]*8
    if not coded and not intrabc and seq["cdef"]:
        damping=val("cdef_damping_minus_3")+3
        bits=val("cdef_bits")
        for i in range(1<<bits):
            yp[i]=val(f"cdef_y_pri_strength[{i}]")
            ys[i]=val(f"cdef_y_sec_strength[{i}]")
            if ys[i]==3:ys[i]=4
            if not mono:
                up[i]=val(f"cdef_uv_pri_strength[{i}]")
                us[i]=val(f"cdef_uv_sec_strength[{i}]")
                if us[i]==3:us[i]=4
    rt=[0]*3;rs=[0]*3;shift=uvshift=0
    if not all_lossless and not intrabc and seq["restoration"]:
        for i in range(1 if mono else 3):rt[i]=val(f"lr_type[{i}]")
        if any(rt):
            # FFmpeg trace prints the decoded increment value, not the first bit.
            shift=val("lr_unit_shift")
            if seq["sx"] and seq["sy"] and any(rt[1:]):uvshift=val("lr_uv_shift")
            rs=[64<<shift,(64<<shift)>>uvshift,(64<<shift)>>uvshift]
    tx=0 if coded else val("tx_mode")
    reduced=val("reduced_tx_set")
    return dict(levels=levels,sharpness=sharp,delta_enabled=enabled,delta_update=update,
        ref_update=ru,ref_delta=rd,mode_update=mu,mode_delta=md,cdef_damping=damping,cdef_bits=bits,
        cdef_y_primary=yp,cdef_y_secondary=ys,cdef_uv_primary=up,cdef_uv_secondary=us,
        restoration_type=rt,restoration_size=rs,restoration_shift=shift,restoration_uv_shift=uvshift,
        tx_mode=tx,reduced_tx_set=reduced,grain_bit_offset=fields["reduced_tx_set"][0]+1-8*(pos-offset))

def native_grain_expected(log, seq, filter_header, payload):
    frames=[row for row in obus(payload) if row[0] in (3,6)]
    require(len(frames)==1,"one reference frame OBU")
    kind,offset,pos,size=frames[0]
    origin=8*(pos-offset)
    begin=origin+filter_header["grain_bit_offset"]
    fields={};padding=[];in_frame=False;seen_group=False
    for line in log.read_text().splitlines():
        if re.search(r"\]\s+Frame Header\s*$",line):in_frame=True
        if not in_frame:continue
        if re.search(r"\]\s+Tile Group\s*$",line):
            seen_group=True
            break
        m=re.search(r"\]\s+(\d+)\s+([\w.\[\]]+)\s+([01]+)\s*=\s*(-?\d+)\s*$",line)
        if not m:continue
        off,k,bits,v=m.groups();off=int(off);v=int(v)
        if off<begin:continue
        if k in ("zero_bit","trailing_one_bit","trailing_zero_bit"):
            padding.append((off,k,v))
        else:
            require(not padding and k not in fields,"unexpected grain trace "+k)
            fields[k]=(off,len(bits),v)
    def value(k):
        require(k in fields,"missing grain trace "+k)
        return fields[k][2]
    result=dict(apply=0,seed=0,chroma_from_luma=0,scaling_minus8=0,lag=0,coeff_shift_minus6=0,scale_shift=0,
        cb_mult=0,cb_luma_mult=0,cb_offset=0,cr_mult=0,cr_luma_mult=0,cr_offset=0,overlap=0,clip=0,
        y_values=[],y_scaling=[],cb_values=[],cb_scaling=[],cr_values=[],cr_scaling=[],ar_y=[],ar_cb=[],ar_cr=[])
    if seq["film_grain"]:
        result["apply"]=value("apply_grain")
    if result["apply"]:
        result["seed"]=value("grain_seed")
        def points(channel,limit):
            count=value(f"num_{channel}_points")
            require(count<=limit,"grain reference point count")
            result[channel+"_values"]=[value(f"point_{channel}_value[{i}]") for i in range(count)]
            result[channel+"_scaling"]=[value(f"point_{channel}_scaling[{i}]") for i in range(count)]
        points("y",14)
        if not seq["mono"]:result["chroma_from_luma"]=value("chroma_scaling_from_luma")
        if not seq["mono"] and not result["chroma_from_luma"] and not (seq["sx"] and seq["sy"] and not result["y_values"]):
            points("cb",10);points("cr",10)
        result["scaling_minus8"]=value("grain_scaling_minus_8")
        result["lag"]=value("ar_coeff_lag")
        ny=2*result["lag"]*(result["lag"]+1);nc=ny+int(bool(result["y_values"]))
        for c,n in (("y",ny if result["y_values"] else 0),
                    ("cb",nc if result["chroma_from_luma"] or result["cb_values"] else 0),
                    ("cr",nc if result["chroma_from_luma"] or result["cr_values"] else 0)):
            result["ar_"+c]=[value(f"ar_coeffs_{c}_plus_128[{i}]")-128 for i in range(n)]
        result["coeff_shift_minus6"]=value("ar_coeff_shift_minus_6")
        result["scale_shift"]=value("grain_scale_shift")
        for c in ("cb","cr"):
            if result[c+"_values"]:
                for suffix in ("mult","luma_mult","offset"):result[c+"_"+suffix]=value(c+"_"+suffix)
        result["overlap"]=value("overlap_flag");result["clip"]=value("clip_to_restricted_range")
    cursor=begin
    for off,n,_ in fields.values():
        require(off==cursor,"noncontiguous grain syntax trace")
        cursor+=n
    result["syntax_end_bit"]=cursor-origin
    if kind==6:
        require(seen_group,"missing reference tile group")
        aligned=(cursor+7)//8*8
        require(padding==[(i,"zero_bit",0) for i in range(cursor,aligned)],"reference frame zero alignment")
        require(aligned-origin<size*8,"reference tile payload missing")
        result["header_bytes"]=(aligned-origin)//8
    else:
        require(padding==[(cursor,"trailing_one_bit",1)]+[(i,"trailing_zero_bit",0) for i in range(cursor+1,origin+size*8)],"reference header trailing bits")
        result["header_bytes"]=size
    return result

def native_groups_expected(log, tile, grain, payload):
    # Reference AVIF corpus has a single OBU_FRAME. FFmpeg independently
    # parses the group header; Python reads its opaque little-endian lengths.
    frames=[row for row in obus(payload) if row[0] in (3,6)]
    require(len(frames)==1 and frames[0][0]==6,"reference embedded frame scope")
    _,offset,pos,size=frames[0]
    begin=pos+grain["header_bytes"]
    end=pos+size
    cols=len(tile["col_starts"])-1;rows=len(tile["row_starts"])-1
    count=cols*rows
    active=False;found=0;trace=[]
    for line in log.read_text().splitlines():
        if re.search(r"\]\s+Tile Group\s*$",line):
            found+=1;active=True;continue
        if not active:continue
        m=re.search(r"\]\s+(\d+)\s+([\w.\[\]]+)\s+([01]+)\s*=\s*(-?\d+)\s*$",line)
        if m:
            off,k,bits,v=m.groups()
            if k not in ("tile_start_and_end_present_flag","zero_bit"):break
            trace.append((int(off),k,int(v)))
    require(found==1,"one reference tile group")
    cursor=begin
    if count>1:
        require(cursor<end and payload[cursor]==0,"embedded group flag/alignment")
        bit=8*(cursor-offset)
        require(trace==[(bit,"tile_start_and_end_present_flag",0)]+[(i,"zero_bit",0) for i in range(bit+1,bit+8)],"independent tile group header trace")
        cursor+=1
    else:require(not trace,"single tile has no group header")
    header=cursor-begin
    tiles=[]
    for i in range(count):
        if i==count-1:n=end-cursor
        else:
            width=tile["size_bytes"]
            require(1<=width<=4 and cursor+width<=end,"reference tile length prefix")
            n=int.from_bytes(payload[cursor:cursor+width],"little")+1
            cursor+=width
        require(0<n<=end-cursor,"reference tile bounds")
        row,col=divmod(i,cols)
        tiles.append([i,row,col,tile["col_starts"][col],tile["col_starts"][col+1],
                      tile["row_starts"][row],tile["row_starts"][row+1],cursor,n])
        cursor+=n
    require(cursor==end,"reference tile byte coverage")
    return dict(groups=[[0,count-1,0,begin,end-begin,header]],tiles=tiles)

def native_range_expected(groups, payload):
    # Arithmetic-only probe, not actual tile syntax symbols.
    states=[]
    for v in groups["tiles"]:
        tile=payload[v[-2]:v[-2]+v[-1]]
        bits="".join(f"{x:08b}" for x in tile[:4])
        pos=min(15,len(bits))
        value=32767 ^ (int(bits[:pos],2) << (15-pos))
        remaining=len(tile)*8-15
        initial=[v[0],32768,value,remaining,pos]
        width=32768;literal=0
        for _ in range(4):
            split=(width//256)*256//2+4
            k=int(value<split)
            literal=2*literal+k
            if k:width=split
            else:value-=split;width-=split
            shift=15-(width.bit_length()-1)
            take=min(shift,max(0,remaining))
            incoming=int(bits[pos:pos+take] or "0",2) << (shift-take)
            pos+=take;remaining-=shift
            value=incoming ^ ((value+1)*(1<<shift)-1)
            width*=1<<shift
        states.append(initial+[literal,width,value,remaining,pos])
    return {"states":states}

def native_partition_expected(groups, payload, seq, frame, filters):
    # Independent spec model of the first actual partition decision only.
    # No read_lr parsing or subsequent block traversal at this stage.
    roots=[]
    bsl=5 if seq["sb128"] else 4
    original=([27899,28219,28529,32484,32539,32619,32639,32768] if bsl==5
              else [20137,21547,23078,29566,29837,30261,30524,30892,31724,32768])
    for tile in groups["tiles"]:
        idx,_,_,x,_,y,_,off,size=tile
        if any(filters["restoration_type"]):
            roots.append([idx,0]);continue
        hr=int(y+(1<<(bsl-1))<frame["mi_rows"])
        hc=int(x+(1<<(bsl-1))<frame["mi_cols"])
        data=payload[off:off+min(4,size)]
        stream=int.from_bytes(data,"big")
        length=len(data)*8
        n=min(15,length)
        pos=n;remaining=size*8-15
        value=32767^((stream>>(length-n))<<(15-n))
        width=32768;symbols=counter=0;first=original[0]
        if not hr and not hc:
            part=3
        else:
            cdf=original
            if not (hr and hc):
                weights=[v-u for u,v in zip([0]+original,original)]
                folded=([2,3,4,6,7]+([9] if bsl!=5 else []) if hc else
                        [1,3,4,5,6]+([8] if bsl!=5 else []))
                cdf=[32768-sum(weights[i] for i in folded),32768]
            bounds=[32768]+[((32768-v)//64)*64+4*(len(cdf)-i-1) for i,v in enumerate(cdf)]
            # Initial range=32768, so the normative split reduces to this formula.
            k=next(i for i,lower in enumerate(bounds[1:]) if value>=lower)
            value-=bounds[k+1];width=bounds[k]-bounds[k+1]
            shift=16-width.bit_length()
            take=min(shift,max(0,remaining))
            incoming=((stream>>(length-pos-take))&((1<<take)-1)) if take else 0
            value=(incoming<<(shift-take))^(((value+1)<<shift)-1)
            width<<=shift;remaining-=shift;pos+=take;symbols=1
            if hr and hc:
                part=k
                if not frame["disable_cdf"]:
                    counter=1;first=first+(32768-first)//32 if k==0 else first-first//32
            else:
                part=3 if k else 1 if hc else 2
        roots.append([idx,1,part,hr,hc,symbols,width,value,remaining,pos,counter,first])
    return {"roots":roots}

def native_restoration_expected(groups,payload,seq,frame,filters,quant=None,intra=False,tools=False,tool_coverage=None,maps=False,tx_sizes=False):
    # Independent spec arithmetic model, no instrumented external decoder trace.
    roots=[];units=[];blocks=[];modes=[];tool_rows=[];map_rows=[];tx_rows=[]
    bsl=5 if seq["sb128"] else 4
    sb=1<<bsl
    partition=([27899,28219,28529,32484,32539,32619,32639,32768] if bsl==5
               else [20137,21547,23078,29566,29837,30261,30524,30892,31724,32768])
    for tile in groups["tiles"]:
        tid,_,_,x,_,y,_,off,size=tile
        raw=payload[off:off+size]
        stream_bits="".join(f"{v:08b}" for v in raw)
        pos=min(15,len(stream_bits));remain=len(stream_bits)-15
        value=32767^(int(stream_bits[:pos],2)<<(15-pos));width=32768;symbols=0
        def symbol(cdf,adapt=False):
            nonlocal value,width,pos,remain,symbols
            n=len(cdf)-1
            bounds=[width]+[((width//256)*((32768-v)//64)//2)+4*(n-i-1) for i,v in enumerate(cdf[:-1])]
            k=next(i for i,v in enumerate(bounds[1:]) if value>=v)
            value-=bounds[k+1];width=bounds[k]-bounds[k+1]
            shift=16-width.bit_length();take=min(shift,max(0,remain))
            value=(((value+1)<<shift)-1)^(int(stream_bits[pos:pos+take] or "0",2)<<(shift-take))
            width<<=shift;remain-=shift;pos+=take;symbols+=1
            require(remain>=-14,"restoration oracle overread")
            if adapt and not frame["disable_cdf"]:
                rate=3+int(cdf[-1]>15)+int(cdf[-1]>31)+min(2,n.bit_length()-1)
                for i in range(n-1):
                    v=cdf[i]
                    cdf[i]=v-(v>>rate) if i<k else v+((32768-v)>>rate)
                cdf[-1]=min(32,cdf[-1]+1)
            return k
        def literal(n):
            v=0
            for _ in range(n):v=2*v+symbol([16384,32768,0])
            return v
        def recenter(r,v):
            return v if v>2*r else r-(v+1)//2 if v%2 else r+v//2
        def coeff(lo,hi,k,ref):
            n=hi-lo;offset=0;i=0
            while True:
                b=k if i==0 else k+i-1;a=1<<b
                if n<=offset+3*a:
                    count=n-offset;w=count.bit_length();m=(1<<w)-count
                    v=literal(w-1)
                    v=offset+(v if v<m else 2*v-m+literal(1))
                    break
                if not literal(1):
                    v=offset+literal(b);break
                offset+=a;i+=1
            r=ref-lo
            return lo+(recenter(r,v) if 2*r<=n else n-1-recenter(n-1-r,v))
        wiener=[11570,32768,0];sgr=[16855,32768,0];switch=[9413,22581,32768,0]
        wr=[[3,-7,15]*2 for _ in range(3)]
        sr=[[-32,31] for _ in range(3)]
        first=len(units)
        if not frame["intrabc"]:
            for plane in range(1 if seq["mono"] else 3):
                wire=filters["restoration_type"][plane]
                if not wire:continue
                u=filters["restoration_size"][plane]
                sx=seq["sx"] if plane else 0;sy=seq["sy"] if plane else 0
                w=(frame["upscaled_width"]+sx)>>sx;h=(frame["height"]+sy)>>sy
                dx=(4>>sx)*(frame["superres_denom"] if frame["use_superres"] else 8);dy=4>>sy
                ys=range(-(-y*dy//u),min(max(1,(h+u//2)//u),-(-(y+sb)*dy//u)))
                xs=range(-(-x*dx//(8*u)),min(max(1,(w+u//2)//u),-(-(x+sb)*dx//(8*u))))
                for row in ys:
                    for col in xs:
                        kind=symbol(switch,True) if wire==1 else symbol(wiener,True) if wire==2 else 2*symbol(sgr,True)
                        taps=[0]*6;weights=[0]*2;setting=0
                        if kind==1:
                            for j in range(6):
                                if plane and j%3==0:continue
                                i=j%3
                                taps[j]=wr[plane][j]=coeff([-5,-23,-17][i],[11,9,47][i],i+1,wr[plane][j])
                        elif kind==2:
                            setting=literal(4)
                            for i in range(2):
                                active=(setting<14 if i else setting<10 or setting>=14)
                                v=coeff([-96,-32][i],[32,96][i],4,sr[plane][i]) if active else (max(-32,min(95,128-sr[plane][0])) if i else 0)
                                weights[i]=sr[plane][i]=v
                        units.append([tid,plane,row,col,kind,setting,*taps,*weights])
        prefix=[tid,len(units)-first,symbols,width,value,remain,pos,wiener[-1],sgr[-1],switch[-1]]
        hr=y+sb//2<frame["mi_rows"];hc=x+sb//2<frame["mi_cols"]
        if not hr and not hc:part=3
        elif hr and hc:part=symbol(partition+[0])
        else:
            weights=[b-a for a,b in zip([0]+partition,partition)]
            folded=([2,3,4,6,7]+([9] if bsl!=5 else []) if hc else [1,3,4,5,6]+([8] if bsl!=5 else []))
            part=3 if symbol([32768-sum(weights[i] for i in folded),32768,0]) else 1 if hc else 2
        roots.append(prefix+[part,symbols,width,value,remain,pos])
        if quant is not None:
            # Continue from the root on the same arithmetic stream.
            path=[part];level=bsl
            tables={
                1:[19132,25510,30392,32768],
                2:[15597,20929,24571,26706,27664,28821,29601,30571,31902,32768],
                3:[18462,20920,23124,27647,28227,29049,29519,30178,31544,32768],
                4:[20137,21547,23078,29566,29837,30261,30524,30892,31724,32768]}
            while part==3:
                level-=1
                require(level>=0,"first block partition depth")
                n=1<<level
                hr=y+n//2<frame["mi_rows"];hc=x+n//2<frame["mi_cols"]
                if not level:part=0
                elif not hr and not hc:part=3
                elif hr and hc:part=symbol(tables[level]+[0])
                else:
                    require(level>1,"partial 8x8")
                    row=tables[level]
                    weights=[b-a for a,b in zip([0]+row,row)]
                    folded=[2,3,4,6,7,9] if hc else [1,3,4,5,6,8]
                    part=3 if symbol([32768-sum(weights[i] for i in folded),32768,0]) else 1 if hc else 2
                path.append(part)
            n=1<<level
            bw=n//2 if part in (2,4,6,7) else n//4 if part==9 else n
            bh=n//2 if part in (1,4,5,6) else n//4 if part==8 else n
            seg=skip=0
            def read_seg():
                v=symbol([5622,7893,16093,18233,27809,28373,32533,32768,0]) if quant["segmentation"] and not skip else 0
                require(v<=quant["last_active"],"first block segment ID")
                return v
            if quant["pre_skip"]:seg=read_seg()
            skip=1 if quant["pre_skip"] and quant["segmentation"] and quant["feature_enabled"][seg*8+6] else symbol([31671,32768,0])
            if not quant["pre_skip"]:seg=read_seg()
            cdef=literal(filters["cdef_bits"]) if not skip and not quant["coded_lossless"] and seq["cdef"] and not frame["intrabc"] else -1
            qi=quant["base_q"];lf=[0]*4
            def delta(res):
                n=symbol([28160,32120,32677,32768,0])
                if n==3:
                    k=literal(3)+1;n=literal(k)+(1<<k)+1
                return n*(1<<res)*(-1 if n and literal(1) else 1)
            if quant["delta_q_present"] and not (skip and bw==sb and bh==sb):
                qi=max(1,min(255,qi+delta(quant["delta_q_res"])))
                if quant["delta_lf_present"]:
                    for i in range((2 if seq["mono"] else 4) if quant["delta_lf_multi"] else 1):
                        lf[i]=max(-63,min(63,delta(quant["delta_lf_res"])))
            blocks.append([tid,bw,bh,seg,skip,quant["lossless"][seg],qi,cdef,*lf,symbols,width,value,remain,pos,len(path),*path])
            if intra:
                # AV1 section 9.3 normative data; separate Python arithmetic model.
                y_default=[15588,17027,19338,20218,20682,21110,21825,23244,24189,28165,29093,30466,32768,0]
                angles=[[2180,5032,7567,22776,26989,30217,32768,0],[2301,5608,8801,23487,26974,30330,32768,0],[3780,11018,13699,19354,23083,31286,32768,0],[4581,11226,15147,17138,21834,28397,32768,0],[1737,10927,14509,19588,22745,28823,32768,0],[2664,10176,12485,17650,21600,30495,32768,0],[2240,11096,15453,20341,22561,28917,32768,0],[3605,10428,12459,17676,21244,30655,32768,0]]
                uv0=[[22631,24152,25378,25661,25986,26520,27055,27923,28244,30059,30941,31961,32768,0],[9513,26881,26973,27046,27118,27664,27739,27824,28359,29505,29800,31796,32768,0],[9845,9915,28663,28704,28757,28780,29198,29822,29854,30764,31777,32029,32768,0],[13639,13897,14171,25331,25606,25727,25953,27148,28577,30612,31355,32493,32768,0],[9764,9835,9930,9954,25386,27053,27958,28148,28243,31101,31744,32363,32768,0],[11825,13589,13677,13720,15048,29213,29301,29458,29711,31161,31441,32550,32768,0],[14175,14399,16608,16821,17718,17775,28551,30200,30245,31837,32342,32667,32768,0],[12885,13038,14978,15590,15673,15748,16176,29128,29267,30643,31961,32461,32768,0],[12026,13661,13874,15305,15490,15726,15995,16273,28443,30388,30767,32416,32768,0],[19052,19840,20579,20916,21150,21467,21885,22719,23174,28861,30379,32175,32768,0],[18627,19649,20974,21219,21492,21816,22199,23119,23527,27053,31397,32148,32768,0],[17026,19004,19997,20339,20586,21103,21349,21907,22482,25896,26541,31819,32768,0],[12124,13759,14959,14992,15007,15051,15078,15166,15255,15753,16039,16606,32768,0]]
                uv1=[[10407,11208,12900,13181,13823,14175,14899,15656,15986,20086,20995,22455,24212,32768,0],[4532,19780,20057,20215,20428,21071,21199,21451,22099,24228,24693,27032,29472,32768,0],[5273,5379,20177,20270,20385,20439,20949,21695,21774,23138,24256,24703,26679,32768,0],[6740,7167,7662,14152,14536,14785,15034,16741,18371,21520,22206,23389,24182,32768,0],[4987,5368,5928,6068,19114,20315,21857,22253,22411,24911,25380,26027,26376,32768,0],[5370,6889,7247,7393,9498,21114,21402,21753,21981,24780,25386,26517,27176,32768,0],[4816,4961,7204,7326,8765,8930,20169,20682,20803,23188,23763,24455,24940,32768,0],[6608,6740,8529,9049,9257,9356,9735,18827,19059,22336,23204,23964,24793,32768,0],[5998,7419,7781,8933,9255,9549,9753,10417,18898,22494,23139,24764,25989,32768,0],[10660,11298,12550,12957,13322,13624,14040,15004,15534,20714,21789,23443,24861,32768,0],[10522,11530,12552,12963,13378,13779,14245,15235,15902,20102,22696,23774,25838,32768,0],[10099,10691,12639,13049,13386,13665,14125,15163,15636,19676,20474,23519,25208,32768,0],[3144,5087,7382,7504,7593,7690,7801,8064,8232,9248,9875,10521,29048,32768,0]]
                alphas=[[7637,20719,31401,32481,32657,32688,32692,32696,32700,32704,32708,32712,32716,32720,32724,32768,0],[14365,23603,28135,31168,32167,32395,32487,32573,32620,32647,32668,32672,32676,32680,32684,32768,0],[11532,22380,28445,31360,32349,32523,32584,32649,32673,32677,32681,32685,32689,32693,32697,32768,0],[26990,31402,32282,32571,32692,32696,32700,32704,32708,32712,32716,32720,32724,32728,32732,32768,0],[17248,26058,28904,30608,31305,31877,32126,32321,32394,32464,32516,32560,32576,32593,32622,32768,0],[14738,21678,25779,27901,29024,30302,30980,31843,32144,32413,32520,32594,32622,32656,32660,32768,0]]
                signs=[1418,2123,13340,18405,26972,28343,32294,32768,0]
                chroma=int(not seq["mono"] and not(seq["sy"] and bh==1 and not(y&1)) and not(seq["sx"] and bw==1 and not(x&1)))
                ibc=symbol([30531,32768,0]) if frame["intrabc"] else 0
                allowed=ay=au=av=auv=0;ym=uv=-1
                if not ibc:
                    ym=symbol(y_default,True)
                    angle_allowed=not(min(bw,bh)==1 and max(bw,bh)<=2)
                    ay=symbol(angles[ym-1],True)-3 if angle_allowed and 1<=ym<=8 else 0
                    if chroma:
                        allowed=int(max(1,bw>>seq["sx"])==max(1,bh>>seq["sy"])==1 if quant["lossless"][seg] else max(bw,bh)<=8)
                        uv=symbol((uv1 if allowed else uv0)[ym],True)
                        if uv==13:
                            su,sv=divmod(symbol(signs,True)+1,3)
                            au=(symbol(alphas[(su-1)*3+sv],True)+1)*(-1 if su==1 else 1) if su else 0
                            av=(symbol(alphas[(sv-1)*3+su],True)+1)*(-1 if sv==1 else 1) if sv else 0
                        auv=symbol(angles[uv-1],True)-3 if angle_allowed and 1<=uv<=8 else 0
                modes.append([tid,ibc,chroma,allowed,ym,uv,ay,auv,au,av,symbols,width,value,remain,pos])
                if tools:
                    dims=[[1,1],[1,2],[2,1],[2,2],[2,4],[4,2],[4,4],[4,8],[8,4],[8,8],[8,16],[16,8],[16,16],[16,32],[32,16],[32,32],[1,4],[4,1],[2,8],[8,2],[4,16],[16,4]]
                    ym_probs=[31676,31912,31823,32030,32309,32265,32450]
                    y_sizes=[[7952,13000,18149,21478,25527,29241],[7139,11421,16195,19544,23666,28073],[7788,12741,17325,20500,24315,28530],[8271,14064,18246,21564,25071,28533],[12725,19180,21863,24839,27535,30120],[9711,14888,16923,21052,25661,27875],[14940,20797,21678,24186,27033,28999]]
                    uv_sizes=[[8713,19979,27128,29609,31331,32272],[5839,15573,23581,26947,29848,31700],[4426,11260,17999,21483,25863,29430],[3228,9464,14993,18089,22523,27420],[3768,8886,13091,17852,22495,27207],[2464,8451,12861,21632,25525,28555],[1269,5435,10433,18963,21700,25865]]
                    filter_probs=[4621,6743,5893,7866,12551,9394,12408,14301,12756,22343,16384,16384,16384,16384,16384,16384,12770,10368,20229,18101,16384,16384]
                    ycolors=[];ucolors=[];vcolors=[];filter_mode=-1
                    idx=dims.index([bw,bh])
                    depth=seq["depth"];mod=1<<depth
                    def read_colors(n,is_y):
                        out=[literal(depth)]
                        bits=depth-3+literal(2)
                        for _ in range(n-1):
                            out.append(min(mod-1,out[-1]+literal(bits)+int(is_y)))
                            remaining=mod-out[-1]-int(is_y)
                            bits=min(bits,max(0,remaining-1).bit_length())
                        return out
                    if not ibc:
                        if frame["screen_tools"] and idx>=3 and max(bw,bh)<=16:
                            ctx=bw.bit_length()+bh.bit_length()-4
                            if ym==0 and symbol([ym_probs[ctx],32768,0]):
                                ycolors=read_colors(symbol(y_sizes[ctx]+[32768,0])+2,True)
                            if chroma and uv==0 and symbol([21488 if ycolors else 32461,32768,0]):
                                n=symbol(uv_sizes[ctx]+[32768,0])+2
                                ucolors=read_colors(n,False)
                                if literal(1):
                                    v_delta_bits=depth-4+literal(2)
                                    vcolors=[literal(depth)]
                                    for _ in range(n-1):
                                        v_delta=literal(v_delta_bits)
                                        vcolors.append((vcolors[-1]+(-v_delta if v_delta and literal(1) else v_delta))%mod)
                                    if tool_coverage is not None:tool_coverage["uv_v_delta"]+=1
                                else:
                                    vcolors=[literal(depth) for _ in range(n)]
                                    if tool_coverage is not None:tool_coverage["uv_v_direct"]+=1
                        if seq["filter_intra"] and ym==0 and not ycolors and max(bw,bh)<=8 and symbol([filter_probs[idx],32768,0]):
                            filter_mode=symbol([8949,12776,17211,29558,32768,0])
                    tool_rows.append([tid,ibc,filter_mode,symbols,width,value,remain,pos,len(ycolors),*ycolors,len(ucolors),*ucolors,len(vcolors),*vcolors])
                    if maps:
                        palette_cdfs=[[[[28710],[16384],[10553],[27036],[31603]],[[27877,30490],[11532,25697],[6544,30234],[23018,28072],[31915,32385]],[[25572,28046,30045],[9478,21590,27256],[7248,26837,29824],[19167,24486,28349],[31400,31825,32250]],[[24779,26955,28576,30282],[8669,20364,24073,28093],[4255,27565,29377,31067],[19864,23674,26716,29530],[31646,31893,32147,32426]],[[23132,25407,26970,28435,30073],[7443,17242,20717,24762,27982],[6300,24862,26944,28784,30671],[18916,22895,25267,27435,29652],[31270,31550,31808,32059,32353]],[[23105,25199,26464,27684,28931,30318],[6950,15447,18952,22681,25567,28563],[7560,23474,25490,27203,28921,30708],[18544,22373,24457,26195,28119,30045],[31198,31451,31670,31882,32123,32391]],[[21689,23883,25163,26352,27506,28827,30195],[6892,15385,17840,21606,24287,26753,29204],[5651,23182,25042,26518,27982,29392,30900],[19349,22578,24418,25994,27524,29031,30448],[31028,31270,31504,31705,31927,32153,32392]]],[[[29089],[16384],[8713],[29257],[31610]],[[25257,29145],[12287,27293],[7033,27960],[20145,25405],[30608,31639]],[[24210,27175,29903],[9888,22386,27214],[5901,26053,29293],[18318,22152,28333],[30459,31136,31926]],[[22980,25479,27781,29986],[8413,21408,24859,28874],[2257,29449,30594,31598],[19189,21202,25915,28620],[31844,32044,32281,32518]],[[22217,24567,26637,28683,30548],[7307,16406,19636,24632,28424],[4441,25064,26879,28942,30919],[17210,20528,23319,26750,29582],[30674,30953,31396,31735,32207]],[[21239,23168,25044,26962,28705,30506],[6545,15012,18004,21817,25503,28701],[3448,26295,27437,28704,30126,31442],[15889,18323,21704,24698,26976,29690],[30988,31204,31479,31734,31983,32325]],[[21442,23288,24758,26246,27649,28980,30563],[5863,14933,17552,20668,23683,26411,29273],[3415,25810,26877,27990,29223,30394,31618],[17965,20084,22232,23974,26274,28402,30390],[31190,31329,31516,31679,31825,32026,32322]]]]
                        def map_plane(n,w,h,vw,vh,plane):
                            if not n:return [0,0,0,0]
                            require(2<=n<=8 and 0<vw<=w<=64 and 0<vh<=h<=64,"palette map geometry")
                            bank=[r+[32768,0] for r in palette_cdfs[plane][n-2]]
                            k=n.bit_length();cut=(1<<k)-n
                            first=literal(k-1)
                            values={(0,0):first if first<cut else 2*first-cut+literal(1)}
                            for diagonal in range(1,vw+vh-1):
                                for c in reversed(range(max(0,diagonal-vh+1),min(diagonal,vw-1)+1)):
                                    r=diagonal-c
                                    scores=[0]*n
                                    for dy,dx,weight in ((0,-1,2),(-1,0,2),(-1,-1,1)):
                                        if (r+dy,c+dx) in values:scores[values[r+dy,c+dx]]+=weight
                                    order=sorted(range(n),key=lambda i:(-scores[i],i))
                                    ranked=sorted(scores,reverse=True)+[0]*3
                                    ctx={2:0,8:1,7:2,6:3,5:4}[ranked[0]+2*ranked[1]+2*ranked[2]]
                                    values[r,c]=order[symbol(bank[ctx],True)]
                            return [w,h,vw,vh]+[values[min(r,vh-1),min(c,vw-1)] for r in range(h) for c in range(w)]
                        w,h=bw*4,bh*4
                        vw,vh=min(bw,frame["mi_cols"]-x)*4,min(bh,frame["mi_rows"]-y)*4
                        ymapping=map_plane(len(ycolors),w,h,vw,vh,0)
                        cw,ch=w>>seq["sx"],h>>seq["sy"]
                        cvw,cvh=vw>>seq["sx"],vh>>seq["sy"]
                        if cw<4:cw+=2;cvw+=2
                        if ch<4:ch+=2;cvh+=2
                        uvmapping=map_plane(len(ucolors),cw,ch,cvw,cvh,1)
                        map_rows.append([tid,ibc,symbols,width,value,remain,pos,*ymapping,*uvmapping])
                        if tx_sizes:
                            require(not ibc,"invalid first-tile IntraBC: no previous source")
                            tx_id=tw=th=tx_depth=coded=0
                            if not ibc:
                                # Normative geometry and first-leaf context zero.
                                dims_tx=[(4,4),(8,8),(16,16),(32,32),(64,64),(4,8),(8,4),(8,16),(16,8),(16,32),(32,16),(32,64),(64,32),(4,16),(16,4),(8,32),(32,8),(16,64),(64,16)]
                                loss=quant["lossless"][seg]
                                tw,th=(4,4) if loss else (64,64) if max(bw,bh)>16 else (4*bw,4*bh)
                                if not loss:
                                    require(filters["tx_mode"] in (1,2),"nonlossless transform mode")
                                    max_depth=max(tw,th).bit_length()-3
                                    if max_depth and filters["tx_mode"]==2:
                                        row={1:[19968],2:[12272,30172],3:[12986,15180],4:[5782,11475]}[max_depth]
                                        tx_depth=symbol(row+[32768,0],True)
                                        coded=1
                                        for _ in range(tx_depth):
                                            if tw==th:tw//=2;th//=2
                                            elif tw>th:tw//=2
                                            else:th//=2
                                tx_id=dims_tx.index((tw,th))
                            tx_rows.append([tid,ibc,tx_id,tw,th,tx_depth,coded,symbols,width,value,remain,pos])
    if tx_sizes:return {"tx":tx_rows}
    if maps:return {"maps":map_rows}
    if tools:return {"tools":tool_rows}
    if intra:return {"intra":modes}
    return {"blocks":blocks} if quant is not None else {"roots":roots,"units":units}

def extradata_evidence(stream, conf, payload, version):
    # FFmpeg 6.1 MOV still-AVIF demux path does not parse iprp/ipco;
    # find_stream_info can instead derive extradata from the packet.
    # Newer versions expose av1C itself. Do not compare different objects.
    rows = obus(payload)
    sequences = [payload[start:pos+size] for kind,start,pos,size in rows if kind==1]
    require(len(sequences)==1,"oracle expected exactly one sequence header")
    actual = stream.get("extradata_hash","").lower()
    size = int(stream.get("extradata_size",0))
    if actual=="sha256:"+sha(conf) and size==len(conf):
        mode="av1C"
    elif actual=="sha256:"+sha(sequences[0]) and size==len(sequences[0]):
        mode="packet_sequence_obu"
    elif len(conf)>4 and actual=="sha256:"+sha(conf[4:]) and size==len(conf)-4:
        mode="config_obus"
    elif version.startswith("6.1.") and not actual and size==0:
        mode="not_exported_by_6.1"
    else:
        raise RuntimeError(f"unexpected ffprobe extradata: version={version}, size={size}, hash={actual}, av1C={conf.hex()}, sequence={sequences[0].hex()}")
    return {"mode":mode,"size":size,"hash":actual,"sequence_sha256":sha(sequences[0])}

def pixel_format(fmt):
    if fmt.startswith("gray"):
        return (int(re.search(r"\d+",fmt).group()) if fmt != "gray" else 8,1,1,1)
    match = re.fullmatch(r"yuv(420|422|444)p(?:(10|12)le)?",fmt)
    require(match, f"unexpected format: {fmt}")
    chroma,depth = match.groups()
    return (int(depth or 8),0,int(chroma != "444"),int(chroma == "420"))

def main():
    probe, root = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()
    root.mkdir(parents=True,exist_ok=True)
    fixtures = root/"fixtures"
    fixtures.mkdir(exist_ok=True)
    report = {"revision":os.environ.get("GITHUB_SHA") or run(["git","rev-parse","HEAD"]).decode().strip(),
              "status":"FAIL","positive":[],"negative":[],
              "intra_tool_coverage":{"uv_v_delta":0,"uv_v_direct":0}}
    def save():
        (root/"report.json").write_text(json.dumps(report,indent=2)+"\n")
    try:
        tools = {n:fingerprint(n) for n in ("ffmpeg","ffprobe")}
        report["tools"] = tools
        save()
        ff,fp = (tools[n]["path"] for n in ("ffmpeg","ffprobe"))
        require(tools["ffmpeg"]["version"].splitlines()[0].split()[2] ==
                tools["ffprobe"]["version"].splitlines()[0].split()[2],"FFmpeg/ffprobe version mismatch")
        require(any("libaom." in p for p in tools["ffmpeg"]["linked_libraries"]) and
                any("libdav1d." in p for p in tools["ffmpeg"]["linked_libraries"]),
                "reference libaom/dav1d linkage not confirmed")
        formats = [f"yuv{c}p{d}" for c in ("420","422","444") for d in ("","10le","12le")]
        formats += ["gray","gray10le","gray12le"]
        variants=[(still,fmt,63 if still else 96,47 if still else 64,"") for still in (1,0) for fmt in formats]
        variants += [(1,"yuv420p",321,257,"2x2"),(0,"yuv444p10le",513,385,"4x2"),
                     (1,"gray",257,321,"1x2"),(0,"yuv422p12le",385,193,"2x1")]
        variants=[(*row,"") for row in variants]+[(1,"gray",63,47,"","lossless"),(0,"yuv420p",320,256,"","segqm"),(1,"yuv420p",128,96,"","grain")]
        for still,fmt,w,h,tiles,mode in variants:
            if True: # retain shared qualification body for all cases
                stem = f"{fmt}-still{still}"+("-tiles"+tiles if tiles else "")+("-"+mode if mode else "")
                src = fixtures/(stem+".avif")
                encode = [ff,"-v","error","-y","-f","lavfi","-i",f"{'testsrc2' if mode in ('segqm','grain') else 'testsrc'}=size={w}x{h}:rate=1",
                          "-frames:v","1","-pix_fmt",fmt,"-c:v","libaom-av1","-cpu-used","6" if mode=="segqm" else "8",
                          "-threads","1","-still-picture",str(still)]+(["-tiles",tiles] if tiles else [])+({"lossless":["-crf","0","-b:v","0","-aom-params","lossless=1"],"segqm":["-aq-mode","1","-aom-params","enable-qm=1"],"grain":["-aom-params","film-grain-test=1"]}.get(mode,[]))+["-f","avif",src]
                run(encode)
                data = src.read_bytes()
                ref = json.loads(run([fp,"-v","error","-select_streams","v:0","-show_streams",
                                      "-show_packets","-show_data_hash","sha256","-of","json",src]))
                require(len(ref["streams"])==len(ref["packets"])==1,stem+" single stream/packet")
                stream,packet = ref["streams"][0],ref["packets"][0]
                require(stream["codec_name"]=="av1" and stream["pix_fmt"]==fmt and
                        (stream["width"],stream["height"])==(w,h) and "K" in packet["flags"],
                        stem+" independent stream geometry/format/keyframe")
                pos,n = int(packet["pos"]),int(packet["size"])
                require(0<=pos<len(data) and 0<n<=len(data)-pos,stem+" reference extent")
                payload = data[pos:pos+n]
                digest = sha(payload)
                require(packet["data_hash"].lower()=="sha256:"+digest,stem+" reference packet hash")
                cp,ce = config_location(data)
                conf = data[cp:ce]
                version=tools["ffprobe"]["version"].splitlines()[0].split()[2]
                (root/(stem+"-ffprobe.json")).write_text(json.dumps(ref,indent=2)+"\n")
                (root/(stem+"-av1C.hex")).write_text(conf.hex()+"\n")
                depth,mono,sx,sy = pixel_format(fmt)
                profile = {"Main":0,"High":1,"Professional":2}[stream["profile"]]
                trace=trace_sequence(ff,src,root/(stem+"-trace.log"),still,conf,fmt,profile)
                extra=extradata_evidence(stream,conf,payload,version)
                item_id=primary_id(data)
                # FFmpeg 6.1 assigns sequential stream IDs rather than
                # container item IDs; compare to the independent pitm walker.
                if not version.startswith("6.1."):
                    require(int(stream["id"],0)==item_id,stem+" ffprobe primary id")
                expected = {"id":item_id,"width":w,"height":h,
                            "profile":profile,"level":trace["seq_level_idx[0]"][0],"depth":depth,"monochrome":mono,
                            "subsampling_x":sx,"subsampling_y":sy,"bytes":n,
                            "extents":[[pos,n]],"obus":obus(payload)}
                # Actual decodability triangulated by independent decoders.
                decode = [ff,"-v","error","-threads","1","-c:v"]
                raw = []
                for decoder in ("libdav1d","libaom-av1"):
                    raw.append(run(decode+[decoder,"-i",src,"-frames:v","1","-pix_fmt",fmt,
                                           "-f","rawvideo","pipe:1"]))
                samples = w*h + (0 if mono else 2*((w+(1<<sx)-1)>>sx)*((h+(1<<sy)-1)>>sy))
                require(len(raw[0])==samples*(1 if depth==8 else 2) and raw[0]==raw[1],
                        stem+" independent decoded planes")
                output = root/"native.obu"
                output.unlink(missing_ok=True)
                got = json.loads(run([probe,src,output,"--validate-direct-header"]))
                require(got==expected, f"{stem} native metadata differs: {got} != {expected}")
                require(output.read_bytes()==payload and src.read_bytes()==data,stem+" native bytes/source")
                sequence_expected=native_sequence_expected(root/(stem+"-trace.log"),conf,fmt,profile,still)
                native_sequence=json.loads(run([probe.with_name("av1_sequence_probe"),output]))
                require(native_sequence==sequence_expected,f"{stem} native sequence differs: {native_sequence} != {sequence_expected}")
                frame_expected=native_frame_prefix_expected(root/(stem+"-trace.log"),sequence_expected,payload)
                native_frame=json.loads(run([probe.with_name("av1_frame_prefix_probe"),output]))
                require(native_frame==frame_expected,f"{stem} native frame prefix differs: {native_frame} != {frame_expected}")
                tile_expected=native_tile_expected(root/(stem+"-trace.log"),sequence_expected,frame_expected)
                native_tile=json.loads(run([probe.with_name("av1_tile_layout_probe"),output]))
                require(native_tile==tile_expected,f"{stem} native tile layout differs: {native_tile} != {tile_expected}")
                if tiles:
                    tc,tr=map(int,tiles.split("x"))
                    require((len(native_tile["col_starts"])-1,len(native_tile["row_starts"])-1)==(tc,tr),stem+" multi-tile coverage")
                quant_expected=native_quant_expected(root/(stem+"-trace.log"),sequence_expected,frame_expected,tile_expected)
                native_quant=json.loads(run([probe.with_name("av1_quantization_probe"),output]))
                require(native_quant==quant_expected,f"{stem} native quantization differs: {native_quant} != {quant_expected}")
                if mode=="lossless":require(native_quant["coded_lossless"] and native_quant["all_lossless"],stem+" lossless coverage")
                if mode=="segqm":require(native_quant["segmentation"] and native_quant["using_qmatrix"] and any(native_quant["feature_data"]),stem+" active segmentation and matrix coverage")
                filter_expected=native_filter_expected(root/(stem+"-trace.log"),sequence_expected,frame_expected,quant_expected,payload)
                native_filter=json.loads(run([probe.with_name("av1_filter_header_probe"),output]))
                require(native_filter==filter_expected,f"{stem} native filter header differs: {native_filter} != {filter_expected}")
                grain_expected=native_grain_expected(root/(stem+"-trace.log"),sequence_expected,filter_expected,payload)
                native_grain=json.loads(run([probe.with_name("av1_grain_header_probe"),output]))
                require(native_grain==grain_expected,f"{stem} native grain header differs: {native_grain} != {grain_expected}")
                if mode=="grain":require(native_grain["apply"] and native_grain["y_values"] and native_grain["cb_values"] and native_grain["cr_values"],stem+" active grain coverage")
                groups_expected=native_groups_expected(root/(stem+"-trace.log"),tile_expected,grain_expected,payload)
                native_groups=json.loads(run([probe.with_name("av1_tile_group_probe"),output]))
                require(native_groups==groups_expected,f"{stem} native tile group differs: {native_groups} != {groups_expected}")
                tile_hashes=[sha(payload[v[-2]:v[-2]+v[-1]]) for v in groups_expected["tiles"]]
                range_expected=native_range_expected(groups_expected,payload)
                native_range=json.loads(run([probe.with_name("av1_range_probe"),output]))
                require(native_range==range_expected,f"{stem} native range arithmetic differs: {native_range} != {range_expected}")
                partition_expected=native_partition_expected(groups_expected,payload,sequence_expected,frame_expected,filter_expected)
                native_partition=json.loads(run([probe.with_name("av1_partition_probe"),output]))
                require(native_partition==partition_expected,f"{stem} native partition roots differ: {native_partition} != {partition_expected}")
                restoration_expected=native_restoration_expected(groups_expected,payload,sequence_expected,frame_expected,filter_expected)
                native_restoration=json.loads(run([probe.with_name("av1_restoration_probe"),output]))
                require(native_restoration==restoration_expected,f"{stem} native restoration differs: {native_restoration} != {restoration_expected}")
                block_expected=native_restoration_expected(groups_expected,payload,sequence_expected,frame_expected,filter_expected,quant_expected)
                native_block=json.loads(run([probe.with_name("av1_first_block_probe"),output]))
                require(native_block==block_expected,f"{stem} first block differs: {native_block} != {block_expected}")
                intra_expected=native_restoration_expected(groups_expected,payload,sequence_expected,frame_expected,filter_expected,quant_expected,True)
                native_intra=json.loads(run([probe.with_name("av1_intra_prefix_probe"),output]))
                require(native_intra==intra_expected,f"{stem} first intra differs: {native_intra} != {intra_expected}")
                tools_expected=native_restoration_expected(groups_expected,payload,sequence_expected,frame_expected,filter_expected,quant_expected,True,True,tool_coverage=report["intra_tool_coverage"])
                native_tools=json.loads(run([probe.with_name("av1_intra_tools_probe"),output]))
                require(native_tools==tools_expected,f"{stem} intra tools differs: {native_tools} != {tools_expected}")
                maps_expected=native_restoration_expected(groups_expected,payload,sequence_expected,frame_expected,filter_expected,quant_expected,True,True,maps=True)
                native_maps=json.loads(run([probe.with_name("av1_palette_map_probe"),output]))
                require(native_maps==maps_expected,f"{stem} palette maps differ")
                tx_expected=native_restoration_expected(groups_expected,payload,sequence_expected,frame_expected,filter_expected,quant_expected,True,True,maps=True,tx_sizes=True)
                native_tx=json.loads(run([probe.with_name("av1_first_tx_size_probe"),output]))
                require(native_tx==tx_expected,f"{stem} first TX size differs: {native_tx} != {tx_expected}")
                report["positive"].append({"tx_expected":tx_expected,"maps_expected":maps_expected,"tools_expected":tools_expected,"intra_expected":intra_expected,"first_block_expected":block_expected,"restoration_expected":restoration_expected,"partition_expected":partition_expected,"range_expected":range_expected,"groups_expected":groups_expected,"tile_sha256":tile_hashes,"grain_expected":grain_expected,"filter_expected":filter_expected,"quant_expected":quant_expected,"tile_expected":tile_expected,"frame_prefix_expected":frame_expected,"sequence_expected":sequence_expected,"file":src.name,"sha256":sha(data),"expected":expected,
                    "obu_sha256":digest,"reference_config_sha256":sha(conf),
                    "reference_extradata":extra,"sequence_trace":trace,
                    "reference_yuv_sha256":sha(raw[0]),"encoder_command":[str(x) for x in encode]})
                save()
                print(stem,"container/packet/config/OBU PASS",flush=True)
                # Negatives derived from genuine encoded input, not invented positive samples.
                if not tiles and not mode and fmt in ("yuv420p","yuv444p10le","gray12le"):
                    cases = []
                    def mutation(label,offset,value,code):
                        changed = bytearray(data)
                        changed[offset:offset+len(value)] = value
                        cases.append((label,bytes(changed),code))
                    mutation("bad-config",cp,b"\x01",2)
                    mutation("unknown-profile",cp+1,bytes([(conf[1]&31)|0xe0]),3)
                    mutation("forbidden-obu",pos,bytes([data[pos]|128]),2)
                    mutation("sequence-brand",8,b"avis",3)
                    cases.append(("truncated",data[:-1],2))
                    for label,changed,code in cases:
                        bad = fixtures/(stem+"-"+label+".avif")
                        bad.write_bytes(changed)
                        output.unlink(missing_ok=True)
                        p = subprocess.run([str(probe),str(bad),str(output)],capture_output=True,timeout=30)
                        require(p.returncode==code and not output.exists() and bad.read_bytes()==changed,
                                f"{bad.name}: expected exit {code}, got {p.returncode}: {p.stderr!r}")
                        report["negative"].append({"file":bad.name,"sha256":sha(changed),"exit":code})
                        save()
        require(len(report["positive"])==31 and len(report["negative"])==30,"coverage count")
        # Lock same-run tool identities: no unnoticed tool replacement during corpus generation.
        require(all(fingerprint(n)==tools[n] for n in tools),"oracle tooling changed during run")
        root_rows=[v for row in report["positive"] for v in row["partition_expected"]["roots"]]
        require(any(v[1]==1 and v[5]==1 for v in root_rows),"real coded partition root coverage")
        print("Partition roots: coded",sum(v[1]==1 and v[5]==1 for v in root_rows),"inferred",sum(v[1]==1 and v[5]==0 for v in root_rows),"LR deferred",sum(v[1]==0 for v in root_rows),flush=True)
        lr_rows=[v for row in report["positive"] for v in row["restoration_expected"]["roots"]]
        lr_units=[u for row in report["positive"] for u in row["restoration_expected"]["units"]]
        require(len(lr_rows)==len(root_rows) and lr_units,"mandatory real restoration coverage")
        print("Restoration roots:",len(lr_rows),"units:",len(lr_units),"active units:",sum(u[4]!=0 for u in lr_units),flush=True)
        first_blocks=[v for row in report["positive"] for v in row["first_block_expected"]["blocks"]]
        require(len(first_blocks)==len(lr_rows),"first block coverage")
        print("First blocks:",len(first_blocks),"split paths:",sum(v[17]>1 for v in first_blocks),"skip:",sum(v[4] for v in first_blocks),flush=True)
        intra_rows=[v for row in report["positive"] for v in row["intra_expected"]["intra"]]
        require(len(intra_rows)==len(first_blocks) and any(v[4]>=0 for v in intra_rows),"first intra coverage")
        print("Intra prefixes:",len(intra_rows),"Y modes:",sum(v[4]>=0 for v in intra_rows),"UV modes:",sum(v[5]>=0 for v in intra_rows),"CfL:",sum(v[5]==13 for v in intra_rows),"IntraBC deferred:",sum(v[1] for v in intra_rows),flush=True)
        tool_rows=[v for row in report["positive"] for v in row["tools_expected"]["tools"]]
        require(len(tool_rows)==len(intra_rows),"intra tools coverage")
        map_rows=[v for row in report["positive"] for v in row["maps_expected"]["maps"]]
        require(len(map_rows)==len(tool_rows)==43,"palette map tile coverage")
        y_count=sum(v[7]>0 for v in map_rows)
        uv_count=sum(v[11+v[7]*v[8]]>0 for v in map_rows)
        require(y_count>0 and uv_count>0,"mandatory actual Y and UV maps")
        print("Palette maps:",len(map_rows),"Y:",y_count,"UV:",uv_count,flush=True)
        tx_rows=[v for row in report["positive"] for v in row["tx_expected"]["tx"]]
        require(len(tx_rows)==len(map_rows),"first TX size tile coverage")
        require(any(v[6] for v in tx_rows),"mandatory actual coded TX depth")
        require(not any(v[1] for v in tx_rows),"first-tile IntraBC conformance")
        print("First TX sizes:",len(tx_rows),"coded:",sum(v[6] for v in tx_rows),"split:",sum(v[5]>0 for v in tx_rows),"deferred IntraBC:",sum(v[1] for v in tx_rows),flush=True)
        print("IntraBC frame permission:",sum(bool(row["frame_prefix_expected"]["intrabc"]) for row in report["positive"]),"first-leaf active: 0 (no legal reference)",flush=True)
        require(report["intra_tool_coverage"]["uv_v_delta"]>0,"mandatory real UV V-delta palette regression coverage")
        print("UV V palette coding:",report["intra_tool_coverage"],flush=True)
        print("Intra tools:",len(tool_rows),"Y palettes:",sum(v[8]>0 for v in tool_rows),"UV palettes:",sum(v[9+v[8]]>0 for v in tool_rows),"Filter Intra:",sum(v[2]>=0 for v in tool_rows),"IntraBC deferred:",sum(v[1] for v in tool_rows),flush=True)
        manifest = {k:report[k] for k in ("revision","positive","negative")}
        (fixtures/"manifest.json").write_text(json.dumps(manifest,indent=2)+"\n")
        report["status"]="PASS"
        print("Real AVIF direct primary: 31/31 exact; 30/30 classified negatives PASS; native sequence 31/31 PASS; native frame prefix 31/31 PASS; native tile layout 31/31 PASS; native quantization 31/31 PASS; native filter header 31/31 PASS; native grain header 31/31 PASS; native tile group 31/31 PASS; native range arithmetic 31/31 PASS; partition root model 31/31 PASS; restoration/root model 31/31 PASS; first block model 31/31 PASS; intra prefix model 31/31 PASS; intra tools model 31/31 PASS; palette map model 31/31 PASS; first TX size model 31/31 PASS",flush=True)
    except Exception as e:
        report["error"]=str(e)
        raise
    finally:
        save()

if __name__=="__main__":
    main()
