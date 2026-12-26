#pragma once
// Asks the game with rays what stands somewhere, for roofs and for walls alike. An answer can come at once, some frames later, or not at all, and "no answer yet" is never taken for "nothing there".
// Every question is remembered until it is answered, so whoever needs several answers just asks for all of them again in the next frame and pays only for what is new.
// Nothing here talks to the game itself: the caller gives two functions, start and result.
#include "walls.hpp"
#include <algorithm>
#include <cstring>
#include <memory>
namespace smoke{
struct Rays{
 enum Use{ROOFS,WALLS,USES};
 // How the game can be asked. later: the kind that may answer some frames after. Flags -1 and options 4 and 7 are what VISE uses; the game's own scripts ask with flags 95 and option 4 (story mode, answer read at once), or with option 7 (src/ray_flags.py lists every such place).
 // Option 6 was this mod's own choice for walls up to 4.1.5: it leaves out wire fences.
 struct Way{bool later;int32_t flags,option;const char*name;};
 static constexpr Way WAYS[]={{false,-1,4,"at once, option 4"},{false,-1,6,"at once, option 6"},{false,-1,7,"at once, option 7"},{false,95,4,"at once, as the game's story asks"},{true,-1,4,"later, option 4"},{true,95,7,"later, as the game's scripts ask"},{true,17,7,"later, flags 17"},{true,0x101,7,"later, flags 0x101"},{false,17,7,"at once, flags 17"}};static constexpr int NW=9;
 static constexpr int FIRST[USES]={0,1};
 struct Count{long asked=0,answered=0,late=0,failed=0;};
 struct State{int way=0,streak=0,tried=1;double since=-1,good=-1e9,first=-1; /* first: the first question since the last answer */ bool ever=false;Count now,all;int left=0,turned=0;int status=-9;};std::array<State,USES> use{State{FIRST[0]},State{FIRST[1]}};
 struct Ask{float k[6]{};int8_t who=-1;uint8_t state=0;int8_t way=0;bool seen_late=false;int32_t id=0;double at=0,polled=-1;Looked got;};enum:uint8_t{EMPTY,PENDING,DONE,FAILED};
 static constexpr int SIZE=1024,NEAR_=16;std::vector<Ask> table=std::vector<Ask>(SIZE);std::array<double,NW> worked{-1e9,-1e9,-1e9,-1e9,-1e9,-1e9,-1e9,-1e9,-1e9};double now=0;int open=0,started=0;
 // A new frame. The budgets say how many new questions each use may start.
 void frame(double t,int roofs,int walls){now=t;use[ROOFS].left=roofs;use[WALLS].left=walls;}
 int best(Use u)const{int w=-1;for(int i=0;i<NW;i++)if(now-worked[i]<20&&(w<0||worked[i]>worked[w]))w=i;return w;}
 void good(Use u,int way){State&s=use[u];s.now.answered++;s.all.answered++;s.streak=0;s.good=now;s.since=s.first=-1;s.ever=true;s.tried=1;worked[way]=now;}
 // Too many without an answer: ask another way. First the one that answers the others right now, then the rest in turn.
 void bad(Use u,int way,int status){State&s=use[u];s.now.failed++;s.all.failed++;s.status=status;if(way!=s.way)return;if(s.since<0)s.since=now;if(++s.streak<12||now-s.since<.5)return;const int b=best(u);s.way=b>=0&&b!=s.way?b:(s.way+1)%NW;s.streak=0;s.since=now;s.tried++;s.turned++;}
 // No answer at all although it was asked: something else has to tell where the roofs are.
 bool silent(Use u)const{return use[u].first>=0&&now-use[u].first>1.2;}
 void rested(Use u){use[u].first=use[u].since=-1;} /* nothing was asked for a while: that is no silence */
 // start(way,from,to) gives a number, 0 if the game did not take it. result(number,hit) gives 0 failed, 1 not ready, 2 ready; hit is left without a value if nothing was hit. Answers from before 'after' do not count any more.
 template<class Start,class Result>Looked ask(Use u,V a,V b,double after,Start&&start,Result&&result){Ask q;const float k[6]{a.x,a.y,a.z,b.x,b.y,b.z};uint32_t h=2166136261u+u;for(float f:k){uint32_t x;memcpy(&x,&f,4);h=(h^x)*16777619u;h^=h>>15;}State&s=use[u];
  Ask*e=nullptr,*free_=nullptr;for(int i=0;i<NEAR_;i++){Ask&x=table[(h+i)&(SIZE-1)];if(x.state!=EMPTY&&now-x.at>4){if(x.state==PENDING)open--;x.state=EMPTY;}if(x.state==EMPTY){if(!free_)free_=&x;continue;}if(x.who==u&&!memcmp(x.k,k,sizeof k)){e=&x;break;}}
  const auto take=[&](Ask&x){Looked got;x.polled=now;const int st=result(x.id,got);if(st==2){if(x.state==PENDING)open--;x.state=DONE;x.got=got;good(u,x.way);return got;}
   if(st==1){if(x.state!=PENDING){x.state=PENDING;open++;}if(!x.seen_late){x.seen_late=true;s.now.late++;s.all.late++;}if(now-x.at<2)return Looked{};}
   if(x.state==PENDING)open--;x.state=FAILED;x.polled=now;bad(u,x.way,st);return Looked{};};
  if(e){if(e->state==DONE&&e->at>=after)return e->got;if(e->state==PENDING)return e->polled==now?Looked{}:take(*e);if(e->state==FAILED&&now-e->polled<.05)return Looked{};free_=e;} /* failed: the same question again, a little later */
  if(!free_||s.left<=0||open>=64)return Looked{};s.left--;started++;if(s.first<0)s.first=now;s.now.asked++;s.all.asked++;Ask&x=*free_;x=Ask{};memcpy(x.k,k,sizeof k);x.who=int8_t(u);x.way=int8_t(s.way);x.at=now;x.id=start(WAYS[s.way],a,b);
  if(!x.id){x.state=FAILED;x.polled=now;bad(u,x.way,-1);Looked r;r.asked=true;return r;}Looked r=take(x);r.asked=true;return r;}
};
}
