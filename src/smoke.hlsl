// Fluid Smoke Dynamics. 3D compute port of the simulator from
// DriftVolume 0.18 / Volumetric Drift Smoke (Cyberpunk): advection, buoyancy,
// confinement, pressure projection, world trail, then ray marching.
// The fluid passes are built twice: for the fine grid, and with NEAR for a small box around the car with cells half that size.
#define NX 128
#define NY 128
#ifdef NEAR
#define NZ 48
static const float H=.0625;                // 6.25 cm, volume 8 x 8 x 3 m
static const float3 N=float3(NX,NY,NZ), EXT=float3(8,8,3);
#else
#define NZ 64
static const float H=.125;                 // fine grid: 12.5 cm, volume 16 x 16 x 8 m
static const float3 N=float3(NX,NY,NZ), EXT=float3(16,16,8);
#endif
static const float3 NEXT=float3(8,8,3);   // size of the small box
#define TX 320
#define TZ 64
static const float TH=.5;                  // trail: 50 cm, 160 x 160 m; 25 cm in height up to 6 m, then taller cells up to 44 m
static const float3 TH3=float3(.5,.5,.25);
static const float3 TN=float3(TX,TX,TZ);
float TZf(float i){float k=max(0,i-24);return .25*i+.018*k*k;}                                    // layer -> height above the grid's floor
float TZi(float z){return z<=6?z*4:24+(sqrt(.0625+.072*(z-6))-.25)/.036;}                         // and back
float3 TCell(float3 w,float3 o){return float3((w.xy-o.xy)/TH,TZi(w.z-o.z));}

cbuffer C:register(b0){
 float4 P[14];          // 0 -,-,-,- 1 center,ground 2 right,half width 3 forward,half length 4 velocity,half height 5 cam 6 cam right,fx 7 cam up,fy 8 cam forward 10-13 wheels,emission
 float4 PrevWheel[4]; float4 WheelAct; float4 Traffic[24];
 float3 VolO; float SimDelta; float3 VolPrev; float SimYaw;
 float3 TrailO; float Time; float3 TrailPrev; float AmbK;
 float3 BMin; float TrafficCount; float3 BMax; float Reset;
 float2 LowSize,FullSize; float2 DepthAB; float PrevValid,Debug;
 float3 LightDir; float SurfaceSoftness;
 float EmissionRate,SourceWidth,SourceLength,MaturationSeconds;
 float MovingEmission,SourcePulse,WheelSwirl,WheelRadius;
 float WheelSwirlWidth,WheelWake,Buoyancy,HeatLifetime;
 float UpperStart,UpperTransition,UpperLift,LowerTurbulence;
 float UpperTurbulence,TurbulenceScale,MotionSpeed,Vorticity;
 float LowerHalfLife,UpperHalfLife,AirDrag,WindX;
 float WindY,TrafficStrength,SmokeOpacity,SmokeBrightness;
 float ShadowStrength,BillowContrast,UpperErosion,DetailScale;
 float DetailStrength,FarStepScale,RenderDistance,FineRaySteps;
 float3 SmokeTint; float TintSuivi; float BurnJet,AmbGain,Young,Image; float4 Rolling; float4 Caisse; 
 float4 Fx;    // game lighting on, how far light is followed in meters, light shafts, reflections
 float4 Ql;    // quality, seconds until old, quality of old smoke, height scale
 float4 Dsp;   // expansion 1/s, spread m2/s, night 0-1, size of the steps along light
 float4 Gd;    // has albedo, has specular albedo, has normals, roughness (0 none, 1 own, 2 in the normals)
 float4 IrrO; float4 IrrPrev; // origin of the light grid; w: view z sign, world light strength
 float4 Gr,GrOld,GrMore,Cam; // ground plane: slope x y, point on it x y; the same for the last frame; last ground height, last height scale
 float4 Wind; float4 Spin; // wind x y m/s, gusts 0-1, rain 0-1; speed of each tire over the road, m/s
 float4 Dust; // color of the kind of ground under the tires, in case it is not in view; tint strength
 float4 Movers[24]; // people and loose objects: center, radius; velocity, half height. Spin.x: how many
 float4 Hz;    // lingering haze: strength, fading 1/s, share of faded smoke that turns into it; cold air 0-1
 float4 Sm;    // sun map: first cell x y, the same for the last frame
 float4 Rk;    // shadow of the smoke on the world, strength of light beams, how many beams, wind reach
 float4 Trk;   // hot tire tracks: how much they smoke, cooling 1/s. z: color of dust measured in the tracks, w: soil under grass
 float4 BeamP[8]; float4 BeamD[32]; // lamps the game says are on: place, kind (1 flashlight, 2 pair of headlights); three possible directions, then half the way between the two lamps
 float4 Tires[192]; // smoking tires of other vehicles, and any beyond four of the own one, 3 each: place, smoke; place a frame ago, dust; direction it rolls x y, speed of the smoke it throws back, rubber laid down
 float4 Num,Laid; // how many people and objects, how many of those tires; rubber laid down now by the four tires of the own car. Num.z: how much the kind of ground matters
 float4 SizeMore; // x: how many of those below have a jet of another width than a car. y: slowest fading allowed, 1/s: less than 1 % is left after the longest lifetime
 float4 Size[68]; // the four tires of the own car, then those of Tires. How much of each rubs the road, 1 is a normal car: width, length, radius of the wheel, share of the smoke
 float4 Sols[11]; // kinds of ground: color, weight of their dust. PrevWheel.w and the second line of Tires hold the share of dust + 2 x the kind + 32 x the place where the measured color of the ground is kept
 float4 LayLow,LayHigh; // smoke near the road and up high: density, brightness, edges. w: how layers add up; the brightest smoke, as a share of white
 float4 DustKind[11]; // how solid the dust of each kind of ground looks
 float4 NearO,NearPrev,WideCorner; // the small box around the car: corner, how much it counts 0-1; corner a frame ago, 1: starts anew; corner of the fine grid
 float4 CarK;   // shape of the own car as seen in the picture. x: looking now, y: how much it is used, z: another car, start anew
 float4 WallK;  // walls. x: pieces found lately, y: 1 = there may be any, z: start anew, w: rays are silent, look for walls in the picture
 float4 Walls[192]; // each piece 2: point x y, height it reaches, half width; direction it faces x y, where it begins
 float4 AirO;   // squares of 3 m that were looked at for roofs and openings (air.hpp): corner x y, size, 1 = there is a roof somewhere
 float4 Air[1728]; // 24 x 24 squares, 3 each: wind x y, height of the ceiling, how closed off (below 0: outside); height of the floor, share of the rain, towards the next opening x y; wall in the east: meters from the middle (below 0 none), direction it faces; the same in the north
 float4 AirLow[576]; // for each square: another floor of the building, height of its ceiling, up to where that reaches (far below: none); up to where the ceiling in Air reaches; height of the other floor
 float4 Sw;    // switches. x: the sun map starts anew, w: the shade on the road reaches up into the smoke
 // Caisse (body): half width, half length, protection. Rolling (roll): visible direction of the rear tires, 1 = two wheels one behind the other, strength, how far the smoke around them has turned
};
Texture3D<float4> SVel:register(t0); Texture3D<float4> SAdv:register(t1); Texture3D<float4> SCurl:register(t2);
Texture3D<float4> SForced:register(t3); Texture3D<float> SDiv:register(t4); Texture3D<float> SPres:register(t5);
Texture3D<float4> SMat:register(t6); Texture3D<float4> SPred:register(t7); Texture3D<float4> STrail:register(t8);
Texture3D<float> SOcc:register(t9); Texture3D<float> SOccF:register(t10); Texture3D<float4> SLight:register(t11);
Texture3D<float4> SNoise:register(t12); Texture2D<float4> SScene:register(t13); Texture2D<float> SDepth:register(t14);
Texture2D<float4> SLow:register(t15); Texture2D<float> SLowZ:register(t16); Texture3D<float4> SAmb:register(t17);
RWTexture3D<float4> U4:register(u0); RWTexture3D<float> U1:register(u0); RWTexture2D<float4> U2:register(u0);
Texture2D<float4> SAlb:register(t18); Texture2D<float4> SSpc:register(t19); Texture2D<float4> SNor:register(t20); Texture2D<float4> SRug:register(t21);
Texture3D<float4> SIrr:register(t22); Texture3D<float4> SOld:register(t24);
Texture2D<float4> SRefl:register(t25); Texture2D<float4> SLit:register(t26); Texture3D<float4> SShad:register(t27);
Texture2D<float4> SSun:register(t23); Texture2D<float4> SCast:register(t28); Texture3D<float4> SHaze:register(t29); Texture3D<float4> SLightT:register(t30); Texture3D<float4> SBeam:register(t31); Texture2D<float4> SHot:register(t32); Texture3D<float4> SStuff:register(t33); RWTexture3D<float4> UP:register(u2);
Texture3D<float4> SNearM:register(t34); Texture3D<float4> SNearV:register(t35); Texture3D<float4> SWideM:register(t36); Texture3D<float4> SWideV:register(t37); Texture3D<float> SWideP:register(t38); Texture3D<float4> SGaugeV:register(t39); Texture3D<float4> SGauge0:register(t40); Texture3D<float4> SGauge1:register(t41); Texture3D<float4> SLightN:register(t42); Texture3D<float4> SCarD:register(t43); Texture3D<float4> SCarE:register(t44); Texture2D<float4> SCarT:register(t45); Texture2D<float4> SCarH:register(t46); Texture2D<float4> SWall:register(t47); // smoke and air of the small box, and of the fine grid around it
#ifdef NEAR
#define VolO NearO.xyz
#define VolPrev NearPrev.xyz
#endif
RWTexture2D<float> UZ:register(u1); RWTexture3D<float4> UA:register(u1);
SamplerState L:register(s0); SamplerState W:register(s1);

#define HOTRATE 1.6             // smoke per second that fully hot rubber gives off
#define SOL P[1].w
#define HS Ql.w
#define HC HS                    // the grid has flatter cells for low smoke, and nothing else: the car, its wheels and the smoke source are always at their real place and size
#define FLATNESS min(1,HS*1.2)  // low smoke rolls in a thinner layer
#define GRAVITY P[0].y          // 1 = normal
#define TOP P[0].w              // nothing is shown above this height over the road, in meters
// The fine simulation runs in its own space: flat ground, and heights divided by the height scale.
// The smoke therefore moves exactly as at full height and is shown lower, with finer detail in height.
// The trail, the light and the camera use the real world.
float3 Up(float3 w){return float3(w.xy,SOL+(w.z-SOL-dot(Gr.xy,w.xy-Gr.zw))/HS);}                     // world -> simulation
float3 Down(float3 p){return float3(p.xy,SOL+dot(Gr.xy,p.xy-Gr.zw)+(p.z-SOL)*HS);}                   // simulation -> world
float3 Before(float3 p){float3 w=Down(p);w.z=GrMore.x+(w.z-GrMore.x-dot(GrOld.xy,w.xy-GrOld.zw))/GrMore.y;return w;} // same world point in last frame's simulation space
float3 Flat(float3 w){return float3(w.xy,SOL+(w.z-dot(Gr.xy,w.xy-Gr.zw)-SOL)/HC);}                                 // wheels on a slope
// Map of the walls, fixed to the world, 12.5 cm cells, same place as the sun map. x: there is one, y: height it reaches, z: 1 = known from the game, below: seen in the picture only, w: where it begins
float4 WallMapAt(float2 g){float2 c=floor(g/.125);if(any(c<Sm.xy+1)||any(c>Sm.xy+1022))return 0;return SWall.Load(int3(fmod(fmod(c,1024)+1024,1024),0));}
// The square under a roof that this place is in, or -1: outside. w: real world
int AirSquare(float2 g){if(AirO.w<=0)return -1;float2 c=floor((g-AirO.xy)/AirO.z);if(any(c<0)||any(c>23))return -1;return (int)(c.y*24+c.x)*3;}
// A wall may run through a square. What lies beyond it belongs to the next square.
int AirNo(float2 g){if(AirO.w<=0)return -1;float2 u=(g-AirO.xy)/AirO.z,c=floor(u);if(any(c<1)||any(c>22))return -1;const float2 q=(u-c-.5)*AirO.z;int i=(int)(c.y*24+c.x)*3;
 const float e=Air[i+2].x,w=Air[i-3+2].x;if(e>=0&&q.x>e)i+=3;else if(w>=0&&q.x+AirO.z<w)i-=3;
 const float n=Air[i+2].z,s=Air[i-72+2].z;if(n>=0&&q.y>n)i+=72;else if(s>=0&&q.y+AirO.z<s)i-=72;else return i;
 const float e2=Air[i+2].x,w2=Air[i-3+2].x;if(e2>=0&&q.x>e2)i+=3;else if(w2>=0&&q.x+AirO.z<w2)i-=3;return i;}
int Under(float3 w){int i=AirNo(w.xy);if(i<0||Air[i].w<0||w.z>Air[i].z+.3||w.z<Air[i+1].x-1.5)return -1;return i;}
// Is there a ceiling between two heights? The cells of the smoke are up to 1.7 m tall high above the ground, so asking at their middle alone could miss it.
bool RoofBetween(float2 g,float a,float b){int i=AirNo(g);if(i<0)return false;const float4 q=AirLow[i/3];const float lo=min(a,b),hi=max(a,b);return (Air[i].w>=0&&hi>Air[i].z-.05&&lo<q.z)||(q.y>-1e8&&hi>q.x-.05&&lo<q.y);}
bool InRoof(float3 w){return RoofBetween(w.xy,w.z,w.z);}
bool WallAt(float3 w){if(WallK.y<=0)return false;if(InRoof(w))return true;float4 m=WallMapAt(w.xy);return m.x>0&&w.z<m.y&&w.z>m.w;}   // w: real world
float RainAt(float3 w){int i=Under(w);if(i<0&&AirO.w>0){const int n=AirNo(w.xy);if(n>=0&&AirLow[n/3].y>-1e8&&w.z<AirLow[n/3].x&&w.z>AirLow[n/3].w-1.5)return 0;}return i<0?Wind.w:Wind.w*Air[i+1].y;}
float ClosedAt(float3 w){int i=Under(w);return i<0?0:Air[i].w;}
// The wind that reaches a place. Under a roof: what blows through, eddies at an opening, and there warm air that leaves at the top while fresh air comes in below.
float2 AirWind(float3 w){int i=Under(w);if(i<0)return Wind.xy;float2 e=Air[i+1].zw;float h=saturate((w.z-Air[i+1].x)/max(Air[i].z-Air[i+1].x,1)),s=length(Wind.xy);
 return Air[i].xy+e*(.30*Air[i].w*lerp(-1,1,smoothstep(.35,.7,h))+.12*min(s,8)*sin(Time*.8+dot(w.xy,float2(.9,1.3))));}
bool Solid(float3 c);float Jit(uint2 id);int BeamN();bool Drawn(int b);float3 BeamSurf(int b,float3 p,float3 n);
// Air dragged around by a spinning rear tire. Position around the wheel: x outwards along the axle, y distance from the axle, z angle travelled with the tread since the contact patch (0-2pi).
// Everything around a wheel is worked out for that of a car and scaled to its real size: Taller() is how much higher its axle is, Broad() how much wider the air it turns.
float Taller(int k){return .33*(Size[k].z-1);}
float Broad(int k){return clamp(Size[k].x,.6,2.6);}
float Throw(int k){float x=Size[k].x;return x<1?max(.36,pow(max(x,.01),.62)):sqrt(x);}  // width of the jet of smoke a tire throws back
// Smoke spreads by whirls as large as the jet is wide, so a thin stream stays together and a wide one mixes more. Share of the usual spreading at this place.
float CalmAt(float3 w,float3 at,int k,float r2){float3 d=w-Flat(at);d.z*=HC;float b=Throw(k);return lerp(1,b<1?b*b:b,exp(-dot(d,d)/r2));}
float Calm(float3 w,float r2){float c=1;if(SizeMore.x<.5)return c;{[loop]for(int k=0;k<4;k++)if(P[10+k].w>0&&Size[k].x!=1)c*=CalmAt(w,P[10+k].xyz,k,r2);}[loop]for(int j=0;j<(int)Num.y;j++)if(Size[4+j].x!=1&&Tires[j*3].w>0&&all(abs(w-Flat(Tires[j*3].xyz))<4))c*=CalmAt(w,Tires[j*3].xyz,4+j,r2);return clamp(c,.1,1.7);}
float RollOut(int k){return clamp(sqrt(Size[k].w),.36,1.25);}                          // size of the rolls that run out over the road: little smoke makes small ones
float SideOf(int k){return Rolling.y>0?0:(k&1)?1:-1;}                                   // -1 left, 1 right, 0 in the middle: a motorcycle
float3 AtWheel(float3 p,int k){float3 q=p-P[10+k].xyz-float3(0,0,.11+Taller(k));float a=dot(q,P[3].xyz)*Rolling.x,th=atan2(-a,-q.z);return float3(dot(q,P[2].xyz)*((k&1)?1:-1)/Broad(k),length(float2(a,q.z))/Size[k].z,th<0?th+6.2831853:th);}
float Spinning(int k){return saturate(max(P[10+k].w/Size[k].w,WheelAct[k])*1.5)*saturate((Spin[k]-3)/9)*(1-.75*smoothstep(5,16,length(P[4].xy)))*min(Rolling.z,3);}
float Tread(int k){return min(Spin[k]*.34,10);}                                       // speed of the rubber, m/s
float WhirlSpeed(int k,float r){return Tread(k)*.62*(r<.36?r/.36:pow(.36/r,1.2));}    // of the air around it
float WhirlReach(float3 a){float o=max(0,a.y-.38)/.26,s=max(0,abs(a.x-.03)-.11)/.15;return exp(-o*o-s*s)*smoothstep(.08,.24,a.y);}float3 WorldCell(float3 c){return VolO+(c+.5)*H;}            // in simulation space
float Hash3(float3 p);
// Slow motion takes many short steps for the same time. CarK.w: how often a normal step was halved, 0 at normal speed, where nothing here changes anything. Slow(): the share of a normal step.
float Slow(){return CarK.w>0?exp2(-CarK.w):1;}
// Rounds up or down by chance when stored, so slow fading never gets stuck between two storable values. Storing cuts off the rest of a number: many short steps must not add that up to a loss.
float Coin(uint3 id){return 1+(Hash3(float3(id.xy,id.z+fmod(Image,512)*.37))-.5*Slow())*.00098;}
#define SLOWGIVE (1+.55*min(CarK.w,3.3))   // short steps blur the thin jet at the tire into the road and the tread, which swallow smoke. Measured with pause_test: that much more has to leave the tire for the same cloud
float4 TrailSample(float3 w,float3 o);float OldAt(float3 w,float3 o);
float4 TrailVel(float3 p,float3 o){float4 t=TrailSample(Down(p),o);t.w/=HS;return t;}   // trail at a simulation point: amount, speed
float4 F4(Texture3D<float4> t,int3 c){return t.Load(int4(c,0));}         // out of bounds: 0
float F1(Texture3D<float> t,int3 c){return t.Load(int4(c,0));}
float4 Grid(Texture3D<float4> t,float3 c){ // c in cells, center = whole number
 if(any(c<0)||any(c>N-1))return 0;return t.SampleLevel(L,(c+.5)/N,0);}
float4 TrailSample(float3 w,float3 o){float3 c=TCell(w,o);if(any(c<.5)||any(c>TN-.5))return 0;return STrail.SampleLevel(L,c/TN,0);}
float OldAt(float3 w,float3 o){float3 c=TCell(w,o);if(any(c<.5)||any(c>TN-.5))return 0;return SOld.SampleLevel(L,c/TN,0).x;}
int3 BlockOf(float3 w){return int3(floor(TCell(w,TrailO)/8));}
// Lingering haze, 1 m cells, two layers of the trail each. rgb: color times amount, a: amount.
static const float3 HN=float3(160,160,32);
float4 HazeAt(float3 w,float3 o){if(Hz.x<=0)return 0;float3 c=TCell(w,o)*.5;if(any(c<.5)||any(c>HN-.5))return 0;return SHaze.SampleLevel(L,c/HN,0);}
float3 TintMass(float3 w,float3 o){float3 c=TCell(w,o);if(any(c<.5)||any(c>TN-.5))return 0;return SOld.SampleLevel(L,c/TN,0).yzw;}
// Color of the smoke at p: white, or that of the ground it was thrown up from.
// What a puff is made of. x: weight, y: share of dust from loose ground; 0 is tire smoke. z: how solid that dust looks, w: how fast it fades. All three times the share of dust.
float DustOf(float p){p=abs(p);return p-2*floor(p*.5);}int KindOf(float p){return min(int(abs(p)*.5)&15,10);}int PlaceOf(float p){return 192+(int(abs(p)/32)&63);}
float RubberOf(float p){return floor(abs(p)/2048)/63;}   // of what the tire gives off, the share that is burning rubber; the rest is dust
float4 Stuff(float p){int g=KindOf(p);return g<5?0:float4(float2(Sols[g].w,1)*saturate(DustOf(p)*2.5*Num.z),DustKind[g].x,DustKind[g].y)*(1-RubberOf(p));}
float4 StuffMass(float3 w,float3 o){float3 c=TCell(w,o);if(any(c<.5)||any(c>TN-.5))return 0;return SStuff.SampleLevel(L,c/TN,0);}
float4 StuffAt(float3 w,float3 o){float4 m=StuffMass(w,o);return m.y<=0?0:clamp(m/max(TrailSample(w,o).x,1e-5),0,float4(1,1,2,8));}
// Can a color seen behind a tire be that kind of loose ground? Black rubber, a shadowed gap or the gray of a road next to it can not. 5 dirt, 6 mud, 7 sand, 8 gravel, 9 grass, 10 snow
bool LooksLike(float3 c,int kind){float l=dot(c,float3(.2126,.7152,.0722));if(l<(kind==6?.02:kind==10?.35:.05))return false;if(kind==8||kind==10)return true;if(kind==9)return max(c.r,c.g)>c.b*1.15;return c.r>c.b*1.12||(kind==7&&l>.3);}
float Heavy(float2 s){return s.x/max(s.y,.001);}
float FallSpeed(float2 s){return 1.5*pow(Heavy(s),1.5)*Num.z;}                      // m/s
float DustSpread(float2 s){return lerp(1,lerp(1,.45,Heavy(s)),s.y);}
float3 TintAt(float3 w){if(Dust.w<=0)return 1;float a=TrailSample(w,TrailO).x;return lerp(1,clamp(TintMass(w,TrailO)/max(a,1e-5),0,1),a>0);}
float NearWeight(float3 w,float3 o){float3 d=min(w-o,o+NEXT-w);return smoothstep(.12,.95,min(d.x,min(d.y,d.z*3)));}
#ifdef NEAR
#define GUIDE 10.
#ifndef BLK
#define BLK 8
#endif
float FineWeight(float3 w,float3 o){return NearWeight(w,o);}
float4 WideMat(float3 w){return SWideM.SampleLevel(L,(w-WideCorner.xyz)/float3(16,16,8),0);}
float3 WideVel(float3 w){return SWideV.SampleLevel(L,(w-WideCorner.xyz)/float3(16,16,8),0).xyz;}
#else
float FineWeight(float3 w,float3 o){float3 d=min(w-o,o+EXT-w);return smoothstep(.5,2.5,min(d.x,min(d.y,d.z*3)));}
#endif
static const float AGE=6;                  // smoke age is stored as mass * exp(-age / AGE)
// Smooth random motion over time. Never a regular beat: that would stack up as stripes in the rising smoke.
float Wander(float x){float i=floor(x),f=x-i;f=f*f*(3-2*f);float2 h=frac(sin(float2(i,i+1)*12.9898)*43758.547);return lerp(h.x,h.y,f);}
float UpperPlume(float3 w){return smoothstep(UpperStart,UpperStart+max(.5,UpperTransition),w.z-SOL);}
// Smoke near the road and smoke up high each have their own look. In between it is a mix of the two, by the real height over the road.
// Dust is no smoke: it is thinner, softer and has no billows. w: share of dust.
static float3 LastAt=1e9;static float2 LastDust=float2(0,1);   // the dust grid has 50 cm cells: samples within 15 cm share one look at it
float4 Layer(float3 w){float4 l=lerp(LayLow,LayHigh,smoothstep(UpperStart,UpperStart+max(.5,UpperTransition),w.z-SOL-dot(Gr.xy,w.xy-Gr.zw)));l.w=0;
 if(Num.w>.5){float3 g=w-LastAt;if(dot(g,g)>.0225){LastAt=w;LastDust=float2(0,1);float4 m=StuffMass(w,TrailO);if(m.y>1e-6)LastDust=float2(saturate(m.y/max(TrailSample(w,TrailO).x,1e-5)),clamp(m.z/m.y,0,2));}
  float s=LastDust.x;l.x*=lerp(1,LastDust.y,s);l.z*=lerp(1,.45,s);l.w=s;}return l;}
// Strong wind tears smoke apart, the usual breeze does not.
float SmokeDecay(float3 w){const float3 rw=Down(w);return (1+RainAt(rw)*.6+.12*max(0,length(AirWind(rw))-2.5))*.69314718/max(.3,lerp(LowerHalfLife,UpperHalfLife,UpperPlume(w)));}
float GlisseLat(int k){return dot(P[4].xyz+cross(float3(0,0,SimYaw),P[10+k].xyz-P[1].xyz),P[2].xyz);} // + = the wheel slides to the right
// A car is a rounded body with a narrower rounded cabin, not a box. Distance to it, negative inside.
float RoundBox(float3 q,float3 e,float r){float3 d=abs(q)-e+r;return length(max(d,0))+min(max(d.x,max(d.y,d.z)),0)-r;}
float CarShape(float3 q,float3 e){float nose=smoothstep(.45,1,abs(q.y)/e.y);   // tapers towards both ends
 float lo=RoundBox(q+float3(0,0,e.z*.36),float3(e.x*(1-.14*nose),e.y,e.z*.64),min(.34,e.z*.6)),hi=RoundBox(q-float3(0,-e.y*.08,e.z*.42),float3(e.x*.78,e.y*.5,e.z*.58),min(.3,e.z*.5));return min(lo,hi);}
float RealZ(float z){return SOL+(z-SOL)*HC;}
// The body of the own car as the camera has seen it: 32 x 64 x 24 cells of about 7 cm that belong to the car. Distance to its surface, see CarSee.
static const float3 CD=float3(32,64,24);
float3 CarE(){return float3(P[2].w,P[3].w,P[4].w)+.25;}float3 CarUp(){return cross(P[2].xyz,P[3].xyz);}
float OwnAt(float3 p){float3 q=p-P[1].xyz;if(any(abs(q)>float3(9,9,4)))return 9;float x=dot(q,P[2].xyz),y=dot(q,P[3].xyz),a=CarShape(float3(x,y,q.z),float3(P[2].w,P[3].w,P[4].w));
 if(CarK.y>0){float3 c=float3(x,y,dot(q,CarUp()))/CarE()*.5+.5;if(all(c>0)&&all(c<1))a=lerp(a,SCarD.SampleLevel(L,c,0).x,CarK.y);}return a;}
float OwnShape(float3 w){return OwnAt(float3(w.xy,RealZ(w.z)));}
float OtherAt(float3 p,int i){int b=i*4;float3 q=p-Traffic[b].xyz;if(any(abs(q)>float3(9,9,4)))return 9;return CarShape(float3(dot(q,Traffic[b+1].xyz),dot(q,Traffic[b+2].xyz),q.z),float3(Traffic[b].w,Traffic[b+1].w,Traffic[b+2].w));}
float OtherShape(float3 w,int i){return OtherAt(float3(w.xy,RealZ(w.z)),i);}
int DansAutre(float3 w){[loop]for(int i=0;i<(int)TrafficCount;i++)if(OtherShape(w,i)<0)return i;return -1;}
// How much a moving car lets smoke pass: it is hidden inside the body, so nothing is cut out of the cloud.
float Passing(float3 v){return smoothstep(2,5,length(v.xy));}
float PassAt(float3 c){float3 w=WorldCell(c);if(w.z<SOL+.03||WallAt(Down(w)))return 0;float k=1;if(OwnShape(w)<.05||Solid(c)&&DansAutre(w)<0)k=Passing(P[4].xyz);int a=TrafficStrength>0?DansAutre(w):-1;if(a>=0)k=min(k,Passing(Traffic[a*4+3].xyz));return k;}
// Smoke is not drawn inside a car body, wherever the car is now. Nothing is left behind when it drives on.
float Outside(float3 p){if(p.z>SOL+4)return 1;float own=lerp(1,smoothstep(-.16,.02,OwnAt(p)),Caisse.z),d=9;{[loop]for(int k=0;k<4;k++){float3 a=AtWheel(p,k);if(abs(a.x)<.45)own=max(own,smoothstep(.56,.46,a.y));}}[loop]for(int i=0;i<(int)TrafficCount;i++)d=min(d,OtherAt(p,i));return own*smoothstep(-.16,.02,d);}
bool Solid(float3 c){
 float3 w=WorldCell(c),q=w-P[1].xyz;if(w.z<SOL+.03)return true;if(TrafficStrength>0&&DansAutre(w)>=0)return true;
 if(OwnShape(w)<(Caisse.x-P[2].w)*.6&&w.z>SOL+.26/HC){
  for(int k=0;k<4;k++){float3 r=w-Flat(P[10+k].xyz)-float3(0,0,(.11+Taller(k))/HC);r.z*=HC;float a=dot(r,P[3].xyz);if(a*a+r.z*r.z<.27*Size[k].z*Size[k].z)return false;}   // open wheel arch
  return true;}
 return WallAt(Down(w));
}
static const float WHIRLSMOKE=1,FED=1.19;   // FED: the smoke that used to come from air streaming apart now comes from the tires
float3 WallVel(float3 c){float3 w=WorldCell(c);if(w.z<SOL+.03)return 0;int a=TrafficStrength>0?DansAutre(w):-1;if(a>=0)return Traffic[a*4+3].xyz+(Cam.w>0?cross(float3(0,0,Traffic[a*4+3].w),w-Traffic[a*4].xyz):0);if(WallAt(Down(w)))return 0;return P[4].xyz+cross(float3(0,0,SimYaw),w-P[1].xyz);}
// The game's wind: slower near the ground, with gusts that travel along with it.
float2 WindAt(float3 w){float2 u=AirWind(Down(w));float s=length(u);if(s<.01)return 0;float2 d=u/s,q=w.xy-u*Time;
 float g=sin(dot(q,d)*.55+sin(q.y*.31)*1.7)*.6+sin(dot(q,float2(-d.y,d.x))*.8+dot(q,d)*.23+Time*.4)*.4;
 float zh=(w.z-SOL)*HS,h=lerp(.45,1,saturate(zh/2.5))*pow(max(1,zh/6),.22);return (u*(1+g*Wind.z*.8)+float2(-d.y,d.x)*(s*Wind.z*.35*sin(Time*.9+dot(q,d)*.4)))*h;}
// How fast a puff fades, 1/s. Smoke mixes away, the more the higher it is. Dust is solid grains: light dirt hangs in the air at any height until the wind takes it, heavy gravel drops out of it.
float Fade(float3 w,float4 s){float de=max(SmokeDecay(w),SizeMore.y);if(s.y<=.001)return de;float lo=(1+RainAt(Down(w))*2)*.69314718/max(.3,LowerHalfLife);return lerp(de,min(de,lo)*lerp(.18,2.8,pow(saturate(Heavy(s.xy)),1.3))*s.w/s.y,saturate(s.y))+SizeMore.y*saturate(s.y);}
float WindPull(float3 w){return (.1+.6*saturate(length(AirWind(Down(w)))/2.5))*AirDrag;}   // how fast smoke takes on the speed of the wind, 1/s
float Wide(){return P[0].x;}                  // dispersion scale
// Hot fresh smoke swells: the rate at which its volume grows.
float Swell(float heat){return Dsp.x*saturate(heat*.8);}
// A car driving through smoke at speed: the air behind it is dragged along, thrown up and rolled into two whirls, in uneven puffs.
float3 Slip(float3 w,float3 v,float dt,float3 at,float3 right,float3 fw,float3 cv,float3 e){
 float sp=min(length(cv.xy),45);float k=Cam.w*smoothstep(3,12,sp);if(k<=0)return v;float3 q=w-at;if(any(abs(q)>float3(18,18,4)))return v;
 float dir=dot(cv,fw)<0?-1:1,b=-dot(q,fw)*dir-e.y,x=dot(q,right),z=(q.z+e.z)*HC,len=4+sp*.75;if(b<-1.2*e.y||b>len*2)return v;
 float gone=exp(-max(b,0)/len),wd=e.x+.45+max(b,0)*.14,core=exp(-x*x/(wd*wd))*exp(-max(0,z-1.5)*max(0,z-1.5)/.8)*smoothstep(-.8*e.y,.3,b)*gone;
 float puff=.45+.6*Wander(b*.55-Time*sp*.13+40);
 v+=(cv*(.85*puff)+float3(0,0,sp*.07/HC)-v)*core*(1-exp(-dt*14*k));
 // the two whirls: down in the middle at first, outwards along the road, up and over at the sides
 float s=x<0?-1:1;float2 c=float2(x*s-wd*.95,z-.75);float R=.45+.05*max(b,0),ring=exp(-dot(c,c)/(2*R*R))*gone*smoothstep(-.2,.8,b);
 v+=(right*(s*-c.y)+float3(0,0,c.x/HC))*(ring*min(sp,28)*.42/R*k*dt*12*puff);
 v.z+=ring*min(sp,28)*.22*k*dt*10*puff/HC;return v;}
// A body that swings or slides sideways: every part pushes at its own speed. Smoke is swept along in front of the flank, drawn in behind it, and curls around the bumpers and over the roof.
// Driving straight ahead has no sideways speed, so nothing happens here.
float3 Sweep(float3 w,float3 v,float dt,float3 at,float3 right,float3 fw,float3 cv,float3 e,float yaw){
 float slide=dot(cv,right);if(abs(slide)+abs(yaw)*e.y<1)return v;float3 q=w-at;if(any(abs(q)>float3(9,9,4)))return v;
 float x=dot(q,right),y=dot(q,fw),z=(q.z+e.z)*HC,ya=clamp(y,-e.y,e.y),sl=clamp(slide-yaw*ya,-20,20),A=abs(sl),k=Cam.w*smoothstep(1,4,A);if(k<=0)return v;
 float s=sl<0?-1:1,a=x*s,past=max(0,abs(y)-e.y),high=max(0,z-2*e.z-.1),side=exp(-past*past/.12);
 float puff=.6+.7*Wander(y*.8+a*.6-Time*A*.25+80),len=.8+A*.22;
 float ahead=max(0,a-e.x),behind=max(0,-a-e.x),push=a>0?exp(-ahead*ahead/.3):exp(-behind/len)*.85*puff;
 v+=(right*(sl*(a>0?.95:.8))-right*dot(v,right))*push*side*exp(-high*high/.12)*(1-exp(-dt*14*k));
 float R=.45+.05*A,g=A*k*dt*7*puff;float c=a+e.x+R*1.1;                       // the whirls sit just behind the trailing flank
 float o=abs(y)-e.y,r1=exp(-(c*c+o*o)/(2*R*R))*exp(-high*high/.3),h=z-2*e.z,r2=exp(-(c*c+h*h)/(2*R*R))*side;
 v+=(right*(-s*o)+fw*((y<0?-1:1)*c))*(r1*g/R);
 v+=(right*(-s*h)+float3(0,0,c/HC))*(r2*g*.8/R);
 v.z+=exp(-(c*c)/(2*R*R))*side*exp(-high*high/.5)*g*.16/HC;return v;}
// A car only moves the smoke it drives through. Smoke comes from tires and hot rubber, nowhere else.
float3 Wakes(float3 w,float3 v,float dt){if(Cam.w<=0)return v;v=Slip(w,v,dt,P[1].xyz,P[2].xyz,P[3].xyz,P[4].xyz,float3(P[2].w,P[3].w,P[4].w));v=Sweep(w,v,dt,P[1].xyz,P[2].xyz,P[3].xyz,P[4].xyz,float3(P[2].w,P[3].w,P[4].w),SimYaw);
 [loop]for(int i=0;i<(int)TrafficCount;i++){int b=i*4;v=Slip(w,v,dt,Traffic[b].xyz,Traffic[b+1].xyz,Traffic[b+2].xyz,Traffic[b+3].xyz,float3(Traffic[b].w,Traffic[b+1].w,Traffic[b+2].w));v=Sweep(w,v,dt,Traffic[b].xyz,Traffic[b+1].xyz,Traffic[b+2].xyz,Traffic[b+3].xyz,float3(Traffic[b].w,Traffic[b+1].w,Traffic[b+2].w),Traffic[b+3].w);}return v;}
float3 TrafficVel(float3 w,float3 v,float dt){
 if(TrafficStrength<=0)return v;dt*=TrafficStrength;
 [loop]for(int i=0;i<(int)TrafficCount;i++){int b=i*4;float3 q=w-Traffic[b].xyz;if(any(abs(q)>float3(9,9,3)))continue;
  float3 right=Traffic[b+1].xyz,fw=Traffic[b+2].xyz,cv=Traffic[b+3].xyz;float speed=min(length(cv),35.);if(speed<.1)continue;
  float x=dot(q,right),y=dot(q,fw),z=q.z;
  float o=max(0,OtherShape(w,i));float shell=exp(-o*o/.35);
  float3 split=right*(x/max(Traffic[b].w,.3)*speed*.22)+float3(0,0,speed*.04);
  v=lerp(v,cv*.75+split,shell*(1-exp(-dt*6)));
  float dir=dot(cv,fw)<0?-1:1,behind=max(0,-y*dir-Traffic[b+1].w);
  float wake=(y*dir<0?1:0)*exp(-behind*behind/12-x*x/3-z*z/2)*min(speed,15);
  v+=(cv/max(speed,.1)*.08+right*sin(behind*2-x)*.12+float3(0,0,.08))*wake*dt;}
 return v;
}
// Only a car that stands still slowly clears the smoke inside it.
float TrafficInside(float3 w){if(TrafficStrength<=0)return 0;float r=0;
 [loop]for(int i=0;i<(int)TrafficCount;i++)r=max(r,smoothstep(0,-.25,OtherShape(w,i))*(1-Passing(Traffic[i*4+3].xyz)));return r*TrafficStrength;}
// People and loose objects: smoke parts in front of them, is drawn along behind, and curls off left and right in turn.
float3 MoverVel(float3 w,float3 v,float dt){if(TrafficStrength<=0||Cam.w<=0)return v;float z=RealZ(w.z);
 [loop]for(int i=0;i<(int)Num.x;i++){float4 a=Movers[i*2],m=Movers[i*2+1];float2 q=w.xy-a.xy;float sp=min(length(m.xy),14);if(sp<.25||dot(q,q)>16)continue;
  float zz=max(0,abs(z-a.z)-m.w);if(zz>.6)continue;float2 d=m.xy/max(length(m.xy),1e-3),s=float2(d.y,-d.x);float R=a.w,x=dot(q,s),b=-dot(q,d),r=length(q),tall=exp(-zz*zz/.05);
  float shell=exp(-pow(max(0,r-R),2)/(R*R*.5+.01))*tall;float2 away=q/max(r,.05);
  v.xy=lerp(v.xy,m.xy*.8+away*(sp*.45),shell*(1-exp(-dt*12)));
  float len=.7+sp*.55,wd=R+.10+max(b,0)*.14,core=exp(-x*x/(wd*wd))*exp(-max(b,0)/len)*smoothstep(-R,R*.6,b)*tall*min(Cam.w,2);
  float curl=sin(b*1.9/max(R,.15)-Time*sp*1.3/max(R,.15)*.5+i*2.1);
  v.xy+=(m.xy*.75+s*(curl*sp*.42)-v.xy)*(core*(1-exp(-dt*9)));v.z+=core*sp*(.25+.35*abs(curl))*dt*3/HC;}
 return v;}
#ifdef NEAR
#ifndef CUBIC
#define CUBIC 1
#endif
#ifndef INFLOW
#define INFLOW .22
#endif
#ifndef CONF
#define CONF .5
#endif
// Cubic (Catmull-Rom) look-up in 27 samples. Straight-line look-up wipes out whirls a few cells wide within a few frames.
float3 Cubic(Texture3D<float4> t,float3 c){if(any(c<2)||any(c>N-3))return Grid(t,c).xyz;float3 b=floor(c),f=c-b,w0=f*(-.5+f*(1-.5*f)),w1=1+f*f*(-2.5+1.5*f),w2=f*(.5+f*(2-1.5*f)),w3=f*f*(-.5+.5*f),w=w1+w2;
 float3 P3[3]={b-1,b+w2/w,b+2},W3[3]={w0,w,w3};float3 a=0;for(int i=0;i<27;i++){int x=i%3,y=(i/3)%3,z=i/9;a+=t.SampleLevel(L,(float3(P3[x].x,P3[y].y,P3[z].z)+.5)/N,0).xyz*(W3[x].x*W3[y].y*W3[z].z);}return a;}
float4 Noise4(float3 p);
#endif
// ------------------------------------------------------------------ fine simulation
[numthreads(8,8,8)]void Advect(uint3 id:SV_DispatchThreadID){
 float3 c=id,w=WorldCell(c);if(Solid(c)){U4[id]=float4(WallVel(c),0);return;}
 float dt=SimDelta;float3 prev=(Before(w)-VolPrev)/H-.5,v=0,m=0;
 #ifdef NEAR
 v=WideVel(w);m=WideMat(w).xyz;
 if(NearPrev.w<.5){float k=FineWeight(Before(w),VolPrev);float3 wide=v;
 #else
 if(Reset<.5){
 #endif
  v=Grid(SVel,prev).xyz;float3 bk=prev-v*dt/H;v=Grid(SVel,bk).xyz;
  #ifdef NEAR
  if(CUBIC)v=Cubic(SVel,bk);
  #endif
  {float3 e=float3(0,0,1);v=lerp(v,(10*v+4*(Grid(SVel,bk+e).xyz+Grid(SVel,bk-e).xyz)-Grid(SVel,bk+2*e).xyz-Grid(SVel,bk-2*e).xyz)/16,1);}   // takes out ringing from one cell to the next, leaves real whirls alone
 
 #ifdef NEAR
  v+=SGaugeV.SampleLevel(L,(float3(id)+.5)/N,0).xyz*(1-exp(-dt*GUIDE*.6));   // see Guide
  v=lerp(wide,v,k);m=lerp(m,Grid(SMat,prev).xyz,k);}   // at its edges the box takes the air and the smoke of the grid around it
 #else
  float4 tv=TrailVel(w,TrailPrev);v=lerp(tv.yzw,v,max(FineWeight(Before(w),VolPrev),1-saturate(tv.x*60)));   // air without smoke has no known speed: it must not stop what flows into it
 m=Grid(SMat,prev).xyz;}
 #endif
 float upper=UpperPlume(w);v*=exp(-.15*AirDrag*dt);v.xy+=(WindAt(w)-v.xy)*(1-exp(-dt*WindPull(w)))*saturate((m.x+m.z)*4+.15);
 float rise=smoothstep(.10,.75,(w.z-SOL)*HC),stay=saturate(Cam.z*.8);v.z+=((m.y*Buoyancy+max(0,Cam.y)*m.y/(m.y+.06)*saturate(m.x*4))*lerp(lerp(.45,.05,stay),1,rise)-m.x*.025-(GRAVITY-1)*2.5*saturate(m.x*3+m.z*.5))*dt;
 if(m.x+m.z>.0001){float2 st=StuffAt(Down(w),TrailPrev).xy;if(st.y>.01)v.z+=(-FallSpeed(st)/HC*smoothstep(.05,.4,(w.z-SOL)*HC)-v.z)*(1-exp(-dt*1.6*st.y));}   // dust settles by its weight
 if(Cam.y<0)v.z+=(Cam.y*max(0,(w.z-SOL)-.75)-min(1.5,1-Cam.y*.5)*max(0,v.z)*smoothstep(.7,1.5,w.z-SOL))*saturate(m.x*8+m.z)*dt;   // Medium: spent smoke stops climbing around roof height and spreads
 if(Cam.y>0)v.z-=max(0,v.z-Rk.w)*(1-exp(-dt*2.6))*smoothstep(.8,2,w.z-SOL);   // High: a rising cloud mixes with the air around it, widens and slows down instead of shooting up in a spire
 if(HS<1)v.z-=max(0,(w.z-SOL)*HC-.10)*min(m.x*8,1)*dt*18/HC;   // Low: cool, heavy smoke that sinks back to the road
 float3 q=w-P[1].xyz,o=max(float3(abs(dot(q,P[2].xyz))-Caisse.x,abs(dot(q,P[3].xyz))-P[3].w,abs(q.z)-P[4].w),0);
 v=lerp(v,WallVel(c),exp(-dot(o,o)/.10)*min(1,dt*.7));
 float3 axle=P[2].xyz,fw=P[3].xyz;float speed=dot(P[4].xyz,fw),dir=Rolling.x;
 for(int k=0;k<4;k++){ // two tire swirls + counter swirls that peel the smoke away
  float4 e=P[10+k];float side=SideOf(k),up_=Taller(k),big=Size[k].z,wide=Throw(k);float3 r=w-(Flat(e.xyz)+axle*(side*.035));r.z=r.z*HC-.12-up_;
  float axis=dot(r,axle);float3 rad=r-axle*axis;float act=saturate(max(e.w/Size[k].w,WheelAct[k])*1.5);
  float R=max(.2,WheelRadius)*big,wd=max(.12,WheelSwirlWidth)*Broad(k);if(act<=0||any(abs(r)>3*(R+wd)))continue;
  float env=exp(-dot(rad,rad)/(R*R)-axis*axis/(wd*wd));
  float om=-clamp((speed/.34+dir*Spin[k]*.75)/big,-34,34);
  v+=(cross(axle,rad)*om/float3(1,1,HC)-v)*env*(1-exp(-dt*7*WheelSwirl))*act;
  // spinning rubber throws smoke backwards, mostly when the car is nearly still
  float3 jt=r+fw*dir*(.35*big)+float3(0,0,.12+up_);float whirl=Spinning(k),jet=exp(-dot(jt,jt)/(.16*wide*wide))*act*(1-smoothstep(3,12,abs(speed)))*(1-.35*min(whirl,1))*saturate(max(max(RubberOf(PrevWheel[k].w)*e.w*20,WheelAct[k]*50),Spin[k]*.5));   // burning or spinning rubber only: a rolling tire throws no jet
  // It leaves at the speed of the tread, hits the road and spreads, and never quite in the same direction.
  float sp=BurnJet*(.25+Spin[k]/22),sway=(Wander(Time*1.9+k*31)-.5)*1.7+(Wander(Time*4.7+k*57)-.5)*.7,puff=.55+.65*Wander(Time*1.3+k*11)+.25*Wander(Time*3.9+k*77);
  v+=((fw*(-dir)+axle*(side*.25+sway*.55)+float3(0,0,Cam.z>0?-.22:.1)/HC)*(sp*puff)-v)*jet*(1-exp(-dt*14));
  #ifdef NEAR
  // The jet is turbulent as it leaves the road, not smooth: gusts of about a fifth of its speed, 10-40 cm wide, that travel along with it. The larger cells can not hold those.
  if(jet>.01&&sp>.1){float3 g=(jt+fw*dir*(sp*puff*.6*Time))*(3.4/min(wide,1))+k*17;float3 n1=Noise4(g).xyz-.5,n2=Noise4(g*2.3+5).xyz-.5;v+=(n1+n2*.6)*(3.2*INFLOW*sp*puff*sqrt(jet))*(1-exp(-dt*14));}
  #endif
  // Tread and air layer carry smoke up behind the tire, under the arch and over the top. The low pressure in the whirl holds it there; part of it spills out over the face of the wheel.
  if(whirl>0){float3 a=AtWheel(Down(w),k);float re=WhirlReach(a);if(re>.01){float3 q=w-Flat(e.xyz);q.z=q.z*HC-.11-up_;q-=axle*dot(q,axle);float3 u=q/max(a.y*big,.05);float U=WhirlSpeed(k,a.y);
   float3 goal=cross(axle,u)*(-dir*U)-u*(U*.22*smoothstep(.34,.46,a.y))+axle*(side*U*.10*smoothstep(1.2,3.5,a.z))+P[4].xyz*.6;goal.z/=HC;
   v=lerp(v,goal,re*(1-exp(-dt*26*whirl)));}}
  // Rolls of smoke running out over the road, like the front of a wave: outwards on top, back underneath.
  if(Cam.z>0){float3 g=w-Flat(e.xyz);float ro=RollOut(k),rd=length(g.xy)/ro,zz=max(0,(w.z-SOL)*HC)/(FLATNESS*ro);
   if(rd<5.5&&zz<1.8){float2 u=g.xy/max(rd*ro,.1);float U=1.6+sp*.42,an=atan2(u.y,u.x),br=sin(an*3+Time*.7+k)*.9,ph=(rd*(1+.12*br)-U*Time*.55)*4.2+br+2.3*sin(Time*1.31+an*2+k)+1.8*sin(Time*2.17-an*3.1+rd*1.7);
    U*=.55+.45*sin(Time*1.77+an*1.6+k*2.1)*sin(Time*.93-an*2.3);
    float en=act*(ro<1?ro*ro:ro)*saturate(m.x*2.5+m.z)*exp(-zz*zz/.40)*(1-smoothstep(3,5.5,rd))*smoothstep(.2,.7,rd)*(1-smoothstep(6,14,abs(speed)));
    v+=float3(u*(sin(ph)*(zz/.55-1)+.55*saturate(1-zz)),cos(ph)*saturate(zz*3)*FLATNESS/HC)*(U*en*Cam.z*dt*9);}}
  float along=dot(r,fw)*dir,behind=(1-smoothstep(-.6,.15,along))*exp(-along*along/1.6);
  float3 wr=axis*axle+float3(0,0,r.z-.15);float wake=behind*exp(-dot(wr,wr)/(.8*R*R));
  v+=cross(fw*dir,wr)/float3(1,1,HC)*(-side)*wake*act*WheelWake*dt*5*(1+min(abs(speed),20)*.12);}
 int nt=int(Num.y);[loop]for(int j=0;j<nt;j++){float4 a=Tires[j*3],b=Tires[j*3+1],e=Tires[j*3+2];float3 r=w-Flat(a.xyz);if(e.z<=0||any(abs(r)>2))continue;   // tires of other vehicles throw smoke back too
  r.z=r.z*HC;float2 mv=a.xy-b.xy;float cs=length(mv)>2.5?0:length(mv)/max(dt,.001);float wide=Throw(4+j);float3 jt=r+float3(e.xy*(.35*Size[4+j].z),0);float jet=exp(-dot(jt,jt)/(.16*wide*wide))*saturate(a.w/Size[4+j].w*1.5)*(1-smoothstep(3,12,cs)),sway=(Wander(Time*1.9+j*31)-.5)*1.7,puff=.55+.65*Wander(Time*1.3+j*11)+.25*Wander(Time*3.9+j*77);
  v+=(float3(-e.xy+float2(e.y,-e.x)*sway*.55,(Cam.z>0?-.22:.1)/HC)*(e.z*puff)-v)*jet*(1-exp(-dt*14));}
 float t=Time*MotionSpeed;float3 n=w/max(.4,TurbulenceScale);
 float3 ed=float3(sin(n.y*2.1+t)*cos(n.z*1.7),sin(n.z*2.2-t*.7)*cos(n.x*1.6),sin(n.x*1.9+t*.5)*cos(n.y*2));
 ed+=float3(sin(n.y*3.4-t*.6)*cos(n.z*2.3),sin(n.z*3.1+t*.5)*cos(n.x*2.8),sin(n.x*3.2-t*.4)*cos(n.y*2.6))*upper*.35;
 ed.xy*=Wide();
 v+=ed*min(m.x+.25*m.z,1)*dt*lerp(LowerTurbulence,UpperTurbulence,upper);
 v.xy*=1-min(.5,dt*4*Cam.z)*exp(-max(0,(w.z-SOL)*HC-.05)/.10);          // the road holds the lowest layer back, so the rest rolls over it
 if(m.x+m.z>.0001)v=MoverVel(w,Wakes(w,TrafficVel(w,v,dt),dt),dt);
 U4[id]=float4(v*min(1,30/max(length(v),.001)),0);
}
[numthreads(8,8,8)]void Curl(uint3 id:SV_DispatchThreadID){int3 c=id;
 float3 dx=F4(SAdv,c+int3(1,0,0)).xyz-F4(SAdv,c-int3(1,0,0)).xyz,dy=F4(SAdv,c+int3(0,1,0)).xyz-F4(SAdv,c-int3(0,1,0)).xyz,dz=F4(SAdv,c+int3(0,0,1)).xyz-F4(SAdv,c-int3(0,0,1)).xyz;
 float3 r=float3(dy.z-dz.y,dz.x-dx.z,dx.y-dy.x)/(2*H);U4[id]=float4(r,length(r));
}
[numthreads(8,8,8)]void Confine(uint3 id:SV_DispatchThreadID){int3 c=id;
 float3 g=float3(F4(SCurl,c+int3(1,0,0)).w-F4(SCurl,c-int3(1,0,0)).w,F4(SCurl,c+int3(0,1,0)).w-F4(SCurl,c-int3(0,1,0)).w,F4(SCurl,c+int3(0,0,1)).w-F4(SCurl,c-int3(0,0,1)).w);
 float3 f=cross(g/max(length(g),.0001),F4(SCurl,c).xyz)*lerp(.65,1.15,UpperPlume(WorldCell(c)))*Vorticity*
 #ifdef NEAR
 CONF;
 #else
 1;
 #endif

 float3 v=F4(SAdv,c).xyz;if(!Solid(c))v+=f*min(1,12/max(length(f),.001))*SimDelta;U4[id]=float4(v,Solid(c)?1:0);
}
[numthreads(8,8,8)]void Diverge(uint3 id:SV_DispatchThreadID){int3 c=id;
 if(F4(SForced,c).w>.5){U1[id]=0;return;}
 #ifdef NEAR
 #define FC(q) F4(SForced,clamp(q,0,int3(N)-1))   // air flows in and out at the edges of the box
 #else
 #define FC(q) F4(SForced,q)
 #endif
 float d=FC(c+int3(1,0,0)).x-FC(c-int3(1,0,0)).x+FC(c+int3(0,1,0)).y-FC(c-int3(0,1,0)).y+FC(c+int3(0,0,1)).z-FC(c-int3(0,0,1)).z;
 U1[id]=d/(2*H)-Swell(F4(SMat,c).y);
}
[numthreads(8,8,8)]void Clear1(uint3 id:SV_DispatchThreadID){
 #ifdef NEAR
 float3 w=WorldCell(id);U1[id]=SWideP.SampleLevel(L,(w-WideCorner.xyz)/float3(16,16,8),0)*FineWeight(w,VolO);   // the pressure around it is a good first guess: far fewer steps
 #else
 U1[id]=0;
 #endif
}
cbuffer Step:register(b1){float Over;};
float NP(int3 c,int3 n){return F4(SForced,n).w>.5?F1(SPres,c):F1(SPres,n);}
[numthreads(8,8,8)]void Jacobi(uint3 id:SV_DispatchThreadID){int3 c=id;
 if(F4(SForced,c).w>.5){U1[id]=0;return;}
 float s=NP(c,c+int3(1,0,0))+NP(c,c-int3(1,0,0))+NP(c,c+int3(0,1,0))+NP(c,c-int3(0,1,0))+NP(c,c+int3(0,0,1))+NP(c,c-int3(0,0,1));
 s=(s-H*H*F1(SDiv,c))/6;U1[id]=Over==1?s:U1[id]+Over*(s-U1[id]);   // Chebyshev: goes further in the direction that the step before took. What this writes over is the result of two steps ago
}
[numthreads(8,8,8)]void Project(uint3 id:SV_DispatchThreadID){int3 c=id;
 float4 f=F4(SForced,c);if(f.w>.5){U4[id]=float4(WallVel(c),0);return;}
 float3 g=float3(NP(c,c+int3(1,0,0))-NP(c,c-int3(1,0,0)),NP(c,c+int3(0,1,0))-NP(c,c-int3(0,1,0)),NP(c,c+int3(0,0,1))-NP(c,c-int3(0,0,1)))/(2*H);
 U4[id]=float4(f.xyz-g,0);
}
// ------------------------------------------------------------------ hot tire tracks
// A sliding tire leaves hot rubber on the road, and that keeps smoking until it has cooled. Map around the car, 12.5 cm cells, same place as the sun map. x: heat, y: heat times height of the road.
static const float SMC=.125,SMN=1024;
float Track(float r,int k){float w=Size[k].x,s=max(w,.55);return smoothstep(.26*s,.10*s,r)*(w/s);}   // as wide as the tire. One narrower than a cell of the map heats it by the part it covers
[numthreads(8,8,1)]void HotMap(uint3 id:SV_DispatchThreadID){float4 o=U2[id.xy];float2 c=Sm.xy+fmod(fmod(float2(id.xy)-Sm.xy,SMN)+SMN,SMN),pc=c-Sm.zw,g=(c+.5)*SMC;float dt=SimDelta;
 if(Reset>.5||any(pc<0)||any(pc>=SMN))o=0;
 o.xy*=exp(-dt*Trk.y*(1+4*(o.x>0?RainAt(float3(g,o.y/o.x+.3)):Wind.w)));                                          // rain cools it at once
 [loop]for(int k=0;k<4;k++){float a=Laid[k];if(a<=0)continue;float2 s1=P[10+k].xy,s0=PrevValid>.5?PrevWheel[k].xy:s1,d=s1-s0;float l=length(d);if(l>2.5){s0=s1;d=0;l=0;}
  float u=l>1e-4?saturate(dot(g-s0,d)/(l*l)):0,r=length(g-s0-d*u),e=Track(r,k)*a*dt*.5/(l+.5);if(e<=0)continue;
  float z=SOL+dot(Gr.xy,g-Gr.zw),x=o.x+(4-o.x)*(1-exp(-4.5*e));o.xy=float2(x,x*z);}
 int nt=int(Num.y);[loop]for(int t=0;t<nt;t++){float a=Tires[t*3+2].w;if(a<=0)continue;float3 q=Tires[t*3].xyz;if(any(abs(g-q.xy)>3))continue;float2 s0=Tires[t*3+1].xy,d=q.xy-s0;float l=length(d);if(l>2.5){s0=q.xy;d=0;l=0;}
  float u=l>1e-4?saturate(dot(g-s0,d)/(l*l)):0,r=length(g-s0-d*u),e=Track(r,4+t)*a*dt*.5/(l+.5);if(e<=0)continue;
  float x=o.x+(4-o.x)*(1-exp(-4.5*e));o.xy=float2(x,x*(q.z-.22));}
 U2[id.xy]=o.x<.02?0:o;}
float SceneZ(float2 uv);float GroundZ(float2 p);bool InCars(float3 p);
// The rays are silent: what the picture shows. Where the same upright surface is seen at three heights above one spot, up to more than two meters, there stands a wall. Less certain than a ray, so it takes several pictures, and it goes as soon as one sees through it.
float4 WallSeen(float4 o,float2 g){const float gz=GroundZ(g);if(any(abs(g-P[1].xy)>15))return o;int on=0,through=0;[loop]for(int k=0;k<3;k++){const float3 w=float3(g,gz+(k?k==1?1.3:2.2:.6)),v=w-P[5].xyz;const float zc=dot(v,P[8].xyz);if(zc<.3)return o;
  const float2 uv=float2(.5+dot(v,P[6].xyz)/zc*P[6].w,.5-dot(v,P[7].xyz)/zc*P[7].w);if(any(uv<.01)||any(uv>.99))return o;const float z=SceneZ(uv);const float3 s=P[5].xyz+v/zc*z;if(InCars(s))return o;if(length(s.xy-w.xy)<.16)on++;else if(z>zc+.6)through++;}
 if(on==3){o.z=min(.6,o.z+.06);if(o.z>.3)o=float4(1,gz+4,o.z,-1e9);}else if(through){o.z=max(0,o.z-.1);if(o.z<=0)o=0;}return o;}
[numthreads(8,8,1)]void WallMap(uint3 id:SV_DispatchThreadID){float4 o=U2[id.xy];float2 c=Sm.xy+fmod(fmod(float2(id.xy)-Sm.xy,SMN)+SMN,SMN),pc=c-Sm.zw,g=(c+.5)*SMC;if(WallK.z>.5||any(pc<0)||any(pc>=SMN))o=0;
 if(o.x>0&&o.z>.99&&all(abs(g-P[1].xy)<14))o.x-=SimDelta/20;                             // something that is gone is forgotten after a while, but only where the rays look
 if(WallK.x>0){float best=-1e9,low=1e9;[loop]for(int i=0;i<(int)WallK.x;i++){float4 a=Walls[i*2],b=Walls[i*2+1];float2 r=g-a.xy;if(any(abs(r)>1.8))continue;float d=-dot(r,b.xy),l=dot(r,float2(-b.y,b.x));
   if(d>-.02&&d<.5&&abs(l)<a.w+.06&&(b.z<low-.1||(b.z<low+.1&&a.z>best))){best=a.z;low=b.z;}}   // half a meter thick, so nothing leaks through the larger cells
  if(best>-1e8)o=float4(1,best,1,low);}
 if(o.z<.99){if(WallK.w>.5)o=WallSeen(o,g);else o=0;}
 // Walls of the buildings around, also those too far from the car for its own rays.
 {bool met=false,known=false;const int i0=AirSquare(g),i1=AirNo(g);[loop]for(int h=0;h<2;h++){const int i=h?i1:i0;if(i<0||(h&&i1==i0))continue;   // twice: for the square it is in, and for the one it belongs to because of a wall
  const float2 a=AirO.xy+(float2((i/3)%24,(i/3)/24)+.5)*AirO.z;known=known||Air[i].w>=0;[loop]for(int k=0;k<4;k++){const int j=i-(k==2?3:k==3?72:0);if(j<0||(k==2&&(i/3)%24==0))continue;const float2 q=k&1?Air[j+2].zw:Air[j+2].xy;if(q.x<0)continue;
   const float2 d=k&1?float2(0,1):float2(1,0),p=a-(k==2?float2(AirO.z,0):k==3?float2(0,AirO.z):0)+d*q.x,f=float2(cos(q.y),sin(q.y)),r=g-p;const float x=dot(r,f);if(abs(x)<.32&&abs(dot(r,d.yx))<AirO.z*(h?1:.5)+.07){const float top=Air[j].z;if(!met||top>o.y)o=float4(1,top,1,-1e9);met=true;}}}
   if(!met&&known&&o.x>0&&o.z>.99&&any(abs(g-P[1].xy)>14))o.x-=SimDelta/3;}
 U2[id.xy]=o.x<=0&&o.z<=0?0:o;}
// Smoke per second that hot rubber gives off at p. r: half the width looked at, hh: half the height of the cell.
float HotSmoke(float3 p,float r,float hh){if(Trk.x<=0||abs(p.z-SOL)>12)return 0;float2 g=p.xy/SMC;if(any(g<Sm.xy+4)||any(g>Sm.xy+SMN-4))return 0;
 float2 t=0;for(int i=0;i<4;i++)t+=SHot.SampleLevel(W,(g+(float2(i&1,i>>1)*2-1)*r/SMC)/SMN,0).xy*.25;if(t.x<.03)return 0;
 float h=p.z-t.y/t.x,s=0;for(int j=0;j<3;j++){float q=h+(j-1)*hh*.67;s+=q>-.06?exp(-q*q/.022)/3:0;}if(s<.002)return 0;
 float n=SNoise.SampleLevel(W,float3(p.xy/26,Time*.006),0).x;                  // rubber lies in patches and does not burn off evenly
 return (t.x-.03)*s*(.35+1.3*n)*Trk.x;}
[numthreads(8,8,8)]void Predict(uint3 id:SV_DispatchThreadID){float3 c=id;
 bool so=Solid(c);float pa=so?PassAt(c):1;if(Reset>.5||pa<=0){U4[id]=0;return;}
 float3 from=WorldCell(c)-F4(SVel,id).xyz*((so?.3:1)*SimDelta),was=Before(from);float4 fine=Grid(SMat,(was-VolPrev)/H-.5);
 #ifdef NEAR
 {float4 o=WideMat(WorldCell(c));U4[id]=NearPrev.w>.5?o:lerp(o,fine,FineWeight(was,VolPrev));return;}
 #endif
 U4[id]=lerp(float4(TrailSample(Down(from),TrailPrev).x,0,0,OldAt(Down(from),TrailPrev)),fine,FineWeight(was,VolPrev));
}
// Half width and half length of the spot on the road the smoke comes from, as a share of 9.5 and 16 cm. Not finer than the cells can hold.
float SourceWide(int k){return max(clamp(SourceWidth,.5,1.8)*Size[k].x,min(1,3.6*H));}
float SourceLong(int k){return max(clamp(SourceLength,.5,2)*Size[k].y,min(1,2.1*H));}
[numthreads(8,8,8)]void Transport(uint3 id:SV_DispatchThreadID){
 float3 c=id,w=WorldCell(c);bool so=Solid(c);float pa=so?PassAt(c):1;if(pa<=0){U4[id]=0;return;}
 float3 v=F4(SVel,id).xyz*(so?.3:1);float dt=SimDelta;float4 m=0;
 #ifdef NEAR
 if(NearPrev.w>.5)m=F4(SPred,id);else
 #endif
 if(Reset<.5){
  float3 old=(Before(w)-VolPrev)/H-.5;float4 fwd=F4(SPred,id),back=Grid(SPred,c+v*dt/H);
  m=fwd+.5*(Grid(SMat,old)-back);
  float3 up=floor(old-v*dt/H);float4 lo=1e8,hi=0;
  for(int z=0;z<2;z++)for(int y=0;y<2;y++)for(int x=0;x<2;x++){float4 q=F4(SMat,int3(up)+int3(x,y,z));lo=min(lo,q);hi=max(hi,q);}
  m=clamp(m,lo,hi);m=lerp(fwd,m,FineWeight(Before(w-v*dt),VolPrev));
  {float3 e=float3(0,0,1);float4 a1=Grid(SPred,c+e),b1=Grid(SPred,c-e);float4 rip=fwd-.5*(a1+b1),r2=.5*(a1+b1)-.5*(Grid(SPred,c+2*e)+Grid(SPred,c-2*e));m=max(0,m-rip*.3*Slow()*smoothstep(0,.5,-rip*r2/max(rip*rip+r2*r2,1e-9)));}   // a value that flips from cell to cell is an error of the grid, not smoke
  if(Dsp.y>0){ // spreads into the air around it; what one cell loses its neighbors gain
   static const int3 D6[6]={int3(2,0,0),int3(-2,0,0),int3(0,2,0),int3(0,-2,0),int3(0,0,2),int3(0,0,-2)};
   #ifndef SPREADN
   #define SPREADN .06
   #endif
   #ifdef NEAR
   float k=Dsp.y*SPREADN*Calm(w,1.7)*dt/(4*H*H);   // spreading stands for the whirls too small for the cells. The small cells work those out; how wide the whole cloud gets comes from the grid around it
   #else
   float k=Dsp.y*Calm(w,1.7)*dt/(4*H*H);
   #endif
   // Neighbors one and two cells away. With the second ones alone, odd and even cells know nothing of each other and drift apart into stripes.
   float4 ex=0,e1=0;for(int i=0;i<6;i++){int3 n=int3(id)+D6[i]/2;bool shut=any(n<0)||any(n>=int3(N))||F4(SForced,n).w>.5;if(!shut)e1+=F4(SPred,n)-fwd;
    n=int3(id)+D6[i];if(shut||any(n<0)||any(n>=int3(N))||F4(SForced,n).w>.5)continue;ex+=F4(SPred,n)-fwd;}
   {const float sl=Slow();k=min(k/sl,.12);m=max(0,m+(ex*k*.85+e1*min(k*.6,.045))*sl);}}
  // The pressure steps leave a little of the air streaming together or apart. Smoke must thin out where it streams apart, or a car's wake would make smoke out of nothing.
  {float dv=(F4(SVel,int3(id)+int3(1,0,0)).x-F4(SVel,int3(id)-int3(1,0,0)).x+F4(SVel,int3(id)+int3(0,1,0)).y-F4(SVel,int3(id)-int3(0,1,0)).y+F4(SVel,int3(id)+int3(0,0,1)).z-F4(SVel,int3(id)-int3(0,0,1)).z)/(2*H);m*=clamp(exp(-dt*dv),.6,1.5);}
  m*=exp(-dt*Swell(m.y));}                                          // same amount of smoke in a larger volume
 {float de=SmokeDecay(w);if(m.x+m.z>.0001){const float4 st=StuffAt(Down(w),TrailPrev);de=Fade(w,st);
   // Moving smoke through these small cells already loses about .11 of it a second (measured with linger.sh). For light dust, which should hang in the air, that counts as part of its fading.
   de=max(min(de,SizeMore.y),de-.11*st.y*(1-saturate(Heavy(st.xy))));}if(CarK.w>0)de*=1-.58*(1-exp2(-1.1*CarK.w));/* the blur of many short steps already takes that much: measured with pause_test */m*=exp(-dt*float4(de,(1+UpperPlume(w)*.8)/max(.5,HeatLifetime),de,de+1/AGE));}
 float dev=m.z*(1-exp(-dt/max(.1,MaturationSeconds)));m.x+=dev;m.z-=dev;m.w+=dev;
 for(int k=0;k<4;k++){float4 e=P[10+k];if(e.w<=0)continue;float side=SideOf(k);
  float gl=GlisseLat(k),lat=clamp(-gl/4.,-1.,1.);float3 off=P[2].xyz*(side*.045*(1-abs(lat))+lat*.16)-P[3].xyz*.08-float3(0,0,.10/HC),s1=Flat(e.xyz)+off,s0=PrevValid>.5?Flat(PrevWheel[k].xyz)+off:s1;
  float dist=length(s1-s0);if(dist>2.5){s0=s1;dist=0;}
  if(any(w<min(s0,s1)-.75)||any(w>max(s0,s1)+.75))continue;
  int seg=min(10,max(1,int(ceil(dist/.12))));float fp=0;float wd=SourceWide(k),ln=SourceLong(k);
  for(int s=0;s<seg;s++){float3 ct=lerp(s0,s1,(s+.5)/seg);
   for(int i=0;i<8;i++){float3 d=w+(float3(i&1,(i>>1)&1,i>>2)-.5)*H*.5-ct;d.z*=HC;float ax=dot(d,P[2].xyz),al=dot(d,P[3].xyz);
    fp+=exp(-ax*ax/(.009*wd*wd)-al*al/(.026*ln*ln)-d.z*d.z/.012);}}
  fp/=wd*ln*seg;
  float pulse=length(P[4].xyz)>2?MovingEmission*(1+SourcePulse*sin(Time*42+k*2.1)):1;
  m+=fp*.125*e.w*dt*SLOWGIVE*P[0].z*pulse*EmissionRate*FED*float4(2.7,15*(1-Stuff(PrevWheel[k].w).y),570,2.7)*(HS<1?.55:1);   // flatter cells hold more per meter of height
  {float3 a=AtWheel(Down(w),k);float wr=a.y-.37,ro=exp(-wr*wr/.009-a.x*a.x/.016)*exp(-a.z/2.4)*Spinning(k)*e.w/(Broad(k)*Size[k].z*Size[k].z)*dt*SLOWGIVE*P[0].z*EmissionRate*FED*WHIRLSMOKE;   // hot tread keeps smoking on its way around
   m+=ro*float4(1,1.2,40,1);}}
 int nt=int(Num.y);[loop]for(int j=0;j<nt;j++){float4 a=Tires[j*3];float3 s1=Flat(a.xyz);if(a.w<=0||any(abs(w-s1)>3.5))continue;float2 fw=Tires[j*3+2].xy;   // a tire of another vehicle close by
  float3 off=float3(-fw*.08,-.10/HC),s0=Flat(Tires[j*3+1].xyz)+off;s1+=off;float dist=length(s1-s0);if(dist>2.5){s0=s1;dist=0;}if(any(w<min(s0,s1)-.75)||any(w>max(s0,s1)+.75))continue;
  int seg=min(10,max(1,int(ceil(dist/.12))));float fp=0,wd=SourceWide(4+j),ln=SourceLong(4+j);
  for(int s=0;s<seg;s++){float3 ct=lerp(s0,s1,(s+.5)/seg);for(int i=0;i<8;i++){float3 d=w+(float3(i&1,(i>>1)&1,i>>2)-.5)*H*.5-ct;d.z*=HC;float ax=dot(d.xy,float2(fw.y,-fw.x)),al=dot(d.xy,fw);fp+=exp(-ax*ax/(.009*wd*wd)-al*al/(.026*ln*ln)-d.z*d.z/.012);}}
  m+=fp/(wd*ln*seg)*.125*a.w*dt*SLOWGIVE*EmissionRate*FED*float4(2.7,15*(1-Stuff(Tires[j*3+1].w).y),570,2.7)*(HS<1?.55:1);}
 {float hs=HotSmoke(Down(w),.03,.5*H*HS)*dt*EmissionRate*HOTRATE;m+=hs*float4(1,.05,0,.35);}
 m*=(CarK.w>0?pow(pa,Slow()):pa)*exp(-dt*8*TrafficInside(w));m=clamp(m,0,float4(7,2,20,7));m.xw*=Coin(id);m.w=min(m.w,m.x);U4[id]=m;
}
#ifdef NEAR
// The fine grid stays in charge of how much smoke there is and where it goes; it was tuned to look right. The small cells only work out what happens below that size:
// over blocks of 50 cm both must agree, so nothing appears, vanishes or shoots up on its own.
// Blocks of BLK cells: the average of the block here and there, then blended smoothly from block to block. That can only ever pull the two together, never overshoot.
float4 BlockNear(Texture3D<float4> t,int3 b){float4 a=0;const int n=BLK/2;[loop]for(int i=0;i<n*n*n;i++)a+=t.SampleLevel(L,(b*BLK+1+2*int3(i%n,(i/n)%n,i/(n*n)))/N,0);return a/(n*n*n);}
float4 BlockWide(Texture3D<float4> t,int3 b){float4 a=0;const int n=BLK/4;[loop]for(int i=0;i<n*n*n;i++)a+=t.SampleLevel(L,(VolO+(b*BLK+2+4*int3(i%n,(i/n)%n,i/(n*n)))*H-WideCorner.xyz)/float3(16,16,8),0);return a/(n*n*n);}
[numthreads(4,4,4)]void GaugeV(uint3 id:SV_DispatchThreadID){ // how much the air of the last frame differs
 float3 a=0;const int n=BLK/2;[loop]for(int i=0;i<n*n*n;i++){float3 w=VolO+(int3(id)*BLK+1+2*int3(i%n,(i/n)%n,i/(n*n)))*H;float3 q=(Before(w)-VolPrev)/EXT;a+=any(q<0)||any(q>1)?WideVel(w):SVel.SampleLevel(L,q,0).xyz;}
 U4[id]=float4(BlockWide(SWideV,id).xyz-a/(n*n*n),0);}
[numthreads(4,4,4)]void GaugeM(uint3 id:SV_DispatchThreadID){U4[id]=BlockNear(SNearM,id);UA[id]=BlockWide(SWideM,id);}
[numthreads(8,8,8)]void Guide(uint3 id:SV_DispatchThreadID){float3 q=(float3(id)+.5)/N;float4 m=SNearM.Load(int4(id,0)),a=SGauge0.SampleLevel(L,q,0),b=SGauge1.SampleLevel(L,q,0);
 // A stream thinner than the larger cells is blurred there into a wide bell. Near such a tire that bell may only take smoke away here, never fill in the clear air beside the stream.
 float k=1-exp(-SimDelta*GUIDE),own=smoothstep(.55,.97,Calm(WorldCell(id),9));float4 f=clamp(b/max(a,1e-5),.2,lerp(1,5,own));m=m*lerp(1,f,k)+max(0,b-a*5)*(k*own);if(Solid(id)&&PassAt(id)<=0)m=0;m.w=min(m.w,m.x);U4[id]=max(0,m);}
#endif
// ------------------------------------------------------------------ world trail
// Color of what a tire throws up: that of the ground for dust from loose ground, white for tire smoke from a hard road. Fine dust in the air is paler than the ground. Dust.w: 1 is the true share of dust, 10 a strong stain.
float3 GroundTint(float p){float du=DustOf(p);int kind=KindOf(p);if(kind<5||du<=0||Dust.w<=0)return 1;float4 g=SAmb.Load(int4(80,0,0,0)),m=SAmb.Load(int4(PlaceOf(p),0,0,0));if(kind!=KindOf(PrevWheel[2].w)||Trk.z<.5||(kind==9&&Trk.w>.5))g.a=0;if(Trk.z<.5)m.a=0;if(abs(m.a-kind-1)>.1)m=Trk.z<.5?0:SAmb.Load(int4(81+kind,0,0,0));if(abs(m.a-kind-1)<.1)g=float4(m.rgb,1);   // the ground under this very tire, else the same kind of ground where it was last seen, else the ground around the own car
 float3 c=lerp(Sols[kind].rgb,g.rgb,saturate(g.a*1.5));float mx=max(c.r,max(c.g,c.b)),s=Dust.w;
 // as bright as that ground is, not paler: else dust turns white once the sun gets through it
 return lerp(1,clamp(1.9*mx,.25,.9)*pow(max(c/max(mx,.01),.02),.9*(1+.10*max(0,s-1)))*lerp(1,.80,saturate((s-1)/9)),saturate(du*s)*(1-RubberOf(p)));}
// Smoke that reaches clear air: it comes from the tires nearby, each by its share.
void SourceMix(float3 w,out float3 ti,out float4 st){ti=1;st=0;float n=0;float3 t=0;float4 s=0;for(int k=0;k<4;k++){float a=P[10+k].w;if(a<=.004)continue;float3 d=w-P[10+k].xyz;float r=dot(d,d)+.05;a/=r*r;t+=a*GroundTint(PrevWheel[k].w);s+=a*Stuff(PrevWheel[k].w);n+=a;}if(n>0){ti=t/n;st=s/n;}}
// Smoke that the tires of other vehicles give to a cell of the trail grid this frame, as much as the fine grid would get. mo: its motion, tm: its color.
#define TIRESHARE .42   // the fine grid loses the rest: the tire itself is in the way and thick smoke stops getting thicker
float TireSmoke(float3 w,float dt,out float3 mo,out float3 tm,out float4 sm){float m=0;mo=0;tm=0;sm=0;int n=int(Num.y);float hs=clamp(HS,.6,1.2);
 [loop]for(int t=0;t<n;t++){float4 a=Tires[t*3],b=Tires[t*3+1],e=Tires[t*3+2];if(a.w<=0||any(abs(w-a.xyz)>5))continue;float2 d=a.xy-b.xy;float l=length(d);if(l>2.5){d=0;l=0;}
  float2 s0=a.xy-d-e.xy*(.45*Size[4+t].z),g=w.xy-s0;float u=l>1e-4?saturate(dot(g,d)/(l*l)):0,b1=clamp(Size[4+t].x,.6,1.6),r2=dot(g-d*u,g-d*u)/(b1*b1),h=(w.z-a.z+.22)/hs-.35;if(r2>3.6||abs(h)>1.2)continue;   // b1: narrow or wide tires, as far as cells of 50 cm can tell them apart
  float k=exp(-r2/.55-h*h/.16)/(b1*(1.728*b1+l*1.3145)*.709*hs)*5.34*TIRESHARE*a.w*EmissionRate*dt,cs=l/max(dt,.001);
  m+=k;mo+=k*float3(d/max(dt,.001)*.2-e.xy*e.z*.22*(1-smoothstep(3,12,cs)),lerp(Cam.y>0?min(Rk.w*.45,1.1):.35*hs,.6*hs,Stuff(b.w).y));tm+=k*(Dust.w>0?GroundTint(b.w):1);sm+=k*Stuff(b.w);}
 return m;}
[numthreads(8,8,4)]void TrailStep(uint3 id:SV_DispatchThreadID){
 float3 w=TrailO+float3((float2(id.xy)+.5)*TH,TZf(id.z+.5));float dt=SimDelta;float4 f=0;float ol=0;float3 ti=1;
 if(any(w<BMin-2)||any(w>BMax+2)){U4[id]=0;UA[id]=0;UP[id]=0;return;}
 float hot=HotSmoke(w,.125,.125)*dt*EmissionRate*HOTRATE;
 float3 pv=0,pt=0;float4 ps=0,st=0;float po=Num.y>0?TireSmoke(w,dt,pv,pt,ps):0;
 if(hot<=0&&po<=0&&FineWeight(Up(w),VolO)<=0){float a=0;[loop]for(int i=0;i<8&&a<.5;i++)a=max(a,F1(SOcc,(int3(id)+int3(i&1?3:-3,i&2?3:-3,i&4?3:-3))/8));if(a<.5||Reset>.5){U4[id]=0;UA[id]=0;UP[id]=0;return;}}   // far from any smoke: nothing to work out
 if(Reset>.5)SourceMix(w,ti,st);
 if(Reset<.5){float4 v4=TrailSample(w,TrailPrev);float3 v=v4.yzw,ts=TintMass(w,TrailPrev);float ta=v4.x,sa=v4.x;float4 ss2=StuffMass(w,TrailPrev);
  if(v4.x<.02){float4 sm=float4(v4.yzw,1)*v4.x;for(int i=0;i<6;i++){float3 o=TH3*1.5*float3(i==0?1:i==1?-1:0,i==2?1:i==3?-1:0,i==4?1:i==5?-1:0);float4 q=TrailSample(w+o,TrailPrev);sm+=float4(q.yzw,1)*q.x;ss2+=StuffMass(w+o,TrailPrev);sa+=q.x;if(Dust.w>0){ts+=TintMass(w+o,TrailPrev);ta+=q.x;}}if(sm.w>1e-5)v=sm.xyz/sm.w;}   // the front of the cloud pushes on into clear air
  f=TrailSample(w-v*dt,TrailPrev);ol=OldAt(w-v*dt,TrailPrev);if(Dust.w>0){if(f.x>.002){ts=TintMass(w-v*dt,TrailPrev);ta=f.x;}}if(f.x>.002){ss2=StuffMass(w-v*dt,TrailPrev);sa=f.x;}if(sa>1e-5)st=clamp(ss2/sa,0,float4(1,1,2,8));if(Dust.w>0&&ta>1e-5)ti=clamp(ts/ta,0,1);if(sa<=1e-5)SourceMix(w,ti,st);
  // Smoke is handed from cell to cell: what arrives here has left somewhere else, so a car driving through can only move it. (Looking back along the wind and copying what is found there made it grow.)
  {float hz=TZf(id.z+1)-TZf(id.z);float3 mv=0;float ks=min(Dsp.y*dt/(TH*TH)*DustSpread(st.xy),.2)*(hot>0?.3:1);float2 own=float2(v4.x,OldAt(w,TrailPrev)),n=own,side=0;
   {float3 c=abs(v4.yzw)*dt/float3(TH,TH,hz);float g=c.x+c.y+c.z;n*=1-min(g,.95);mv=v4.yzw*n.x;}
   [loop]for(int i=0;i<6;i++){int ax=i>>1,way=i&1?-1:1,z=int(id.z)+(ax==2?way:0);if(z<0||z>=int(TN.z))continue;float3 q=w;if(ax==2)q.z=TrailO.z+TZf(z+.5);else q[ax]+=way*TH;
    float4 a=TrailSample(q,TrailPrev);if(ax<2&&WallAt(q)){side+=own;continue;}if(ax==2&&RoofBetween(w.xy,w.z,q.z))continue;if(a.x<=0)continue;float2 am=float2(a.x,OldAt(q,TrailPrev));if(ax<2)side+=am;float hq=ax==2?TZf(z+1)-TZf(z):hz;
    float3 c=abs(a.yzw)*dt/float3(TH,TH,hq);float g=c.x+c.y+c.z;if(a[ax+1]*way<0){float2 in_=am*(c[ax]*min(1,.95/max(g,1e-6))*hq/hz);n+=in_;mv+=a.yzw*in_.x;}}
   if(f.x<.002&&n.x>1e-6)f.yzw=mv/n.x;n=max(0,n+(side-4*own)*ks);f.x=n.x;ol=min(n.y,n.x);}
  {float de=Fade(Up(w),st);f.x*=exp(-dt*de);ol*=exp(-dt*(de+1/AGE));}
  float fx0=max(f.x,1e-6);f.yzw*=exp(-dt*.18*AirDrag);
  float3 e=min(w-TrailO,TrailO+TN*TH-w);f.x*=1-dt*2*(1-smoothstep(4,14,min(e.x,e.y)));
  if(f.x>.00005){float t=Time*MotionSpeed;float3 ph=w*float3(.72,.68,.86)/max(.4,TurbulenceScale)+float3(-.30*t,.40*t,.25*t),ss=sin(ph),cc=cos(ph);
   float3 cu=float3(ss.y*cc.z,ss.z*cc.x,ss.x*cc.y);float up=UpperPlume(Up(w));
   float3 p2=w*float3(1.7,1.6,1.35)/max(.4,TurbulenceScale)+float3(.65*t,-.45*t,.6*t),sf=sin(p2),cf=cos(p2);
   cu+=float3(sf.y*cf.z,sf.z*cf.x,sf.x*cf.y)*(.25+up*.6);
   cu.xy*=Wide();cu.z*=HS;
   f.yzw+=(cu*DustSpread(st.xy)*(.70*lerp(LowerTurbulence,UpperTurbulence,up)*saturate(f.x*20))+float3(0,0,(.16+.16*saturate(f.x*4))*UpperLift*HS*lerp(1,.55,up)*(1-.92*st.y)-(GRAVITY-1)*.3*HS*saturate(f.x*20)))*dt;
   f.w+=(-FallSpeed(st.xy)-f.w)*(1-exp(-dt*1.6*st.y));                  // dust settles by its weight
   f.w=max(f.w,-max(0,(Up(w).z-SOL)*HS-.12)*2);                       // settles on the road instead of sinking into it
   f.yz+=(WindAt(Up(w))-f.yz)*(1-exp(-dt*WindPull(Up(w))));
   f.yzw=MoverVel(w,Wakes(w,TrafficVel(w,f.yzw,dt),dt),dt);f.x*=exp(-dt*8*TrafficInside(w));f.yzw*=min(1,(3+length(Wind.xy)*1.8+14*saturate(Cam.w))/max(length(f.yzw),.001));}ol*=f.x/fx0;}
 if(hot>0){float k=hot/(f.x+hot);f.yzw=lerp(f.yzw,float3(WindAt(Up(w))*.3,.16),k);ti=lerp(ti,1,k);st*=1-k;f.x+=hot;ol+=hot*.35;}
 if(po>0){float k=po/(f.x+po);f.yzw=lerp(f.yzw,pv/po,k);ti=lerp(ti,pt/po,k);st=lerp(st,ps/po,k);f.x=min(f.x+po,7);}
 float wt=FineWeight(Up(w),VolO);
 if(wt>0){float mass=0,mold=0;float3 mo=0;
  for(int i=0;i<8;i++){float3 p=(Up(w+(float3(i&1,(i>>1)&1,i>>2)-.5)*TH3*.5)-VolO)/H-.5;float4 g4=Grid(SMat,p);float d=min(g4.x,4);mass+=d;mold+=d*saturate(g4.w/max(g4.x,1e-5));mo+=Grid(SVel,p).xyz*d;}
  float3 v=mo/max(mass,.0001);v.z*=HS;v*=min(1,(4+length(Wind.xy)*1.8+14*saturate(Cam.w))/max(length(v),.0001));f=lerp(f,float4(mass/8,v),wt);ol=lerp(ol,mold/8,wt);}
 // The fine grid does not know colors. Of the smoke in this cell, only what each tire gave it this very frame takes the color of the ground under that tire; the rest keeps its own.
 {float add=0,hs=clamp(HS,.6,1.2);float3 t=0;float4 s=0;[loop]for(int k=0;k<4;k++){float4 a=P[10+k];if(a.w<=.004||any(abs(w-a.xyz)>5))continue;float2 d=a.xy-PrevWheel[k].xy;float l=length(d);if(l>2.5){d=0;l=0;}
  float2 g=w.xy-(a.xy-d-P[3].xy*.35);float u=l>1e-4?saturate(dot(g,d)/(l*l)):0,r2=dot(g-d*u,g-d*u),h=(w.z-a.z+.22)/hs-.35;if(r2>3.6||abs(h)>1.2)continue;
  float m=exp(-r2/.55-h*h/.16)/((1.728+l*1.3145)*.709*hs)*5.34*TIRESHARE*a.w*EmissionRate*dt;add+=m;t+=m*GroundTint(PrevWheel[k].w);s+=m*Stuff(PrevWheel[k].w);}
  if(add>0){float k=saturate(add/max(f.x,1e-5));ti=lerp(ti,t/add,k);st=lerp(st,s/add,k);}}
 // Walls: no smoke inside, and what blows against them turns aside and slides along.
 if(WallK.y>0&&f.x>0){int in_=0;[loop]for(int i=0;i<4;i++)in_+=WallAt(w+float3(i&1?.15:-.15,i&2?.15:-.15,0));if(in_>2){f.x=0;ol=0;}
  else [loop]for(int j=0;j<8;j++){float a=j*.785398;const float2 to=float2(cos(a),sin(a));const float4 m=WallMapAt(w.xy+to*.55);if(m.x>0&&w.z<m.y&&w.z>m.w)f.yz-=to*max(0,dot(f.yz,to));}}   // there stands a wall in this direction: nothing moves towards it. (4.1.6 took how sure and how high the wall is for the direction it faces: smoke that touched one got speeds beyond all measure and grew into a block)
 if(AirO.w>0&&f.w>0&&RoofBetween(w.xy,w.z,TrailO.z+TZf(id.z+1.5)))f.w=0;   // spreads out under a ceiling
 {float co=Coin(id);f.x*=co;ol*=co;}
 U4[id]=f.x<.00005?0:f;UA[id]=f.x<.00005?0:float4(min(ol,f.x),ti*f.x);UP[id]=f.x<.00005?0:st*f.x;
}
// What fades out of the visible smoke is not gone: it has thinned out into a light haze, which the wind carries off and which slowly settles.
// How the air carries haze at a place: eddies, wind, and along with the visible smoke.
float3 HazeWind(float3 w,bool under){float4 f=TrailSample(w,TrailO);float t=Time*.21;float3 q=w*.13,v=float3(sin(q.y*2.1+t)*cos(q.z*3+t*.7),sin(q.z*2.7-t)*cos(q.x*1.8),.35*sin(q.x*1.7+t)*cos(q.y*2.2))*.22;
 v.xy+=WindAt(Up(w));v.z+=under?.015:.03-.05*saturate((w.z-SOL)/4);return lerp(v,f.yzw,saturate(f.x*6)*.8);}
[numthreads(8,8,4)]void HazeStep(uint3 id:SV_DispatchThreadID){float3 w=TrailO+float3((float2(id.xy)+.5)*2*TH,TZf(id.z*2+1));float dt=SimDelta;
 if(Hz.x<=0||Reset>.5||any(w<BMin-2)||any(w>BMax+2)){U4[id]=0;return;}
 const float4 f=TrailSample(w,TrailO);const float closed=ClosedAt(w);if(AirO.w>0&&WallAt(w)){U4[id]=0;return;}float4 h;
 if(closed>0){ // Under a roof nothing may get lost at the walls: haze is handed from cell to cell, and what one gives the next one gets.
  h=HazeAt(w,TrailPrev);const float4 own=h;const float hz=TZf(id.z*2+2)-TZf(id.z*2);[loop]for(int i=0;i<6;i++){const int ax=i>>1,way=i&1?-1:1,z=int(id.z)+(ax==2?way:0);if(z<0||z>=int(HN.z))continue;
    float3 q=w;if(ax==2)q.z=TrailO.z+TZf(z*2+1);else q[ax]+=way*2*TH;const float3 m=(w+q)*.5;if(q.z<SOL-.6||WallAt(q)||WallAt(m)||(ax==2&&RoofBetween(w.xy,w.z,q.z)))continue;
    const float4 o=HazeAt(q,TrailPrev);const float size=ax==2?hz:2*TH,out_=clamp(HazeWind(m,true)[ax]*way*dt/size,-.15,.15),mix=min((ax==2?.10:1.2)*dt/(size*abs(q[ax]-w[ax])),.12);h+=out_>0?-own*out_:-o*out_;h+=(o-own)*mix;}
  h=max(h,0);}
 else{float3 v=HazeWind(w,false);if(AirO.w>0)[loop]for(int a=0;a<3;a++){float3 q=w;q[a]-=(v[a]>0?1:-1)*(a==2?.5*(TZf(id.z*2+2)-TZf(id.z*2)):TH);float3 q2=2*q-w;if(WallAt(q)||WallAt(q2)||(a==2&&RoofBetween(w.xy,w.z,q2.z)))v[a]=0;} // nothing blows out through a wall or a roof
 float3 from=w-v*dt;from.z=max(from.z,SOL+.05);if(AirO.w>0&&WallAt(from))from=w;h=HazeAt(from,TrailPrev);
 float k=min(.55*dt,.15);float4 av=0;for(int i=0;i<4;i++){float3 q=from+2*TH*float3(i==0?1:i==1?-1:0,i==2?1:i==3?-1:0,0);av+=AirO.w>0&&(WallAt(q)||WallAt((q+from)*.5))?h:HazeAt(q,TrailPrev);}h+=(av-4*h)*k;}
 h*=exp(-dt*(closed>0?max(SizeMore.z,Hz.y)+.005*(1/max(closed,.01)-1):.35*(1+RainAt(w)*3)));                                             // rain washes it out
 float4 du=StuffAt(w,TrailO);float s=f.x*(1-exp(-dt*Fade(Up(w),du)))*Hz.z*(1-du.x)*closed;   // heavy dust ends on the road, not in the air
 h+=float4(f.x>1e-4?clamp(TintMass(w,TrailO)/f.x,0,1):1,1)*s;
 float2 e=min(w.xy-TrailO.xy,TrailO.xy+160-w.xy);h*=1-dt*2*(1-smoothstep(4,14,min(e.x,e.y)));
 if(h.a<(closed>0?1e-6:2e-5)){U4[id]=0;return;}
 // The picture memory keeps only 11 digits of a number and drops the rest. At 60 steps a second a closed room would lose half its haze in a minute by that alone. So it is rounded up or down by chance, right on average.
 h=clamp(h,0,4);const float4 unit=exp2(max(floor(log2(max(h,1e-9))),-14)-10);U4[id]=floor(h/unit+Hash3(float3(id.xy,id.z+fmod(Image,512)*.37)))*unit;}
[numthreads(4,4,4)]void OccTrail(uint3 id:SV_DispatchThreadID){ // blocks of 8 cells, with a margin. 1: smoke, 0.4: only haze
 int3 b=id*8;float3 w=TrailO+float3(b.xy*TH,TZf(b.z)),w1=TrailO+float3((b.xy+8)*TH,TZf(b.z+8));if(any(w>BMax+2)||any(w1<BMin-2)){U1[id]=0;return;}
 float m=0;[loop]for(int i=0;i<125&&m<.001;i++)m=max(m,8*STrail.SampleLevel(L,(float3(b)+2*float3(i%5,(i/5)%5,i/25))/TN,0).x);
 float o=m>=.001?1:0;if(o<.5&&Hz.x>0){float h=0;[loop]for(int k=0;k<27;k++)h=max(h,8*SHaze.SampleLevel(L,(float3(b/2)+2*float3(k%3,(k/3)%3,k/9))/HN,0).a);if(h*Hz.x>.0008)o=.4;}
 U1[id]=o;
}
[numthreads(4,4,4)]void OccFine(uint3 id:SV_DispatchThreadID){ // 1 m blocks
 int3 b=id*8;float m=0;[loop]for(int z=-1;z<=8&&m<.001;z++)[loop]for(int y=-1;y<=8;y++)[loop]for(int x=-1;x<=8;x++)m=max(m,F4(SMat,b+int3(x,y,z)).x);
 float3 w=VolO+float3(id);if(m<.001&&(any(id.xy<3)||any(id.xy>12)||id.z<1||id.z>6)){ // edge: the trail may show up
  for(int i=0;i<8;i++){int3 tb=BlockOf(Down(w+float3(i&1,(i>>1)&1,i>>2)*.999));m=max(m,step(.5,F1(SOcc,tb)));}}
 U1[id]=m>=.001?1:0;
}
// ------------------------------------------------------------------ density, light
float Hash3(float3 p){p=frac(p*.1031);p+=dot(p,p.yzx+33.33);return frac((p.x+p.y)*p.z);}
[numthreads(8,8,8)]void Noise(uint3 id:SV_DispatchThreadID){float3 c=id;U4[id]=float4(Hash3(c),Hash3(c+float3(17,59,11)),Hash3(c+float3(43,7,31)),Hash3(c+float3(71,19,5)));}
float4 Noise4(float3 p){float3 c=floor(p),f=p-c;f=f*f*(3-2*f);return SNoise.SampleLevel(W,(c+f+.5)/64,0);}
// Matter: formed smoke + a little fresh smoke, so it thickens instead of popping in.
float Lid(float z){return 1-smoothstep(TOP*.5,TOP,(z-SOL)*HS);}   // fades towards the highest point allowed; z in simulation space
float BaseDensity(float3 w){
 float3 p=Up(w);float lid=Lid(p.z);if(lid<=0)return 0;float wt=FineWeight(p,VolO),far=wt<.999?TrailSample(w,TrailO).x*lid:0;if(wt<=0)return far;
 float4 m=SMat.SampleLevel(L,(p-VolO)/EXT,0);return lerp(far,min(m.x+m.z*Young,4)*lid,wt);
}
// The same with the small cells close to the car. Only for what the camera sees; light and shadow do not need them.
float SharpDensity(float3 w,float b){if(NearO.w<=0)return b;float3 p=Up(w);float k=NearWeight(p,NearO.xyz)*NearO.w;if(k<=0)return b;float4 m=SNearM.SampleLevel(L,(p-NearO.xyz)/NEXT,0);return lerp(b,min(m.x+m.z*Young,4)*Lid(p.z),k);}
// 1 = just made, 0 = older than the drop-off time.
float Fresh(float3 w){float3 p=Up(w);float wt=FineWeight(p,VolO);float2 a=0;if(wt<.999)a=float2(TrailSample(w,TrailO).x,OldAt(w,TrailO));
 if(wt>0){float4 m=SMat.SampleLevel(L,(p-VolO)/EXT,0);a=lerp(a,float2(m.x+m.z,m.w+m.z),wt);}
 float age=-AGE*log(clamp(a.y/max(a.x,1e-6),1e-6,1));return 1-smoothstep(.15,1,age/max(.1,Ql.y));}
float3 FlowAt(float3 w){float3 p=Up(w);float wt=FineWeight(p,VolO);float3 v=0;if(wt<.999)v=TrailSample(w,TrailO).yzw;
 if(wt>0)v=lerp(v,SVel.SampleLevel(L,(p-VolO)/EXT,0).xyz*float3(1,1,HS),wt);if(NearO.w>0){float k=NearWeight(p,NearO.xyz)*NearO.w;if(k>0)v=lerp(v,SNearV.SampleLevel(L,(p-NearO.xyz)/NEXT,0).xyz*float3(1,1,HS),k);}return v*min(1,5/max(length(v),.001));}
float Coeur(float b){return 1-exp(-b*3.4);}                 // soft thickness: never a wall
float Fil(float x){return 1-abs(2*x-1);}                     // strands rather than balls
// One layer of curls at four scales. Coordinates are bent by the scale above.
float Volutes(float3 w,float foot,float mince){
 float s=DetailScale*(Fx.x>.5?pow(min(Ql.w,1),-.55):1);    // billows are as large as the cloud is high
 float4 a=Noise4(w*float3(.62,.62,.78)*s);float3 k=(a.yzw-.5);
 float4 b=Noise4(w*1.55*s+k*1.9);k+=(b.yzw-.5)*.5;
 float n=a.x*.34+b.x*.30,p=.64;float f1=1-smoothstep(.10,.30,foot*s),f2=1-smoothstep(.05,.13,foot*s);
 float c=.5,d=.5;if(f1>.01){float4 q=Noise4(w*3.7*s+k*2.6);c=lerp(.5,lerp(q.x,Fil(q.y),.45),f1*DetailStrength);k+=(q.yzw-.5)*.35;}
 if(f2>.01)d=lerp(.5,Fil(Noise4(w*8.6*s+k*3.4).x),f2*DetailStrength);
 float e=.5,f3=1-smoothstep(.022,.05,foot*s);if(f3>.01)e=lerp(.5,Fil(Noise4(w*19.*s+k*4.1).y),f3*DetailStrength);   // finest wisps, only for high quality fresh smoke
 return n+(c-.5)*.34+.115+(d-.5)*.20+.065+(e-.5)*.13;
}
// Smoke rolling with the tire: a thick ring against the outer sidewall, whose ribbons turn
// with the rubber and also curl on themselves. It never leaves the wheel arch.
#ifndef PLAINK
#define PLAINK .0015
#endif
static float Plain=0; // below this thickness the billows cannot be told in the picture: their average will do
float Density(float3 w,float foot,float wide,out float dl){dl=1; // wide: BaseDensity(w)
 float base=max(0,SharpDensity(w,wide)-.0015);if(base<=0)return 0;
 float up=UpperPlume(Up(w)),co=Coeur(base);float4 ly=Layer(w);
 // the noise is carried by the air: two layers offset in time, blended into each other
 // Three copies, each fading in and out in turn. Their weights always add up to the same contrast, so nothing pulses.
 const bool plain=co<Plain;const float T=1.5;float ta=Time*MotionSpeed/T,n=0;float3 v=0;if(plain)n=.025;else{v=FlowAt(w);v*=min(1,3/max(length(v),.001));}
 [loop]for(int k=0;k<3&&!plain;k++){float x=ta+k/3.,a=frac(x),wk=(1-cos(a*6.2831853))/3;if(wk<.03)continue;
  n+=wk*(Volutes(w-v*((a-.5)*T)+floor(x)*float3(3.7,1.9,5.3)+k*float3(11.3,7.1,2.9),foot,co)-.5);}
 // Around a spinning tire the air shears smoke into curved streaks that turn with it, the inner ones faster.
 float gap=1;
 [loop]for(int j=0;j<4&&!plain;j++){float sp=Spinning(j);if(sp<=.02)continue;float3 at=AtWheel(w,j);float re=min(1,WhirlReach(at)*1.5)*min(sp*1.5,1);if(re<.03)continue;
  float A=at.z-Rolling.w+at.y*3.2,B=at.z-Rolling.w*.62+at.y*4.4+2,s1,c1,s2,c2;sincos(A,s1,c1);sincos(B,s2,c2);
  float4 q1=Noise4(float3(c1*1.5+j*7,s1*1.5+Time*.5,at.y*7+at.x*3)),q2=Noise4(float3(c2*2.6+q1.y*.9,s2*2.6+j*5,at.y*13-at.x*5+Time*.8));
  float st=q1.x*.6+q2.x*.4;n=lerp(n,(st-.5)*1.15,re*.85);gap*=lerp(1,.10+1.25*smoothstep(.34,.66,st),re*.9);}
 n=n/.707*.80+.5;
 // Thick smoke has edges, thin smoke is an even haze: opacity falls away gradually instead of at a threshold.
 float thin=1-smoothstep(.03,.60,co),lo=lerp(.42,.20,smoothstep(0,.6,co))+up*UpperErosion,ba=(Fx.x>.5?.23:.36)/max(.25,BillowContrast*ly.z)*(1+1.2*thin);
 float m=saturate((n-lo)/ba);m=m*m*(3-2*m)*.65+m*.35;m=lerp(m,.45+.6*m,.15+.50*thin);m=lerp(m,.42+.35*m,ly.w*.75);
 dl=Fx.x>.5?lerp(1,clamp(.66+(n-.5)*3.6,.10,1.35),min(1,.86*ShadowStrength)):lerp(1,saturate(.62+(n-.5)*1.9),.66*ShadowStrength);        // hollows a bit darker, crests lighter
 dl=lerp(dl,1,ly.w*.6);return co*(.6+.4*co)*m*1.55*gap*Outside(w)*ly.x;
}
// Middle of the real pixel a pixel of the smaller smoke image looks through. On the border between two, rounding would pick the upper and the lower one in turn and leave stripes.
float2 LowUV(uint2 id){return (floor((float2(id)+.5)*FullSize/LowSize-.01)+.5)/FullSize;}
float SceneZ(float2 uv){int2 p=clamp(int2(uv*FullSize),0,int2(FullSize)-1);float r=SDepth.Load(int3(p,0))-DepthAB.y;
 float z=DepthAB.x/(abs(r)<1e-9?1e-9:r);return z<=0||z>100000?100000:z;}
float3 RayDir(float2 uv){return P[8].xyz+P[6].xyz*((uv.x-.5)/P[6].w)+P[7].xyz*((.5-uv.y)/P[7].w);} // depth 1

// ------------------------------------------------------------------ light from the game
// The image handed to DLSS holds the game's ray traced light: sun, sky, lamps, shadows and bounces.
// Dividing it by the surface color leaves the light that arrives there. No light source has to be known.
#define GAME (Fx.x>.5)
#define NIGHT Dsp.z
static const float IH=1.5;static const float3 IN=float3(80,80,6);
float Lum(float3 c){return dot(c,float3(.2126,.7152,.0722));}
float3 Glob(){return SAmb.Load(int4(1,0,0,0)).rgb;}
// Light of the darker parts of the view: for smoke in places nothing is known about. Never the average, which one bright lamp or shop front can rule.
float3 Dim(){float4 d=SAmb.Load(int4(2,0,0,0));return d.a>0?lerp(Glob(),min(d.rgb,Glob()),smoothstep(.1,.7,NIGHT)):Glob();}
bool Received(int2 px,out float3 e){
 float3 c=SScene.Load(int3(px,0)).rgb;e=0;if(any(isnan(c))||any(isinf(c)))return false;c=clamp(c,0,60000);
 if(Gd.x<.5){e=c/.25;return true;}
 float3 al=saturate(SAlb.Load(int3(px,0)).rgb);float la=Lum(al);if(la<.03)return false;      // metal, glass, sky: nothing to learn
 float sp=Gd.y>.5?Lum(saturate(SSpc.Load(int3(px,0)).rgb)):.04;
 e=c/max(al+min(sp,.5),la*.35+.01);return true;}
float3 WorldAt(float2 uv,float z){return P[5].xyz+RayDir(uv)*z;}
// May a surface tell what light arrives around it? Up to 4.1.1 every surface did, and metallic paint sent its own color into the smoke: what it mirrors is tinted, and no division by its color takes that out.
// Vehicles never count, nor does anything that mirrors more than plain ground does: chrome, glass, metal, a wet and shiny floor.
bool InBody(float3 w,float3 c,float3 r_,float3 f_,float3 e){float3 d=w-c;return all(abs(float3(dot(d,r_),dot(d,f_),d.z))<e+float3(.18,.18,.12));}
bool DullAt(int2 px){
 if(Gd.y>.5){float3 m=saturate(SSpc.Load(int3(px,0)).rgb);if(Lum(m)>.09||max(m.r,max(m.g,m.b))-min(m.r,min(m.g,m.b))>.03)return false;}
 if(Gd.w>.5){float g=Gd.w>1.5?SNor.Load(int3(px,0)).w:SRug.Load(int3(px,0)).x;if(g>0&&g<.38)return false;}return true;}
bool Source(float3 w,int2 px){float h=w.z-SOL-dot(Gr.xy,w.xy-Gr.zw);
 if(h>.12){if(InBody(w,P[1].xyz,P[2].xyz,P[3].xyz,float3(P[2].w,P[3].w,P[4].w)))return false;[loop]for(int i=0;i<(int)TrafficCount;i++)if(InBody(w,Traffic[i*4].xyz,Traffic[i*4+1].xyz,Traffic[i*4+2].xyz,float3(Traffic[i*4].w,Traffic[i*4+1].w,Traffic[i*4+2].w)))return false;}
 return DullAt(px);}
float3 DepthNormal(float2 uv,float z){float2 t=1/FullSize;float3 o=WorldAt(uv,z);float a=SceneZ(uv+float2(t.x,0)),b=SceneZ(uv-float2(t.x,0)),c=SceneZ(uv+float2(0,t.y)),d=SceneZ(uv-float2(0,t.y));
 float3 x=abs(a-z)<abs(b-z)?WorldAt(uv+float2(t.x,0),a)-o:o-WorldAt(uv-float2(t.x,0),b),y=abs(c-z)<abs(d-z)?WorldAt(uv+float2(0,t.y),c)-o:o-WorldAt(uv-float2(0,t.y),d);
 float3 n=cross(x,y);float l=length(n);if(l<1e-9)return float3(0,0,1);n/=l;return dot(n,RayDir(uv))>0?-n:n;}
// The game's normals can be stored in four ways. Ambient finds out which by comparing with the depth image.
float3 GuideNormal(int2 px,int mode){float3 n=SNor.Load(int3(px,0)).xyz;if(mode==1||mode==3)n=n*2-1;if(mode>1)n=P[6].xyz*n.x+P[7].xyz*n.y+P[8].xyz*(n.z*IrrO.w);return n/max(length(n),1e-4);}
float3 NormalAt(int2 px,float2 uv,float z){int m=int(SAmb.Load(int4(3,0,0,0)).x+.5);return m<1?DepthNormal(uv,z):GuideNormal(px,m-1);}

// How smoke sends light on, against the same in every direction = 1: mostly forwards, a little straight back.
float HG(float c,float g){return (1-g*g)/pow(max(1+g*g-2*g*c,1e-3),1.5);}
float Phase(float c,float k){return min(lerp(HG(c,-.28*k),HG(c,.62*k),.78),5);}
// Light from one direction after crossing tau of smoke. Once scattered light keeps its direction and dies off fast; light that has
// bounced on and on loses its direction and gets much further (Wrenninge 2013, Bouthors 2008). body: how thick the smoke is right here: only thick smoke, or cold and damp smoke, keeps light bouncing and turns milky.
float Scatter(float tau,float c,float body){float a=1,b=1,k=1,r=0,m=lerp(.50,.80,saturate(body+Hz.w*.35));[loop]for(int i=0;i<5;i++){r+=a*exp(-tau*b)*Phase(c,k);a*=m;b*=.42;k*=.5;}return r*.267;}
float3 ToEye(float3 w){float3 d=P[5].xyz-w;return d/max(length(d),1e-3);}   // safe when the camera is inside the smoke
// ---- lights of the world: where the light falls on the road tells which smoke is lit.
// SAmb 12, 13: road in the sun, road in shade. 14: the sun. 80: color of the ground. The smoke has no lights of its own.
float GroundZ(float2 p){return SOL+dot(Gr.xy,p-Gr.zw);}
// Does something on screen stand between p and the light? Follows the line towards the light through the depth image.
// Things on screen are taken to be half a meter thick: a post in front of the light does not block what passes meters behind it.
float Lit1(float3 p,float3 d,float far,float jit){float z0=dot(p-P[5].xyz,P[8].xyz);[loop]for(int i=0;i<14;i++){float s=(i+jit)/14.;float t=far*s*sqrt(s);float3 v=p+d*t-P[5].xyz;float z=dot(v,P[8].xyz);if(z<.15)return 1;
  float2 uv=float2(.5+dot(v,P[6].xyz)/z*P[6].w,.5-dot(v,P[7].xyz)/z*P[7].w);if(any(uv<=0)||any(uv>=1))return 1;float b=z-SceneZ(uv);if(b>.05+z*.006&&b<.5+abs(z-z0)*1.2)return 0;z0=z;}return 1;}
// Brighter than the shade, but not warmer: not in the sun. Shade is lit by the sky, so sunlight on top of it always makes a place warmer. A damp spot that mirrors the sky does not.
bool Mirrors(float3 e,float3 shade){float3 d=e-shade;return Lum(e)>Lum(shade)*1.3&&d.r*shade.b<1.04*d.b*shade.r;}
// The sun as measured from the shadows on the road (SAmb 14: direction, certainty). Unsure: light simply comes from above.
float SunSure(){return SAmb.Load(int4(6,0,0,0)).w;}
// The lowest the sun can stand at this time of day. The game's clock tells its height only roughly, but at noon it is never near the horizon. The measured direction may be wrong, under a roof above all, and a sun believed too low would come out several times too bright.
float SunLeast(){return max(.12,.6*LightDir.z);}
float3 SunDir(){if(!GAME)return LightDir;if(NIGHT>.6)return float3(0,0,1);return normalize(lerp(float3(0,0,1),SAmb.Load(int4(6,0,0,0)).xyz,SunSure()));}
float3 SunTry(int i,float4 best,float4 nrm){if(i==0)return best.xyz;if(nrm.w>.3&&i<6)return normalize(nrm.xyz+(i==1?0:.07*(float3(Hash3(float3(i,Image,9)),Hash3(float3(Image,i,1)),Hash3(float3(i,8,Image)))*2-1)));float3 h=float3(Hash3(float3(i,Image,3)),Hash3(float3(Image,i,7)),Hash3(float3(i,5,Image)))*2-1;
 float3 d=i<24?best.xyz+h*.05:i<40?best.xyz+h*.25:i<48?LightDir+h*.35:normalize(float3(h.xy,abs(h.z)*.9+.12));d=normalize(d);float least=SunLeast()*.67;return d.z<least?float3(normalize(d.xy+1e-5)*sqrt(1-least*least),least):d;}
float RayBox(float3 o,float3 d,float3 at,float3 r,float3 f,float3 e){float3 q=o-at,a=float3(dot(q,r),dot(q,f),q.z),b=float3(dot(d,r),dot(d,f),d.z);b=float3(abs(b.x)<1e-4?1e-4:b.x,abs(b.y)<1e-4?1e-4:b.y,abs(b.z)<1e-4?1e-4:b.z);float3 u=(-e-a)/b,v=(e-a)/b,lo=min(u,v),hi=max(u,v);float x=max(lo.x,max(lo.y,lo.z)),y=min(hi.x,min(hi.y,hi.z));return y>max(x,0)?y:-1;}
// Is the way to the sun closed by one of the cars whose place and size are known? Returns the distance to where it leaves the car, or -1.
float CarHit(float3 p,float3 d,float k){float h=RayBox(p,d,P[1].xyz,P[2].xyz,P[3].xyz,float3(P[2].w,P[3].w,P[4].w)*k);[loop]for(int i=0;i<(int)TrafficCount;i++)h=max(h,RayBox(p,d,Traffic[i*4].xyz,Traffic[i*4+1].xyz,Traffic[i*4+2].xyz,float3(Traffic[i*4].w,Traffic[i*4+1].w,Traffic[i*4+2].w)*k));return h;}
// The edges of a tall thing's shadow run exactly along the sun's bearing. 16 bearings around the present one: along which does the road stay the same,
// lit or dark? Only places next to an edge count, and only road the camera has really seen.
float RoadLit(float2 g,out float sure){float2 c=floor(g/.125);sure=0;if(any(c<Sm.zw+2)||any(c>Sm.zw+1021))return 0;float4 m=SSun.Load(int3(int2(fmod(c+1024*64,1024)),0));sure=step(.5,m.y);return m.x;}
// Every try is a group of its own and its samples are shared out among 64 threads. Up to 3.9 each try was one single thread: the whole card waited 3 to 5 ms for a handful of them, in every fourth picture.
groupshared float4 FA[64],FB[64],FC[64],FD[64],FE[64];
void FitSum(uint t,inout float4 a,inout float4 b,inout float4 c,inout float4 d,inout float4 e){FA[t]=a;FB[t]=b;FC[t]=c;FD[t]=d;FE[t]=e;GroupMemoryBarrierWithGroupSync();if(t==0){a=b=c=d=e=0;[loop]for(int i=0;i<64;i++){a+=FA[i];b+=FB[i];c+=FC[i];d+=FD[i];e+=FE[i];}}}
void Bearing(int i,uint t0){uint3 at=uint3(176+i,0,0);bool off=Sw.w<.5||NIGHT>.6||SunSure()<.2;float2 a=normalize(SAmb.Load(int4(6,0,0,0)).xy+1e-5);float an=(i-7.5)*.045,cs=cos(an),sn=sin(an);float2 d=float2(a.x*cs-a.y*sn,a.x*sn+a.y*cs),e=float2(-a.y,a.x);
 float n=0,x=0;if(!off)[loop]for(int k=t0;k<1400;k+=64){float r=2+26*sqrt((k+Hash3(float3(k,Image,1)))/1400),t=k*2.39996+Image;float2 p=P[1].xy+float2(cos(t),sin(t))*r;float s0,s1,s2;float l0=RoadLit(p,s0);if(s0<.5)continue;float l1=RoadLit(p+e*.30,s1),l2=RoadLit(p-e*.30,s2);if(s1*s2<.5||abs(l1-l2)<.35)continue;
  float u=0;[loop]for(int q=0;q<4;q++){float v;float l=RoadLit(p+d*(q<2?1.:2.)*(q&1?1:-1),v);if(v>.5){x+=abs(l-l0);n++;}}}
 float4 s0_=float4(n,x,0,0),z1=0,z2=0,z3=0,z4=0;FitSum(t0,s0_,z1,z2,z3,z4);if(t0>0)return;n=s0_.x;x=s0_.y;if(off){U4[at]=0;return;}
 U4[at]=lerp(U4[at],float4(n>60?x/n:0,n>60?1:0,n,0),U4[at].y<.05?1:.2);}
// One try per thread: do the shadows this direction would give agree with the dark parts of the road? 1 = exactly, 0 = not at all.
[numthreads(64,1,1)]void SunFit(uint3 gid:SV_GroupID,uint3 tid:SV_GroupThreadID){int i=gid.x;uint t0=tid.x;float4 best=SAmb.Load(int4(14,0,0,0));if(abs(fmod(Image,4)-2)<.5&&i<16){Bearing(i,t0);return;}if(fmod(Image,4)>.5)return;if(t0==0)U4[uint3(16+i,0,0)]=0;if(NIGHT>.6)return;if(best.w<=0)best.xyz=LightDir;
 float s=Lum(SAmb.Load(int4(12,0,0,0)).rgb),a=Lum(SAmb.Load(int4(13,0,0,0)).rgb);if(s<a*1.5)return;float3 d=SunTry(i,best,SAmb.Load(int4(5,0,0,0)));float n=0,sx=0,sy=0,sxy=0;
 [loop]for(int xy=t0;xy<1196;xy+=64){int x=xy%46,y=xy/46;float2 uv=(float2(x,y)+float2(Hash3(float3(x,y,Image)),Hash3(float3(y,Image,x))))/float2(46,26);float4 l=SLit.Load(int3(uv*LowSize,0));if(l.a<=0||l.a>45||Mirrors(l.rgb,SAmb.Load(int4(13,0,0,0)).rgb))continue;
  float3 w=WorldAt(uv,l.a);if(abs(w.z-GroundZ(w.xy))>.12)continue;float dark=1-smoothstep(.25,.75,(Lum(l.rgb)-a)/max(s-a,1e-6)),bl=CarHit(w+float3(0,0,.05),d,1)>0?1:1-Lit1(w+float3(0,0,.06),d,12,.5);
  float k=dark*(1-bl)>.5?.25:1;n+=k;sx+=dark*k;sy+=bl*k;sxy+=dark*bl*k;}   // a shadow whose cause is out of sight says little against this direction
 float4 s0_=float4(n,sx,sy,sxy),z1=0,z2=0,z3=0,z4=0;FitSum(t0,s0_,z1,z2,z3,z4);if(t0>0)return;n=s0_.x;sx=s0_.y;sy=s0_.z;sxy=s0_.w;
 if(n<40||sx<n*.015||sy<n*.01)return;float vx=sx-sx*sx/n,vy=sy-sy*sy/n;U4[uint3(16+i,0,0)]=float4((sxy-sx*sy/n)/sqrt(max(vx*vy,1e-6)),1,n,sx/n);}
// What is lit, in 12.5 cm cells: by the sun (x). Steadied over a few frames.
[numthreads(8,8,8)]void Shadow(uint3 id:SV_DispatchThreadID){float3 q=VolO+(float3(id)+.5)*H,c=Before(q);bool turn=(((id.x+id.y+id.z)&1)*2+(id.z>>1&1))==(uint(Image)&3);float3 pc=(c-VolPrev)/EXT;float4 o=1;o.y=.5;if(F1(SOccF,int3(id)/8)<.5||Fx.z<=0){U4[id]=o;return;}
 {bool had=Reset<.5&&all(pc>0)&&all(pc<1);if(!turn&&had){U4[id]=SShad.SampleLevel(L,pc,0);return;}}
 float j=frac(Hash3(float3(id))+Image*.618034);float3 p=Down(q+(float3(frac(j*7.13),frac(j*3.71),j)-.5)*H);
 if(NIGHT<.6&&SunSure()>0){float3 d=SunDir();o.x=Lit1(p,d,14,j);
  // y: does the sun reach this place? Follow its ray down to where it lands on the road. Is that spot sunny, then so is everything along the ray. 0.5 = cannot be seen.
  float t=max(0,p.z-GroundZ(p.xy))/max(d.z+dot(Gr.xy,-d.xy),.05);float3 g=p-d*t,v=g-P[5].xyz;float z=dot(v,P[8].xyz);float2 uv=float2(.5+dot(v,P[6].xyz)/z*P[6].w,.5-dot(v,P[7].xyz)/z*P[7].w);
  if(z>.3&&t<60&&all(uv>0)&&all(uv<1)){float4 sl=SLit.Load(int3(uv*LowSize,0));if(sl.a>0&&abs(sl.a-z)<.05*z+.15&&!Mirrors(sl.rgb,SAmb.Load(int4(13,0,0,0)).rgb)){float l0=Lum(SAmb.Load(int4(13,0,0,0)).rgb),l1=max(Lum(SAmb.Load(int4(12,0,0,0)).rgb),l0*1.05+1e-6),f=smoothstep(.3,.7,(Lum(sl.rgb)-l0)/(l1-l0));
   if(f<.9&&Lit1(g+float3(0,0,.06),d,max(t-.3,.1),j)<.5)f=1;      // that spot is dark because of something lower than the smoke
   o.y=.5+.5*f;}}}
 float4 old=Reset<.5&&all(pc>0)&&all(pc<1)?SShad.SampleLevel(L,pc,0):o;U4[id]=lerp(old,o,.4);}
float4 Lights(float3 p){float3 q=Up(p);float k=FineWeight(q,VolO);return k>0?lerp(1,smoothstep(.12,.88,SShad.SampleLevel(L,(q-VolO)/EXT,0)),k):1;}
// Light around the smoke, in 1.5 m cells, from the visible surfaces near each cell.
[numthreads(8,8,6)]void Irr(uint3 id:SV_DispatchThreadID){
 float3 w=IrrO.xyz+(float3(id)+.5)*IH;int3 pi=int3(id)+int3(round((IrrO.xyz-IrrPrev.xyz)/IH));float4 old=all(pi>=0)&&all(pi<int3(IN))&&Reset<.5?SIrr.Load(int4(pi,0)):0;
 float3 g=Dim(),sum=0;if(any(w<BMin-3)||any(w>BMax+3)){U4[id]=float4(g,0);return;}
 float sw=0,cap=max(Lum(Glob())*12,1e-6),ro=frac(Image*.618034+Hash3(float3(id)))*6.2831853,gz=GroundZ(w.xy),nk=smoothstep(.1,.7,NIGHT),ex=.5*nk;   // at night light differs from meter to meter: a bright place nearby must not count as light here
 [loop]for(int i=0;i<40;i++){float a=ro+i*2.39996,rr=sqrt((i+.5)/40)*2.4;float3 q=w+float3(cos(a)*rr,sin(a)*rr,(frac(i*.38197+.5)-.5)*1.6);
  if(i>=28){q.z=gz+.03;}                       // the ground below: what lights it also lights the smoke above it
  float3 v=q-P[5].xyz;
  float z=dot(v,P[8].xyz);if(z<.3)continue;float2 uv=float2(.5+dot(v,P[6].xyz)/z*P[6].w,.5-dot(v,P[7].xyz)/z*P[7].w);if(any(uv<=0)||any(uv>=1))continue;
  float sz=SceneZ(uv);if(sz>400)continue;float3 at=WorldAt(uv,sz),d=at-w;float dh=max(0,abs(d.z)-1);bool below=abs(at.z-GroundZ(at.xy))<.5&&d.z<0;float r2=dot(d.xy,d.xy)+(below?dh*dh*.25:d.z*d.z),wt=exp(-r2/lerp(3.2,1.8,nk));if(wt<.003)continue;
  float4 sl=SLit.Load(int3(uv*LowSize,0));if(sl.a<=0||abs(sl.a-sz)>.1*sz)continue;float3 e=sl.rgb;   // already evened out over a patch of road, no grain
  float l=Lum(e);e*=min(1,cap/max(l,1e-6));float3 sn=DepthNormal(uv,sz);
  if(BeamN()>0){float3 q=0;[loop]for(int b=0;b<BeamN();b++)if(Drawn(b))q+=BeamSurf(b,at,sn);e=max(e*.12,e-q*.88);}
  wt*=lerp(.12,1,saturate(sn.z));   // the ground tells best: of upright surfaces the camera only sees one side
  sum+=e*(wt*pow(max(Lum(e),1e-9),-ex));sw+=wt;}
 sum/=max(sw,1e-5);sum*=pow(max(Lum(sum),1e-9),ex/(1-ex));
 float k=old.a<.05?1:saturate(sw*1.5)*(1-pow(1-AmbK,5));float4 now=float4(sum,saturate(sw*2));
 if(sw<.02){float3 ns=0;float nw=0,na=0;[loop]for(int n=0;n<6;n++){int3 o=int3(n==0?1:n==1?-1:0,n==2?1:n==3?-1:0,n==4?-1:n==5?1:0),b=pi+o;if(any(b<0)||any(b>=int3(IN)))continue;   // out of view: the light of the cells next to it, best the one below
   float4 q=SIrr.Load(int4(b,0));float qw=q.a*q.a*(n==4?4:1);ns+=q.rgb*qw;nw+=qw;na=max(na,q.a);}
  na*=.86;now=nw>1e-4&&Reset<.5?float4(lerp(g,ns/nw,saturate(na*3)),na):float4(g,0);k=old.a<.05?1:AmbK*.7;}
 U4[id]=lerp(old,now,saturate(k));}
float3 WorldLight(float3 w){float3 c=(w-IrrO.xyz)/IH;c.z=clamp(c.z,.5,IN.z-.5);float4 e=0;if(all(c>0)&&all(c<IN))e=SIrr.SampleLevel(L,c/IN,0);return lerp(Dim(),e.rgb,smoothstep(.01,.12,e.a));}
float Thick(){return GAME?pow(min(HS,1),-.6):1;}      // the same smoke in a lower cloud is denser
// ---- how much smoke lies between a point and a light
// One law for every light and every shadow: how much light the smoke stops per meter follows from how solid it looks to the camera. Sun, sky and lamps all use it, by day and by night,
// both for the smoke's shadow on itself and for its shadow on the world. ShadowStrength 1 = as measured, 0 = no smoke shadows at all, and the same factor for both.
// .44: most light that hits a smoke particle goes on nearly straight, so a shadow is lighter than the smoke is opaque.
float LSig(){return 4.2*Thick()*SmokeOpacity*.44*ShadowStrength;}
float Through(float tau){return lerp(exp(-tau),1/(1+.3*tau),.35);}   // light that comes out behind the smoke: the straight part, and the part that arrives by detours
float Conc(float c){c=Coeur(max(0,c-.0015));return c*(.6+.4*c);}
static const float HK=.20;
// Reaches zero before the blocks that are skipped and before the edge of the space that is computed, so it never ends in a straight cut.
float HazeConc(float3 w){float2 e=min(w.xy-BMin.xy,BMax.xy-w.xy);float a=max(0,HazeAt(w,TrailO).a*Hz.x-.0012);return min(a*a/(a+.002)*HK*smoothstep(0,3,min(min(e.x,e.y),(BMax.z-w.z)*1.5)),1);}
float4 BeamState(int b);float2 GlowSize(int b);float3 GlowIn(int b,float3 p);
float LampNear(float3 p){float d=99;[loop]for(int b=0;b<(int)Rk.z;b++){if(BeamP[b].w>3.5){if(BeamState(b).w>0){float3 q=GlowIn(b,p);d=min(d,length(float3(max(0,abs(q.xy)-GlowSize(b)),q.z*.5))+.5);}}else if(BeamP[b].w>.5&&Rk.y>5e-4)d=min(d,length(p-BeamP[b].xyz));}return d;}   // distance to the nearest lamp: light changes fast there
// Follows the line through the 50 cm grid and jumps over empty blocks.
float TauFar(float3 p,float3 d,float t,float far,float jit){float s=0;far=min(far,Fx.y);float3 r=float3(abs(d.x)<1e-4?1e-4:d.x,abs(d.y)<1e-4?1e-4:d.y,abs(d.z)<1e-4?1e-4:d.z);
 [loop]for(int i=0;i<40&&t<far&&s<9;i++){float3 q=p+r*t;if(any(q<BMin)||any(q>BMax))break;int3 b=BlockOf(q);float o=F1(SOcc,b);
  if(o<.2){float3 f=TrailO+float3((b.xy+float2(r.x>=0,r.y>=0))*8*TH,TZf((b.z+(r.z>=0?1:0))*8)),n=(f-q)/r;t+=max(.02,min(n.x,min(n.y,n.z))+.01);continue;}
  float st=min(.45+t*.05,1.4)*Dsp.w;q=p+r*(t+st*jit);s+=(o>.5?Conc(TrailSample(q,TrailO).x)*Layer(q).x:0)*st;s+=HazeConc(q)*st;t+=st;}
 return s*LSig();}
float TauNear(float3 p,float3 d){float s=0,t=0;[loop]for(int i=0;i<6;i++){float st=.14+i*.07;float3 q=p+d*(t+st*.5);s+=Conc(BaseDensity(q))*Layer(q).x*st;t+=st;}return s*LSig();}   // 1.9 m
// Sky that still reaches a place under a car or inside its wheel arch. Up to 4.1.1 the smoke there got as much as the smoke beside the car, and shone behind the dark sill with a hard, straight edge.
float UnderOne(float3 p,float3 at,float3 r_,float3 f_,float3 e){float3 d=p-at;if(d.z>0||dot(d.xy,d.xy)>dot(e.xy,e.xy)+1)return 1;float in_=min(e.x-abs(dot(d,r_)),e.y-abs(dot(d,f_)));if(in_<-1)return 1;
 float g=max(0,at.z-e.z*.55-p.z)+.15;return lerp(saturate(.1+.8*(1-in_/sqrt(in_*in_+g*g))),1,smoothstep(-.35*e.z,0,d.z));}
bool InCars(float3 p){const float3 a=float3(P[2].w,P[3].w,P[4].w)+.35;float3 q=p-P[1].xyz;if(abs(dot(q,P[2].xyz))<a.x&&abs(dot(q,P[3].xyz))<a.y)return true;[loop]for(int i=0;i<(int)TrafficCount;i++){q=p-Traffic[i*4].xyz;if(abs(dot(q,Traffic[i*4+1].xyz))<Traffic[i*4+1].w+.35&&abs(dot(q,Traffic[i*4+2].xyz))<Traffic[i*4+2].w+.35)return true;}return false;}
float UnderCar(float3 p){float k=UnderOne(p,P[1].xyz,P[2].xyz,P[3].xyz,float3(P[2].w,P[3].w,P[4].w));[loop]for(int i=0;i<(int)TrafficCount;i++)k=min(k,UnderOne(p,Traffic[i*4].xyz,Traffic[i*4+1].xyz,Traffic[i*4+2].xyz,float3(Traffic[i*4].w,Traffic[i*4+1].w,Traffic[i*4+2].w)));return k;}
// Smoke crossed towards the sun (x) and straight up (y). z: share of the sky that a car takes away.
[numthreads(8,8,8)]void Light(uint3 id:SV_DispatchThreadID){float3 q=VolO+(float3(id)+.5)*H*2;if(F1(SOccF,int3(id)/4)<.5){U4[id]=0;return;}
 float3 w=Down(q),sd=SunDir(),up=float3(0,0,1);float j=frac(Hash3(float3(id))+Image*.618034);float a=TauNear(w,up)+TauFar(w,up,1.89,40,j),b=a;if(sd.z<.99)b=TauNear(w,sd)+TauFar(w,sd,1.89,60,j);U4[id]=float4(b,a,1-UnderCar(w),1);}
// The same for the small box, on 12.5 cm cells: small folds shade each other.
#define NLN float3(64,64,24)
float TauSharp(float3 p,float3 d){float s=0,t=0;[loop]for(int i=0;i<12;i++){float st=.04+i*.02136;float3 q=p+d*(t+st*.5);s+=Conc(SharpDensity(q,BaseDensity(q)))*Layer(q).x*st;t+=st;}return s*LSig();}   // 1.9 m
[numthreads(8,8,8)]void LightN(uint3 id:SV_DispatchThreadID){float3 q=NearO.xyz+(float3(id)+.5)*NEXT/NLN;int3 b=int3(floor(q-VolO));if(any(b<0)||any(b>=int3(16,16,8))||F1(SOccF,b)<.5){U4[id]=0;return;}
 float3 w=Down(q),sd=SunDir(),up=float3(0,0,1);float j=frac(Hash3(float3(id))+Image*.618034);float a=TauSharp(w,up)+TauFar(w,up,1.89,40,j),c=a;if(sd.z<.99)c=TauSharp(w,sd)+TauFar(w,sd,1.89,60,j);U4[id]=float4(c,a,1-UnderCar(w),1);}
[numthreads(8,8,8)]void LightT(uint3 id:SV_DispatchThreadID){if(F1(SOcc,int3(id)/4)<.2){U4[id]=0;return;}float3 w=TrailO+float3((float2(id.xy)+.5)*2*TH,TZf(id.z*2+1)),sd=SunDir();
 float j=frac(Hash3(float3(id))+Image*.618034);float a=TauFar(w,float3(0,0,1),.1,40,j),b=sd.z<.99?TauFar(w,sd,.1,60,j):a;U4[id]=float4(b,a,1-UnderCar(w),1);}
float3 TauAt(float3 w){float3 q=Up(w);float wt=FineWeight(q,VolO);float3 f=0,g=0;if(wt>0)f=SLight.SampleLevel(L,(q-VolO)/EXT,0).xyz;if(wt<.999){float3 c=TCell(w,TrailO)*.5/HN;if(all(c>0)&&all(c<1))g=SLightT.SampleLevel(L,c,0).xyz;}f=lerp(g,f,wt);if(NearO.w>0){float k=NearWeight(q,NearO.xyz)*NearO.w;if(k>0)f=lerp(f,SLightN.SampleLevel(L,(q-NearO.xyz)/NEXT,0).xyz,k);}return f;}
float LightAt(float3 w){return exp(-TauAt(w).x);}
// Light bounces a lot in pale smoke: three softer and softer scatterings.
float3 Eclaire(float3 p,float dl,float3 sun){float t=max(LightAt(p),1e-4);if(GAME)t=lerp(t,1,NIGHT*.55);        // at night light comes from all around
 float d=t*.36+pow(t,.38)*.25+pow(t,.13)*.12;
 float ciel=lerp(.72,1,saturate((Up(p).z-SOL)/2.2));return float3(1,.985,.96)*(d*dl*sun)+float3(.235,.245,.26)*ciel*lerp(1,dl,.5);}
// ---- the sun map: for every spot of road, is it in the sun, and if not, how high up does the thing stand that shades it?
// Whatever darkens the road also darkens the air on the way down to it. So every shadow on the road stands in the smoke as a dark shaft, also when the post that throws it is behind the camera.

float HitOnScreen(float3 p,float3 d,float far){float z0=dot(p-P[5].xyz,P[8].xyz);[loop]for(int i=0;i<20;i++){float x=(i+.5)/20,t=far*x*sqrt(x);float3 v=p+d*t-P[5].xyz;float z=dot(v,P[8].xyz);if(z<.15)return -1;
  float2 uv=float2(.5+dot(v,P[6].xyz)/z*P[6].w,.5-dot(v,P[7].xyz)/z*P[7].w);if(any(uv<=0)||any(uv>=1))return -1;float b=z-SceneZ(uv);if(b>.05+z*.006&&b<.5+abs(z-z0)*1.2)return t;z0=z;}return -1;}
// The same, but the last thing in the way: under a roof the roof decides how high the shade reaches, not the post or the car below it.
float HitHighest(float3 p,float3 d,float far){float top=-1,z0=dot(p-P[5].xyz,P[8].xyz);[loop]for(int i=0;i<20;i++){float x=(i+.5)/20,t=far*x*sqrt(x);float3 v=p+d*t-P[5].xyz;float z=dot(v,P[8].xyz);if(z<.15)return top;
  float2 uv=float2(.5+dot(v,P[6].xyz)/z*P[6].w,.5-dot(v,P[7].xyz)/z*P[7].w);if(any(uv<=0)||any(uv>=1))return top;float b=z-SceneZ(uv);if(b>.05+z*.006&&b<.5+abs(z-z0)*1.2)top=t;z0=z;}return top;}
// How far the shade on the road reaches towards the sun. What stands on the ground cannot be further away than that, so it cannot be taller than that allows either.
// Without this, any dark spot on the road would send a shaft of shade up through all of the smoke. -1: too long to tell, a tall thing.
float ShadeRun(float2 id,float2 cr,float2 az){[loop]for(int i=0;i<14;i++){float s=2+i*1.6+i*i*.32,wd=max(2,s*.06);bool sun=true;[loop]for(int k=-1;k<2;k++){float2 q=round(az*s+float2(-az.y,az.x)*(wd*k));if(any(cr+q<0)||any(cr+q>=SMN))return -1;float4 m=U2[int2(fmod(id+q+SMN,SMN))];sun=sun&&m.y>.45&&m.x>.6;}if(sun)return s*SMC;}return -1;}
bool Split(out float l0,out float l1){float4 a=SAmb.Load(int4(13,0,0,0)),b=SAmb.Load(int4(12,0,0,0));l0=Lum(a.rgb);l1=Lum(b.rgb);return NIGHT<.6&&b.w>.5&&l1>l0*1.5;}
[numthreads(8,8,1)]void SunMap(uint3 id:SV_DispatchThreadID){float4 o=U2[id.xy];float2 c=Sm.xy+fmod(fmod(float2(id.xy)-Sm.xy,SMN)+SMN,SMN),pc=c-Sm.zw;if(Reset>.5||Sw.x>.5||any(pc<0)||any(pc>=SMN))o=0;   // x: in the sun 0-1, y: how sure (up to .45: worked out from the road around it), z: 1/height of a low thing that shades it, 0 = none, w: the same as x for the air above that low thing
 float l0,l1;float2 g=(c+.5)*SMC;float3 w=float3(g,GroundZ(g)),v=w-P[5].xyz;float z=dot(v,P[8].xyz);
 if(!Split(l0,l1)||SunSure()<=0){o.y=max(0,o.y-.02);U2[id.xy]=o;return;}
 float2 uv=z>.4?float2(.5+dot(v,P[6].xyz)/z*P[6].w,.5-dot(v,P[7].xyz)/z*P[7].w):-1;float sz=1e9;float4 sl=0;bool see=z>.4&&z<85&&all(w.xy>BMin.xy-30)&&all(w.xy<BMax.xy+30)&&all(uv>0)&&all(uv<1);
 bool return_=false;if(see){sz=SceneZ(uv);sl=SLit.Load(int3(uv*LowSize,0));see=sl.a>0&&abs(sl.a-sz)<=.04*sz+.1&&abs(WorldAt(uv,sz).z-w.z)<=.22&&abs(sz-z)<=.06*z+.2;
  // A damp spot says nothing about the sun. It is lit like the ground all around it, not only like the ground along the sun's direction: that drew each gap between two puddles out into a long stripe, and the stripes stood in the smoke as streaks.
  if(see&&Mirrors(sl.rgb,SAmb.Load(int4(13,0,0,0)).rgb)){if(o.y>.45)return_=true;else{float4 su=0;float sn=0;[loop]for(int i=0;i<12;i++){float an=i*2.39996+Image*.7,ra=3+27*sqrt((i+frac(Image*.618034))/12);float2 q=round(float2(cos(an),sin(an))*ra),cr=c-Sm.xy+q;if(any(cr<0)||any(cr>=SMN))continue;float4 m=U2[int2(fmod(float2(id.xy)+q+SMN,SMN))];if(m.y<=.45)continue;float k=1/(1+ra*.15);su+=m*k;sn+=k;}
    if(sn>0){su/=sn;o=lerp(o,float4(su.x,.45,su.z,su.w),o.y<.05?1:.2);o.y=.45;return_=true;}else see=false;}}}
 if(return_){U2[id.xy]=o;return;}
 // The road further along the sun's direction. A tall shadow runs on that way, also where a car hides the road or throws its own shadow on it.
 float2 az=normalize(SunDir().xy+float2(1e-5,0));float a=0,n=0,best=0,ca=0,cn=0;[loop]for(int i=0;i<8;i++){float st_=(i&1?-1:1)*(i<2?2:i<4?5:i<6?11:23);float2 q=round(az*st_+float2(-az.y,az.x)*(st_*.6*(frac(Hash3(float3(id.xy,i))+Image*.618034)-.5))),cr=c-Sm.xy+q;if(any(cr<0)||any(cr>=SMN))continue;float4 m=U2[int2(fmod(float2(id.xy)+q+SMN,SMN))];if(m.y<.05)continue;float k=m.y*m.y/(1+i*.3);a+=m.w*k;n+=k;best=max(best,m.y);if(m.z<.02&&m.y>.45){ca+=m.w*k;cn+=k;}}
 if(n>0)a/=n;if(cn>0)ca/=cn;   // ca: only from ground that was seen while nothing low stood in its sun
 if(!see){if(o.y<=.45&&n>0){float x=lerp(o.w,a,o.y<.05?1:.3);o=float4(x,min(.45,best*.985-.004),0,x);}U2[id.xy]=o;return;}
 float lit=smoothstep(.22,.72,(Lum(sl.rgb)-l0)/(l1-l0)),q=0,high=lit;
 if(lit<.75){float3 d=SunDir(),p=w+float3(0,0,.05);float h=max(CarHit(p,d,1.03),HitHighest(p,d,14));if(h<0)h=ShadeRun(float2(id.xy),c-Sm.xy,az)/max(length(d.xy),.1);if(h>0){q=1/(h*d.z+.2);
   float fa=ca*cn,fn=cn;float4 tall=0;[loop]for(int i=0;i<12;i++){float2 e=i<6?az:float2(-az.y,az.x),q2=round(e*((i&1?-1:1)*((i%6)<2?16:(i%6)<4?38:72))),cr=c-Sm.xy+q2;if(any(cr<0)||any(cr>=SMN))continue;float4 m=U2[int2(fmod(float2(id.xy)+q2+SMN,SMN))];if(m.y<=.45)continue;float k=.25/(1+(i%6)*.8);if(m.x>.6)tall.w+=k;else if(m.x<.4&&m.z<.28&&m.z<.5*q)tall.xyz+=float3(m.z,m.w,1)*k;if(m.z>=.02)continue;fa+=m.w*k;fn+=k;}   // out from under a wide car
   ca=fn>0?fa/fn:ca;cn=fn;high=cn>0?ca:o.y>.45?o.w:n>0?a:1;
   if(tall.z>tall.w){q=tall.x/tall.z;high=tall.y/tall.z;cn=0;}}}   // a car in the shade of a house: the house, not the car, says how high the shade reaches
   // (a car in the shade of a house does not mean that the sun shines above it)
 if(cn>0)high=lerp(high,ca,.35);
 // Is there sun above the thing that shades this spot? That is up to whatever is taller, and changes over meters, not from one 12 cm cell to the next. So it is taken from the ground all around; judged cell by cell, sun and shade alternated under a roof and stood in the smoke as upright streaks.
 if(q>0){float su=0,sn=0,zu=0,zn=0;[loop]for(int i=0;i<10;i++){float an=i*2.39996+Image*.7,ra=4+30*sqrt((i+frac(Image*.618034))/10);float2 q2=round(float2(cos(an),sin(an))*ra),cr=c-Sm.xy+q2;if(any(cr<0)||any(cr>=SMN))continue;float4 m=U2[int2(fmod(float2(id.xy)+q2+SMN,SMN))];if(m.y<=.45)continue;su+=m.w;sn++;if(m.x<.4&&m.z>.02){zu+=m.z;zn++;}}if(sn>0)high=lerp(high,su/sn,.9);if(zn>0)q=lerp(q,zu/zn,.7);}
 float k=o.y<=.45?1:o.z>.02&&q<=0?.5:.10;   // the car has moved on: this is the true state of the road, learned before it leaves the picture
 o=float4(lerp(o.x,lit,k),o.y<=.45?.5:min(1,o.y+.1),lerp(o.z,q,k),lerp(o.w,high,k));U2[id.xy]=o;}
// Sun that reaches p, 0-1. guess: for places whose shadow nobody can see.
float SunHere(float3 p,float guess){if(Sw.w<.5)return Fx.z>0?min(guess,1-(1-Lights(p).x)*Fx.z):guess;float3 d=SunDir();float t=max(0,p.z-GroundZ(p.xy))/max(d.z-dot(Gr.xy,d.xy),.05);float2 g=(p-d*t).xy/SMC;float v=guess;
 if(all(g>Sm.xy+1)&&all(g<Sm.xy+SMN-1)&&t<90){float h=t*d.z+.2,bl=max(1.2,t*.05),r=0,n=0;   // the edge of a shadow gets softer with the distance
  [loop]for(int i=0;i<9;i++){float2 o=i<1?0:float2(cos(i*2.4),sin(i*2.4))*bl*sqrt(i/8.);float4 m=SSun.Load(int3(int2(floor(g+o))&1023,0));float k=smoothstep(0,.4,m.y)+1e-3;r+=lerp(guess,lerp(m.w,min(m.x,m.w),m.z>.02?smoothstep(1.0,.65,m.z*h):0),smoothstep(0,.4,m.y))*k;n+=k;}
  v=r/n;}
 // The shade of houses, trees and cars, learned from the ground and kept in place, always counts. What is followed through the picture (Fx.z, Light Shafts) knows only
 // what the camera sees and changes when it turns.
 return Fx.z>0?min(v,1-(1-Lights(p).x)*Fx.z):v;}
// World Shade off: how much of the sun reaches this part of the air, without any edge. Taken from how bright the ground near it is, over some 6 m, and kept while the camera looks elsewhere.
// Under a roof or in the shade of a house that ground is dark, so the smoke there gets no sun. Only where nothing was ever seen the average of all road in view counts.
float SunWide(float3 p,float l0,float l1){float r=0,n=0,near_=0;[loop]for(int i=0;i<5;i++){float3 w=p+(i<1?0:3*float3(i==1?1:i==2?-1:0,i==3?1:i==4?-1:0,0)),c=(w-IrrO.xyz)/IH;c.z=clamp(c.z,.5,IN.z-.5);if(any(c<=0)||any(c>=IN))continue;float4 e=SIrr.SampleLevel(L,c/IN,0);float k=smoothstep(.01,.12,e.a)*(i<1?1.5:1);r+=smoothstep(.2,.7,(Lum(e.rgb)-l0)/(l1-l0))*k;n+=k;}
 return lerp(smoothstep(.15,.6,SAmb.Load(int4(15,0,0,0)).x)*.9,r/max(n,1e-4),smoothstep(.1,1,n));}
// The sun alone, in its own color, on a surface that faces it: road in the sun minus road in the shade.
float SunLight(out float3 e,out float3 shade){float3 s1=SAmb.Load(int4(12,0,0,0)).rgb;shade=SAmb.Load(int4(13,0,0,0)).rgb;float3 dz=max(0,s1-shade);float l1=Lum(s1);e=dz/max(SunDir().z,SunLeast());e*=min(1,5*l1/max(Lum(e),1e-6));// Shade is lit by the sky, so what the sun adds is always warmer than the shade. Damp spots that mirror the sky are bright too, but bluer: they are not in the sun.
 float warm=smoothstep(1.04,1.22,dz.r*max(shade.b,1e-9)/max(dz.b*shade.r,1e-12));return NIGHT<.6&&l1>Lum(shade)*1.3?smoothstep(.5,.85,SunSure())*warm*(1-NIGHT):0;}
// ---- light beams: flashlights and headlights that are switched on in the game. How bright they are, their color and exact direction are measured
// from the light they throw on the road and walls. A lamp that lights nothing in the picture gives nothing here either.
// SAmb 96+: strength color, certainty; 104+: which direction and width; 112+: tries, 6 for each lamp.
// Headlights: the game tells which are on and whole, but not how bright they are or in what color. Both are measured once for each car, low and high beam apart, and then remembered (256+).
// 240: what most headlights are like, for a car nobody has seen shine yet; 241: how bright the game's picture is by now, so what is remembered keeps fitting.
// BeamD of headlights, w: place in that memory + 1, below 0 the first time; how much of the beam is shown (0-1, softer with the distance); -; whose lamp.
bool Head(int b){return BeamP[b].w>1.5&&BeamP[b].w<2.5;}
int HeadSlot(int b){return 255+(int)(abs(BeamD[b*4].w)+.5);}
int BeamN(){return Rk.y>0&&GAME?(int)Rk.z:0;}
float3 BeamDir(int b,int i){return BeamD[b*4+i%3].xyz;}
float Cone(int b,float3 u,float3 d,int wide){if(BeamP[b].w>2.5)return 1;float a=dot(u,d);if(a<=.15)return 0;float3 r=normalize(cross(d,float3(0,0,1))),h=cross(r,d);float x=dot(u,r)/a,y=dot(u,h)/a;
 if(BeamP[b].w>1.5){float2 k=wide?float2(.30,.030):float2(.12,.008);return exp(-x*x/k.x-y*y/(k.y*(y<0?2.2:1)))+.035*exp(-x*x/.5-y*y/.07);}   // and the faint light every headlight spills around its beam
 float q=(x*x+y*y)/(wide?.110:.030);return .8*exp(-q*q)+.2*exp(-q*.35);}
float GlowRoad(int b,float3 p,float3 n);
float BeamAt(int b,float3 p,float3 n,float3 d,int wide){if(BeamP[b].w>3.5)return GlowRoad(b,p,n);float r=0;float3 side=BeamD[b*4+3].xyz;bool two=dot(side,side)>.01;[loop]for(int k=0;k<(two?2:1);k++){float3 v=p-BeamP[b].xyz-side*(two?(k?1:-1):0);float r2=dot(v,v),l=sqrt(max(r2,1e-6));if(l>60)continue;v/=l;r+=Cone(b,v,d,wide)/(r2+.15)*(dot(n,n)>.1?max(0,-dot(n,v)):1);}return r;}
bool Drawn(int b){return BeamP[b].w>3.5||Rk.y>5e-4;}   // beams switched off: they are only measured, so that Underglow does not take their light for its own
float4 BeamState(int b){float4 s=SAmb.Load(int4(96+b,0,0,0));if(BeamP[b].w<3.5)s.w*=BeamD[b*4+1].w;return s;}
int BeamPick(int b){return (int)(SAmb.Load(int4(104+b,0,0,0)).x+.5);}
float3 BeamSurf(int b,float3 p,float3 n){float4 st=BeamState(b);if(st.w<=0)return 0;int i=BeamPick(b);return st.rgb*st.w*BeamAt(b,p,n,BeamDir(b,i),i/3);}
// ---- underglow (kind 4): light tubes under a car. The game does not say whether a car has any, so nothing is assumed: the road beside the car is compared with
// the pattern only such tubes make, brightest under the edge of the car, fading outwards. Only a glow that is really there lights the smoke, in its own color and strength.
// BeamD: forward + half length, right + half width, (front wheels, rear wheels, height of the car's underside, how strong the car's shadow is), (strength, 0, 0, which car).
bool Glow(int b){return BeamP[b].w>3.5;}
float2 GlowSize(int b){return float2(BeamD[b*4+1].w,BeamD[b*4].w);}
float GlowGround(int b){return GroundZ(BeamP[b].xy);}
float GlowTube(int b){return min(.16,max(.05,BeamD[b*4+2].z-GlowGround(b)-.03));}   // height of the tubes above the road
float3 GlowIn(int b,float3 p){float3 v=p-BeamP[b].xyz;return float3(dot(v,BeamD[b*4+1].xyz),dot(v,BeamD[b*4].xyz),p.z-GroundZ(p.xy));}   // place as seen from the car: right, forward, above the road
// One straight tube along y from -h to h, d2: distance to its line, squared. All of its light at once, so it shows no separate spots.
float TubeAll(float y,float h,float d2){float d=sqrt(d2+.015);return (atan((y+h)/d)-atan((y-h)/d))/d;}
float TubeFlat(float y,float h,float d2){d2+=.015;return ((y+h)/sqrt(d2+(y+h)*(y+h))-(y-h)/sqrt(d2+(y-h)*(y-h)))/d2;}
// On the road: how bright it is there.
float GlowRoad(int b,float3 p,float3 n){float3 q=GlowIn(b,p);float2 s=GlowSize(b)*float2(.85,.92);float z=GlowTube(b),h=max(0,z-q.z),r=0;[loop]for(int i=0;i<4;i++){bool a=i<2;float o=i&1?1:-1,x=(a?q.x:q.y)-o*(a?s.x:s.y);r+=TubeFlat(a?q.y:q.x,a?s.y:s.x,x*x+h*h)*h;}return r*max(0,n.z);}
// Does the car itself stand between two places? The body, and the wheels where the light leaves at the sides.
float GlowSee(int b,float3 p,float3 s){float2 e=GlowSize(b);float lo=BeamD[b*4+2].z-GlowGround(b);float3 d=s-p;d=float3(abs(d.x)<1e-4?1e-4:d.x,abs(d.y)<1e-4?1e-4:d.y,abs(d.z)<1e-4?1e-4:d.z);
 float3 u=(float3(-e.x*.97,-e.y*.97,lo)-p)/d,v=(float3(e.x*.97,e.y*.97,lo+1.05)-p)/d,a=min(u,v),c=max(u,v);if(max(max(a.x,max(a.y,a.z)),0)<min(min(c.x,min(c.y,c.z)),1))return 0;
 float w=e.x*.93*(p.x<0?-1:1),t=(w-p.x)/d.x;if(t>0&&t<1){float2 q=p.yz+d.yz*t-float2(0,.33);float2 y=float2(q.x-BeamD[b*4+2].x,q.x-BeamD[b*4+2].y);if(min(y.x*y.x,y.y*y.y)+q.y*q.y<.115)return 0;}return 1;}
// How far the glow of a tube reaches, by the real distance to it (squared): as good as unchanged beside the car, half at 2 m, a hundredth at 4.2 m. Measured from
// each tube on its own, so the glow is round about the car and above it. Where the table below ends there is nothing left that could show its edge.
#define GLOW_FAR 4.4
float GlowFade(float d2){return max(0,(exp(-pow(d2/5.5,1.3))-.0059)/.9941);}
// The shadow the body throws into the smoke. Real tubes shine out under the sill, and above that line it is dark. The soft size of the tubes and the light the road throws back blurred it.
// Returns what is left of (light of the tubes, light from the road) here. Below the line, so all around the lower part of the car, nothing changes. Strength 1: usual, 2: stronger, below 1 it fades out.
float2 GlowShade(int b,float3 q){float S=BeamD[b*4+2].w,more=saturate(S-1);float2 e=GlowSize(b);float z=GlowTube(b),lo=BeamD[b*4+2].z-GlowGround(b),far=length(max(abs(q.xy)-e*float2(.85,.92),0)),line_=z+far*max(lo-z,.03)/(e.x*.12);
 float w=smoothstep(.05,lerp(.45,.25,more),q.z-line_)*saturate(S);return 1-w*lerp(float2(.8,.85),1,more);}
// Everything the tubes send to a place in the air: (light that arrives, smoke on the way, share the car lets through).
float3 GlowAir(int b,float3 q,float j){float2 e=GlowSize(b),s=e*float2(.85,.92);float z=GlowTube(b),whole=0,see=0,tau=0,S=saturate(BeamD[b*4+2].w),in_=(1-S)*(1-S),blur=2.6-.8*BeamD[b*4+2].w;float2 left=GlowShade(b,q);
 [loop]for(int i=0;i<4;i++){bool a=i<2;float o=i&1?1:-1,h=a?s.y:s.x,y=a?q.y:q.x,x=o*(a?s.x:s.y),dx=(a?q.x:q.y)-x,dz=q.z-z,v=0,c1=clamp(y,-h,h),off=y-c1,l=TubeAll(y,h,dx*dx+dz*dz)*GlowFade(dx*dx+dz*dz+off*off);
  [loop]for(int k=0;k<4;k++){float c=clamp(y+((k+j)/4-.5)*max(.8,blur*sqrt(dx*dx+dz*dz)),-h,h);float x1=x*(.93+.045*((k*2+1)%4+j)),z1=z*(.5+.18*(k+j));v+=GlowSee(b,q,a?float3(x1,c,z1):float3(c,x1,z1))*.25;}   // tubes and their holders have a size: soft edges
  // The lit road at the edge of the car throws a part of it back up. That is what reaches the smoke higher up, where the body hides the tubes.
  float g=o*((a?e.x:e.y)+.22),ex=(a?q.x:q.y)-g,zz=max(q.z,.02),m=TubeFlat(y,h,ex*ex+zz*zz+.05)*zz*.14*GlowFade(ex*ex+zz*zz+off*off),vm=GlowSee(b,q,a?float3(g,c1,.02):float3(c1,g,.02));
  float r=l*lerp(v,1,in_)*left.x+m*lerp(vm,1,in_)*left.y;whole+=l+m;see+=r;if(r>1e-4){float3 st=(a?float3(x,c1,z):float3(c1,x,z))-q;float n=0;[loop]for(int k2=0;k2<3;k2++){float3 c=q+st*((k2+j)/3),p=BeamP[b].xyz+BeamD[b*4+1].xyz*c.x+BeamD[b*4].xyz*c.y;p.z=GroundZ(p.xy)+max(c.z,.03);n+=Conc(BaseDensity(p))*Layer(p).x+HazeConc(p);}tau+=n/3*length(st)*r;}}
 return float3(see,see>0?min(tau/see*LSig(),20):0,see/max(whole,1e-6));}
// The table around the car: fine at its edge, where the light changes fast, wider further out. u: -1 to 1 across the table, x: place beside the middle of the car, e: half its size.
#define GLOW_OUT GLOW_FAR
#define GLOW_UP GLOW_FAR
#define GLOW_NEAR 1.9
float2 GlowIn1(float2 e){return e/(e+GLOW_NEAR);}   // share of the table for the ground under the car, so cells are as fine on both sides of its edge
float2 GlowTo(float2 u,float2 e){float2 a=abs(u),k=GlowIn1(e),t=saturate((a-k)/(1-k));return sign(u)*select(a<k,a/k*e,e+t*(GLOW_NEAR+t*(GLOW_OUT-GLOW_NEAR)));}
float2 GlowFrom(float2 x,float2 e){float2 a=abs(x),k=GlowIn1(e);const float B=GLOW_OUT-GLOW_NEAR;float2 o=max(0,a-e),t=(sqrt(GLOW_NEAR*GLOW_NEAR+4*B*o)-GLOW_NEAR)/(2*B);return sign(x)*select(a<e,a/e*k,k+t*(1-k));}
// From the table that BeamVol fills: (smoke on the way, share let through, light that arrives).
float4 GlowAt(int b,float3 p){float3 q=GlowIn(b,p);float2 e=GlowSize(b);if(any(abs(q.xy)>=e+GLOW_OUT)||q.z>=GLOW_UP)return 0;float2 t=clamp((GlowFrom(q.xy,e)*.5+.5)*63+.5,.5,63.5);float k=48*pow(saturate(q.z/GLOW_UP),1/1.6);
 return SBeam.SampleLevel(L,float3((b*64+t.x)/512,t.y/64,clamp(k,.5,47.5)/48),0);}
// Compares the road at both sides of the car with that pattern. The ends are left out: head and tail lights shine there, and the wheels stand in the way.
float4 GlowFit(int b,uint t0){float cnt=0,cap=max(Lum(Glob())*(NIGHT>.3?60:6),1e-6)*.4,n=0,sx=0,sxx=0,near=0;float3 sy=0,syy=0,sxy=0;float2 e=GlowSize(b);float front=BeamD[b*4+2].x-.42,back=BeamD[b*4+2].y+.42;if(front-back<.6){front=e.y*.4;back=-front;}   // between the wheels, which keep the light in
 [loop]for(int i=t0;i<640;i+=64){float x=((i/2%16)+Hash3(float3(i,Image,1)))/16,y=((i/32)+Hash3(float3(Image,i,2)))/20*2-1;float3 p=BeamP[b].xyz+BeamD[b*4+1].xyz*((e.x-.3+1.9*x*sqrt(x))*(i&1?1:-1))+BeamD[b*4].xyz*lerp(back,front,y*.5+.5);p.z=GroundZ(p.xy);
  float3 v=p-P[5].xyz;float z=dot(v,P[8].xyz);if(z<.3||z>45)continue;float2 uv=float2(.5+dot(v,P[6].xyz)/z*P[6].w,.5-dot(v,P[7].xyz)/z*P[7].w);if(any(uv<=0)||any(uv>=1))continue;uint2 px=uint2(uv*LowSize);float4 l=SLit.Load(int3(px,0));if(l.a<=0||abs(l.a-z)>.06+z*.03)continue;
  float3 w=WorldAt(LowUV(px),l.a);if(abs(w.z-GroundZ(w.xy))>.12)continue;float q=GlowRoad(b,w,float3(0,0,1)),wt=1/((.4+q)*(.4+q));near+=dot(w.xy-BeamP[b].xy,BeamD[b*4+1].xy)*(i&1?1:-1)<e.x+.15;
  cnt++;if(max(l.r,max(l.g,l.b))>cap)continue;/* cut off when it was measured (Lit): its true strength is unknown */n+=wt;sx+=q*wt;sxx+=q*q*wt;sy+=l.rgb*wt;syy+=l.rgb*l.rgb*wt;sxy+=q*l.rgb*wt;}
 float4 s0_=float4(cnt,n,sx,sxx),s1_=float4(sy,near),s2_=float4(syy,0),s3_=float4(sxy,0),s4_=0;FitSum(t0,s0_,s1_,s2_,s3_,s4_);if(t0>0)return 0;cnt=s0_.x;n=s0_.y;sx=s0_.z;sxx=s0_.w;sy=s1_.xyz;near=s1_.w;syy=s2_.xyz;sxy=s3_.xyz;
 if(cnt<40||near<8||n<=0)return float4(0,0,0,-1);   // that part of the road is not in the picture
 // Each color on its own: blue tubes under an orange street lamp hardly change the brightness, but all of the blue.
 float vx=max(sxx-sx*sx/n,1e-9);float3 vy=syy-sy*sy/n,cv=sxy-sx*sy/n,co=cv/sqrt(max(vx*vy,1e-20)),st=max(0,cv/vx),base=max(0,(sy-st*sx)/n);co=max(0,co)*smoothstep(.15,.6,st*sx/max(n*base,1e-9));return float4(st,max(co.r,max(co.g,co.b)));}
[numthreads(64,1,1)]void BeamFit(uint3 gid:SV_GroupID,uint3 tid:SV_GroupThreadID){int b=gid.x/8,i=gid.x%8;uint t0=tid.x;if(i>5)return;uint3 at=uint3(112+b*8+i,0,0);if(b>=BeamN()||BeamP[b].w<.5||Glow(b)&&i>0){if(t0==0)U4[at]=0;return;}
 if(Glow(b)){float4 f=GlowFit(b,t0);if(t0>0)return;bool same=abs(U4[uint3(104+b,0,0)].y-BeamD[b*4+3].w)<.5&&Reset<.5;if(f.w>=0)U4[at]=same?lerp(U4[at],f,.15):f;else if(!same)U4[at]=0;return;}
 float3 d=BeamDir(b,i),c0=BeamP[b].xyz,k0=BeamState(b).rgb;float3 r=normalize(cross(d,float3(0,0,1))),h=cross(r,d);float2 ext=BeamP[b].w>1.5?float2(1.5,.45):(i/3?.95:.55);bool omni=BeamP[b].w>2.5;if(omni&&i>0){if(t0==0)U4[at]=0;return;}float n=0,cnt=0,sx=0,sxx=0,in1=0,seen=0,due=0;float3 sy=0,syy=0,sxy=0;float4 mem=U4[uint3(240,0,0)];/* headlights measured before: color and strength, direction + 1 */mem.rgb*=max(U4[uint3(241,0,0)].x,1e-3);
 // Looks only in and just around the beam: the bright spot against the ring around it. Points are taken evenly over the beam, then found in the picture.
 [loop]for(int xy=t0;xy<1560;xy+=64){int x=xy%52,y=xy/52;float2 uv=(float2(x,y)+float2(Hash3(float3(x,y,Image)),Hash3(float3(y,Image,x))))/float2(52,30);float4 l=SLit.Load(int3(uv*LowSize,0));if(l.a<=0||l.a>60)continue;
  float3 w=WorldAt(uv,l.a),v=w-c0;float r1=length(v),a=dot(v,d);if(r1>32||!omni&&(a<.4||any(abs(float2(dot(v,r),dot(v,h)))>ext*a)))continue;float3 nn=DepthNormal(uv,l.a);float q=BeamAt(b,w,nn,d,i/3),fc=max(0,-dot(nn,v/r1));if(fc<.02)continue;if(q>1e-4&&Lit1(w+nn*.05,-v/r1,r1-.6,.5)<.5)continue;
  float wt=min(r1*r1,150)/fc;wt=min(wt,600)*.02;float3 e=l.rgb;cnt++;n+=wt;sx+=q*wt;sxx+=q*q*wt;sy+=e*wt;syy+=e*e*wt;sxy+=q*e*wt;if(q>.25*fc/(r1*r1+.15)){in1++;seen+=Lum(e);due+=q*Lum(mem.rgb);}}   // evened out for distance and slant, so near and far count alike
 {float4 a=float4(n,cnt,sx,sxx),b1=float4(sy,in1),c=float4(syy,seen),d1=float4(sxy,due),e1=0;FitSum(t0,a,b1,c,d1,e1);if(t0>0)return;n=a.x;cnt=a.y;sx=a.z;sxx=a.w;sy=b1.xyz;in1=b1.w;syy=c.xyz;seen=c.w;sxy=d1.xyz;due=d1.w;}
 if(Reset<.5&&Lum(k0)>0&&U4[at].w>.5&&in1<8)return;   // its light falls where the camera cannot see it, so nothing can be learned now: keep what was measured
 // Headlights whose light on the road cannot be told apart, or falls outside the picture (w -1). The game says they are on, so they count as strong as those
 // measured before, unless the road they would have to light stays dark.
 float4 o=0;bool open=BeamP[b].w>1.5&&BeamP[b].w<2.5&&i<3&&mem.w>.5&&(in1<8||seen>.35*due);if(cnt>24&&in1>=8&&(omni||cnt-in1>=8)){float vx=max(sxx-sx*sx/n,1e-12);float3 cv=sxy-sx*sy/n,vy=syy-sy*sy/n,st=max(0,cv/vx),base=max(0,(sy-st*sx)/n);
  if(Head(b)){float3 co=max(0,cv/sqrt(max(vx*vy,1e-20)))*smoothstep(.04,.25,st*sx/max(n*base,1e-9));o=float4(st,max(co.r,max(co.g,co.b)));}   // each color on its own: a blue beam under an orange street lamp hardly changes the brightness
  else{const float3 lw=float3(.2126,.7152,.0722);/* the spread of the brightness as a whole is not in these sums; the three colors of a white lamp move together */float3 co3=cv/sqrt(max(vx*vy,1e-20));float co=dot(co3,lw*sqrt(max(vy,0)))/max(dot(lw,sqrt(max(vy,0))),1e-12);co*=smoothstep(.04,.25,Lum(st)*sx/max(n*Lum(base),1e-9));o=float4(st,max(0,co));}}
 if(open&&o.w<.5){U4[at]=float4(0,0,0,-1);return;}U4[at]=lerp(U4[at],o,Reset>.5||U4[at].w<0?1:.15);}
// Smoke between each lamp and the places in its beam (x), and whether something solid stands in the way (y). One tile of 64 x 64 directions for each lamp, 48 steps outwards.
float2 Oct(float3 v){v/=abs(v.x)+abs(v.y)+abs(v.z);float2 q=v.xy;if(v.z<0)q=(1-abs(v.yx))*float2(v.x<0?-1:1,v.y<0?-1:1);return q;}
float3 UnOct(float2 q){float3 v=float3(q,1-abs(q.x)-abs(q.y));if(v.z<0)v.xy=(1-abs(v.yx))*float2(v.x<0?-1:1,v.y<0?-1:1);return normalize(v);}
float2 BeamExt(int b){return BeamP[b].w>1.5?float2(1.3,.55):.85;}
float BeamR(float k){return 40*pow(k/48,1.8);}
[numthreads(8,8,1)]void BeamVol(uint3 id:SV_DispatchThreadID){int b=id.x/64;float4 st=b<BeamN()&&Drawn(b)?BeamState(b):0;if(st.w<=0){U4[uint3(id.xy,0)]=0;return;}
 if(Glow(b)){float2 g=GlowTo(float2(id.x%64,id.y)/63*2-1,GlowSize(b));float jt=Hash3(float3(id.xy,Image));
  // The table rides along with the car and changes slowly, so a third of it at a time is enough.
  [loop]for(int k=(int)fmod(Image,3);k<48;k+=3){uint3 at=uint3(id.xy,k);float4 v=float4(GlowAir(b,float3(g,GLOW_UP*pow((k+.5)/48,1.6)),jt).yzx,1);U4[at]=lerp(U4[at],v,st.w<.2?1:.5);}return;}
 bool fresh=U4[uint3(id.xy,0)].w<.5||SAmb.Load(int4(96+b,0,0,0)).w<.1,known=false;int pick=BeamPick(b);float3 d=BeamDir(b,pick),r=normalize(cross(d,float3(0,0,1))),h=cross(r,d);
 float2 g=float2(id.x%64,id.y)/63*2-1,q=g*BeamExt(b);float3 u=normalize(d+r*q.x+h*q.y),o=BeamP[b].xyz;if(BeamP[b].w>2.5)u=UnOct(g);float t=0,s=0,j=Hash3(float3(Image,b,5)),vis=1,z0=dot(o-P[5].xyz,P[8].xyz);
 [loop]for(int k=0;k<48;k++){float t1=BeamR(k+1),m=lerp(t,t1,.5+.4*(j-.5));float3 p=o+u*m;s+=(Conc(BaseDensity(p))*Layer(p).x+HazeConc(p))*(t1-t)*LSig();
  // Along the beam in steps of 30 cm at most: once something stands in the way, it stays dark behind it.
  if(vis>0){int n=(int)ceil((t1-t)/.3);[loop]for(int i=0;i<n;i++){float3 v=o+u*lerp(t,t1,(i+j)/n)-P[5].xyz;float z=dot(v,P[8].xyz),za=z0;z0=z;if(z<.15||lerp(t,t1,(i+j)/n)<.7)continue;float2 uv=float2(.5+dot(v,P[6].xyz)/z*P[6].w,.5-dot(v,P[7].xyz)/z*P[7].w);if(any(uv<=0)||any(uv>=1))continue;known=true;
   float q=z-SceneZ(uv);if(q>.05+z*.006&&q<.5+abs(z-za)*1.2){vis=0;break;}}}float4 was=U4[uint3(id.xy,k)];U4[uint3(id.xy,k)]=float4(fresh?min(s,20):lerp(was.x,min(s,20),.35),fresh?vis:known?lerp(was.y,vis,.25):lerp(was.y,1,.004),0,1);t=t1;}}
float2 BeamTau(int b,float3 p,float3 d){if(Glow(b))return GlowAt(b,p).xy;float3 v=p-BeamP[b].xyz,r=normalize(cross(d,float3(0,0,1))),h=cross(r,d);bool omni=BeamP[b].w>2.5;float a=dot(v,d);if(a<=.01&&!omni)return float2(0,0);float2 q=omni?Oct(v):float2(dot(v,r),dot(v,h))/a/BeamExt(b);if(!omni&&any(abs(q)>=1))return float2(0,1);
 float2 t=clamp((q*.5+.5)*63+.5,.5,63.5);float k=48*pow(saturate(length(v)/40),1/1.8);return SBeam.SampleLevel(L,float3((b*64+t.x)/512,t.y/64,(k-.5)/48),0).xy;}
float3 Beams(float3 p,float3 eye,float body){float3 r=0;[loop]for(int b=0;b<BeamN();b++){float4 st=BeamState(b);if(st.w<=0||!Drawn(b))continue;
  if(Glow(b)){float4 g=GlowAt(b,p);if(g.z<1e-4)continue;float3 q=GlowIn(b,p);float2 c=clamp(q.xy,-GlowSize(b),GlowSize(b)),o=q.xy-c;float3 v=normalize(BeamD[b*4+1].xyz*o.x+BeamD[b*4].xyz*o.y+float3(0,0,max(.05,q.z)));r+=st.rgb*(st.w*g.z*Scatter(g.x,dot(v,eye),body)*BeamD[b*4+3].x);continue;}
  int i=BeamPick(b);float3 d=BeamDir(b,i);float e=BeamAt(b,p,0,d,i/3);if(e<1e-5)continue;
  float2 t=BeamTau(b,p,d);float3 v=normalize(p-BeamP[b].xyz);r+=st.rgb*(st.w*e*t.y*Scatter(t.x,dot(v,eye),body)*Rk.y);}return r;}
// All light that smoke at p sends to the camera: sun, sky and lamps of the game, each from where it really comes, each dimmed by the smoke in between.
// shape: hollows and crests of the billow, body: how solid the smoke is here, more: smoke crossed in the last bit towards the light.
float3 Shine(float3 p,float dl,float3 amb,float body,float more){
 if(!GAME)return Eclaire(p,dl,1)*amb;
 float3 wl=WorldLight(p),eye=ToEye(p),es,s0,r=0,sky=wl;float3 tau=TauAt(p);tau.x+=more;tau.y+=more*.6;float ks=SunLight(es,s0),lit=0,crest=lerp(1,dl*1.4,.5);
 if(ks>.01){float l0=Lum(s0),l1=max(Lum(SAmb.Load(int4(12,0,0,0)).rgb),l0*1.05+1e-6),open=Sw.w<.5?SunWide(p,l0,l1):saturate(max(smoothstep(.2,.7,(Lum(wl)-l0)/(l1-l0)),smoothstep(.15,.6,SAmb.Load(int4(15,0,0,0)).x)*.9));
  lit=ks*SunHere(p,open);r+=es*(lit*Scatter(tau.x,dot(-SunDir(),eye),body))*crest;
  sky=lerp(wl,s0*min(1.15,Lum(wl)/max(l0,1e-6)),ks);/* the color of the shade, not that of the sun */}
 // The sky and everything around: from above through the smoke, a little from the sides, a little back up from the road.
 float m=saturate(body+Hz.w*.35),a=.22+.12*m+(.36+.14*m)/(1+.17*tau.y);
 sky*=1-tau.z;r+=sky*a*lerp(1,dl*1.4,.6);
 // Smoke scatters the light it gets, it cannot add any: however many layers there are, it stays below white paper lying in the same light. w: highest share of that.
 if(LayLow.w<1.5){float x=Lum(r)/max(LayHigh.w*1.12*lerp(1,dl,.75)*(Lum(sky)+max(0,Lum(es)*lit)),1e-7);r*=pow(1+x*x*x,-1/3.);}
 r+=Beams(p,eye,body)*crest;
 return r*IrrPrev.w*SmokeBrightness;}
// The smoke's shadow: how much light the smoke takes away from what the camera sees. Only from the part of the light that really comes through it.
[numthreads(8,8,1)]void Cast(uint3 id:SV_DispatchThreadID){if(any(float2(id.xy)>=LowSize))return;U2[id.xy]=1;float4 l=SLit.Load(int3(id.xy,0));l.a=abs(l.a);if(!GAME||Rk.x<=0||l.a<=0||l.a>140)return;
 float2 uv=LowUV(id.xy);float3 w=WorldAt(uv,l.a),n=DepthNormal(uv,l.a);if(abs(w.z-GroundZ(w.xy))<.15&&n.z>.8)n=normalize(float3(-Gr.xy,1));   // on the road: the measured slope, the depth alone is too coarse for a low sun
 float3 p=w+n*.12,e=max(l.rgb,1e-7),es,s0,f=1,rest=1;float j=Jit(id.xy),ks=SunLight(es,s0);
 if(ks>.01){float3 d=SunDir();{float3 q=saturate((e-s0)/e)*(ks*smoothstep(0,.05,dot(n,d)));rest-=q;f-=q*(1-Through(TauFar(p,d,.05,90,j)));}}
 [loop]for(int b=0;b<BeamN();b++){float4 st=BeamState(b);if(st.w<=0||!Drawn(b))continue;float3 q=BeamSurf(b,w,n);const float part=Lum(q)/max(Lum(e),1e-9);if(part<.01)continue;q*=smoothstep(.01,.04,part);
  if(Glow(b)){const float3 g=GlowIn(b,p);const float2 o=max(0,abs(g.xy)-GlowSize(b));q*=GlowFade(dot(o,o)+g.z*g.z);if(Lum(q)<=0)continue;}   // falls off with the real distance like the glow itself. Up to 4.0 the shadow on the road stopped where its table ends, 4.4 m from the car: a box
  float2 t=BeamTau(b,p,BeamDir(b,BeamPick(b)));q=saturate(q/e);rest-=q;f-=q*(1-Through(t.x))*t.y;}
 // Whatever is left comes from the sky and from all around. Smoke overhead covers less than half of that.
 // It is gone 3 m inside the edge of the space that is computed; the smoke itself never comes that near to it.
 {const float2 o=min(p.xy-BMin.xy,BMax.xy-p.xy);const float in_=smoothstep(0,3,min(o.x,o.y))*smoothstep(-1,0,min(p.z-BMin.z,BMax.z-p.z));if(in_>0)f-=saturate(rest)*.42*in_*(1-Through(TauFar(float3(p.xy,max(p.z,BMin.z+.01)),float3(0,0,1),.05,20,j)));}
 U2[id.xy]=float4(clamp(f,.02,1),1);}
// ------------------------------------------------------------------ image
// Scene light measured on surfaces near the smoke, steady over time.
#define NT 128
groupshared float4 GA[7*NT];groupshared int GC[32],GS[32];groupshared float4 GP[4];
#define ALL AllMemoryBarrierWithGroupSync()
float4 Total(int k){float4 v=0;[loop]for(int i=0;i<NT;i++)v+=GA[k*NT+i];return v;}
[numthreads(NT,1,1)]void Ambient(uint3 tid:SV_GroupThreadID){int T=tid.x;uint3 id=0;if(T<32){GC[T]=0;GS[T]=0;}
 float3 a=0,g=0;float s=0;float3 at=P[1].xyz;
 [loop]for(int n0=T;n0<2304;n0+=NT){int x=n0%64,y=n0/64;float2 uv=(float2(x,y)+.5)/float2(64,36);
  float z=SceneZ(uv);if(z>400)continue;float3 w=P[5].xyz+RayDir(uv)*z,d=w-at;float wt=exp(-dot(d,d)/450)+.004;
  float3 c=clamp(SScene.Load(int3(uv*FullSize,0)).rgb,0,60000);if(any(isnan(c)))c=0;a+=c*wt;g+=log(c+1e-5)*wt;s+=wt;}
 GA[T]=float4(a,s);GA[NT+T]=float4(g,0);ALL;
 if(T==0){float4 t0=Total(0);a=t0.xyz;s=t0.w;g=Total(1).xyz;
 float3 r=0;if(s>0)r=lerp(exp(g/s),min(a/s,exp(g/s)*4),.45);
 float lu=dot(r,float3(.2126,.7152,.0722));r=lerp(lu.xxx,r,TintSuivi);
 float4 o=U4[id];U4[id]=float4(o.w<.5?r:lerp(o.rgb,r,AmbK),1);
 GP[0]=o;}
 if(!GAME)return;
 if(T==0){float4 o=GP[0];float4 nrm=U4[uint3(5,0,0)];
  {float4 b=U4[uint3(14,0,0)];if(b.w<=0)b=float4(LightDir,.001);float4 z0=U4[uint3(16,0,0)];if(NIGHT>.6)b=float4(LightDir,.001);else if(fmod(Image,4)<.5){int bi=0;float bs=z0.x;[loop]for(int i=1;i<64;i++){float4 q=U4[uint3(16+i,0,0)];if(q.y>.5&&q.x>bs+.02){bs=q.x;bi=i;}}
   if(bi>0&&bs>.2){float3 d=SunTry(bi,b,nrm);b.xyz=normalize(lerp(b.xyz,d,b.w<.3||bs>z0.x+.25?1:.25));}
   if(bs>.02&&(z0.y>.5||bi>0))b.w=max(.001,lerp(b.w,max(z0.x,bi>0?bs*.9:0),min(1,AmbK*3)));}U4[uint3(14,0,0)]=b;}
 float4 s12=U4[uint3(12,0,0)],s13=U4[uint3(13,0,0)];float split=Lum(s12.rgb)>Lum(s13.rgb)*1.5&&o.w>.5?.5*(Lum(s12.rgb)+Lum(s13.rgb)):0;   // halfway between sun and shade, once both are known
 GP[1]=float4(split,max(Lum(U4[uint3(1,0,0)].rgb),1e-7),0,0);}
 ALL;
 float4 o=GP[0];float split=GP[1].x;
 {   // where the line between sun and shade lies: the split that leaves the two most even groups (Otsu), on the evened-out light of the road
  float lm=GP[1].y;
  [loop]for(int n1=T;n1<2304;n1+=NT){int x=n1%64,y=n1/64;float2 uv=(float2(x,y)+frac(float2(.3,.7)+Image*float2(.754878,.569840)))/float2(64,36);float4 ev=SLit.Load(int3(uv*LowSize,0));if(ev.a<=0||ev.a>90)continue;float3 w=WorldAt(uv,ev.a);if(abs(w.z-GroundZ(w.xy))>.25||Mirrors(ev.rgb,U4[uint3(13,0,0)].rgb))continue;
   float g=log2(max(Lum(ev.rgb),1e-9)/lm);int k=clamp((int)((g+4)*4),0,31);InterlockedAdd(GC[k],1);InterlockedAdd(GS[k],(int)(clamp(g,-60,60)*4096));}
  ALL;
  if(T==0){float hc[32],hs[32],nt=0,st=0;{for(int k=0;k<32;k++){hc[k]=GC[k];hs[k]=GS[k]/4096.;nt+=hc[k];st+=hs[k];}}
  float bv=0,bt=0,c0=0,s0=0;for(int k=0;k<31;k++){c0+=hc[k];s0+=hs[k];if(c0<nt*.01||nt-c0<nt*.01)continue;float d=s0/c0-(st-s0)/(nt-c0),v=c0*(nt-c0)*d*d;if(v>bv){bv=v;bt=.5*(s0/c0+(st-s0)/(nt-c0));}}
  if(nt>40&&bv>0){float tv=lm*exp2(bt);float4 q=U4[uint3(8,0,0)];U4[uint3(8,0,0)]=float4(o.w<.5||q.w<.5?tv:lerp(q.x,tv,AmbK),0,0,1);}
  GP[2]=float4(U4[uint3(1,0,0)].rgb,U4[uint3(8,0,0)].x);}
 }
 ALL;
 // light received around the smoke, and how normals are stored
 float3 sunS=0,shaS=0;float sunN=0,shaN=0,nearS=0,nearA=0;float4 gc=0;
 float cut=GP[2].w;
 float3 e0=GP[2].rgb,sum=0;float cap=o.w<.5?1e9:max(Lum(e0)*12,1e-6),sw=0;float4 agree=0;float nn=0,gm=0,gw=0;float3 gc3=0;
 [loop]for(int n2=T;n2<2304;n2+=NT){int x=n2%64,y=n2/64;float2 uv=(float2(x,y)+frac(float2(.5,.5)+Image*float2(.754878,.569840)))/float2(64,36);
  float z=SceneZ(uv);if(z>150)continue;float3 w=WorldAt(uv,z),d=w-at;int2 px=clamp(int2(uv*FullSize),0,int2(FullSize)-1);float hg=w.z-GroundZ(w.xy);float3 e;
  if(Dust.w>0&&Gd.x>.5&&abs(hg)<.12){float2 d2=w.xy-P[12].xy,d3=w.xy-P[13].xy;float n2=min(dot(d2,d2),dot(d3,d3));if(n2<9){float3 al=saturate(SAlb.Load(int3(px,0)).rgb);if(Lum(al)>.015)gc+=float4(al,1)*exp(-n2/3);}}
  if(!Received(px,e)||!Source(w,px))continue;
  float l=Lum(e);float4 ev=SLit.Load(int3(uv*LowSize,0));
  if(ev.a>0&&Mirrors(ev.rgb,U4[uint3(13,0,0)].rgb))continue;
  if(abs(hg)<.25&&ev.a>0&&abs(ev.a-z)<.1*z){float l=Lum(ev.rgb);float3 e=ev.rgb;   // evened out over a patch: sorting single grainy pixels into sun and shade would make the sun too bright and the shade as well
   if(l>cut){float4 s0=U4[uint3(12,0,0)];float q=l/max(1.25*Lum(s0.rgb),1e-7);q*=q;float ws=s0.w>.5?max(.03,1/(1+q*q*q)):1;sunS+=e*ws;sunN+=ws;}/* wet spots in the sun mirror the sky on top of it: what stands out brighter than the rest of the sunny road counts little */else{shaS+=e;shaN++;}float wn=exp(-dot(d,d)/200)*z*z;nearA+=wn;if(split>0&&l>split)nearS+=wn;}float3 ec=e*min(1,cap/max(l,1e-6));float wt=exp(-dot(d,d)/300)+.002;sum+=ec*wt;sw+=wt;gm+=log(max(l,1e-8))*min(1,wt*4);gw+=min(1,wt*4);gc3+=e/max(l,1e-8)*min(1,wt*4);
  if(Gd.z>.5&&((x+y)&3)==0){float3 n=DepthNormal(uv,z);
   for(int m=0;m<4;m++)agree[m]+=dot(GuideNormal(px,m),n);nn++;}}
 GA[T]=float4(sunS,sunN);GA[NT+T]=float4(shaS,shaN);GA[2*NT+T]=float4(nearS,nearA,sw,nn);GA[3*NT+T]=gc;GA[4*NT+T]=float4(sum,gm);GA[5*NT+T]=agree;GA[6*NT+T]=float4(gc3,gw);ALL;
 if(T==0){float4 t=Total(0);sunS=t.xyz;sunN=t.w;t=Total(1);shaS=t.xyz;shaN=t.w;t=Total(2);nearS=t.x;nearA=t.y;sw=t.z;nn=t.w;gc=Total(3);t=Total(4);sum=t.xyz;gm=t.w;agree=Total(5);t=Total(6);gc3=t.xyz;gw=t.w;float4 gold=U4[uint3(80,0,0)];
 float3 e1=sw>0?sum/sw:e0;e1=o.w<.5?e1:lerp(e0,e1,AmbK);U4[uint3(1,0,0)]=float4(e1,1);if(gw>0){float3 dm=gc3/gw*exp(gm/gw);float4 dp=U4[uint3(2,0,0)];U4[uint3(2,0,0)]=float4(dp.a<.5||o.w<.5?dm:lerp(dp.rgb,dm,AmbK),1);}if(gc.a>1.5)gold=gold.a<.05?float4(gc.rgb/gc.a,.3):lerp(gold,float4(gc.rgb/gc.a,1),min(1,AmbK*2));else gold.a=max(0,gold.a-.01);U4[uint3(80,0,0)]=gold;
 {
  float4 s1=U4[uint3(12,0,0)],h1=U4[uint3(13,0,0)];if(sunN>8)s1=s1.w<.5||o.w<.5?float4(sunS/sunN,1):lerp(s1,float4(sunS/sunN,1),AmbK);if(shaN>8)h1=h1.w<.5||o.w<.5?float4(shaS/shaN,1):lerp(h1,float4(shaS/shaN,1),AmbK);
  if(s1.w<.5)s1=float4(e0,0);if(h1.w<.5)h1=float4(e0,0);U4[uint3(12,0,0)]=s1;U4[uint3(13,0,0)]=h1;}
 {float4 nb=U4[uint3(15,0,0)];if(nearA>1e-3&&split>0){float f=nearS/nearA;nb=float4(nb.a<.5?f:lerp(nb.x,f,AmbK),0,0,1);}U4[uint3(15,0,0)]=nb;}   // share of the road around the car that is in the sun
 const float dt_=SimDelta;bool led=false;[loop]for(int bb=0;bb<8;bb++){float4 st=U4[uint3(96+bb,0,0)];int old=(int)(U4[uint3(104+bb,0,0)].x+.5),bi=old;float bs=U4[uint3(112+bb*8+old,0,0)].w;[loop]for(int i=0;i<6;i++){float v=U4[uint3(112+bb*8+i,0,0)].w;if(v>bs+(U4[uint3(104+bb,0,0)].z>.5?.12:.05)){bs=v;bi=i;}}
  const bool here=bb<BeamN()&&BeamP[bb].w>.5,head=here&&Head(bb);const float who=here?BeamD[bb*4+3].w:0;if(abs(U4[uint3(104+bb,0,0)].y-who)>.5)st=0;
  float4 t=U4[uint3(112+bb*8+bi,0,0)];float ok=here?(Glow(bb)?smoothstep(.60,.74,t.w):smoothstep(.50,.64,t.w))*(Glow(bb)?1:smoothstep(.60,.76,min(t.r,min(t.g,t.b))/max(max(t.r,max(t.g,t.b)),1e-9))):0;
  /* flashlights are white. Underglow and headlights may have any color */
  if(head){int at=HeadSlot(bb);float4 M=U4[uint3(at,0,0)],mem=U4[uint3(240,0,0)];float G=U4[uint3(241,0,0)].x;if(o.w<.5||BeamD[bb*4].w<0||NIGHT<.3)M=0;if(o.w<.5||NIGHT<.3){mem=0;G=0;}if(G<=0)G=1;
   int mb=(int)floor(M.w);float sure=M.w-mb;bs=-1;[loop]for(int i=0;i<6;i++){float v=U4[uint3(112+bb*8+i,0,0)].w+(i==mb&&sure>0?.05:0);if(v>bs){bs=v;bi=i;}}float proven=U4[uint3(241,0,0)].y;if(NIGHT<.3||o.w<.5)proven=0;
   // The shape: a poor view of the road proves none. Then it is the one that fitted well on another car, and a shape once chosen only gives way to a clearly better one.
   {float vb=U4[uint3(112+bb*8+mb,0,0)].w;const int usual_=proven>.5?(int)(proven-.5):-1;if(sure>.5&&!(vb>=0&&bs>.85&&bs>vb+.2))bi=mb;float now_=U4[uint3(112+bb*8+bi,0,0)].w;if(now_>.8){if(!led){proven=1+bi;led=true;/* what is known of headlights in general follows the first car that shows its beam well */if(sure>=.9&&mem.w>.5&&Lum(M.rgb)>0)mem=float4(lerp(mem.rgb,Lum(M.rgb)*mem.rgb/max(Lum(mem.rgb),1e-9),.03),proven);}}else if(usual_>=0&&(sure<=.5||vb<.6)&&now_<.6){const float vu=U4[uint3(112+bb*8+usual_,0,0)].w;if(vu>.3||sure>.5)bi=usual_;}}
   t=U4[uint3(112+bb*8+bi,0,0)];
   // The more colorful, the longer it has to match: a red glow on the road may also come from tail lights passing by.
   float mx=max(t.r,max(t.g,t.b)),white=smoothstep(.3,.7,min(t.r,min(t.g,t.b))/max(mx,1e-9)),need=lerp(.32,.50,white);ok=smoothstep(need,need+.14,t.w);bool dark=true;[loop]for(int i2=0;i2<3;i2++)dark=dark&&U4[uint3(112+bb*8+i2,0,0)].w>=0;
   if(NIGHT<.3){}   // by day only what is seen right now counts, as the light of the sun is far stronger
   else{if(ok>.5&&mx>0){if(sure<.9){M.rgb=sure<=0?t.rgb/G:lerp(M.rgb,t.rgb/G,max(.02,1/(1+sure/lerp(.008,.02,white))));sure=min(.95,sure+lerp(.008,.02,white)*ok);if(sure>=.9||mem.w<.5)mem=mem.w<.5?float4(M.rgb,1+bi):float4(lerp(mem.rgb,Lum(M.rgb)*normalize(mem.rgb)/max(Lum(normalize(mem.rgb)),1e-4),.2),mem.w);}
      else G=clamp(G*lerp(1,clamp(Lum(t.rgb)/max(Lum(M.rgb)*G,1e-9),.5,2),.015),1e-4,1e4);}   // known by now: it stays as it is, only the brightness of the whole picture is followed
     M.w=bi+sure;float3 usual=mem.rgb/max(Lum(mem.rgb),1e-9)*Lum(mem.rgb);float own=smoothstep(.1,.5,sure);t.rgb=lerp(mem.w>.5?usual:M.rgb,M.rgb,mem.w>.5?own:1)*G;
     ok=sure>.1||mem.w>.5&&!dark?1:0;if(sure<=.1&&mem.w>.5)bi=(int)((proven>.5?proven:mem.w)-.5);}   // on, but its road stays dark: nothing to show
   U4[uint3(at,0,0)]=M;U4[uint3(240,0,0)]=mem;U4[uint3(241,0,0)]=float4(G,proven,0,1);}
  // How sure this is only decides whether the lamp counts, never how bright it is: up to 4.0 the smoke pulsed with every doubt. Recognized it stays on (z) until the game says it is off or broken (here),
  // or until its light is clearly gone from the road for a tenth of a second (w), as with neon tubes, which the game says nothing about.
  float4 pk=U4[uint3(104+bb,0,0)];float on_=pk.z,gone=pk.w;if(o.w<.5||!here||abs(pk.y-who)>.5)on_=gone=0;
  {const float step_=max(dt_,.001);const bool night_=head&&NIGHT>=.3;   // a single odd frame switches nothing: a clear lamp is on after 3 frames, a faint one once enough speaks for it, and it goes off within a tenth of a second
   if(on_<.5){gone=max(0,gone+step_*(ok-.15));if(gone>.035)on_=1,gone=0;}
   else if(night_||t.w>=0){const bool out_=night_?ok<.5:t.w<.3||Lum(t.rgb)<.2*Lum(st.rgb);gone=out_?gone+step_:max(0,gone-2*step_);if(gone>.1)on_=gone=0;}}
  // The strength: grain in the picture moves it by a few percent, which is ignored. A real change is far larger and is followed at once.
  {const float3 a0=st.rgb,a1=t.rgb;const float far_=max(abs(a1.r-a0.r),max(abs(a1.g-a0.g),abs(a1.b-a0.b)))/max(max(a0.r,max(a0.g,a0.b)),1e-9),k=st.w<=0?1:lerp(.01,head?.1:.3,smoothstep(.06,.25,far_));
   st=o.w<.5?0:float4(on_>.5?lerp(a0,a1,k):a0,st.w+clamp(on_-st.w,-15*max(dt_,.001),12*max(dt_,.001)));}
  if(st.w<.003)st.w=0;U4[uint3(96+bb,0,0)]=st;U4[uint3(104+bb,0,0)]=float4(bi,who,on_,gone);}
 {float4 a1=U4[uint3(3,0,0)];if(nn>20){agree/=nn;int best=0;for(int m=1;m<4;m++)if(agree[m]>agree[best]+.02)best=m;a1=float4(agree[best]>.6?best+1:0,agree[best],nn,1);}U4[uint3(3,0,0)]=a1;}
 // Color of the ground in the track right behind each tire, from the game's own surface colors, wherever that spot can be seen. The smoke of this mod is not in those colors, so it never hides the track. Kept while it cannot. a: kind of ground + 1.
 if(Dust.w>0&&Gd.x>.5&&Trk.z>.5){int nk=4+int(Num.y);[loop]for(int k=0;k<nk;k++){float4 a=k<4?P[10+k]:Tires[(k-4)*3],b=k<4?PrevWheel[k]:Tires[(k-4)*3+1];if(a.w<=.004||KindOf(b.w)<5||b.w<0)continue;float2 fw=k<4?P[3].xy*Rolling.x:Tires[(k-4)*3+2].xy;float2 go=a.xy-b.xy;float gl=length(go);if(gl>.02&&gl<2.5)fw=go/gl;float3 su=0;float n=0;
  [loop]for(int i=0;i<6;i++){float3 d=float3(a.xy-fw*(.4+.3*(i>>1))+float2(fw.y,-fw.x)*((i&1)?.06:-.06),a.z-.22)-P[5].xyz;float z=dot(d,P[8].xyz);if(z<.3||z>90)continue;float2 uv=float2(.5+dot(d,P[6].xyz)/z*P[6].w,.5-dot(d,P[7].xyz)/z*P[7].w);
   if(any(uv<=0)||any(uv>=1)||abs(SceneZ(uv)-z)>.06+.02*z)continue;float3 al=saturate(SAlb.Load(int3(uv*FullSize,0)).rgb);if(!LooksLike(al,KindOf(b.w)))continue;su+=al;n++;}
  if(n>0){int q=PlaceOf(b.w),kd=KindOf(b.w);su/=n;
   if(kd==9&&Trk.w>.5){float4 di=U4[uint3(86,0,0)];su=lerp(abs(di.a-6)<.1?di.rgb:Sols[9].rgb,su,smoothstep(1.0,1.2,su.r/max(su.g,.001)));}   // the track in the grass once the game has painted it brown; until then the soil seen nearby, else a usual one
float4 old=U4[uint3(q,0,0)],ne=float4(abs(old.a-kd-1)<.1?lerp(old.rgb,su,min(1,AmbK*2)):su,kd+1);U4[uint3(q,0,0)]=ne;U4[uint3(81+kd,0,0)]=ne;}}}
 GP[3]=float4(Lum(U4[uint3(13,0,0)].rgb),max(Lum(U4[uint3(12,0,0)].rgb),1e-9),0,0);}
 ALL;
 // Faces turned to the sun get more of it: light above the shade level is proportional to how squarely a face looks at the sun. Road, walls and cars together give its direction,
 // also when whatever throws the shadows is out of sight. Trusted only as far as the numbers pin it down.
 float3x3 M=0;float3 rh=0;float mn=0,yy=0,l0=GP[3].x,l1=GP[3].y;if(split>0)[loop]for(int n3=T;n3<1296;n3+=NT){int x=n3%48,y=n3/48;float2 uv=(float2(x,y)+frac(float2(.5,.5)+Image*float2(.754878,.569840)))/float2(48,27);float z=SceneZ(uv);if(z>90)continue;float4 sl=SLit.Load(int3(uv*LowSize,0));if(sl.a==0||sl.a<0&&!DullAt(clamp(int2(uv*FullSize),0,int2(FullSize)-1)))continue;/* a plain car may show where the sun stands, but never its color */float l=Lum(sl.rgb);if(l<split||l>split*10)continue;
   int2 px=clamp(int2(uv*FullSize),0,int2(FullSize)-1);float3 v=NormalAt(px,uv,z);l=(l-l0)/l1;float w=v.z>.9?.25:1;M[0]+=v.x*v*w;M[1]+=v.y*v*w;M[2]+=v.z*v*w;rh+=v*l*w;yy+=l*l*w;mn+=w;}
 GA[T]=float4(M[0],mn);GA[NT+T]=float4(M[1],yy);GA[2*NT+T]=float4(M[2],0);GA[3*NT+T]=float4(rh,0);ALL;
 if(T>0)return;
 float4 nrm=U4[uint3(5,0,0)];
 if(split>0){float4 t=Total(0);M[0]=t.xyz;mn=t.w;t=Total(1);M[1]=t.xyz;yy=t.w;M[2]=Total(2).xyz;rh=Total(3).xyz;
  bool ok=false;float two=(M[0][0]*M[1][1]-M[0][1]*M[1][0]+M[0][0]*M[2][2]-M[0][2]*M[2][0]+M[1][1]*M[2][2]-M[1][2]*M[2][1])/max(mn*mn,1);
  if(mn>60&&two>.012){   // at least two kinds of faces. What they leave open is filled in from the time of day
   {float la=.02*mn;float3 pr=LightDir*((l1-l0)/l1/max(LightDir.z,.15));M[0][0]+=la;M[1][1]+=la;M[2][2]+=la;rh+=pr*la;yy+=la*dot(pr,pr);}
   float3 c0=cross(M[1],M[2]),c1=cross(M[2],M[0]),c2=cross(M[0],M[1]);float det=dot(M[0],c0);if(det>1e-6*mn*mn*mn){float3x3 I=float3x3(c0,c1,c2)/det;float3 b3=mul(I,rh);float ln=length(b3),rs=max(0,yy-dot(b3,rh))/mn,er=sqrt(rs*max(I[0][0],max(I[1][1],I[2][2])))/max(ln,1e-6);
    if(ln>.2&&b3.z>0){ok=er<.15;float3 d=b3/ln;d.z=max(d.z,.04);d=normalize(d);if(er<.3)nrm.xyz=nrm.w<.05?d:normalize(lerp(nrm.xyz,d,.06));}}}
  nrm.w=saturate(nrm.w+(ok?.03:-.012));}else nrm.w=max(0,nrm.w-.012);if(NIGHT>.6)nrm.w=0;U4[uint3(5,0,0)]=nrm;
 {float4 b=U4[uint3(14,0,0)],was=U4[uint3(6,0,0)];float a=smoothstep(.20,.34,b.w),c=smoothstep(.55,.95,nrm.w);float3 d=a>=c*.9?b.xyz:nrm.xyz;float u=max(a,c);if(was.w<.02)was.xyz=d;   // the sun used for everything: from the shadows if they match, else from the faces
  // fine tuning of the bearing: turned bit by bit until the measured shadow edges run straight along it
  float4 co7=U4[uint3(7,0,0)];if(o.w<.5)co7=0;if(abs(fmod(Image,4)-3)<.5){float lo=9,av=0,ok7=1;int bi=0;[loop]for(int i=0;i<16;i++){float4 q=U4[uint3(176+i,0,0)];ok7*=step(.5,q.y);av+=q.x/16;if(q.x<lo){lo=q.x;bi=i;}}
   if(ok7>.5&&lo<av*.72){float off=(bi-7.5)*.045;if(bi>0&&bi<15){float y0=U4[uint3(175+bi,0,0)].x,y2=U4[uint3(177+bi,0,0)].x;off+=.045*clamp(.5*(y0-y2)/max(y0-2*lo+y2,1e-5),-.5,.5);}co7.x=clamp(co7.x+off*.12,-.45,.45);co7.y=min(1,co7.y+.05);}else co7.y=max(0,co7.y-.01);}
  U4[uint3(7,0,0)]=co7;{float cs=cos(co7.x*co7.y),sn=sin(co7.x*co7.y);d.xy=float2(d.x*cs-d.y*sn,d.x*sn+d.y*cs);}
  U4[uint3(6,0,0)]=float4(normalize(lerp(was.xyz,d,.12)),o.w<.5?0:was.w+clamp(u-was.w,-.03,.03));}
}
// ---- the shape of the own car, measured in the game's own depth picture. No list of models, no guess at hoods and roofs.
// Where the camera looks through a cell there is no bodywork, where the picture ends in a cell there is. What it has never seen is taken from the other side of the car, else from the rounded shape.
#ifndef NEAR
float3 CarCell(float3 id){return ((id+.5)/CD*2-1)*CarE();}
[numthreads(4,4,4)]void CarSee(uint3 id:SV_DispatchThreadID){float e=CarK.z>.5?0:U4[id].x;
 if(CarK.x>.5){float3 l=CarCell(id),v=P[1].xyz+P[2].xyz*l.x+P[3].xyz*l.y+CarUp()*l.z-P[5].xyz;float z=dot(v,P[8].xyz);
  if(z>.3){float2 uv=float2(.5+dot(v,P[6].xyz)/z*P[6].w,.5-dot(v,P[7].xyz)/z*P[7].w);if(all(uv>.002)&&all(uv<.998)){float d=SceneZ(uv)-z,k=min(SimDelta*4,.2);
   if(d>.035+z*.002)e-=k;else if(d>-.12&&d<.02)e+=k*1.5;}}}
 U4[id]=clamp(e,-1,1);}
// Height of the body over every spot of its floor plan, in meters from the middle of the car. -99: no body there
[numthreads(8,8,1)]void CarTop(uint3 id:SV_DispatchThreadID){float t=-99,hz=CarE().z/CD.z;[loop]for(int z=int(CD.z)-1;z>=0;z--){int3 c=int3(id.xy,z);float e=SCarE.Load(int4(c,0)).x,m=SCarE.Load(int4(int(CD.x)-1-c.x,c.y,z,0)).x;float3 l=CarCell(c);
  if(abs(e)<.15)e=abs(m)>=.15?m:CarShape(l,float3(P[2].w,P[3].w,P[4].w))<0?1:-1;if(e>0){t=l.z+hz;break;}}
 if(t<-P[4].w+.22)t=-99;U2[id.xy]=t;}   // so low: that is the road, not the car
// Glass is not in the depth picture, one looks right through it into the car. The line from the hood to the roof closes it, up to 1.2 m long.
[numthreads(8,8,1)]void CarHull(uint3 id:SV_DispatchThreadID){int2 c=id.xy;float t=SCarT.Load(int3(c,0)).x;float h=t,cl=2*CarE().y/CD.y;int m=int(1.2/cl);
 [loop]for(int i=1;i<m;i++){if(c.y-i<0)break;float a=SCarT.Load(int3(c.x,c.y-i,0)).x;if(a<-90)continue;[loop]for(int j=1;i+j<=m&&c.y+j<int(CD.y);j++){float b=SCarT.Load(int3(c.x,c.y+j,0)).x;if(b>-90)h=max(h,lerp(a,b,float(i)/(i+j)));}}
 U2[id.xy]=h;}
[numthreads(4,4,4)]void CarDist(uint3 id:SV_DispatchThreadID){float3 l=CarCell(id);float2 cl=2*CarE().xy/CD.xy;bool in_=l.z<SCarH.Load(int3(id.xy,0)).x;float d=.45;
 [loop]for(int y=-6;y<=6;y++)[loop]for(int x=-6;x<=6;x++){int2 c=int2(id.xy)+int2(x,y);float t=any(c<0)||any(c>=int2(CD.xy))?-99:SCarH.Load(int3(c,0)).x;float2 h=max(0,abs(float2(x,y))-.5)*cl;
  float v=in_?max(0,t-l.z):t<-90?9:max(0,l.z-t);d=min(d,sqrt(dot(h,h)+v*v));}
 U4[id]=in_?-d:d;}
#endif
// Smoke Color Temperature: cooler or warmer than the light that falls on it, just as bright. Smoke itself is neutral, so all other color comes from the game's light. dust: 0-1, keeps its color.
float3 Warmth(float3 c,float dust){if(Caisse.w==0)return c;float3 t=c*exp(Caisse.w*(1-dust)*float3(.20,0,-.40));return t*(Lum(c)/max(Lum(t),1e-9));}
float4 MarchRay(float3 cam,float3 ray,float surf,float jit,float away,bool cheap){
 float3 sr=float3(abs(ray.x)<1e-5?1e-5:ray.x,abs(ray.y)<1e-5?1e-5:ray.y,abs(ray.z)<1e-5?1e-5:ray.z);
 float3 a=(BMin-cam)/sr,b=(BMax-cam)/sr,mn=min(a,b),mx=max(a,b);
 float en=max(0,max(mn.x,max(mn.y,mn.z))),ex=min(min(RenderDistance,surf),min(mx.x,min(mx.y,mx.z)));
 if(ex<=en)return 0;
 float3 cs=Up(cam),rs=Up(cam+ray*64)-cs;rs/=64;rs=float3(abs(rs.x)<1e-5?1e-5:rs.x,abs(rs.y)<1e-5?1e-5:rs.y,abs(rs.z)<1e-5?1e-5:rs.z);
 a=(VolO-cs)/rs;b=(VolO+EXT-cs)/rs;mn=min(a,b);mx=max(a,b);
 float fe=max(en,max(mn.x,max(mn.y,mn.z))),fx=min(ex,min(mx.x,min(mx.y,mx.z)));
 float qf=max(.1,Ql.x),q=qf*(cheap?.35:1),fs0=16/max(16,FineRaySteps),tr=1,travel=en;int cap=cheap?90:520,bare=0;bool seen=false;float3 col=0,il3=0;float3 amb=SAmb.Load(int4(0,0,0,0)).rgb*AmbGain*SmokeBrightness*.72;
 float den=4.2*Thick();float3 ldir=SunDir();
 [loop]for(int i=0;i<cap&&travel<ex;i++){float fs=min(.5,fs0/q);
  bool fine=travel>=fe&&travel<fx;float3 rr=fine?rs:sr,pr=fine?cs+rs*(travel+.0005):cam+ray*(travel+.0005);
  float3 wp=cam+ray*(travel+.0005);int3 bl=fine?int3(floor(pr-VolO)):BlockOf(wp);
  float oc=fine?F1(SOccF,bl):F1(SOcc,bl);bool haze=Hz.x>0&&(fine?F1(SOcc,BlockOf(wp)):oc)>.2;
  if(oc<.5){float3 up1=float3(rr.x>=0,rr.y>=0,rr.z>=0),face=fine?VolO+float3(bl)+up1:TrailO+float3((bl.xy+up1.xy)*8*TH,TZf((bl.z+up1.z)*8)),nx=(face-pr)/rr;
   float j=max(.002,min(nx.x,min(nx.y,nx.z))+.001);if(!fine&&travel<fe)j=min(j,fe-travel+.0002);if(!haze){travel+=j;continue;}
   j=min(min(j,ex-travel+.001),min((cheap?2.:.7)+travel*.03,.08+LampNear(wp)*.35));float3 p=cam+ray*(travel+jit*j);travel+=j;float c=HazeConc(p);if(c<1e-5)continue;float4 h=HazeAt(p,TrailO);   // nothing here but the lingering haze: long steps
   c*=(1-smoothstep(RenderDistance-8,RenderDistance,travel))*saturate((surf-(travel-(1-jit)*j))/.3);float al=1-exp(-c*SmokeOpacity*j*den);col+=tr*al*Warmth(Shine(p,1,amb,0,0)*SmokeTint*(h.rgb/max(h.a,1e-6)),saturate((1-h.b/max(h.a,1e-6))*4));tr*=1-al;if(tr<.012)break;continue;}
  float fsz=lerp(.17,.5,smoothstep(20,80,travel))*clamp(FarStepScale,.6,4)/clamp(q,.35,1.6),st=fine?fs:fsz,ds=min(ex-travel,st);
  float low=fine?.2:.17*(1+max(0,TCell(wp,TrailO).z-24)*.12);ds=min(ds,fine?.2/max(length(rs),1):low/max(abs(ray.z),.17));            // never step over a low layer of smoke
  if(fine&&!cheap)for(int k=0;k<4;k++){float3 r=cam+ray*travel-P[10+k].xyz-float3(0,0,.11);if(P[10+k].w>.004&&dot(r,r)<.5)ds=min(ds,.045);} // fine step near the tire
  ds*=1+1.4*saturate((.34-tr)*3.5);   // behind thick smoke only a small part of what is there can still be seen: larger steps
  if(!fine&&bare>1)ds*=1.9;   // nothing here for a while: half a cell at a time finds the next smoke just as well
  if(!fine&&travel<fe)ds=min(ds,fe-travel+.0002);
  float3 p=cam+ray*(travel+jit*ds);travel+=ds;float dl,foot=max(st*.85,(away+travel)/(P[7].w*LowSize.y));
  const float wide=BaseDensity(p);bare=wide>1e-5?0:bare+1;if(wide>.001){q=qf*lerp(Ql.z,1,Fresh(p))*(cheap?.35:1)*lerp(1,.5,Num.w>.5?Layer(p).w:0);foot/=clamp(q/qf,.12,1);}   // old smoke and dust, which has no billows: larger steps, fewer wisps
  Plain=cheap?0:PLAINK/max(tr*SmokeOpacity*ds*den,1e-4);
  float d=Density(p,foot,wide,dl)*(1-smoothstep(RenderDistance-8,RenderDistance,travel))*saturate((surf-(travel-(1-jit)*ds))/max(.03,SurfaceSoftness));
  if(haze)d+=HazeConc(p)*saturate((surf-(travel-(1-jit)*ds))/.3);
  if(d<.00001)continue;
  float al=1-exp(-d*SmokeOpacity*ds*den);
  if(!seen||tr*al>(Rk.z>0?.00015:.0025)){seen=true;float3 ta=TintAt(p);float more=0;if(fine&&!cheap&&GAME&&d>.012&&foot<.09&&tr*al>.006){/* less than that cannot be told in the picture */float x;const float3 p2=p+ldir*.20;Plain=0;more=Density(p2,max(foot,.05),BaseDensity(p2),x)*.30*LSig();}   // the shadow a billow throws on the one behind it
   il3=Shine(p,dl,amb,saturate(d*1.3),more)*SmokeTint*ta*Layer(p).y;     // steps that add next to nothing reuse the light of the step before
  il3=Warmth(il3,max(saturate((1-ta.b)*4),Num.w>.5?saturate(Layer(p).w):0));
  }
  if(LayLow.w>.5&&LayLow.w<1.5)al*=saturate((tr-.18)/.25);   // Veil: something of what is behind always shows
  col+=tr*al*il3*(LayLow.w<1.5?lerp(.90,1,tr):1);tr*=1-al;if(tr<.012)break;}
 float t2=saturate((tr-.012)/.988);col*=(1-t2)/max(1-tr,1e-4);return float4(col,1-t2);   // thick smoke turns solid gradually, without an outline
}
float4 March(float2 uv,float z,float jit){float3 rd=RayDir(uv);float l=length(rd);return MarchRay(P[5].xyz,rd/l,z*l,jit,0,false);}
float Jit(uint2 id){float2 q=float2(id)+5.588238*fmod(Image,64);return frac(52.9829189*frac(dot(q,float2(.06711056,.00583715))));}
// Light arriving on what the camera sees, evened out over a few pixels; a: depth.
[numthreads(8,8,1)]void Lit(uint3 id:SV_DispatchThreadID){if(any(float2(id.xy)>=LowSize))return;float2 uv=LowUV(id.xy);float z=SceneZ(uv);if(z>200){U2[id.xy]=0;return;}
 // The game's light is one grainy ray per pixel. Averaged over a patch of road about 12 cm wide, so the grain does not turn into streaks.
 float3 at=WorldAt(uv,z);bool road=abs(at.z-GroundZ(at.xy))<.6&&all(at.xy>BMin.xy-8)&&all(at.xy<BMax.xy+8);int taps=road?28:4;
 float3 s=0;float n=0,cap=max(Lum(Glob())*(NIGHT>.3?60:6),1e-6);float2 px=clamp(.12/(z*float2(1/P[6].w,1/P[7].w)),float2(3,2)/FullSize,float2(16,12)/FullSize);
 for(int i=0;i<taps;i++){float a=i*2.39996,rr=sqrt((i+.5)/taps);float2 u=uv+float2(cos(a),sin(a))*rr*px;if(any(u<=0)||any(u>=1))continue;float zz=SceneZ(u);float3 e,q=WorldAt(u,zz)-at;
  if(abs(q.z-dot(Gr.xy,q.xy))>.04+z*.004||!Received(clamp(int2(u*FullSize),0,int2(FullSize)-1),e))continue;s+=min(e,cap);n++;}
 // Below 0: lit like this, but no measure for the light around it.
 U2[id.xy]=n>0?float4(s/n,Source(at,clamp(int2(uv*FullSize),0,int2(FullSize)-1))?z:-z):0;}
// The smoke's reflection in smooth surfaces. 
[numthreads(8,8,1)]void MarchFx(uint3 id:SV_DispatchThreadID){if(any(float2(id.xy)>=LowSize))return;U2[id.xy]=0;
 float2 uv=LowUV(id.xy);float z=SceneZ(uv);if(z>RenderDistance+10)return;float3 w=WorldAt(uv,z);float jit=Jit(id.xy);
 if(Fx.w>0&&z<60&&Gd.w>.5){int2 px=clamp(int2(uv*FullSize),0,int2(FullSize)-1);float ru=Gd.w>1.5?SNor.Load(int3(px,0)).w:SRug.Load(int3(px,0)).x;float k=1-smoothstep(.22,.5,ru);
  if(k>.01){float3 n=NormalAt(px,uv,z),v=normalize(RayDir(uv)),r=reflect(v,n);if(dot(r,n)<0)r=normalize(r-2*dot(r,n)*n);float nv=saturate(-dot(n,v));
   float3 f0=Gd.y>.5?saturate(SSpc.Load(int3(px,0)).rgb):(.04+.96*pow(1-nv,5)).xxx,al=Gd.x>.5?saturate(SAlb.Load(int3(px,0)).rgb):.25;
   if(Lum(f0)>.015){float4 m=MarchRay(w+n*.06,r,22,jit,z,true);U2[id.xy]=float4(m.rgb*f0,m.a*Lum(f0)/max(Lum(f0)+Lum(al),.02))*(k*saturate(Fx.w));}}}
}
[numthreads(8,8,1)]void MarchCS(uint3 id:SV_DispatchThreadID){if(any(float2(id.xy)>=LowSize))return;
 float2 uv=LowUV(id.xy);float z=SceneZ(uv);UZ[id.xy]=z;
 U2[id.xy]=March(uv,z,Jit(id.xy));} // per-pixel offset: no visible slices
float4 Upsample(float2 uv,out float4 rf,out float3 ca){rf=0;ca=0; // 9 points, soft, without spilling over near or far objects
 float ref=SceneZ(uv);float2 g=uv*LowSize-.5;int2 b=int2(floor(g+.5));float4 v=0;float t=0;int2 mxp=int2(LowSize)-1;float dz[9];float nr=1e9;int k=0;
 for(k=0;k<9;k++){dz[k]=abs(SLowZ.Load(int3(clamp(b+int2(k%3-1,k/3-1),0,mxp),0))-ref);nr=min(nr,dz[k]);}
 for(k=0;k<9;k++){int2 q=b+int2(k%3-1,k/3-1);float2 e=float2(q)-g;float w=exp(-dot(e,e)*1.25)*exp(-min(40,(dz[k]-nr)/max(ref*.015,.05)));int3 qq=int3(clamp(q,0,mxp),0);v+=SLow.Load(qq)*w;t+=w;if(GAME)rf+=SRefl.Load(qq)*w;ca+=GAME?SCast.Load(qq).rgb*w:w;}
 t=max(t,1e-6);rf/=t;ca/=t;return v/t;
}
// Debug view: the ceilings that were found, as see-through sheets with lines every 3 m. Each square of the map the look passes over is tried.
float3 Ceilings(float3 s,float2 uv){const float3 o=P[5].xyz,rd=RayDir(uv);const float z=SceneZ(uv);const float lum=max(Lum(GAME?Glob():SAmb.Load(int4(0,0,0,0)).rgb*AmbGain),1e-6);
 // Walls on their own surface, with or without a ceiling: orange known from the game, yellow seen in the picture only.
 if(WallK.y>0){[loop]for(int i=0;i<2;i++){const float3 w=o+rd*z+normalize(rd)*(i?.3:.1);const float4 m=WallMapAt(w.xy);if(m.x>0&&w.z<m.y&&w.z>max(m.w,GroundZ(w.xy)+.12)){s=lerp(s,(m.z>.99?float3(1.6,.6,0):float3(1.5,1.4,0))*lum,.5);break;}}}
 if(AirO.w<=0)return s;
 const float2 inv=1/(rd.xy+float2(1.3e-7,1.7e-7)),a=(AirO.xy-o.xy)*inv,b=(AirO.xy+24*AirO.z-o.xy)*inv;float t=max(0,max(min(a.x,b.x),min(a.y,b.y)));const float e=min(z*1.02+.05,min(max(a.x,b.x),max(a.y,b.y)));
 [loop]for(int k=0;k<52;k++){if(t>=e)break;const float2 c=floor((o.xy+rd.xy*(t+1e-3)-AirO.xy)/AirO.z),n=(AirO.xy+(c+(rd.xy>0))*AirO.z-o.xy)*inv;const float t2=max(min(n.x,n.y),t+1e-3);
  if(all(c>=0)&&all(c<24)){const int i=(int)(c.y*24+c.x)*3;[loop]for(int m=0;m<2;m++){const bool there=m?AirLow[i/3].y>-1e8:Air[i].w>=0;if(!there)continue;const float h=((m?AirLow[i/3].x:Air[i].z)-o.z)/(abs(rd.z)<1e-6?1e-6:rd.z);if(h<t||h>=t2||h>e)continue;
    const float2 g=frac((o.xy+rd.xy*h-AirO.xy)/AirO.z),d=min(g,1-g);const bool rim=min(d.x,d.y)<.03,wall=!m&&((Air[i+2].x>=0&&abs(g.x*3-1.5-Air[i+2].x)<.12)||(Air[i+2].z>=0&&abs(g.y*3-1.5-Air[i+2].z)<.12));s=lerp(s,(wall?float3(1.6,.6,0):m?float3(.1,.4,1.6):WallK.w>.5?float3(1.1,1.4,.1):float3(.1,1.4,.3))*lum,wall||rim?.7:.22);}}t=t2;}return s;}
float3 Mix(float3 s,float4 v,float4 rf,float3 ca,float2 uv){
 if((int)Debug&1){if(uv.x<.08&&uv.y<.08)return GAME?Glob():SAmb.Load(int4(0,0,0,0)).rgb*AmbGain;}
 s=s*ca*(1-saturate(rf.a))+rf.rgb;s=s*(1-v.a)+v.rgb;if(Debug>1.5)s=Ceilings(s,uv);return s;}
[numthreads(8,8,1)]void Compose(uint3 id:SV_DispatchThreadID){if(any(float2(id.xy)>=FullSize))return;   // before DLSS: copy
 float2 uv=(float2(id.xy)+.5)/FullSize;float4 s=SScene.Load(int3(id.xy,0));float4 rf;float3 ca;float4 v=Upsample(uv,rf,ca);U2[id.xy]=float4(Mix(s.rgb,v,rf,ca,uv),s.a);}
[numthreads(8,8,1)]void ComposeOut(uint3 id:SV_DispatchThreadID){uint w,h;U2.GetDimensions(w,h);if(id.x>=w||id.y>=h)return; // after: in place
 float2 uv=(float2(id.xy)+.5)/float2(w,h);float4 rf;float3 ca;float4 v=Upsample(uv,rf,ca);if(v.a<1e-5&&rf.a<1e-5&&all(ca>.999)&&Debug<.5)return;float4 s=U2[id.xy];U2[id.xy]=float4(Mix(s.rgb,v,rf,ca,uv),s.a);}
// After DLSS, only where there is smoke: turns steps in dark, smooth smoke back into a gradient. First evens out neighbors that
// differ by no more than one step of the image format, then adds noise of about one step of the screen, which DLSS would have removed.
[numthreads(8,8,1)]void Deband(uint3 id:SV_DispatchThreadID){uint w,h;U2.GetDimensions(w,h);if(id.x>=w||id.y>=h)return;
 float2 uv=(float2(id.xy)+.5)/float2(w,h);float a=smoothstep(.02,.2,SLow.SampleLevel(L,uv,0).a);if(a<=0)return;
 float4 o=U2[id.xy];float3 c=max(o.rgb,0);if(any(isnan(c))||any(isinf(c)))return;
 float3 sum=c;float n=1;float ro=Jit(id.xy)*6.2831853,st=h*.022;
 [loop]for(int k=0;k<5;k++){float g=ro+k*2.39996;int2 v=int2(round(float2(cos(g),sin(g))*st*sqrt((k+.4)/5)));int2 p=int2(id.xy)+v,q=int2(id.xy)-v;
  if(any(p<0)||any(q<0)||p.x>=(int)w||q.x>=(int)w||p.y>=(int)h||q.y>=(int)h)continue;float3 x=U2[p].rgb,y=U2[q].rgb,lim=c*float3(.055,.055,.085)+1e-7;
  if(all(abs(x-c)<lim)&&all(abs(y-c)<lim)){sum+=x+y;n+=2;}}
 float3 m=lerp(c,sum/n,a);float v=max(Lum(m)/max(Lum(Glob()),1e-9)*(GAME?lerp(1.5,.125,NIGHT):1),.0004);
 float3 sc=clamp(.0086*pow(v,-.4545),.004,.16);if(Cam.x>.5)sc=max(sc,float3(1/64.,1/64.,1/32.));
 float s=fmod(Image,512)*.61;float3 r1=float3(Hash3(float3(id.xy,s)),Hash3(float3(id.xy,s+17.3)),Hash3(float3(id.xy,s+41.9))),r2=float3(Hash3(float3(id.yx,s+5.1)),Hash3(float3(id.yx,s+29.7)),Hash3(float3(id.yx,s+53.3)));
 U2[id.xy]=float4(max(0,m*(1+sc*a*(r1-r2+(Cam.x>.5?.25:0)))),o.a);}
