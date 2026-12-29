// Prints the share of asphalt smoke per ground in dry, wet and snowy weather, and checks the rules.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <string>
#include <vector>
#include "../src/params.hpp"
using namespace smoke;
int main(){Options o;o.noWet=false;int bad=0;auto ck=[&](bool b,const char*n){if(!b){printf("FAILED %s\n",n);bad++;}};printf("%-10s dry  damp wet  snow\n","");
 for(int i=0;i<GROUNDS;i++){Ground g=(Ground)i;printf("%-10s %.2f %.2f %.2f %.2f\n",GROUND_NAMES[i],ground_share(g,0,0,o),ground_share(g,.5f,0,o),ground_share(g,1,0,o),ground_share(g,0,1,o));}
 ck(ground_share(ASPHALT,0,0,o)==1,"dry asphalt is the reference");ck(std::abs(ground_share(ASPHALT,1,0,o)-o.wetRoad)<1e-5,"soaked asphalt = wet road share");ck(ground_share(ASPHALT,0,1,o)==0,"snow covers the road");
 {Options w;w.noWet=true;w.wetRoad=1;for(auto&x:w.ground)x=1;for(int i=0;i<GROUNDS;i++){Ground g=(Ground)i;ck(ground_share(g,.3f,0,w)==0&&ground_share(g,1,0,w)==0,"wet toggle: nothing on wet ground");ck(g==MUD||ground_share(g,0,0,w)==1,"wet toggle: dry ground is unchanged");}}
 ck(drive_dust(DIRT,0,0,15,0,0)>.1f&&drive_dust(SAND,0,0,15,0,0)>.1f,"dirt and sand give dust");ck(drive_dust(DIRT,0,0,25,0,0)>drive_dust(DIRT,0,0,8,0,0),"more dust with speed");ck(drive_dust(DIRT,0,0,0,0,0)==0,"no dust at a standstill");ck(drive_dust(ASPHALT,0,0,30,1,0)==0&&drive_dust(MUD,0,0,30,1,0)==0&&drive_dust(DIRT,.5f,0,30,1,0)==0&&drive_dust(DIRT,0,.6f,30,1,0)==0,"no dust from roads, mud, wet or snowy ground");ck(drive_dust(ASPHALT,0,0,20,0,1)>0&&drive_dust(ASPHALT,0,0,20,0,1)<drive_dust(DIRT,0,0,20,0,1)*.3f&&drive_dust(ASPHALT,1,0,20,0,1)==0,"Dust From Paved Roads: faint, and only when dry");
 o.ground[DIRT]=1;ck(ground_share(DIRT,0,0,o)==1&&ground_share(DIRT,1,0,o)==0,"soaked dirt acts like mud");o.ground[MUD]=.5f;ck(ground_share(DIRT,1,0,o)==.5f,"the mud slider counts for soaked dirt");
 o.ground[SNOW]=.4f;ck(std::abs(ground_share(ASPHALT,0,1,o)-.4f)<1e-5,"the snow slider counts for snowy roads");
 // snow spray: on snow and ice, or on ground that snow covers, and nowhere else
 {bool k=true;for(int i=0;i<GROUNDS;i++){const Ground g=(Ground)i;k&=(covered(g,0)==SNOW)==(g==SNOW);k&=covered(g,1)==SNOW;}ck(k,"without snowy weather only snow and ice are snow, in snowy weather all ground is");}
 ck(drive_dust(SNOW,0,0,15,0,0)>.1f&&drive_dust(SNOW,0,0,25,0,0)>drive_dust(SNOW,0,0,8,0,0)&&drive_dust(SNOW,0,0,0,0,0)==0,"snow sprays when driving, more with speed, none when standing");
 ck(ground_weight(SNOW)>=ground_weight(SAND),"snow falls back at least as quickly as sand");
 printf(bad?"%d FAILED\n":"all right\n",bad);return bad;}
