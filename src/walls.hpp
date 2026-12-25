#pragma once
// Walls around the car. The game is asked with rays what stands there, a few per frame, all the way around.
#include "params.hpp"
#include <array>
#include <optional>
#include <vector>
namespace smoke{
// A piece of wall: a point on it, the direction it faces, half its width and how high it reaches (world height).
struct WallPatch{V p,n;float half=0,top=0;};
struct RayHit{V p,n;};
struct WallFinder{
 static constexpr int DIRS=96;static constexpr float REACH=9;
 std::array<WallPatch,DIRS> ring{};int dir=0;
 void forget(){ring={};dir=0;}
 // ray(from,to): what it hits, without vehicles and people. count: directions this time.
 template<class Ray> void sweep(Ray&&ray,V center,float ground,V slope,int count){
  for(int i=0;i<count;i++){dir=(dir+37)%DIRS;const float a=6.2831853f*dir/DIRS;V d{std::cos(a),std::sin(a),0};d.z=slope.x*d.x+slope.y*d.y;WallPatch w;float first=0;
   // Four heights over the road tell a barrier from a wall. What does not stand there at knee height is no wall for smoke on the road.
   static constexpr float up[]={.5f,1.4f,2.8f,5.5f},top[]={.95f,2.1f,4.f,14.f};
   for(int k=0;k<4;k++){const V from{center.x,center.y,ground+up[k]};const float far_=k?std::min(REACH,first+.6f):REACH;auto h=ray(from,from+d*far_);if(!h)break;
    if(std::abs(h->n.z)>.45f)break;const float r=len(V{h->p.x-from.x,h->p.y-from.y,0});V n{h->n.x,h->n.y,0};const float l=len(n);if(l<.3f||r<.3f)break;n=n*(1/l);if(dot(n,d)>0)n=n*-1.f; // too flat: a slope, no wall
    if(!k){first=r;w.p=h->p;w.n=n;w.half=std::clamp(.65f*r*6.2831853f/DIRS/std::max(.25f,std::abs(dot(n,d))),.12f,1.2f);}w.top=h->p.z-up[k]+top[k];}
   ring[dir]=w;}}
 void list(std::vector<WallPatch>&o)const{o.clear();for(auto&w:ring)if(w.half>0)o.push_back(w);}
};
}
