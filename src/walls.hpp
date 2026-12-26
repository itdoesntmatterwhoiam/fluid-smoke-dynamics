#pragma once
// Everything solid around the car and the smoke: walls, pillars, fences, containers, overhangs. The game is asked with rays what stands there, a few per frame, all the way around.
// This does not depend on a ceiling. What was found is remembered by place, not by direction, and stays until a ray goes through it.
#include "params.hpp"
#include <algorithm>
#include <array>
#include <optional>
#include <vector>
namespace smoke{
// A piece of wall: a point on it, the direction it faces, half its width, how high it reaches and where it begins (world heights; bottom far below: it stands on the ground). full: half its width when a ray last met it.
struct WallPatch{V p,n;float half=0,top=0,bottom=-1e9f,full=0;};
struct RayHit{V p,n;};
// What a ray says. LATER: no answer yet, or none this time. That is not the same as FREE.
struct Looked{enum Kind:uint8_t{LATER,FREE,HIT}kind=LATER;bool asked=false;RayHit hit{};Looked()=default;Looked(const std::optional<RayHit>&h):kind(h?HIT:FREE),asked(true){if(h)hit=*h;}explicit operator bool()const{return kind==HIT;}const RayHit*operator->()const{return &hit;}};
struct WallFinder{
 static constexpr int DIRS=96,MOST=400;static constexpr float REACH=15;
 std::vector<WallPatch> all;int dir=0,turns=0;
 struct Open{int dir=-1;V center,slope;float ground=0,shift=0;int turns=0;bool high=false;};std::array<Open,16> open{};bool again=false; /* again: the ray asked now may have been answered already */ // directions whose answers are still on the way, asked from where the car was then
 void forget(){all.clear();dir=turns=0;open={};}
 static float flat(V a){return std::hypot(a.x,a.y);}
 // A new piece is joined with what is known of the same wall there, up to 2.4 m wide.
 void add(const WallPatch&w){const V u{-w.n.y,w.n.x,0};for(auto&q:all){if(dot(q.n,w.n)<.8f||(q.bottom<-1e8f)!=(w.bottom<-1e8f))continue;const V e=q.p-w.p;if(std::abs(dot(e,w.n))>.3f)continue;const float l=e.x*u.x+e.y*u.y;if(std::abs(l)>q.half+w.half)continue;
   const float lo=std::min(-w.half,l-q.half),hi=std::max(w.half,l+q.half);if(hi-lo>2.4f){if(l-q.half<=-w.half&&l+q.half>=w.half){q.top=w.top;q.bottom=w.bottom;q.full=q.half;return;}continue;}
   q.p=V{w.p.x+u.x*(lo+hi)*.5f,w.p.y+u.y*(lo+hi)*.5f,w.p.z};q.n=w.n;q.half=q.full=(hi-lo)*.5f;q.top=w.top;q.bottom=w.bottom;return;}if(all.size()<MOST)all.push_back(w),all.back().full=w.half;}
 // One direction. Four heights over the road tell a barrier from a wall, and one round in four also finds what begins higher up. Returns false while an answer is missing; what was known there stays until then.
 template<class Ray>bool piece(Ray&&ray,const Open&o){const float a=6.2831853f*(o.dir+o.shift)/DIRS;V d{std::cos(a),std::sin(a),0};d.z=o.slope.x*d.x+o.slope.y*d.y;
  static constexpr float up[]={.5f,1.4f,2.8f,5.5f},top[]={.95f,2.1f,4.f,14.f};WallPatch found[4];int n=0;float r_[4],free_[4]{0,0,0,0},last=0;bool on=false;int looked=0;
  for(int k=0;k<4;k++){const V from{o.center.x,o.center.y,o.ground+up[k]};if(k&&!on&&!o.high)break;const float far_=on&&!o.high?std::min(REACH,last+.6f):REACH;const Looked h=ray(from,from+d*far_);if(h.kind==Looked::LATER)return false;looked=k+1;free_[k]=far_;
   if(!h){on=false;continue;}const float r=flat(h->p-from);free_[k]=r;V m{h->n.x,h->n.y,0};const float l=len(m);if(std::abs(h->n.z)>.45f||l<.3f||r<.3f){on=false;continue;}m=m*(1/l);if(dot(m,d)>0)m=m*-1.f; // too flat: a slope, no wall
   if(!on||std::abs(r-last)>.6f){WallPatch&w=found[n];r_[n++]=r;w=WallPatch{};w.p=h->p;w.n=m;w.half=std::clamp(.65f*r*6.2831853f/DIRS/std::max(.25f,std::abs(dot(m,d))),.12f,1.2f);if(k)w.bottom=h->p.z-(up[k]-up[k-1])*.5f;}
   found[n-1].top=h->p.z-up[k]+top[k];last=r;on=true;}
  // Where a ray went through, nothing stands any more: the piece ends there, and what is left of it is the larger part.
  for(auto&q:all){const V e=q.p-o.center;const float along=dot(q.n,d);if(std::abs(along)<.12f)continue;const float t=(q.n.x*e.x+q.n.y*e.y)/along;if(t<=0)continue;const V x=o.center+d*t-q.p;const float l=x.x*-q.n.y+x.y*q.n.x;if(std::abs(l)>q.half)continue;
   bool through=false,stands=false;for(int k=0;k<looked;k++){const float z=o.ground+up[k]+d.z*t;if(z<q.bottom||z>q.top)continue;if(t<free_[k]-.45f)through=true;else stands=true;}if(!through||stands)continue;
   const float lo=l>0?-q.half:l+.03f,hi=l>0?l-.03f:q.half,c=(lo+hi)*.5f;q.p.x+=-q.n.y*c;q.p.y+=q.n.x*c;q.half=(hi-lo)*.5f;}
  std::erase_if(all,[](auto&q){return q.half<std::max(.1f,q.full*.4f);});for(int i=0;i<n;i++)add(found[i]);return true;}
 // ray(from,to): what it hits, without vehicles and people. count: directions this time.
 template<class Ray> void sweep(Ray&&ray,V center,float ground,V slope,int count){
  again=true;for(auto&o:open)if(o.dir>=0&&(piece(ray,o)||++o.turns>60))o.dir=-1;
  again=false;for(int i=0;i<count;i++){Open*o=nullptr;for(auto&x:open)if(x.dir<0){o=&x;break;}if(!o)return;dir=(dir+37)%DIRS;if(!dir)turns++;bool waits=false;for(auto&x:open)waits|=x.dir==dir;if(waits)continue;
   const Open q{dir,center,slope,ground,turns%2?std::fmod(turns*.618034f,1.f):0.f,0,turns%4==1};if(!piece(ray,q))*o=q;}} // every other round looks between the directions of the one before, so that narrow pillars are met too
 // The nearest pieces first: only so many can be used at once.
 void list(std::vector<WallPatch>&o,V near_,size_t most=96)const{o.assign(all.begin(),all.end());const auto d=[&](const WallPatch&w){return flat(w.p-near_);};std::sort(o.begin(),o.end(),[&](auto&a,auto&b){return d(a)<d(b);});if(o.size()>most)o.resize(most);}
 // Pieces far behind the car and its smoke are let go. They are found again when it comes back.
 void leave(V a,V b){std::erase_if(all,[&](auto&w){return flat(w.p-a)>REACH+8&&flat(w.p-b)>REACH+8;});}
};
}
