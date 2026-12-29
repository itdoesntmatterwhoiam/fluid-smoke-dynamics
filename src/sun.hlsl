// The game's own sun or moon in the smoke. Direction, color and strength come from the game, and so does the shade: from the four shadow images it drew for this picture (real_sun.hpp).
// SAmb 490: how sure it is that images and cameras belong together, strength the picture itself shows, how well that fits, places looked at. 491: which reading of the cameras and which image fit, and how well either image does.
float SunOn(){return SunC.w>0?SunC.w*saturate(SAmb.Load(int4(490,0,0,0)).x):0;}
float3 SunTo(int c,int s,float3 p){const int k=(c*4+s)*3;return float3(dot(SunM[k].xyz,p)+SunM[k].w,dot(SunM[k+1].xyz,p)+SunM[k+1].w,dot(SunM[k+2].xyz,p)+SunM[k+2].w);}
// The finest step that covers a place, -1: none. at: place in its image in dots, depth.
static int SunWhich=0; // which of the last two images fits the picture
float SunDot(int2 c){const int3 q=int3(c,0);return SunWhich?SSunB.Load(q):SSun.Load(q);}
int SunStep(float3 p,float4 pick,out float3 at){at=0;SunWhich=int(pick.y+.5);[loop]for(int s=0;s<4;s++)if(SunS[s].z>.5){const float3 q=SunTo(int(pick.x+.5),s,p);if(max(abs(q.x),abs(q.y))<.97){at=float3((q.x+1)*.5*SunK.x,(1-q.y)*.5*SunK.x,q.z);return s;}}return -1;}
// How far in meters the nearest thing towards the light stands before a place. Below 0: nothing does.
float SunBefore(int s,float2 at,float z){const int2 c=clamp(int2(at),0,int(SunK.x)-1);return (min(z,1)-SunDot(int2(c.x,c.y+s*int(SunK.x))))*SunS[s].y;}
// For surfaces: one look, lifted off the surface so it does not shade itself.
float3 SunSurf(float3 p,float3 n){const float c=dot(n,SunD.xyz);if(c<=0)return 0;const float4 pick=SAmb.Load(int4(491,0,0,0));float3 at;int s=SunStep(p,pick,at);if(s<0)return 0;const float dot_=SunS[s].x/SunK.x;s=SunStep(p+n*(.03+dot_*1.5),pick,at);if(s<0||SunBefore(s,at.xy,at.z)>.02+dot_)return 0;return SunC.rgb*(SunOn()*c);}
// Share of the disc of the sun that a place in the air sees. The disc has a real size, so the edge of a shade is sharp close to what casts it and gets wider by 9 mm for every meter away from it.
// First: how far away is what stands in the light around here? Then: which share of the disc does it cover?
float SunSee(float3 p,float j){
 float3 at;const int s=SunStep(p,SAmb.Load(int4(491,0,0,0)),at);if(s<0)return 0;const float m=SunK.x/SunS[s].x,least=.02+1/m,far_=min(.35,250/m)*m;float d=0,n=0;
 [loop]for(int i=0;i<4;i++){const float a=(i+j)*2.39996*4,r=i==0?0:sqrt((i-.5+j*.5)/3.5)*far_;const float b=SunBefore(s,at.xy+float2(cos(a),sin(a))*r,at.z);if(b>least){d+=b;n++;}}
 if(n<1)return 1;d/=n;const float wide=max(d*SunD.w*m,.75);if(n>3&&wide<far_*.4)return 0;
 float see=0;[loop]for(int k=0;k<5;k++){const float a=(k+j*5)*2.39996,r=sqrt((k+.5)/5)*wide;see+=SunBefore(s,at.xy+float2(cos(a),sin(a))*r,at.z)<=least;}return see/5;}
// The same, but a change fades in and out. What stays as it is keeps its sharp edges: only the difference between the faded and the present shade is added.
#define FADE_N float3(160,160,32)
#define FADE_CELL .5
float SunSoft(float3 p,float j){const float see=SunSee(p,j);if(FadeO.w<=0||FadeO.w>=1)return see;const float3 q=(p-FadeO.xyz)/(FADE_N*FADE_CELL);if(any(q<=0)||any(q>=1))return see;const float2 e=saturate((.5-abs(q.xy-.5))*20);return saturate(see+SFade.SampleLevel(L,q,0).y*min(e.x,e.y));}
// Where a ray from p towards the light enters the space with smoke, in meters; below 0: never.
float SunEnter(float3 p){float3 r=SunD.xyz;r=float3(abs(r.x)<1e-4?1e-4:r.x,abs(r.y)<1e-4?1e-4:r.y,abs(r.z)<1e-4?1e-4:r.z);const float3 a=(BMin-p)/r,b=(BMax-p)/r,lo=min(a,b),hi=max(a,b);const float t0=max(0,max(lo.x,max(lo.y,lo.z))),t1=min(hi.x,min(hi.y,hi.z));return t0<t1?t0+.01:-1;}
