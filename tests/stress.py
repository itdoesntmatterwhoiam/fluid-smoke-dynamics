"""Every setting at its lowest and its highest value: does anything break, does the picture change, what does it cost?
   stress.py look <part> <parts>   pictures of all settings in eight scenes, four at a time      stress.py cost <part> <parts>   graphics card time, one run at a time
   Run it in the build folder. Results: p/stress/look<part>.txt, cost<part>.txt"""
import subprocess,sys,re,os
from concurrent.futures import ThreadPoolExecutor
import numpy as np
INI='../package/recommended/Fluid Smoke Dynamics.ini';S=[]
for l in open(INI,encoding='utf-8'):
    m=re.match(r'^([A-Za-z]\w*) = (\S+) ; (.*)',l)
    if not m or m[1].endswith('Preset') and 'erformance' not in m[1]:continue
    r=re.match(r'.*?, (-?[\d.]+) to (-?[\d.]+)\. ',m[3]);S.append((m[1],float(m[2]),*((float(r[1]),float(r[2])) if r else (0.,1.))))
SCENES={'day':'day 640x360 drift=9','lamps':'night 640x360','neon':'night 640x360 neon=.2,.4,2','wet':'day 640x360 rain=.6 part=.3 wind=5','dirt':'day 640x360 drift=9 ground=dirt part=0 soil=2,1.4,.9 wall=0','sand':'day 640x360 drift=9 ground=sand part=0 soil=3.5,2.7,1.7 wall=0','grass':'day 640x360 drift=9 ground=grass part=0 soil=.8,1.3,.6 wall=0','snow':'day 640x360 drift=9 ground=snow part=0 soil=6,6.1,6.3 wall=0'}
def run(name,scene,frames,extra=()):
    a=scene.split();p=subprocess.run(['./light_bench',a[0],name,str(frames),a[1],*a[2:],*extra],capture_output=True,text=True,timeout=110)
    g=re.search(r'GPU ([\d.]+) ms, worst ([\d.]+)',p.stdout);bad='FAILED' in p.stdout and 'no smoke' not in p.stdout or p.returncode not in(0,1);return p.stdout,(float(g[1]),float(g[2])) if g else None,bad
def picture(n):
    if not os.path.exists(n+'.ppm'):return None
    b=open(n+'.ppm','rb').read();return np.frombuffer(b[-640*360*3:],'u1').astype('f4').reshape(360,640,3)
if __name__=='__main__':
    what,part,parts=sys.argv[1],int(sys.argv[2]),int(sys.argv[3]);todo=S[part::parts]
    if what=='count':print(len(S));sys.exit()
    out=open(f'p/stress/{what}{part}.txt','w')
    if what=='look':
        base={}
        for k,s in SCENES.items():
            n=f'p/stress/base_{k}_{part}';run(n,s,130);base[k]=picture(n);os.remove(n+'.ppm')
        def one(q):
            (key,now,lo,hi),v,k=q;n=f'p/stress/{key}_{v:g}_{k}'
            if v==now:return key,v,k,0.,0.,False,''
            try:t,g,bad=run(n,SCENES[k],130,[f'{key}={v:g}'])
            except subprocess.TimeoutExpired:return key,v,k,-1.,-1.,True,'too slow'
            im=picture(n)
            if im is None:return key,v,k,-2.,-2.,bad,'no smoke' if 'no smoke' in t else t[-200:].replace('\n',' ')
            os.remove(n+'.ppm');d=abs(im-base[k]).mean(2);return key,v,k,float(d.mean()),float(np.percentile(d,99)),bad,'' if np.isfinite(im).all() else 'broken numbers'
        with ThreadPoolExecutor(3) as ex:
            for r in ex.map(one,[(s,v,k) for s in todo for v in s[2:4] for k in SCENES]):print(*r,sep='\t',file=out,flush=True)
    else:
        P=['day 1280x720 drift=9','night 1280x720 neon=.2,.4,2']
        for i,(key,now,lo,hi) in enumerate(todo):
            for j,s in enumerate(P):
                b=run('p/stress/c',s,110)[1];r=[run('p/stress/c',s,110,[f'{key}={v:g}'])[1] if v!=now else b for v in(lo,hi)];print(key,('day','night')[j],now,lo,hi,b and b[0],r[0] and r[0][0],r[1] and r[1][0],sep='\t',file=out,flush=True)
