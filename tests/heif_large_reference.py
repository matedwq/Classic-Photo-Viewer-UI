"""Test-only compact independent YUV samples and exact H.273 RGB reference.
The equations are derived from normalized luma/chroma and normative Kr/Kb,
with common-denominator arithmetic and no intermediate sample rounding.
"""
from array import array
from fractions import Fraction
from math import lcm
import struct
import sys

def binary_planes(data,w,h):
    assert data[:4]==b"YUV1" and len(data)>=12
    depth,components=struct.unpack_from("<II",data,4)
    assert depth in (8,10) and components==3
    pos=12;planes={}
    for c in range(3):
        scale=2 if c else 1
        pw,ph=struct.unpack_from("<II",data,pos);pos+=8
        assert (pw,ph)==(w//scale,h//scale)
        count=pw*ph;end=pos+2*count
        assert end<=len(data)
        samples=array("H");samples.frombytes(memoryview(data)[pos:end])
        if sys.byteorder!="little":samples.byteswap()
        assert max(samples)<(1<<depth)
        planes[c]=(pw,ph,samples);pos=end
    assert pos==len(data)
    return depth,planes

def exact_bgra(planes,depth,matrix,full,loc):
    w,h,ys=planes[0];cw,ch,cb=planes[1];_,_,cr=planes[2]
    kr,kb=map(Fraction,{1:("0.2126","0.0722"),2:("0.299","0.114"),
                       5:("0.299","0.114"),6:("0.299","0.114"),
                       9:("0.2627","0.0593")}[matrix])
    kg=1-kr-kb;scale=1<<(depth-8)
    yr=(1<<depth)-1 if full else 219*scale
    chroma_range=(1<<depth)-1 if full else 224*scale
    low=0 if full else 16*scale
    # Chroma interpolation is a rational weighted mean of four samples;
    # all weights have denominator four on each axis for these six sitings.
    ox,oy=[(0,1),(1,1),(0,0),(1,0),(0,2),(1,2)][loc]
    def axis(size,limit,origin):
        result=[]
        for n in range(size):
            q=max(0,min(2*n-origin,4*(limit-1)))
            i,t=divmod(q,4);result.append((i,min(i+1,limit-1),4-t,t))
        return result
    xx=axis(w,cw,ox);yy=axis(h,ch,oy)
    ycoef=Fraction(1,yr)
    bcoef=2*(1-kb)/(16*chroma_range)
    rcoef=2*(1-kr)/(16*chroma_range)
    gu=kb*bcoef/kg;gv=kr*rcoef/kg
    den=lcm(*(x.denominator for x in (ycoef,bcoef,rcoef,gu,gv)))
    yl,bu,rv,ug,vg=(int(x*den) for x in (ycoef,bcoef,rcoef,gu,gv))
    mid=16*(1<<(depth-1));half=den//2
    def pack(n):
        return 0 if n<=0 else 255 if n>=den else (255*n+half)//den
    out=bytearray(w*h*4);pos=0
    for y,(j,k,wy0,wy1) in enumerate(yy):
        j*=cw;k*=cw
        # Combine vertical weights once for each chroma sample in this row.
        u=[wy0*cb[j+x]+wy1*cb[k+x] for x in range(cw)]
        v=[wy0*cr[j+x]+wy1*cr[k+x] for x in range(cw)]
        for x,(a,b,wx0,wx1) in enumerate(xx):
            lum=(ys[y*w+x]-low)*yl
            cbu=wx0*u[a]+wx1*u[b]-mid;crv=wx0*v[a]+wx1*v[b]-mid
            out[pos]=pack(lum+bu*cbu)
            out[pos+1]=pack(lum-ug*cbu-vg*crv)
            out[pos+2]=pack(lum+rv*crv)
            out[pos+3]=255;pos+=4
    return bytes(out)
