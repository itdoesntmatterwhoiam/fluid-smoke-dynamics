"""What each setting costs on the graphics card: 1080p, no budget limit, default and changed value by turns, the best of three. Run alone, in the build folder. cost.py <file> [only names given]"""
import sys,statistics;sys.path.insert(0,'../tests')
import stress
SC={'day':'day 1920x1080 drift=9','night':'night 1920x1080 neon=.2,.4,2','wet':'day 1920x1080 puddles=1 wet=1','garage':'day 1920x1080 house=garage','both':'day 1920x1080 both=1 okind=car more=8','brick':'day 1920x1080 brick=2'}
FIT={'Reflections':'wet','SmokeHitsWalls':'garage','FindWallsAndCeilings':'garage','SessionHaze':'garage','SessionHazeMinutes':'garage','OtherVehicles':'both','OtherVehiclesAmount':'both','Underglow':'night','UnderglowShadow':'night','SmoothGradients':'night'}
skip=('Debug','TireLog','Actif','EnleverFumeeOrigine','SleepSeconds','GpuBudget','SunAndMoon','SunAndMoonStrength','GameLamps')
def ms(s,*x):
    g=stress.run('p/stress/c2',s,130,['GpuBudget=15',*x])[1];return g[0] if g else 0.
if __name__=='__main__':
    only=sys.argv[2:];out=open(sys.argv[1],'w')
    for key,now,lo,hi in stress.S:
        if key in skip or only and key not in only or key.startswith(('Smoke','Sand','Snow','Dirt','Gravel','Grass')) and key not in FIT and key not in('SmokeQuality','SmokeHeight','SmokeLayering'):continue
        s=SC[FIT.get(key,'day')];r={now:[],lo:[],hi:[]}
        for n in range(3):
            for v in r:r[v].append(ms(s,f'{key}={v:g}'))
            if not n and max(abs(r[v][0]-r[now][0]) for v in r)<.12:break  # the same: no need to repeat
        print(key,FIT.get(key,'day'),now,lo,hi,*(round(min(r[v]),3) for v in(now,lo,hi)),round(max(r[now])-min(r[now]),2),sep='\t',file=out,flush=True)
