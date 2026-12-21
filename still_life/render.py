"""Independent still-life renderer; Python standard library + g++/OpenMP."""
from pathlib import Path
import argparse,json,os,shutil,struct,subprocess,time,zlib
ROOT=Path(__file__).resolve().parent

def png(source):
    with source.open('rb') as f:
        assert f.readline().strip()==b'P6'
        w,h=map(int,f.readline().split());assert f.readline().strip()==b'255';data=f.read()
    assert len(data)==w*h*3
    def chunk(k,d):return struct.pack('>I',len(d))+k+d+struct.pack('>I',zlib.crc32(k+d))
    rows=b''.join(b'\0'+data[y*w*3:(y+1)*w*3] for y in range(h))
    out=source.with_suffix('.png');out.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+chunk(b'sRGB',b'\0')+chunk(b'IDAT',zlib.compress(rows,6))+chunk(b'IEND',b''));return out

def main():
    p=argparse.ArgumentParser(__doc__);p.add_argument('mode',choices=['preview','final','suite','check','validate','materials','showcase','studies','plate','convert'],default='preview',nargs='?');p.add_argument('--spp',type=int)
    modes=('legacy','principled','layered','both')
    p.add_argument('--material', choices=modes, default='both')
    p.add_argument('--style',type=int,choices=(1,2,3),help='Studio lighting rig. Plate defaults to rig 3.')
    a=p.parse_args()
    if a.spp is not None and a.spp<1:p.error('spp must be positive')
    os.chdir(ROOT);(ROOT/'output').mkdir(exist_ok=True)
    if a.mode=='convert':
        for f in (ROOT/'output').glob('*.ppm'):print(png(f))
        return
    build=ROOT/'build'
    build.mkdir(exist_ok=True)
    unit='validate' if a.mode=='validate' else 'main'
    binary=build/('validate.exe' if unit=='validate' else 'still_life.exe')
    subprocess.run([shutil.which('g++') or 'g++','-std=c++17','-O3','-fopenmp',unit+'.cpp','-o',str(binary)],check=True)
    if unit=='validate':
        subprocess.run([binary],check=True)
        return
    def run(w,h,spp,name,ap=.025,shutter=0,flag='on',mode=a.material,style=0):
        subprocess.run([str(binary),str(w),str(h),str(spp),name,str(ap),str(shutter),flag,mode,str(style)],check=True)
        if name!='check':png(ROOT/'output'/f'{name}.ppm')
    if a.mode=='check':run(1,1,1,'check',style=a.style or 0);return
    if a.mode=='studies':
        for style in ([a.style] if a.style else (1,2,3)):
            run(640,360,a.spp or 40,'study_'+str(style),.032,style=style)
        return
    if a.mode=='plate':
        style=a.style or 3
        run(3840,2160,a.spp or 256,'jade_4k_'+str(style),.032,style=style)
        return
    if a.mode=='materials':
        for mode in modes:
            run(800,450,a.spp or 64,'material_'+mode,mode=mode)
        return
    if a.mode=='showcase':
        run(1920,1080,a.spp or 128,'showcase_'+a.material)
        return
    if a.mode=='suite':
        run(1,1,1,'check')
        for name,ap,t,flag in [('alpha_off',0,0,'solid'),('alpha_on',0,0,'on'),('motion_off',0,0,'on'),('motion_on',0,1,'on'),('dof_on',.14,0,'on'),('maps_off',0,0,'flat')]:run(640,360,a.spp or 128,name,ap,t,flag)
        for flag in ('normal_off','roughness_off','point_off','area_off','opaque','color_off','env_off','median','no_rr','bsdf_only','uniform'):
            run(640,360,a.spp or 128,flag,0,0,flag)
        run(640,360,1,'aa_1spp',0)
        run(640,360,max(128,2*(a.spp or 128)),'reference',0)
    elif a.mode=='final':run(3840,2160,a.spp or 256,'final_4k' if a.material=='legacy' else 'final_4k_'+a.material)
    else:run(960,540,a.spp or 128,'preview')
if __name__=='__main__':main()
