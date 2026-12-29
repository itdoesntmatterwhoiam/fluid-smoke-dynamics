// ---- the game's own lights, as they stand in its memory (real_lights.hpp). Place, direction, color, strength and reach are the game's.
// Only one number is measured: how bright the game's strength 1 looks in the picture (480: x, y how sure). It is the same for all lights and follows the exposure.
int RealN(){return (int)RealK.x;}
float RealShare(){return RealK.x>0?RealK.y*saturate(SAmb.Load(int4(480,0,0,0)).y):0;}
float RealScale(){return SAmb.Load(int4(480,0,0,0)).x*RealShare();}
float RealR(int i){float r=Real[i*3].w;return r>0?min(r,60):60;}
float RealFall(int i,float r2){float q=r2/(RealR(i)*RealR(i));if(q>=1)return 0;q=1-q*q;return q*q/(r2+.01);}   // with the square of the distance, and gone at its reach
float RealCone(int i,float c){float o=Real[i*3+1].w;return o<=-1?1:smoothstep(0,.6,(c-o)/max(1-o,1e-3));}      // the limit of the light, with a soft edge
float RealAt(int i,float3 p,float3 n){float3 v=p-Real[i*3].xyz;float r2=dot(v,v),f=RealFall(i,r2);if(f<=0)return 0;v/=sqrt(max(r2,1e-6));return f*RealCone(i,dot(v,Real[i*3+1].xyz))*(dot(n,n)>.1?max(0,-dot(n,v)):1);}
// Each light has a tile of 64 x 64 directions around its own, 48 steps outwards: smoke on the way (x), whether something solid stands in it (y), and how much smoke there is further out (z).
float RealWide(int i){float o=Real[i*3+1].w;return o<=-1?3.1:min(acos(o)+.03,3.1);}
void RealAxes(float3 d,out float3 r,out float3 h){r=normalize(cross(d,abs(d.z)>.9?float3(1,0,0):float3(0,0,1)));h=cross(r,d);}
float3 RealTau(int i,float3 p){float3 v=p-Real[i*3].xyz,d=Real[i*3+1].xyz,r,h;float l=length(v);v/=max(l,1e-4);RealAxes(d,r,h);float a=acos(clamp(dot(v,d),-1,1))/RealWide(i);if(a>=1)return 0;float2 q=float2(dot(v,r),dot(v,h));q*=a/max(length(q),1e-5);
 float2 t=clamp((q*.5+.5)*63+.5,.5,63.5);float k=48*pow(saturate(l/RealR(i)),1/1.8);return SBeam.SampleLevel(L,float3(((i%8)*64+t.x)/512,(64+(i/8)*64+t.y)/192,(k-.5)/48),0).xyz;}
// Where a ray enters a car, 99: not at all. A lamp that sits in or on that car is not hidden by it.
float RealBox(float3 o,float3 d,float3 at,float3 r,float3 f,float3 e){float3 q=o-at,a=float3(dot(q,r),dot(q,f),q.z),b=float3(dot(d,r),dot(d,f),d.z);if(all(abs(a)<e+.3))return 99;b=float3(abs(b.x)<1e-4?1e-4:b.x,abs(b.y)<1e-4?1e-4:b.y,abs(b.z)<1e-4?1e-4:b.z);float3 u=(-e-a)/b,v=(e-a)/b,lo=min(u,v),hi=max(u,v);float n=max(lo.x,max(lo.y,lo.z));return n<min(hi.x,min(hi.y,hi.z))&&n>0?n:99;}
float RealCar(float3 o,float3 d,float k){float t=RealBox(o,d,P[1].xyz,P[2].xyz,P[3].xyz,float3(P[2].w,P[3].w,P[4].w*.85)*k);[loop]for(int i=0;i<(int)TrafficCount;i++)t=min(t,RealBox(o,d,Traffic[i*4].xyz,Traffic[i*4+1].xyz,Traffic[i*4+2].xyz,float3(Traffic[i*4].w,Traffic[i*4+1].w,Traffic[i*4+2].w*.85)*k));return t;}
// People and animals stand upright: a cylinder with the width and height the game gives.
float RealBody(float3 o,float3 d){float t=99;const float a=dot(d.xy,d.xy);if(a<1e-5)return t;[loop]for(int i=0;i<(int)Num.x;i++){const float3 q=o-Movers[i*2].xyz;const float R=Movers[i*2].w,H_=Movers[i*2+1].w,b=dot(q.xy,d.xy),c=dot(q.xy,q.xy)-R*R;if(c<.1)continue;const float D=b*b-a*c;if(D<=0)continue;const float s=(-b-sqrt(D))/a;if(s>0&&s<t&&abs(q.z+d.z*s)<H_)t=s;}return t;}
// Does the way from one height to another at this place lead through a ceiling? A lamp that hangs right at the ceiling is not hidden by it.
bool RealRoof(float2 g,float a,float b){const int i=AirNo(g);if(i<0)return false;const float4 q=AirLow[i/3];const float2 m=float2(Air[i].w>=0?Air[i].z:1e9,q.z),n=float2(q.y>-1e8?q.x:1e9,q.y);
 [unroll]for(int k=0;k<2;k++){const float2 c=k?n:m;if(c.x>1e8)continue;const float up=c.x+.02,down=c.x+.12;if(b>a?a<=up&&b>up:a>=down&&b<down)return true;}return false;}
[numthreads(8,8,1)]void RealVol(uint3 id:SV_DispatchThreadID){int i=id.x/64+(id.y/64)*8;uint2 px=uint2(id.x,id.y+64);if(i>=RealN())return;
 float2 g=float2(id.xy%64)/63*2-1;float a=length(g);if(a>1.05){return;}float3 d=Real[i*3+1].xyz,r,h;RealAxes(d,r,h);float th=min(a,1)*RealWide(i);g/=max(a,1e-5);float3 u=d*cos(th)+(r*g.x+h*g.y)*sin(th),o=Real[i*3].xyz;
 bool fresh=Real[i*3+2].w<0||Reset>.5;float R=RealR(i),t=0,s=0,j=Hash3(float3(id.xy,Image)),jj=Hash3(float3(Image,i,5)),vis=1,z0=dot(o-P[5].xyz,P[8].xyz),car=min(RealCar(o,u,.94+.1*j),RealBody(o,u)),behind=fresh?0:U4[uint3(px,47)].x,zr=o.z;const bool solid=WallK.y>0,roof=AirO.w>0;
 [loop]for(int k=0;k<48;k++){float t1=R*pow((k+1)/48.,1.8),m=lerp(t,t1,.5+.4*(jj-.5));float3 p=o+u*m;s+=(Conc(BaseDensity(p))*Layer(p).x+HazeConc(p))*(t1-t)*LSig();bool known=false;
  if(vis>0){if(t1>car)vis=0;else{int n=(int)clamp(ceil((t1-t)/.3),1,8);[loop]for(int q=0;q<n;q++){float at=lerp(t,t1,(q+jj)/n);const float3 here=o+u*at;if(roof&&RealRoof(here.xy,zr,here.z)){vis=0;known=true;break;}zr=here.z;if(solid&&at>.4){const float4 wm=WallMapAt(here.xy);if(wm.x>0&&here.z<wm.y){vis=0;known=true;break;}}float3 v=here-P[5].xyz;float z=dot(v,P[8].xyz),za=z0;z0=z;if(z<.15||at<.5||here.z<GroundZ(here.xy)+.12/* the road does not shade itself */)continue;float2 uv=float2(.5+dot(v,P[6].xyz)/z*P[6].w,.5-dot(v,P[7].xyz)/z*P[7].w);if(any(uv<=0)||any(uv>=1))continue;known=true;float e=z-SceneZ(uv);if(e>.05+z*.006&&e<.5+abs(z-za)*1.2){
   // How deep it is cannot be seen. Something thin, like a post, is taken as deep as it is wide: a lamp behind its own post still shines.
   const float du=.2*P[6].w/z;if(e>.2&&SceneZ(uv+float2(du,0))>z+.3&&SceneZ(uv-float2(du,0))>z+.3)continue;vis=0;break;}}}}else known=true;
  float4 was=U4[uint3(px,k)];U4[uint3(px,k)]=float4(fresh?min(s,20):lerp(was.x,min(s,20),.35),fresh?vis:known||t1>car?lerp(was.y,vis,.35):lerp(was.y,1,.02),max(0,behind-s),1);t=t1;}}
// How much of the light that arrives is sent to the camera. One formula for all lamps, fitted to a simulation that follows 400000 rays through balls of smoke of every thickness (lamp_light/scatter_fit.py):
// light that hit one particle, light that hit a few, and light that has lost its direction. The last two only build up as far as smoke all around (w) keeps the light from leaving, so the smoke never gives off more than it gets:
// up to 3 % error in total, where the older formula for measured lamps gives off up to three times too much in thick smoke.
// t: smoke towards the lamp, behind: further away from it, up: overhead, all as LSig counts it. c: 1 when looking straight into the lamp.
float RealScatter(float t,float behind,float up,float c){const float k=1/(.44*max(ShadowStrength,.05));t*=k;const float w=saturate(1-.25*(exp(-t)+exp(-behind*k)+2*exp(-up*k)));
 return .2425*(exp(-t)*Phase(c,1)+w*1.3815*exp(-.5874*t)*Phase(c,.5)+pow(w,4.07)*1.7211*exp(-.1357*t));}
// Along one line of sight: which lamps can matter there at all?
uint RealMask(float3 o,float3 d,float far_){uint m=0;[loop]for(int i=0;i<RealN();i++){const float3 v=Real[i*3].xyz-o;const float s=clamp(dot(v,d),0,far_),R=RealR(i);const float3 q=v-d*s;if(dot(q,q)<R*R)m|=1u<<i;}return m;}
static uint REALS=0xffff;
float3 Reals(float3 p,float3 eye,float up){float K=RealScale();if(K<=0)return 0;float3 r=0;uint m=REALS&((1u<<RealN())-1);[loop]while(m){const int i=firstbitlow(m);m&=m-1;const float e=RealAt(i,p,0);if(e<=0)continue;const float3 q=Real[i*3+2].rgb*(e*K*abs(Real[i*3+2].w));if(Lum(q)<1e-6)continue;const float3 t=RealTau(i,p);if(t.y<=.004)continue;r+=q*(t.y*RealScatter(t.x,t.z,up,dot(normalize(p-Real[i*3].xyz),eye)));}return r;}
float3 RealSurf(int i,float3 p,float3 n,bool shadow){float e=RealAt(i,p,n);if(e<=0)return 0;return Real[i*3+2].rgb*(e*RealScale()*(shadow?RealTau(i,p+n*.12).y:1));}
// How bright is strength 1 in the picture? All lights together must explain how the road gets brighter and darker from place to place. What is the same everywhere (sky, bounced light) does not count.
[numthreads(64,1,1)]void RealFit(uint3 tid:SV_GroupThreadID){uint t0=tid.x;float4 was=U4[uint3(480,0,0)];float m0=max(U4[uint3(481,0,0)].x,1e-6),n=0,cap=max(Lum(Glob())*(NIGHT>.3?60:6),1e-6)*.4,sx=0,sy=0,sxx=0,sxy=0,syy=0,all_=0,places=0,band=0,cut_=0,most=U4[uint3(481,0,0)].w;if(most<=0)most=1e9;

 [loop]for(int xy=t0;xy<1560;xy+=64){int x=xy%52,y=xy/52;float2 uv=(float2(x,y)+float2(Hash3(float3(x,y,Image)),Hash3(float3(y,Image,x))))/float2(52,30);float4 l=SLit.Load(int3(uv*LowSize,0));if(l.a<=0||l.a>45)continue;float3 w=WorldAt(uv,l.a),nn=normalize(float3(-Gr.xy,1));if(abs(w.z-GroundZ(w.xy))>.15)continue;/* the road only: at the edges of cars and posts the slope cannot be told from the picture */float q=0,by_car=0,clear_=0;
  [loop]for(int i=0;i<RealN();i++){float e=RealAt(i,w,nn);if(e<=0)continue;e*=Lum(Real[i*3+2].rgb);const float s=e*RealTau(i,w+nn*.12).y;if((uint)RealK.z>>i&1)by_car+=s;else{q+=s;clear_+=e;}}
  if(by_car>.1*q&&by_car>m0*.01)continue;   // headlights throw patterns that a cone cannot tell: up to 4.1.9 every passing car changed this number, and with it all lamps in the smoke, up to a hundred times
  if(q<.8*clear_)continue;   // in a shadow: what throws it is only known roughly, a car as a box. Whether a place counts never depends on how bright it looks
  float v=Lum(l.rgb);all_+=q;places++;
  // Where it is very bright, Lit cuts it off and its true strength is unknown. Those places are left out by the light they should get (most), never by how bright they look: that would leave only the darker ones and make every lamp too weak.
  if(q>most*.5&&q<=most*1.05){band++;cut_+=max(l.r,max(l.g,l.b))>cap;}if(q>most)continue;float wt=m0/(m0+q);n+=wt;sx+=q*wt;sy+=v*wt;sxx+=q*q*wt;sxy+=q*v*wt;syy+=v*v*wt;}
 float4 a=float4(n,sx,sy,sxx),b=float4(sxy,syy,0,0),c=float4(all_,places,band,cut_),d=0,e=0;FitSum(t0,a,b,c,d,e);if(t0>0)return;if(Reset>.5)was=0;n=a.x;if(m0<=1e-6&&c.y>0&&c.x>0)U4[uint3(481,0,0)]=float4(c.x/c.y,0,0,c.x/c.y*30);else if(c.y>40&&n>4){float mx=a.y/n,my=a.z/n,vx=a.w/n-mx*mx,cv=b.x/n-mx*my,vy=b.y/n-my*my;
  const float mean_=c.x/max(c.y,1);/* of all places alike: weighted, it would shrink to nothing where only a part of the road is lit */U4[uint3(481,0,0)]=float4(m0<=1e-6?mean_:lerp(m0,mean_,.1),cv/sqrt(max(vx*vy,1e-30)),n,U4[uint3(481,0,0)].w);if(vx>0&&cv>0&&mx>0){float K=cv/vx,co=cv/sqrt(max(vx*vy,1e-30));const float sure=smoothstep(.6,.8,co)*SimDelta;
   // An average over the last 3 s of sound measurements (w: how many seconds there are so far). One picture alone hardly moves it.
   if(sure>0){if(was.w>.5)K=clamp(K,was.x*.5,was.x*2);was.x=lerp(was.x,K,sure/(was.w+sure));was.w=min(was.w+sure,3);was.y=saturate(was.w*4);}}}
if(m0>1e-6&&c.y>40){float4 k_=U4[uint3(481,0,0)];if(c.w>c.z*.06)k_.w*=.85;else k_.w*=c.z>8?1.02:1;if(c.z<=8)k_.w*=.95;k_.w=clamp(k_.w,k_.x*.2,k_.x*60);U4[uint3(481,0,0)]=k_;}
 U4[uint3(480,0,0)]=was;}
