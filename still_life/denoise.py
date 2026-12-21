"""Optional geometric-guide a-trous filter. Never changes the raw radiance PFM.
Requires numpy and Pillow only for this optional presentation pass.
"""
from pathlib import Path
import argparse, subprocess, json
import numpy as np
from PIL import Image
ROOT=Path(__file__).resolve().parent/'output'
def pfm(name):
    with (ROOT/name).open('rb') as f:
        assert f.readline().strip()==b'PF';w,h=map(int,f.readline().split());assert float(f.readline())==-1
        return np.frombuffer(f.read(),dtype='<f4').reshape(h,w,3)[::-1].copy()
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', nargs='?', default='final_4k_both')
    name=parser.parse_args().image
    if not name.isidentifier():parser.error('Pass the PFM stem only')
    c=pfm(name+'.pfm')
    h,w=c.shape[:2]
    folder=ROOT.parent
    exe=folder/'build/guides.exe'
    exe.parent.mkdir(exist_ok=True)
    subprocess.run(['g++','-std=c++17','-O3','-fopenmp','guides.cpp','-o',exe],cwd=folder,check=True)
    metadata=ROOT/(name+'.json')
    style=json.loads(metadata.read_text()).get('style',0) if metadata.exists() else 0
    subprocess.run([exe,str(w),str(h),name,str(style)],cwd=folder,check=True)
    prefix=name+'_guide_'
    n=pfm(prefix+'normal.pfm')
    a=pfm(prefix+'albedo.pfm')
    d=pfm(prefix+'depth.pfm')[:,:,0]
    if style:
        # Limit isolated fireflies only for the exhibition copy. A thin highlight
        # with two bright neighbours survives. Keep chromaticity by scaling RGB.
        light=c@np.array([.2126,.7152,.0722],np.float32)
        padded=np.pad(light,1,mode='edge')
        first=np.zeros_like(light)
        second=np.zeros_like(light)
        for y in range(3):
            for x in range(3):
                if (y,x)==(1,1):continue
                near=padded[y:y+h,x:x+w]
                second=np.maximum(second,np.minimum(first,near))
                first=np.maximum(first,near)
        limit=second*3.5+.065
        c*=np.minimum(1,limit/np.maximum(light,1e-8))[:,:,None]
        del light,padded,first,second,limit,near
    # Small strides preserve glass silhouettes and alpha edges in the geometric guides.
    for step in (1,2,4):
        result=c.copy();total=np.ones((h,w),np.float32)
        lum=c@np.array([.2126,.7152,.0722],np.float32)
        for dy,dx in ((0,1),(0,-1),(1,0),(-1,0),(1,1),(-1,-1),(1,-1),(-1,1)):
            dy*=step;dx*=step
            nn=np.roll(n,(dy,dx),(0,1));aa=np.roll(a,(dy,dx),(0,1));dd=np.roll(d,(dy,dx),(0,1));cc=np.roll(c,(dy,dx),(0,1))
            weight=np.exp(-np.sum((n-nn)**2,axis=2)*80-np.sum((a-aa)**2,axis=2)*35-np.abs(d-dd)/(0.015*step+1e-5)-np.abs(lum-np.roll(lum,(dy,dx),(0,1)))/(.12+.3*lum))
            if dy>0:weight[:dy]=0
            if dy<0:weight[dy:]=0
            if dx>0:weight[:,:dx]=0
            if dx<0:weight[:,dx:]=0
            result+=cc*weight[:,:,None];total+=weight
        c=result/total[:,:,None];print('Filtered stride',step,flush=True)
    c*=2**.25;c=np.clip(c*(2.51*c+.03)/(c*(2.43*c+.59)+.14),0,1)
    c=np.where(c<=.0031308,12.92*c,1.055*np.power(c,1/2.4)-.055)
    Image.fromarray(np.uint8(np.clip(c*255+.5,0,255))).save(ROOT/(name+'_denoised.png'))
    Image.open(ROOT/(name+'_denoised.png')).resize((1280,720),Image.Resampling.LANCZOS).save(ROOT/(name+'_preview.jpg'),quality=95)
if __name__=='__main__':main()
