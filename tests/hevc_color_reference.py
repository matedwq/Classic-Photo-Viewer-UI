"""Independent H.273 nonlinear RGB equations and sample-centre bilinear interpolation.
No native constants/code are imported; floating point for real pictures, Fraction
for exact analytic vectors. Unspecified matrix/siting policy is documented.
"""
from fractions import Fraction
import math

def display_2020(rgb):
    # BT.2020 (10-bit transfer) to D65 sRGB. Cross-check interpolation
    # against continuous transfer functions before requiring byte equality.
    def decode(x):return x/4.5 if x<.081 else ((x+.099)/1.099)**(1/.45)
    def encode(x):return 12.92*x if x<=.0031308 else 1.055*x**(1/2.4)-.055
    def analytic(fn,x):return fn(max(0.,min(1.,float(x))))
    def sampled(fn,x):
        u=max(0.,min(1.,float(x)))*16384
        i=min(math.floor(u),16383)
        return (1-(u-i))*fn(i/16384)+(u-i)*fn((i+1)/16384)
    def convert(apply):
        linear=[apply(decode,x) for x in rgb]
        return [apply(encode,sum(a*b for a,b in zip(row,linear))) for row in (
            (1.660491,-.587641,-.072850),(-.124550,1.132900,-.008350),
            (-.018151,-.100579,1.118730))]
    values=convert(sampled)
    assert all(abs(a-b)*255<1 for a,b in zip(values,convert(analytic)))
    return values

def bgra(planes,depth,matrix,full,loc,exact=False,primaries=2,transfer=2):
    w,h,ys=planes[0]
    f=Fraction if exact else float
    # H.273 Kr and Kb, expressed as normative decimal fractions.
    kr,kb={1:("0.2126","0.0722"),2:("0.299","0.114"),
           5:("0.299","0.114"),6:("0.299","0.114"),9:("0.2627","0.0593")}[matrix]
    kr,kb=f(kr),f(kb)
    kg=1-kr-kb
    scale=2**(depth-8);maximum=2**depth-1
    yr=maximum if full else 219*scale
    cr=maximum if full else 224*scale
    low=0 if full else 16*scale
    neutral=2**(depth-1)
    # Locations in luma coordinates, independent of native integer weights.
    x0,y0=[(0,"0.5"),("0.5","0.5"),(0,0),("0.5",0),(0,1),("0.5",1)][loc]
    x0,y0=f(x0),f(y0)
    def weights(n,origin,size):
        pos=max(0,min((f(n)-origin)/2,size-1))
        first=math.floor(pos)
        return first,min(first+1,size-1),pos-first
    def interpolate(p,wx,wy):
        cw,ch,v=p;a,b,t=wx;c,d,u=wy
        return (v[c*cw+a]*(1-t)+v[c*cw+b]*t)*(1-u)+(v[d*cw+a]*(1-t)+v[d*cw+b]*t)*u
    if 1 in planes:
        cw,ch,_=planes[1]
        xx=[weights(x,x0,cw) for x in range(w)]
        yy=[weights(y,y0,ch) for y in range(h)]
    half=f("0.5")
    def pack(v):return max(0,min(255,math.floor(v*255+half)))
    out=[]
    for y in range(h):
        for x in range(w):
            lum=f(ys[y*w+x]-low)/yr
            if 1 in planes:
                cb=(f(interpolate(planes[1],xx[x],yy[y]))-neutral)/cr
                cv=(f(interpolate(planes[2],xx[x],yy[y]))-neutral)/cr
            else:cb=cv=f(0)
            red=lum+2*(1-kr)*cv
            blue=lum+2*(1-kb)*cb
            green=(lum-kr*red-kb*blue)/kg
            if (primaries,transfer)==(9,14):
                red,green,blue=display_2020((red,green,blue))
            out.extend((pack(blue),pack(green),pack(red),255))
    return out
