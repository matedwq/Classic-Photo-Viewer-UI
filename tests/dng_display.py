"""Independent full-frame color check using the reference sensor, DNG tags and NumPy."""
import numpy as np
import tifffile

with tifffile.TiffFile("colorchart.dng") as t:
    tags=t.pages[0].tags
    def rational(k):
        items=np.array(tags[k].value,dtype=float).reshape((-1,2))
        return items[:,0]/items[:,1]
    neutral=rational(50728)
    xyz=np.linalg.inv(rational(50721).reshape((3,3)))
    top,left,bottom,right=tags[50829].value
    black=tags[50714].value
    white=tags[50717].value
    pattern=np.frombuffer(tags[33422].value,np.uint8).reshape(2,2)
    h,w=t.pages[0].shape
a=np.fromfile("colorchart.dng.u16","<u2").reshape(h,w)[top:bottom,left:right]
a=np.clip((a.astype(float)-black)/(white-black),0,1)
mosaic=np.tile(pattern,(a.shape[0]//2,a.shape[1]//2))
planes=[]
for c in range(3):
    mask=(mosaic==c)
    def filt(values):
        x=np.pad(values.astype(float),1,mode='reflect')
        return sum(x[i:i+a.shape[0],j:j+a.shape[1]] for i in range(3) for j in range(3))
    planes.append(np.where(mask,a,filt(a*mask)/filt(mask)))
cone=np.array([[.8951,.2664,-.1614],[-.7502,1.7135,.0367],[.0389,-.0685,1.0296]])
adapt=np.linalg.inv(cone)@np.diag((cone@[.95047,1,1.08883])/(cone@xyz@neutral))@cone
srgb=np.array([[3.2404542,-1.5371385,-.4985314],[-.969266,1.8760108,.041556],[.0556434,-.2040259,1.0572252]])
v=np.stack(planes,axis=-1)@(srgb@adapt@xyz).T*max(neutral)
v=np.clip(v,0,1)
expected=np.rint(255*np.where(v<=.0031308,12.92*v,1.055*v**(1/2.4)-.055))
actual=np.fromfile('colorchart.dng.bgra',np.uint8).reshape(a.shape+(4,))
assert np.all(actual[:,:,3]==255)
err=np.abs(actual[:,:,2::-1]-expected)
print('Independent Bayer display RGB',err.size,'peak',err.max(),'mean',err.mean())
assert err.max()<=1 and err.mean()<0.03
