"""Run from the submission root after cold verification."""
from pathlib import Path
import shutil, subprocess, sys, json
d=Path('build/measure')
d.mkdir(exist_ok=True,parents=True)
def run(*args):
    subprocess.run([sys.executable,'scripts/studio.py',*map(str,args)],check=True)
def frames(w,n,*names):
    run('--stills',w,w*9//16,n,*[d/(name+'.json') for name in names])
for name in ('low','high','finest','ewa','mips','plasma','mist'):
    shutil.copyfile('results/settings/'+name+'.json',d/(name+'.json'))
for name,src in [('skyref','finest'),('ringref','low'),('ring4','low')]:
    shutil.copyfile(d/(src+'.json'),d/(name+'.json'))
for name,src in [('BlackHole','startup'),('ref64','3')]:
    shutil.copyfile('src/studio/demos/'+src+'.json',d/(name+'.json'))
run('--demo-bench')
frames(1280,64,'ref64')
frames(640,1,'low','high')
frames(640,2,'ring4')
frames(640,32,'ringref')
frames(960,6,'finest','ewa','mips','plasma','mist')
frames(960,256,'skyref')
frames(3840,4,'BlackHole')
