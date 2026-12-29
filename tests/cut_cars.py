"""Cuts 9 s with moving cars out of the drive of Light Recorder 4: both lists, every look.   cut_cars.py <0-2>  writes light_recorder_4/cars<n>.bin
   per look: time f64, list u32 (0 short, 1 long), lights u32, camera 3 f32, then 12 f32 a light: place, direction, color, strength, reach, angle (0 in the long list, which does not have them)"""
import sys,bisect,os;R=os.path.join(os.path.dirname(os.path.abspath(__file__)),'../../light_recorder_4');sys.path.insert(0,R)
from drive import *
d=Drive(R+'/drive_2026-12-25b/Light Recorder 4 12-25 16-58-12.bin');part=int(sys.argv[1]);tt=d.tt;v=np.linalg.norm(d.T['vel'],axis=1);w=np.arange(tt[0]+10,tt[-1]-10,8.)
m=np.array([v[(tt>=a)&(tt<a+8)].mean() if ((tt>=a)&(tt<a+8)).any() else 0 for a in w]);a0=w[np.argsort(-m)[[0,6,14][part]]];head=lambda a,f,n:struct.unpack(f,bytes(d.m[a:a+n]));E=[]
G={}  # pieces of 64 KB of the long list: what was in them, when they changed, when they were seen. Once a second the recorder saved everything, old copies too; the mod only uses pieces that are being written
for q,k in((d.short,0),(d.long,1)):
    t=np.array([head(a,'<d',8)[0] if not k else head(a,'<dd',16)[1] for a,z in q])
    for i in range(bisect.bisect_left(t,a0-4),bisect.bisect_left(t,a0+5)):
        a,z=q[i]
        if k:
            b=np.frombuffer(bytes(d.m[a+40:a+z]),'u1').reshape(-1,136);g=b[:,:8].copy().view('<u8')[:,0]>>16;ok=np.zeros(len(b),bool)
            for x in np.unique(g):
                w=g==x;h=b[w].tobytes();o=G.get(x);fresh=o is not None and t[i]-o[2]<.1;G[x]=(h,t[i] if fresh and o[0]!=h else o[1] if o else -9,t[i]);ok|=w&(t[i]-G[x][1]<.06)
            b=b[ok][:,8:]
            if not len(b):continue
            f=F(b)
            c=f[:,8:11];s=f[:,11:12];e=np.zeros((len(f),2),'f4')
        else:
            _,_,first,n=head(a,'<dQII',24);b=np.frombuffer(bytes(d.m[a+24:a+z]),'u1');n=min(n,(len(b)-first)//80)
            if n<1:continue
            b=b[first:first+80*n].reshape(-1,80);f=F(b);c=np.stack([(U(b)[:,9]>>x&255)/255 for x in(0,8,16)],1);s=f[:,10:11];e=np.stack([f[:,12],U(b)[:,3]>>16],1)
        l=np.concatenate([f[:,:3],f[:,4:7],c,s,e],1).astype('<f4');l=l[l[:,9]>1];l=l[np.unique(l.round(3),axis=0,return_index=True)[1]] if k else l;E.append((t[i],k,l,head(a+(16 if k else 8),'<Q',8)[0]))
# As the mod reads them: a car list that the game is just filling is left out (the mod knows it by its count), and the long list is all its blocks together, not one after the other.
E.sort(key=lambda e:e[0]);s=[e for e in E if not e[1]];part_=[i for i in range(1,len(s)-1) if len(s[i][2])<.8*min(len(s[i-1][2]),max(len(x[2]) for x in s[i+1:i+3]))];bad={id(s[i][2]) for i in part_};O=[];last={}
for t,k,l,b in E:
    if not k:
        if id(l) not in bad:O.append((t,k,l))
        continue
    last[b]=(t,l);q=np.concatenate([x for u,x in last.values() if t-u<.1]);O.append((t,k,q[np.unique(q.round(3),axis=0,return_index=True)[1]]))
print('left out, half filled:',len(bad),'blocks of the long list:',len(last));E=O
with open(R+f'/cars{part}.bin','wb') as o:
    for t,k,l in E:o.write(struct.pack('<dII3f',t-a0+100,k,len(l),*d.at(t)['cam']));o.write(l.tobytes())
print(part,len(E),'looks')
