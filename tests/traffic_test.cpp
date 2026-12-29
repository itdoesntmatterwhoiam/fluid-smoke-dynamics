#include <windows.h>
#include <new>
#include <cstdlib>
#include <cstdint>
// HUGE_MEMORY=1: the vehicles, their parts and their wheels stand in blocks of 512 MB each, as in the real game, where 4.1 lost its time.
struct Block{uint8_t*at=nullptr;size_t used=0;};inline Block blocks[3];inline const bool huge_=[]{char v[8];return GetEnvironmentVariableA("HUGE_MEMORY",v,8)>0;}();constexpr size_t BIG=size_t(512)<<20;
void*operator new(size_t n){const int k=!huge_?-1:n==0x200?0:n==0x400?1:n>=0x1300&&n<0x1340?2:-1;if(k>=0){auto&b=blocks[k];if(!b.at){b.at=(uint8_t*)VirtualAlloc(nullptr,BIG,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);if(b.at)for(size_t i=0;i<BIG;i+=4096)b.at[i]=1;}if(b.at&&b.used+n+64<BIG){auto*p=b.at+b.used;b.used+=(n+63)&~size_t(63);return p;}}if(void*p=malloc(n?n:1))return p;throw std::bad_alloc();}
void operator delete(void*p)noexcept{for(auto&b:blocks)if(b.at&&(uint8_t*)p>=b.at&&(uint8_t*)p<b.at+BIG)return;free(p);}void operator delete(void*p,size_t)noexcept{operator delete(p);}
// The real game side of the mod (module.cpp) in a small made-up city: any number of cars with full 16-byte IDs, their wheel records in memory as the game keeps them,
// drivers, burnout flags, people under the tires, headlights and a game clock that can run slowly. Everything runs on a clock of its own, so minutes pass in seconds.
// Compiles against any version of the mod (V40 is set for 4.0 and up), so a fault can be shown before and after its repair.
#include <windows.h>
#include <map>
#include <set>
#include <string>
#include <functional>
#include <cstdio>
#include <chrono>
static double cpu_sum=0,cpu_most=0;static int cpu_n=0;
static double fake_clock=1000;static BOOL WINAPI fake_qpc(LARGE_INTEGER*c){LARGE_INTEGER f;QueryPerformanceFrequency(&f);c->QuadPart=LONGLONG(fake_clock*double(f.QuadPart));return TRUE;}
#define QueryPerformanceCounter fake_qpc
#include "module.cpp"
#undef QueryPerformanceCounter
#include <dxgi1_6.h>
namespace {
struct Car{bool rider=false;V rot[2]{},hub[2]{};float hill=0,rise_=0;/* rider: a bike whose wheels steer, lean and turn for real, see bikes_ in traffic_scenes.hpp: rotation and place of its two wheels, height of the road, how steep it is ahead */ float lift[10]{};uint32_t rims=0,gone=0;int sort=0; /* how high each wheel is over the road; bare rims and missing wheels as bits; 1 plane, 2 helicopter, 3 boat, 4 train, 5 quad */ bool grounded()const{for(int i=0;i<wheels;i++)if(lift[i]>.03f&&!(gone>>i&1))return false;return true;} Ent id{};V pos{};float yaw=0,size=.33f,rear=0,lean=0;bool bike=false;uint64_t model=0; /* size: radius of its wheels, rear: of the rear ones if they differ; lean: radians, to the right */ V vel{};float turn[10]{};int wheels=4;bool driver=true,burn=false,engine=true,seen=true,low=false,high=false,leftBroken=false,rightBroken=false;std::vector<uint8_t> body,part;std::vector<std::vector<uint8_t>> rec;std::vector<uint8_t*> list;
 V f()const{return{-std::sin(yaw),std::cos(yaw),0};}V r()const{return{f().y,-f().x,0};}
 float radius(int i)const{return i>1&&rear>0?rear:size;}
 // Where the axle of wheel i is. The road is at 20 m, and a wheel that leans stands on its shoulder.
 V wheel(int i)const{if(rider)return hub[i/2];const float x=bike?std::sin(lean)*(.72f*radius(i)-.5f):i&1?.8f:-.8f,y=bike?(i<2?.62f:-.62f):i<2?1.35f:i>3?-2.6f:-1.35f,R=radius(i);return pos+r()*x+f()*y+V{0,0,20-pos.z+lift[i]+R*(.28f+.72f*std::cos(lean))};}};
struct Body{Ent id;V pos;bool animal=false;float heading=0;};
// What the game says about the kinds of vehicles in traffic_scenes.hpp, model 0x100 and up: class, weight, half width, half length, height
struct Said{int cls;float weight,w,l,h;};const Said SAID[]={{8,90,.33f,.88f,1.1f},{8,115,.35f,.92f,1.1f},{8,210,.4f,1.05f,1.2f},{13,12,.28f,.88f,1.1f},{23,160,.6f,.9f,.6f},{0,850,.75f,1.7f,1.4f},{1,1500,.95f,2.3f,1.4f},{7,1450,1.f,2.25f,1.2f},{9,2200,1.05f,2.35f,1.9f},{20,9000,1.25f,4.3f,3.2f},{11,4200,1.1f,2.f,2.6f}};
const Said*said(uint64_t model){return model>=0x100&&model<0x100+sizeof SAID/sizeof*SAID?SAID+(model-0x100):nullptr;}
int hour_=14;bool rays_=true;std::vector<std::unique_ptr<Car>> cars;std::vector<Body> bodies;Ent player{5,1};bool inside=true;V player_at{};int own=0;double game_ms=0;bool no_step=false,stuck_step=false;float frame_s=1/60.f,step_s=1/60.f;V campos_;std::string ground_mat="ROAD_TARMAC";std::map<int,std::vector<Ent>> sets;int set_no=0;
// A garage around the place 0,0: walls at x -6 and 6, y -9 and 9, a ceiling 3.3 m above the road, a door 3 m wide in the west. asked_solid: how often the game was asked for a wall or a roof
bool garage_=false;float rain_=0;long asked_solid=0;
bool garage_ray(V a,V b,V&at,V&n){static const float B[][6]={{-6.2f,-9.2f,20,-6,-1.5f,23.3f},{-6.2f,1.5f,20,-6,9.2f,23.3f},{6,-9.2f,20,6.2f,9.2f,23.3f},{-6.2f,-9.2f,20,6.2f,-9,23.3f},{-6.2f,9,20,6.2f,9.2f,23.3f},{-6.2f,-9.2f,23.3f,6.2f,9.2f,23.6f},{-200,-200,19,200,200,20}};const V d=b-a;const float A[]={a.x,a.y,a.z},D[]={d.x,d.y,d.z};float best=2;
 for(auto&q:B){float t0=0,t1=1;int ax=-1;bool hit=true;for(int i=0;i<3&&hit;i++){if(std::abs(D[i])<1e-6f){hit=A[i]>q[i]&&A[i]<q[i+3];continue;}float u=(q[i]-A[i])/D[i],v=(q[i+3]-A[i])/D[i];if(u>v)std::swap(u,v);if(u>t0)t0=u,ax=i;t1=std::min(t1,v);hit=t0<=t1;}if(hit&&ax>=0&&t0<best){best=t0;n={ax==0?(d.x>0?-1.f:1.f):0,ax==1?(d.y>0?-1.f:1.f):0,ax==2?(d.z>0?-1.f:1.f):0};}}
 if(best>1)return false;at=a+d*best;return true;}
std::map<std::string,int> called;long total_calls=0;std::set<std::string> no_such;std::map<std::string,uint64_t> nid;std::vector<std::string> nname;std::string all_names;
Car*car_of(uint64_t lo,uint64_t hi){for(auto&c:cars)if(c->id.lo==lo&&c->id.hi==hi)return c.get();return nullptr;}Body*body_of(uint64_t lo,uint64_t hi){for(auto&c:bodies)if(c.id.lo==lo&&c.id.hi==hi)return &c;return nullptr;}
// ---- the game's memory: header, three functions, vehicles and wheels (see wheels_test.cpp)
uintptr_t w_resolve(const Ent*h){auto*c=car_of(h->lo,h->hi);return c?(uintptr_t)c->body.data():0;}uintptr_t w_part(uint32_t id){for(auto&c:cars)if(*(uint32_t*)&c->body[0x9C]==id)return (uintptr_t)c->part.data();return 0;}
void build_memory(){auto*b=(uint8_t*)VirtualAlloc(nullptr,0x0B06D000,MEM_RESERVE,PAGE_EXECUTE_READWRITE);auto page=[&](size_t at){VirtualAlloc(b+at,0x1000,MEM_COMMIT,PAGE_EXECUTE_READWRITE);return b+at;};
 auto*d=(IMAGE_DOS_HEADER*)page(0);d->e_magic=IMAGE_DOS_SIGNATURE;d->e_lfanew=0x80;auto*n=(IMAGE_NT_HEADERS64*)(b+0x80);n->Signature=IMAGE_NT_SIGNATURE;n->FileHeader.TimeDateStamp=0x6AF783D4;n->OptionalHeader.SizeOfImage=0x0B06D000;
 page(0x00D35000);page(0x00437000);uint8_t*f=b+0x00D35050;const uint8_t re[]={0x56,0x48,0x83,0xEC,0x20,0xE8,0x76,0x22,0x70,0xFF,0x48,0x85,0xC0,0x48,0x83,0xC4,0x20,0x5E,0xC3};memcpy(f,re,sizeof re);uint8_t*g=f+10+*(int32_t*)(re+6);page(size_t(g-b)&~size_t(0xFFF));
 const uint8_t go[]={0x48,0xB8,0,0,0,0,0,0,0,0,0xFF,0xE0};memcpy(g,go,sizeof go);*(void**)(g+2)=(void*)&w_resolve;
 f=page(0x0515D000)+0x910;const uint8_t co[]={0x89,0xC8,0x25,0x00,0x00,0x3E,0x00,0x3D,0x00,0x00,0x04,0x00};memcpy(f,co,sizeof co);memcpy(f+12,go,sizeof go);*(void**)(f+14)=(void*)&w_part;
 f=page(0x0552A000)+0xCC0;const uint8_t wh[]={0x41,0x89,0xD0,0x41,0x8D,0x40,0xE2,0x83,0xF8,0x15,0x77,0x21,0x0F,0xB6,0x84,0x01,0xC8,0,0,0,0x3C,0xFF,0x74,0x15,0x48,0x8B,0x89,0x98,0,0,0,0x48,0x8B,0x04,0xC1,0xC3};memcpy(f,wh,sizeof wh);f[0x2D]=0x31;f[0x2E]=0xC0;f[0x2F]=0xC3;}
Car&add(Ent id,V pos,float yaw=0,int wheels=4){auto c=std::make_unique<Car>();c->id=id;c->pos=pos;c->yaw=yaw;c->wheels=wheels;static uint32_t no=0x40007;c->body.resize(0x200);*(uint32_t*)&c->body[0x9C]=no++;c->part.resize(0x400);c->rec.assign(wheels,std::vector<uint8_t>(0x1300));for(auto&w:c->rec){*(uint8_t**)&w[0x1160]=c->body.data();c->list.push_back(w.data());}
 *(uint32_t*)&c->part[0x94]=wheels;*(uint8_t***)&c->part[0x98]=c->list.data();memset(&c->part[0xC8],0xFF,22);for(int i=0;i<wheels;i++)c->part[0xC8+i]=(uint8_t)i;cars.push_back(std::move(c));return *cars.back();}
// ---- the game's functions
uint64_t two(float a,float b){uint32_t x,y;memcpy(&x,&a,4);memcpy(&y,&b,4);return x|(uint64_t(y)<<32);}
std::function<float(vise_native_ctx_v1*)> road_z;
vise_status_t VISE_CALL w_call(void*,uint64_t h,vise_native_ctx_v1*c){const std::string&n=nname[h-1000];called[n]++;total_calls++;auto has=[&](const char*s){return n.find(s)!=n.npos;};
 auto V3=[&](V v){c->returns[0]=two(v.x,v.y);c->returns[1]=two(v.z,0);c->return_count=2;return VISE_OK;};auto I=[&](uint64_t v){c->returns[0]=v;c->return_count=1;return VISE_OK;};auto F_=[&](float v){return I(two(v,0));};auto E=[&](Ent e){c->returns[0]=e.lo;c->returns[1]=e.hi;c->return_count=2;return VISE_OK;};
 Car*a=car_of(c->args[0],c->args[1]);Body*b=a?nullptr:body_of(c->args[0],c->args[1]);const bool me=c->args[0]==player.lo&&c->args[1]==player.hi;
 static Ent met{};static bool stood=false;static V stood_at{},stood_n{};if(has("SHAPE_TEST_LOS_PROBE")){V f,g_;memcpy(&f,c->args,8);memcpy(&f.z,&c->args[1],4);memcpy(&g_,&c->args[2],8);memcpy(&g_.z,&c->args[3],4);met={};stood=false;if(const bool tire=std::abs(f.z-g_.z-.53f)<.02f&&len(f-g_)<.6f;!tire){asked_solid++;if(garage_&&rays_)stood=garage_ray(f,g_,stood_at,stood_n);return I(1);}if(rays_)for(auto&x:bodies){const V d=f-x.pos,l{-std::sin(x.heading),std::cos(x.heading),0};const float u=dot(d,l);if(std::abs(u)<.95f&&std::abs(d.x*l.y-d.y*l.x)<.16f&&std::abs(d.z)<.8f)met=x.id;}return I(1);}
 if(has("GET_SHAPE_TEST_RESULT")){int q=met.valid()||stood;memcpy((void*)c->args[1],&q,4);if(stood){memcpy((void*)c->args[2],&stood_at,12);memcpy((void*)c->args[3],&stood_n,12);Ent none{};memcpy((void*)c->args[4],&none,16);return I(2);}if(q)memcpy((void*)c->args[4],&met,16);return I(rays_?2:0);}
 if(has("PLAYER_PED_ID"))return E(player);if(has("IS_PED_IN_ANY"))return I(me&&inside);if(has("GET_VEHICLE_PED_IS_USING"))return E(cars[own]->id);if(has("DOES_ENTITY_EXIST"))return I(a!=nullptr);
 if(has("ENTITIES_NEAR_POINT")){V p;memcpy(&p,c->args,12);float r;memcpy(&r,&c->args[2],4);auto&s=sets[(int)c->args[3]];const int k=(int)c->args[4];if(k==2){for(auto&x:cars)if(len(x->pos-p)<r)s.push_back(x->id);}else if(k==1)for(auto&x:bodies)if(len(x.pos-p)<r)s.push_back(x.id);return I(s.size());}
 if(has("CREATE_ITEMSET")){sets[++set_no];return I(set_no);}if(has("DESTROY_ITEMSET")){sets.erase((int)c->args[0]);return I(0);}if(has("GET_ITEMSET_SIZE"))return I(sets[(int)c->args[0]].size());if(has("GET_INDEXED_ITEM"))return I(c->args[1]*1000+c->args[0]+1);
 if(has("_FROM_INDEXED_ITEM")){auto&s=sets[int(c->args[0]/1000)];const size_t i=c->args[0]%1000-1;return E(i<s.size()?s[i]:Ent{});}
 if(has("IS_ENTITY_A_PED"))return I(b!=nullptr||me);if(has("IS_ENTITY_A_VEHICLE"))return I(a!=nullptr);if(has("IS_PED_HUMAN"))return I(b&&!b->animal);if(has("IS_ENTITY_DEAD")||has("IS_PED_DEAD")||has("IS_PED_RAGDOLL"))return I(b!=nullptr);
 if(has("IS_VEHICLE_IN_BURNOUT"))return I(a&&a->burn);if(has("ON_ALL_WHEELS"))return I(!a||a->grounded());if(has("IS_VEHICLE_TYRE_BURST")){static const int to[]={0,1,4,5,2,3,0,2};return I(a&&c->args[2]<8&&(a->rims>>to[c->args[2]]&1));}if(has("IS_ENTITY_VISIBLE"))return I(!a||a->seen);if(has("GET_ENTITY_ALPHA"))return I(255);if(has("GET_DRIVER_OF_VEHICLE"))return E(a&&a->driver?(a==cars[own].get()&&inside?player:Ent{a->id.lo^0x55,a->id.hi+9}):Ent{});if(has("ENGINE_RUNNING"))return I(a&&a->engine);
 if(has("GET_ENTITY_COORDS"))return V3(a?a->pos:b?b->pos:me?(inside?cars[own]->pos:player_at):V{});if(has("FORWARD_VECTOR"))return V3(a?a->f():b?V{-std::sin(b->heading),std::cos(b->heading),0}:V{0,1,0});if(has("SPEED_VECTOR"))return V3(a?a->vel:V{});if(has("ROTATION_VELOCITY"))return V3({});
 if(has("IS_THIS_MODEL_A_PLANE"))return I(c->args[0]==0x201);if(has("IS_THIS_MODEL_A_HELI"))return I(c->args[0]==0x202);if(has("IS_THIS_MODEL_A_BOAT"))return I(c->args[0]==0x203);if(has("IS_THIS_MODEL_A_TRAIN"))return I(c->args[0]==0x204);if(has("IS_THIS_MODEL_A_QUADBIKE"))return I(c->args[0]==0x205);
 if(has("GET_ENTITY_MODEL"))return I(a&&a->sort?0x200+a->sort:a?a->model?a->model:a->bike?0x77ull:a->wheels>4?0x66ull:0x55ull:0x44ull);if(has("IS_THIS_MODEL_A_BIKE"))return I(c->args[0]==0x77||(c->args[0]>=0x100&&c->args[0]<0x103));if(has("IS_THIS_MODEL_A_BICYCLE"))return I(c->args[0]==0x103);if(a&&said(a->model)){if(has("GET_VEHICLE_CLASS"))return I(said(a->model)->cls);if(has("ENTITY_MASS"))return F_(said(a->model)->weight);}
 if(has("GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS")){V o;memcpy(&o.x,&c->args[2],8);memcpy(&o.z,&c->args[3],4);if(!a)return V3({});const V u=a->r()*std::sin(a->lean)+V{0,0,std::cos(a->lean)},q=a->r()*std::cos(a->lean)-V{0,0,std::sin(a->lean)};return V3(a->pos+q*o.x+a->f()*o.y+u*o.z);}if(has("GET_MODEL_DIMENSIONS")&&c->args[0]==0x201){alignas(16) float x[4]={-14,-17,-.55f,0},y[4]={14,17,5,0};memcpy((void*)c->args[1],x,16);memcpy((void*)c->args[2],y,16);return I(1);}if(has("GET_MODEL_DIMENSIONS")){if(auto*q=said(c->args[0])){alignas(16) float x[4]={-q->w,-q->l,-.55f,0},y[4]={q->w,q->l,q->h-.55f,0};memcpy((void*)c->args[1],x,16);memcpy((void*)c->args[2],y,16);c->return_count=0;return VISE_OK;}const bool t=c->args[0]==0x66,k=c->args[0]==0x77,p=c->args[0]==0x44;alignas(16) float x[4]={t?-1.1f:k?-.35f:p?-.3f:-.95f,t?-4.f:k?-.9f:p?-.3f:-2.3f,p?-.9f:-.55f,0},y[4]={t?1.1f:k?.35f:p?.3f:.95f,t?4.f:k?.9f:p?.3f:2.3f,p?.9f:.8f,0};memcpy((void*)c->args[1],x,16);memcpy((void*)c->args[2],y,16);c->return_count=0;return VISE_OK;}
 if(has("BONE_INDEX")){const uint32_t q=(uint32_t)c->args[2];static const char*o[]={"wheel_lf","wheel_rf","wheel_lr","wheel_rr","wheel_lm1","wheel_rm1","wheel_lm2","wheel_rm2","wheel_lm3","wheel_rm3"};int r=-1;if(a)for(int i=0;i<a->wheels;i++)if(q==jo(o[i])&&!(a->bike&&i%2))r=a->gone>>i&1?-1:10+i;if(a&&q==jo("headlight_l"))r=30;if(a&&q==jo("headlight_r"))r=31;if(b){static const char*k[]={"SKEL_Pelvis","SKEL_Spine3","SKEL_Head","SKEL_L_Calf","SKEL_R_Calf","SKEL_L_Foot","SKEL_R_Foot"};for(int i=0;i<7;i++)if(q==jo(k[i]))r=40+i;}return I(uint64_t(int64_t(r)));}
 if(has("WORLD_POSITION_OF_ENTITY_BONE")){const int i=(int)c->args[2];if(a)return V3(i>=30?a->pos+a->r()*(i==31?.7f:-.7f)+a->f()*2.2f+V{0,0,.1f}:a->wheel(i-10));if(b){static const float al[]={0,.45f,.75f,-.5f,-.5f,-.9f,-.9f};const V f{-std::sin(b->heading),std::cos(b->heading),0};return V3(b->pos+f*(i>=40?al[i-40]:0));}return V3({});}
 if(has("ROTATION_OF_ENTITY_BONE")){const int i=(int)c->args[2]-10;return V3(a&&a->rider&&i>=0&&i<4?a->rot[i/2]:V{});}if(has("_GET_LIGHTS_STATE"))return I(a&&((uint32_t)c->args[2]==0xC6A2C4F2u?a->low:(uint32_t)c->args[2]==0xE3A0BAC9u?a->high:false));if(has("LEFT_VEHICLE_HEADLIGHT_DAMAGED"))return I(a&&a->leftBroken);if(has("RIGHT_VEHICLE_HEADLIGHT_DAMAGED"))return I(a&&a->rightBroken);
 if(has("GROUND_Z_AND_MATERIAL")){float z=road_z?road_z(c):20.f;{float from;const uint32_t b_=(uint32_t)c->args[1];memcpy(&from,&b_,4);if(from>20+3)asked_solid++;V q;memcpy(&q,c->args,8);if(garage_&&!road_z&&from>23.6f&&std::abs(q.x)<6.2f&&std::abs(q.y)<9.2f)z=23.6f;}uint32_t m=jo(ground_mat.c_str()),f=0;memcpy((void*)c->args[4],&z,4);memcpy((void*)c->args[5],&m,4);memcpy((void*)c->args[6],&f,4);return I(1);}
 if(has("INTERIOR::"))asked_solid++;if(has("GET_RAIN_LEVEL"))return F_(rain_);if(has("GET_WIND_SPEED"))return F_(2);if(has("GET_CONTROL_NORMAL"))return F_(1);if(has("CLOCK_HOURS"))return I(hour_);if(has("CLOCK_MINUTES"))return I(0);if(has("SUNRISE_TIME"))return F_(6);if(has("SUNSET_TIME"))return F_(19);if(has("FINAL_RENDERED_CAM"))return V3(campos_);
 if(has("GET_FRAME_TIME"))return no_step?F_(-1):F_(stuck_step?step_s:frame_s);if(has("GET_SYSTEM_TIME_STEP"))return F_(step_s);if(n=="MISC::GET_GAME_TIMER")return I((uint64_t)(int32_t)(uint32_t)(uint64_t)game_ms);
 return I(0);}
vise_status_t VISE_CALL w_name(void*,vise_str_view_t n,uint64_t*o){std::string s(n.data,n.len);if(all_names.find("\""+s+"\"")==std::string::npos){no_such.insert(s);return VISE_ERR_NOT_FOUND;}auto&i=nid[s];if(!i){i=nname.size()+1000;nname.push_back(s);}*o=i;return VISE_OK;}
vise_host_api_v1 w_api{};float rate_=1;unsigned rng_=7;float rnd(){rng_=rng_*1664525+1013904223;return float(rng_>>16)/65536;}
// One picture: the world moves by game time, the clock on the wall by real time.
std::function<void(float)> drive;const int SPIN=77,RADIUS=404;bool radius_in_record=false;
void frame(float fps=60){const float real=1/fps,dt=real*rate_;fake_clock+=real;game_ms+=dt*1000;frame_s=dt;step_s=real;if(drive)drive(dt);for(auto&c:cars){c->pos=c->pos+c->vel*dt;for(int i=0;i<c->wheels;i++){*(float*)(c->rec[i].data()+SPIN*4)=c->turn[i];if(radius_in_record)*(float*)(c->rec[i].data()+RADIUS*4)=c->radius(i);}}campos_=cars[own]->pos+V{0,-7,2};
 {const auto a=std::chrono::steady_clock::now();game_frame(real);const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-a).count();cpu_sum+=ms;cpu_most=std::max(cpu_most,ms);cpu_n++;}
 Scene s=latest;
#ifndef V40
 s.dt=real; // 3.9: the picture side goes by the clock on the wall
#else
 if(nb)s=hist[nb%16].s; // what the picture side really gets, also in a pause
#endif
 Camera cam;cam.pos=campos_;cam.rightward={1,0,0};cam.upper={0,0,1};cam.forward={0,1,0};cam.px=1.2f;cam.py=2.2f;cam.a=.1f;cam.b=0;cam.vz=1;engine.reg=conf.r;engine.opt=conf.o;if(engine.prepare(s,cam,1280,720,DXGI_FORMAT_R16G16B16A16_FLOAT))drawn=fake_clock;engine.reset=false;}
void run_for(float s,float fps=60){for(int i=0;i<int(s*fps+.5f);i++)frame(fps);}
// Smoke that comes from one car right now: what the renderer is told to blow out at its place.
#ifdef V41
float share_(int i){return std::max(.01f,engine.c.Size[4+i].w);}   // small tires give less smoke on purpose: what counts here is how hard they skid
#else
float share_(int){return 1;}
#endif
float smoke_of(const Car&c){float r=0;if(&c==cars[own].get()&&inside)for(int k=0;k<4;k++)r+=engine.gives[k].all();for(int i=0;i<engine.tires;i++){const auto&t=engine.c.Tires[i*3];if(len(V{t.x-c.pos.x,t.y-c.pos.y,0})<3.2f)r+=t.w/share_(i);}return r;}
int bad=0;void say(const char*w,bool ok){printf("%s %s\n",ok?"OK    ":"FAILED",w);bad+=!ok;}
void begin(){garage_=false;rain_=0;hour_=14;rays_=true;cars.clear();bodies.clear();drive={};rate_=1;own=0;inside=true;ground_mat="ROAD_TARMAC";conf=Conf{};conf.o.tireHeat=false;conf.o.warmUp=1.8f;conf.o.otherCars=6;tracked_all.clear();around.clear();t_list=0;ai=false;a_last=false;engine.states.clear();engine.gives={};engine.heat_of={};engine.reset=true;engine.last_one=-1e9;engine.hot=-1e9;fake_clock+=100;finder.use({SPIN});radius_in_record=false;
#ifdef V41
 sizes=SizeFinder{};turning.right=turning.wrong=0;
#endif
 add({0x1111,1},{0,0,20.55f});}
}
#include "traffic_scenes.hpp"
int main(int ac,char**av){setvbuf(stdout,nullptr,_IONBF,0);folder_=std::filesystem::current_path();{std::ifstream f(getenv("VISE_NATIVES"),std::ios::binary);all_names.assign(std::istreambuf_iterator<char>(f),{});}
 build_memory();w_api.size=sizeof w_api;w_api.abi_major=1;w_api.abi_minor=1;w_api.invoke_native=w_call;w_api.query_capability=[](void*,vise_str_view_t,int32_t*o)->vise_status_t{*o=1;return VISE_OK;};w_api.resolve_native_name=w_name;host_=vise::Host(&w_api);std::error_code ec;std::filesystem::remove(place_file(),ec);
 ComPtr<IDXGIFactory6> fa;CreateDXGIFactory1(IID_PPV_ARGS(&fa));ComPtr<IDXGIAdapter1> ad;fa->EnumAdapterByGpuPreference(0,DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,IID_PPV_ARGS(&ad));ComPtr<ID3D12Device> dev;D3D12CreateDevice(ad.Get(),D3D_FEATURE_LEVEL_12_0,IID_PPV_ARGS(&dev));if(!engine.init(dev.Get())){puts("FAILED the engine does not start");return 1;}

#ifdef V41
 records.open(); /* the mod does this on its own thread, which does not run here */
#endif
 find_spin();scenes(ac>1?av[1]:"");for(auto&s:no_such)printf("FAILED function missing from the game: %s\n",s.c_str()),bad++;printf(bad?"\n%d FAILED\n":"\nALL GOOD\n",bad);fflush(stdout);ExitProcess(bad);}
