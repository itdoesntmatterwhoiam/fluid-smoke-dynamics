#pragma once
// How much open air reaches a place. The area around the smoke is looked at in squares of 3 m: is there a roof over it, how high is it, and how open is the way to the next square?
// From that follows where the wind blows through a building, how fast its air is replaced and where its walls stand. Only squares under a roof that smoke can get to are looked at; everything else counts as outside.
// Nothing here talks to the game: the caller gives two functions, one for rays and one for the height of the ground.
#include "walls.hpp"
#include <algorithm>
#include <memory>
#include <bit>
namespace smoke{
struct AirOut{static constexpr int N=24;static constexpr float S=3;bool on=false;float x=0,y=0;float closed=0;struct Cell{float wx=0,wy=0,ceil=0,top=0,closed=-1,floor=0,rain=1,ex=0,ey=0,wallE=-1,turnE=0,wallN=-1,turnN=0;};struct Low{float ceil=0,floor=0,top=-1e9f;};std::array<Cell,N*N> c{};std::array<Low,N*N> low{};}; // low: another floor of the building in the same square. top: up to here the ceiling itself reaches, at most to the floor above. closed below 0: outside, or not known. ex, ey: towards the next opening, longer the nearer. wallE: meters from the middle of the square to its wall in the east, below 0 none; turnE: the direction it faces
// Looks for the lowest ceiling above a place with nothing but "what lies below this height". top(h): height of what was found from h meters above a, far below if that is only the floor.
template<class Top>Looked climb(V a,Top&&top){static constexpr float rough[]={2.5f,6,14,36};int i=0;while(i<4&&top(rough[i])<-1e8f)i++;if(i>3)return Looked(std::nullopt);float free_=i>1?rough[i-2]:.3f;
 for(float h=free_;h<=rough[i];h+=h<6?.5f:h<14?1.f:2.f){const float z=top(h);if(z>-1e8f)return Looked(RayHit{{a.x,a.y,std::clamp(z-.3f,a.z+free_,z)},{0,0,-1}});free_=h;}
 return Looked(RayHit{{a.x,a.y,a.z+free_},{0,0,-1}});}
struct AirMap{
 static constexpr int N=AirOut::N;static constexpr float S=AirOut::S;static constexpr int NEAR_=4; /* squares of 3 m around smoke in the open */ enum Kind:uint8_t{NEW,OPEN,ROOF};
 struct Way{uint16_t seen=0;uint8_t n=0;float at=0,turn=0;int hits=0,waits=0;bool guess=false;double due=0;float open()const{return n?float(std::popcount(uint16_t(seen&((1u<<n)-1))))/n:0;}};  // the last 16 looks: 1 free, 0 blocked
 struct Cell{int ix=INT32_MIN,iy=0;Kind kind=NEW;float floor=0,ceil=0,px=0,py=0,dist=0;int part=-1;bool reach=false;double due=0;bool asking=false,doubt=false,guess=false,close=false; /* close: not under a roof the smoke is under, but near it */ float from=0,here=0;double since=0; /* a look in progress: from which height, over which floor, since when; doubt: a roof that was not seen once */ float room[4]{1.35f,1.35f,1.35f,1.35f};Way way[2];}; // way: to the east, to the north. room: how far it is free from the middle to the east, north, west, south
 std::array<Cell,N*N> cells{},other{};int ox=0,oy=0;bool any=false;std::vector<std::pair<int,int>> todo;double next=0;int rays=0,round=0,idle=0;std::shared_ptr<const AirOut> out;float closedness=0,exchange=0;int roofed=0,parts=0,lows=0,known=0;bool weak=false; /* rays do not answer: what is asked instead only finds roofs, it cannot say that one is gone, and knows nothing of walls */ double fresh=-1e9; /* answers from before this time do not count for the ray asked now */ V middle{};
 static constexpr int DX[4]={1,0,-1,0},DY[4]={0,1,0,-1};
 // Rays answer again: what was only guessed meanwhile is looked at anew. The ceilings stay until then.
 void sure(){for(auto&c:cells){if(c.guess)c.due=0,c.guess=c.asking=false;for(auto&w:c.way)if(w.guess)w=Way{};}}
 static int at(float x){return int(std::floor(x/S));}static int mod(int a){return((a%N)+N)%N;}
 bool in(int ix,int iy)const{return ix>=ox&&iy>=oy&&ix<ox+N&&iy<oy+N;}
 Cell&slot(int ix,int iy){Cell&c=cells[mod(iy)*N+mod(ix)];if(c.ix!=ix||c.iy!=iy){c=Cell{};c.ix=ix;c.iy=iy;}return c;}
 void forget(){for(auto&c:cells)c=Cell{};for(auto&c:other)c=Cell{};any=false;out.reset();closedness=0;roofed=0;todo.clear();round=0;}
 void center(V p){ox=at(p.x)-N/2;oy=at(p.y)-N/2;any=true;}
 V mid(const Cell&c)const{return{(c.ix+.5f)*S,(c.iy+.5f)*S,c.floor};}
 // Another floor of the building in the same square: what is known of the old one is kept, and taken up again on the way back.
 void change(Cell&c,float floor){Cell&o=other[&c-cells.data()];const int ix=c.ix,iy=c.iy;if(o.ix==ix&&o.iy==iy&&o.kind!=NEW&&std::abs(o.floor-floor)<1.9f)std::swap(c,o);else{if(c.kind==ROOF)o=c;c=Cell{};c.ix=ix;c.iy=iy;c.floor=floor;}c.reach=false;c.asking=false;}
 // The nearest ceiling over a place, or nothing.
 std::optional<float> ceiling(V p)const{std::optional<float> r;const int ix=at(p.x),iy=at(p.y),i=mod(iy)*N+mod(ix);for(const Cell*c:{&cells[i],&other[i]})if(c->ix==ix&&c->iy==iy&&c->kind==ROOF&&c->ceil>p.z&&c->floor<p.z+2&&(!r||c->ceil<*r))r=c->ceil;return r;}
 // Is there a roof, and how high? Four rays: a roof is where at least three meet something at about the same height. A tree, a sign or a pole does not do that. The nearest thing above counts, not the top of the building.
 // Answers may be missing: then it is tried again in the next frame, and what was known stays. Only full answers can take a roof away, and only twice in a row.
 template<class Ray,class Ground>void look(Cell&c,float near_floor,Ray&&ray,Ground&&ground,double t){
  if(weak&&c.kind==ROOF){c.asking=false;c.due=t+6;return;}
  if(!c.asking){c.asking=true;c.from=near_floor;c.since=t;const auto g=ground(V{(c.ix+.5f)*S,(c.iy+.5f)*S,near_floor+1.3f});rays++;c.here=g?*g:near_floor;}
  const V m{(c.ix+.5f)*S,(c.iy+.5f)*S,c.here};const auto done=[&](Kind k){c.asking=false;c.due=t+6;if(k==OPEN&&c.kind==ROOF&&!c.doubt){c.doubt=true;c.due=t+.5;return;}c.doubt=false;c.kind=k;c.guess=weak;};
  if(std::abs(c.here-c.from)>1.9f){c.floor=c.from;done(OPEN);return;}
  fresh=c.since;const auto see=[&](V a,V b){const Looked h=ray(a,b);rays+=h.asked;return h;};bool all=true;float room[4];
  for(int k=0;k<4;k++){const V a{m.x,m.y,m.z+1.2f};const Looked h=see(a,a+V{float(DX[k]),float(DY[k]),0}*1.35f);if(h.kind==Looked::LATER)all=false,room[k]=c.room[k];else room[k]=h?std::max(.05f,len(h->p-a)):1.35f;} // a wall may run through the square: only this side of it counts
  if(!all&&t-c.since<.7)return;
  float z[4]{};int n=0,known=0,level=0;for(int i=0;i<4;i++){const float sx=room[i&1?0:2],sy=room[i&2?1:3];const V a{m.x+(i&1?1:-1)*std::min(.9f,sx*.8f),m.y+(i&2?1:-1)*std::min(.9f,sy*.8f),m.z+1.7f};const Looked h=see(a,a+V{0,0,45});if(h.kind==Looked::LATER)continue;known++;if(h&&std::abs(h->n.z)>.3f)z[n++]=h->p.z,level+=std::abs(h->n.z)>.85f;}
  std::sort(z,z+n);const float q=n?z[n/2]:0;int same=0;for(int i=0;i<n;i++)same+=std::abs(z[i]-q)<1.1f;const auto roof=[&](float h){for(int k=0;k<4;k++)c.room[k]=room[k];c.floor=m.z;c.ceil=h;};
  if(same>=3&&q>m.z+1.8f){roof(q);done(ROOF);}
  else if(n==4&&level==4&&z[0]>m.z+1.8f&&(!weak||z[3]-z[0]<1.5f)){roof(z[0]>z[2]-1.6f?z[2]:z[1]);done(ROOF);} // beams, pipes and lamps under a ceiling: something level above all four places, only not at one height. Leaves and branches are not level
  else if(n+4-known<3||known==4){for(int k=0;k<4;k++)c.room[k]=room[k];if(c.kind!=ROOF)c.floor=m.z;done(OPEN);}
  else if(z[0]>m.z+1.8f&&level==n&&((t-c.since>.7&&same>=2&&n*2>known)||(t-c.since>1.6&&n&&n==known))){roof(z[0]);done(ROOF);c.due=t+.5;} // some rays stay without an answer: the lowest of the others will do for now
  else if(t-c.since>3){c.asking=false;c.due=t+.3;}}
 // One look from a square towards the next one, each time at another height and place, so that doors and windows are found, and noticed when they open or break.
 template<class Ray>void look_way(const Cell&c,Way&y,int side,Ray&&ray,double t){if(weak){if(y.n>=8)return;y.guess=true;}const int w=side%2;const bool back=side>1;const int k=y.hits;const float a=std::fmod(.5f+k*.7548777f,1.f)*2-1,h=.45f+1.9f*std::fmod(.5f+k*.5698403f,1.f);const V m=mid(c),d=(w?V{0,1,0}:V{1,0,0})*(back?-1.f:1.f),s=w?V{1,0,0}:V{0,1,0},f=m+s*(a>0?a*c.room[w?0:1]*(c.room[w?0:1]<1.3f?.9f:1):a*c.room[w?2:3]*(c.room[w?2:3]<1.3f?.9f:1))+V{0,0,std::min(h,std::max(.6f,c.kind==ROOF?c.ceil-c.floor-.3f:h))};
  fresh=-1e9;const Looked r=ray(f,f+d*S);rays+=r.asked;if(r.kind==Looked::LATER){if(++y.waits>90)y.waits=0,y.hits++;return;}y.waits=0;y.hits++;bool free=!r;if(r&&std::abs(r->n.z)>.75f)free=true; /* a slope or a step, no wall */
  if(!free){const float x=back?S-dot(r->p-m,d):dot(r->p-m,d);V n{r->n.x,r->n.y,0};const float l=len(n);if(l>.3f){n=n*(1/l);if(dot(n,d)>0)n=n*-1.f;const float turn=std::atan2(n.y,n.x);const float q=y.at>0?.25f:1.f;y.at=std::max(.01f,y.at+(x-y.at)*q);y.turn=turn;}}
  y.seen=uint16_t(y.seen<<1|(free?1:0));y.n=uint8_t(std::min<int>(y.n+1,16));}
 // The way from one square to a neighbor: 0 east, 1 north, 2 west, 3 south.
 Way*way(int ix,int iy,int k){if(k==0)return &slot(ix,iy).way[0];if(k==1)return &slot(ix,iy).way[1];return k==2?(in(ix-1,iy)?&slot(ix-1,iy).way[0]:nullptr):(in(ix,iy-1)?&slot(ix,iy-1).way[1]:nullptr);}
 // seeds: where smoke is made or was made. budget: rays this frame. wind: m/s. Returns whether anything around is under a roof.
 template<class Ray,class Ground>bool update(const std::vector<V>&seeds,V wind,int budget,double t,Ray&&ray,Ground&&ground){rays=0;if(!any||seeds.empty())return false;
  const bool plan=t>=next;if(plan){next=t+.1;todo.clear();for(auto&c:cells)c.reach=c.close=false;std::vector<std::pair<int,int>> q;
   for(auto&p:seeds){const int ix=at(p.x),iy=at(p.y);if(!in(ix,iy))continue;Cell&c=slot(ix,iy);if(c.reach)continue; /* the own car comes first */if(c.kind!=NEW&&std::abs(c.floor-p.z)>2.2f)change(c,p.z);if(c.kind==NEW)c.floor=p.z;if(!c.reach){c.reach=true;q.push_back({ix,iy});}}
   for(size_t i=0;i<q.size();i++){auto[ix,iy]=q[i];Cell&c=slot(ix,iy);if(c.kind==NEW||t>=c.due)todo.push_back({ix,iy});if(c.kind!=ROOF)continue;
    for(int k=0;k<4;k++){const int jx=ix+DX[k],jy=iy+DY[k];if(!in(jx,jy))continue;Way*w=way(ix,iy,k);Cell&b=slot(jx,jy);if(b.kind==NEW)b.floor=c.floor; /* rays start from its middle: it needs a height */
     if(w->open()<=0||b.reach)continue;if(b.kind==ROOF&&std::abs(b.floor-c.floor)>2.2f)change(b,c.floor);if(!b.reach){b.reach=true;q.push_back({jx,jy});}}}
   // Then what is near but not under the same roof, the nearest first: an awning, the other half of a bridge, the building next door. One look is enough where nothing was found.
   std::vector<std::pair<int,int>> e;for(auto&p:seeds){const int ix=at(p.x),iy=at(p.y);if(in(ix,iy)&&!slot(ix,iy).close)slot(ix,iy).close=true,e.push_back({ix,iy});}const size_t first=e.size();
   for(size_t i=0;i<e.size();i++){auto[ix,iy]=e[i];const float fl=slot(ix,iy).floor;Cell&c=slot(ix,iy);if(!c.reach&&(c.kind==NEW||t>=c.due+(c.kind==OPEN?114:0)))todo.push_back({ix,iy});
    for(int k=0;k<4;k++){const int jx=ix+DX[k],jy=iy+DY[k];if(!in(jx,jy))continue;bool near_=false;for(size_t j=0;j<first;j++)near_|=(jx-e[j].first)*(jx-e[j].first)+(jy-e[j].second)*(jy-e[j].second)<=NEAR_*NEAR_;if(!near_)continue;Cell&b=slot(jx,jy);if(b.close)continue;b.close=true;if(b.kind==NEW&&!b.asking)b.floor=fl;e.push_back({jx,jy});}}
   solve(wind);}
  int left=budget;for(auto[ix,iy]:todo){if(rays>=left)break;Cell&c=slot(ix,iy);if(c.kind==NEW||t>=c.due)look(c,c.floor,ray,ground,t);}
  // The ways: first those hardly known, then all in turn; those at the edge to the outside twice as often.
  for(int pass=0;pass<2&&rays<left;pass++)for(int i=0;i<N*N&&rays<left;i++){const int j=(round+i)%(N*N);Cell&c=cells[j];if(!c.reach||c.kind!=ROOF||!in(c.ix,c.iy))continue;
    for(int k=0;k<4;k++){if(!in(c.ix+DX[k],c.iy+DY[k]))continue;Way*w=way(c.ix,c.iy,k);
     if(pass==0?w->n<8:t>=w->due){look_way(c,*w,k,ray,t); /* always from under the roof: the other side may be outside, past a corner */ if(pass==1&&!w->waits){const bool edge=slot(c.ix+DX[k],c.iy+DY[k]).kind!=ROOF;w->due=t+(edge?.35:1.2);}if(rays>=left){round=j;break;}}}}
  // Ceilings nothing leads to any more, such as in the building the car just left: one now and then, so that they are known to be there still.
  if(rays<left&&plan){for(int i=0;i<N*N;i++){const int j=(idle+i)%(N*N);Cell&c=cells[j];if(c.kind==ROOF&&!c.reach&&in(c.ix,c.iy)&&(c.asking||t>=c.due+6)){look(c,c.floor,ray,ground,t);idle=c.asking?j:j+1;break;}}}
  return roofed>0;}
 // Air flows through the building like water through a net: outside the wind sets the pressure, walls let nothing through, openings as much as they are open, and the way through a wide hall slows it down.
 void solve(V wind){std::vector<Cell*> r;roofed=0;for(auto&c:cells){c.part=-1;c.dist=1e3f;if(c.kind==ROOF&&c.reach&&in(c.ix,c.iy))r.push_back(&c);else if(c.kind==OPEN){c.px=-(c.ix+.5f)*S;c.py=-(c.iy+.5f)*S;}}
  roofed=(int)r.size();closedness=0;parts=0;lows=0;known=0;auto o=std::make_shared<AirOut>();o->x=ox*S;o->y=oy*S;for(int i=0;i<N*N;i++){const Cell&c=cells[i],&e=other[i];if(!in(c.ix,c.iy))continue;const int n=(c.iy-oy)*N+c.ix-ox;auto&w=o->c[n];auto&l=o->low[n];
   if(c.kind==ROOF){known++;if(!c.reach){if(out){const int x=int(std::lround((c.ix*S-out->x)/S)),y=int(std::lround((c.iy*S-out->y)/S));if(x>=0&&y>=0&&x<N&&y<N&&out->c[y*N+x].closed>=0&&std::abs(out->c[y*N+x].ceil-c.ceil)<1.1f)w=out->c[y*N+x];}w.closed=.02f;w.ceil=c.ceil;w.floor=c.floor;w.rain=0;w.top=c.ceil+.8f;if(!c.way[0].n&&!c.way[1].n)w.wx=std::clamp(wind.x*.5f,-25.f,25.f),w.wy=std::clamp(wind.y*.5f,-25.f,25.f);}} // nothing leads there any more: its ceiling stays
   if(e.kind==ROOF&&e.ix==c.ix&&e.iy==c.iy&&std::abs(e.floor-c.floor)>1.9f){lows++;l={e.ceil,e.floor,e.ceil+.8f};if(c.floor>e.ceil)l.top=std::min(l.top,std::max(c.floor-.05f,e.ceil+.15f));}}
  if(r.empty()){if(!known&&!lows)out=nullptr;else{o->on=true;out=o;}return;}
  struct Link{Cell*b;float g;int k;};std::vector<std::array<Link,4>> l(r.size());std::vector<Cell*> f;
  for(size_t i=0;i<r.size();i++)for(int k=0;k<4;k++){Cell&c=*r[i];l[i][k]={nullptr,0,k};if(!in(c.ix+DX[k],c.iy+DY[k]))continue;Cell&b=slot(c.ix+DX[k],c.iy+DY[k]);Way*w=way(c.ix,c.iy,k);if(b.kind==NEW||w->n<4||w->open()<=0)continue;l[i][k]={&b,w->open(),k};if(b.kind==OPEN&&c.dist>1.5f){c.dist=1.5f;}}
  // distance to the open air
  for(auto*c:r)if(c->dist<9)f.push_back(c);std::vector<int> no(N*N,-1);for(size_t i=0;i<r.size();i++)no[r[i]-cells.data()]=int(i);
  for(size_t q=0;q<f.size();q++){Cell*c=f[q];for(auto&x:l[no[c-cells.data()]])if(x.b&&x.b->kind==ROOF&&x.b->dist>c->dist+S){x.b->dist=c->dist+S;f.push_back(x.b);}}
  auto slow=[&](const Cell*c){return std::exp(-std::min(c->dist,60.f)/28);};
  for(size_t i=0;i<r.size();i++)for(auto&x:l[i])if(x.b)x.g*=.5f*(slow(r[i])+(x.b->kind==ROOF?slow(x.b):1.f));
  for(int n=0;n<8;n++)for(size_t q=0;q<r.size();q++){const size_t i=n&1?r.size()-1-q:q;Cell&c=*r[i];float s=0,a=0,b=0;for(auto&x:l[i])if(x.b)s+=x.g,a+=x.g*x.b->px,b+=x.g*x.b->py;if(s>0){c.px+=(a/s-c.px)*1.5f;c.py+=(b/s-c.py)*1.5f;}}
  // Through one small opening a room only slowly takes on the pressure outside it, step by step from square to square. So each part is set as a whole: as much has to flow in as out. Without this a door that opens looks like a storm at first.
  {std::vector<char> was(r.size(),0);for(size_t i=0;i<r.size();i++){if(was[i])continue;std::vector<size_t> q{i};was[i]=1;for(size_t n=0;n<q.size();n++)for(auto&x:l[q[n]])if(x.b&&x.b->kind==ROOF){const int j=no[x.b-cells.data()];if(j>=0&&!was[j])was[j]=1,q.push_back(j);}
    for(int turn=0;turn<6;turn++){float g=0,a=0,b=0;for(size_t n:q)for(auto&x:l[n])if(x.b&&x.b->kind==OPEN)g+=x.g,a+=x.g*(x.b->px-r[n]->px),b+=x.g*(x.b->py-r[n]->py);if(g<=0)break;for(size_t n:q)r[n]->px+=a/g,r[n]->py+=b/g;
     for(int s_=0;s_<12;s_++)for(size_t k=0;k<q.size();k++){const size_t n=q[s_&1?q.size()-1-k:k];Cell&c=*r[n];float s=0,u=0,v=0;for(auto&x:l[n])if(x.b)s+=x.g,u+=x.g*x.b->px,v+=x.g*x.b->py;if(s>0)c.px+=(u/s-c.px)*1.5f,c.py+=(v/s-c.py)*1.5f;}}}}
  // Each closed-off part: how much air it holds, how much of it is replaced each second
  for(size_t i=0;i<r.size();i++){if(r[i]->part>=0)continue;const int part=parts++;std::vector<size_t> q{i};r[i]->part=part;float vol=0,flow=0,hole=0;for(size_t n=0;n<q.size();n++){Cell&c=*r[q[n]];const float h=std::max(1.5f,c.ceil-c.floor);vol+=S*S*h;
    for(auto&x:l[q[n]]){if(!x.b)continue;if(x.b->kind==ROOF){if(x.b->part<0){x.b->part=part;q.push_back(no[x.b-cells.data()]);}continue;}const float A=S*h*way(c.ix,c.iy,x.k)->open();hole+=A;flow+=.5f*S*h*x.g*std::abs(((c.px-x.b->px)*wind.x+(c.py-x.b->py)*wind.y)/S);}}
   const float change=(flow+hole*(.12f+.04f*len(wind)))/std::max(vol,1.f)+.00015f,closed=.01f/(change+.01f);closedness=std::max(closedness,closed);exchange=change;
   for(size_t n:q){Cell&c=*r[n];auto&w=o->c[(c.iy-oy)*N+c.ix-ox];w.closed=closed;w.ceil=c.ceil;w.floor=c.floor;w.top=c.ceil+.8f;{const auto&l=o->low[(c.iy-oy)*N+c.ix-ox];if(l.top>-1e8f&&l.floor>c.ceil)w.top=std::min(w.top,std::max(l.floor-.05f,c.ceil+.15f));}float v[4]{};w.rain=0;for(auto&x:l[n])if(x.b){v[x.k]=x.g*((c.px-x.b->px)*wind.x+(c.py-x.b->py)*wind.y)/S;if(x.b->kind==OPEN){const float e=way(c.ix,c.iy,x.k)->open();w.ex+=DX[x.k]*e;w.ey+=DY[x.k]*e;w.rain=std::max(w.rain,e*std::min(.5f,len(wind)/16));}}
    w.wx=std::clamp(.5f*(v[0]-v[2]),-25.f,25.f);w.wy=std::clamp(.5f*(v[1]-v[3]),-25.f,25.f);const float el=std::hypot(w.ex,w.ey);if(el>1)w.ex/=el,w.ey/=el;}}
  // Walls: where most looks from one square to the next were stopped. They stand where the rays met them.
  for(auto*c:r)for(int k=0;k<4;k++){if(!in(c->ix+DX[k],c->iy+DY[k]))continue;Way*w=way(c->ix,c->iy,k);if(w->n<4||w->open()>.3f||w->at<=0)continue;const int ax=k==2?c->ix-1:c->ix,ay=k==3?c->iy-1:c->iy;auto&p=o->c[(ay-oy)*N+ax-ox];if(k%2){p.wallN=std::min(w->at,S-.01f);p.turnN=w->turn;}else{p.wallE=std::min(w->at,S-.01f);p.turnE=w->turn;}
    if(p.closed<0&&p.ceil==0)p.ceil=c->ceil,p.floor=c->floor,p.top=c->ceil+.8f;}
  o->on=true;o->closed=closedness;V m{};for(auto*c:r)m=m+mid(*c);middle=m*(1.f/r.size());out=o;}
};
}
