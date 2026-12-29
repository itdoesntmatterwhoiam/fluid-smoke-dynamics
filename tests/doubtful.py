"""Settings that hardly showed in stress.py, lowest against highest value in scenes made for them. Run in the build folder."""
import subprocess,os
from concurrent.futures import ThreadPoolExecutor
import numpy as np
T=[('TrafficStrength',0,2,['day','170','pass=60'],['day','200','pass=90']),('HeatLifetime',.5,6,['day','400','stop=2'],['day','300','SmokeHeight=3']),('UpperLift',0,2,['day','420','stop=2'],['day','300','leave=12','dv=8','stop=2.5'],['day','300','SmokeHeight=3']),
('ExpansionRate',0,3,['day','60'],['day','200'],['day','300','SmokeHeight=3']),('SourcePulse',0,.6,['day','200'],['day','200','drift=9','look=side']),('SourceWidth',.5,1.8,['day','200'],['day','60']),('SourceLength',.5,2,['day','200'],['day','60']),
('SmoothGradients',0,1,['night','300'],['night','200','neon=.2,.4,2']),('Reflections',0,1,['day','200','puddles=1','wet=1'],['night','200','puddles=1','neon=.2,.4,2']),('OldSmokeQuality',.1,1,['day','600'],['day','500','stop=5']),('WeatherWind',0,3,['day','300','wind=8'],['day','500','wind=8','stop=3']),
('Carrosserie',0,1,['day','200'],['day','200','look=side'],['day','200','look=front']),('SmokeHitsWalls',0,1,['day','300','house=garage'],['day','300','brick=2']),('FindWallsAndCeilings',0,1,['day','300','house=garage'],['day','300','roof=1']),('FarStepScale',.6,4,['day','300'],['night','300']),('LightRayDetail',.25,1,['day','300'],['night','300']),
('UpperTransition',.5,4,['day','300','SmokeHeight=3']),('LightRayLength',0,3,['day','300','sun=evening']),('RoadDust',0,1,['day','200','drive=25','ground=asphalt']),('UpperTurbulence',0,4,['day','400','SmokeHeight=3']),('ApresDLSS',0,1,['day','200'])]
def one(q):
    k,v,s,i=q;n=f'p/stress/s/d_{k}_{v}_{i}';p=subprocess.run(['./light_bench',s[0],n,s[1],'640x360',*s[2:],f'{k}={v}'],capture_output=True,text=True,timeout=110)
    if not os.path.exists(n+'.ppm'):return None
    b=open(n+'.ppm','rb').read();os.remove(n+'.ppm');return np.frombuffer(b[-640*360*3:],'u1').astype('f4').reshape(360,640,3)
J=[(t[0],v,s,i) for t in T for i,s in enumerate(t[3:]) for v in t[1:3]]
with ThreadPoolExecutor(3) as ex:R=list(ex.map(one,J))
for a in range(0,len(J),2):
    x,y=R[a],R[a+1];k,_,s,_=J[a]
    if x is None or y is None:print(f'{k:22} no picture',s);continue
    d=abs(x-y).max(2);print(f'{k:22} mean {d.mean():.3f}  99% {np.percentile(d,99):5.1f}  most {d.max():5.0f}  pixels changed by 6+: {100*(d>=6).mean():.1f}%  ',' '.join(s))
