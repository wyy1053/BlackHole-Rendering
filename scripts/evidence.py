"""Build English comparison plates after verify_project.py and measure.py."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import numpy as np
import shutil, csv, statistics, json
base=max(Path('build/verification').glob('*'))
cpu=base/'still_life/output'
gpu=Path('build/measure')
bench=Path('output/studio/demo-bench')
out=Path('results')
for src in [cpu/'validation.txt',base/'tests.log',bench/'timings.csv',gpu/'BlackHole.png',Path('output/verification')/base.name/'metrics.json']:
    shutil.copyfile(src,out/src.name)
font=ImageFont.truetype('C:/Windows/Fonts/arial.ttf',24)
def read(folder,name):
    return Image.open(folder/(name+'.png')).convert('RGB')
def plate(name,title,off,on='alpha_on',folder=cpu,box=None):
    ims=[read(folder,x) for x in (off,on)]
    assert ims[0].size==ims[1].size
    if box: ims=[im.crop(box).resize((720,405),Image.Resampling.NEAREST) for im in ims]
    w,h=ims[0].size
    canvas=Image.new('RGB',(2*w,h+52),'#111820')
    draw=ImageDraw.Draw(canvas)
    for i,(im,status) in enumerate(zip(ims,['OFF','ON'])):
        canvas.paste(im,(i*w,52))
        draw.text((w*i+w/2,25),title+' '+status,font=font,anchor='mm')
    delta=np.abs(np.asarray(ims[0],float)-np.asarray(ims[1],float)).mean()
    print(name,round(delta,5))
    if name!='SAH': assert delta>0
    canvas.save('evidence/'+name+'.png')
plate('SAH','SAH','median')
plate('Importance','BSDF Importance Sampling','uniform','bsdf_only')
for name,title,off in [('Roulette','Russian Roulette','no_rr'),('MIS','Multiple Importance Sampling','bsdf_only'),('HDR','HDR Environment Lighting','env_off'),('Area','Area Light','area_off'),('Point','Point Light','point_off'),('Alpha','Alpha Shadows','alpha_off'),('Transmission','Glass Transmission','opaque'),('Color','Procedural Color Mapping','color_off'),('Normal','Normal Mapping','normal_off'),('Roughness','Roughness Mapping','roughness_off'),('AA','Subpixel Supersampling','aa_1spp')]:
    plate(name,title,off)
plate('Motion','Motion Blur','motion_off','motion_on')
plate('Focus','Depth of Field','motion_off','dof_on')
plate('Principled','Principled Reflection','material_legacy','material_principled')
plate('Layers','Multi-Layer Material','material_principled','material_both')
plate('Volume','Inhomogeneous Volume','plasma','mist',gpu)
plate('Mipmap','Adaptive Mipmap','finest','mips',gpu,(259,255,499,390))
plate('EWA','EWA Filtering','mips','ewa',gpu,(259,255,499,390))
plate('Adaptive','Adaptive Sampling','low','high',gpu)
plate('Accumulation','Progressive Accumulation','3-1280','round16',bench)
def arr(folder,n):return np.asarray(read(folder,n),float)
summary={}
for n in ('finest','mips','ewa'):
    e=np.abs((arr(gpu,n)-arr(gpu,'skyref'))@np.array([.2126,.7152,.0722]))
    summary[n]=[e.mean(),e[255:390,259:499].mean()]
summary['accumulation']=[np.abs(arr(bench,n)-arr(gpu,'ref64')).mean() for n in ('3-1280','round4','round16')]
assert (bench/'cached.png').read_bytes()==(bench/'rebuilt.png').read_bytes()
rows=list(csv.DictReader((bench/'timings.csv').open()))
for w in ('1280','1920'):
    summary[w]=[statistics.mean(float(r['ray_ms'])+float(r['optics_ms']) for r in rows if r['width']==w and r['mode']=='moving' and r['demo']==str(i)) for i in range(1,7)]
for n in ('low','ring4','high'):
    summary[n]=np.abs(arr(gpu,n)-arr(gpu,'ringref')).mean()
print(summary)
(out/'measurements.json').write_text(json.dumps(summary,indent=2))
