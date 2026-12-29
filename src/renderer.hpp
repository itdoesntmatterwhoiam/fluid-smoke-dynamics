// Smoke engine: only records compute work into the command list it is given.
// Never changes the state of the game's textures (they arrive already readable).
#pragma once
#include <windows.h>
#include <d3d12.h>
#include <wrl/client.h>
#include <array>
#include <vector>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
#include <algorithm>
#include "walls.hpp"
#include "air.hpp"
#include "rays.hpp"
#include "params.hpp"
#include "real_sun.hpp"
#include "shaders.h"
#include <mutex>
#include "wheels.hpp"
namespace smoke {
using Microsoft::WRL::ComPtr;
struct F4{float x=0,y=0,z=0,w=0;F4()=default;F4(float a,float b,float c,float d):x(a),y(b),z(c),w(d){}F4(V v,float d=0):x(v.x),y(v.y),z(v.z),w(d){}};
struct alignas(16) Const{
 F4 P[14],PrevWheel[4],WheelAct,Traffic[24];
 V VolO;float SimDelta;V VolPrev;float SimYaw;V TrailO;float Time;V TrailPrev;float AmbK;V BMin;float TrafficCount;V BMax;float Reset;
 float LowW,LowH,FullW,FullH,DepthA,DepthB,PrevValid,Debug;V Free0{};float SurfaceSoftness;Tuning R;V Tint;float Free1=0;float BurnJet,Free2=0,Young=.05f,Image=0;F4 Rolling,Body;F4 Fx,Ql,Dsp,Gd,IrrO,IrrPrev,Gr,GrOld,GrMore,Cam,Wind,Spin,Dust,Movers[24],Hz,Sm,Rk,Trk,GlowP[2],GlowD[8],Tires[192],Num,Laid,SizeMore,Size[68],Grounds[GROUNDS],LayLow,LayHigh,DustOf_[GROUNDS],NearO,NearPrev,WideCorner,CarK,WallK,Walls[192],AirO,Air[AirOut::N*AirOut::N*3],AirLow[AirOut::N*AirOut::N],Real[48],RealK,SunD,SunC,SunK,SunS[4],SunM[48],FadeO,FadePrev,FadeK;};
static_assert(sizeof(Tuning)==36*4);
struct Tire{Patch patch;V p;float slide_=0,rollDust=0,spin=18,part=1,dustShare=0;int nr=0,sens=0;Ground ground_=ASPHALT;float wet=0;float scuff=0,rub=0,puff=0;/* a plane touches down: smokes at once, 0-1 */float load=1;/* weight on it now, 1: at rest */bool body=false;/* stands on a person or animal */}; // a tire: place, slide 0-1, dust from rolling; tread over the road m/s, smoke and dust for the ground, number of the wheel, direction it spins (0: as the car goes)
struct Vehicle{V center,rightward,forward,velocity;float halfWidth=.95f,halfLength=2.3f,halfHeight=.55f,yaw=0,rise=0; // yaw: how fast it turns, rad/s; rise: meters it points up per meter forward
 bool thin=false; /* two wheels: hardly any body */Id id;std::vector<Tire> tires;}; // no ID: makes no smoke. The own car lists here only the tires beyond four
struct Mover{V center,velocity;float radius_=.28f,halfHeight=.9f;}; // a person or a loose object
struct Heads{bool lit=false;V pos[2];}; // the own headlights: on and whole, and where they are. Only used to recognize the right list among the lights of the game
struct RealLamp{V pos,dir,color;float reach=0,limit=-1,air=1;bool car=false;}; // a light as the game itself keeps it: color x strength in its own numbers; reach in m, 0: not known; limit: cosine of its outer edge, -1: all around; air: setting for its strength in smoke; car: on a vehicle, says nothing about how bright lamps look
struct SunNow{bool on=false; /* its data is there */V to{0,0,1},color,whole;float share=0;ID3D12Resource*maps[2]{};int newest=0;sun::Cameras cams[4];}; // the game's sun or moon. color: strength in the picture on a surface that faces it; whole: the same before the picture is darkened, only for the write_log
struct Scene{V me{};bool on_foot=false;/* the player */SunNow sun;uint32_t finder=0; /* how often the search for walls and roofs had been switched off when this was found */ bool guessed=false; /* the rays are silent: ceilings come from the ground lookup, walls also from the picture */ std::vector<RealLamp> real;float realShare=0; /* at most 16, strongest first; share of the light that comes from them */ float closed=0; /* 0: open air, 1: the air around the own car can hardly get out. Only there does haze stay */std::vector<WallPatch> walls;std::shared_ptr<const AirOut> air; /* roofs and openings around, null: open air */ Heads heads;bool cold=false;std::vector<Mover> movers;std::array<float,4> dustShare{},rollDust{};V groundColor{.4f,.36f,.3f}; // what the game provides for one frame
 bool is_valid=false;float dt=0,clock=-1; /* dt: game time; clock: real time, below 0 the same as dt */ Vehicle own_car;float ground_=0;std::array<V,4> wheel_{};std::array<Patch,4> patch{};std::array<float,4> slide_{},scuff{},rub{},puff{},load{1,1,1,1};/* scuff, rub: only for Tire Heat, see tire_scuffs */std::array<bool,4> body_{};/* wheels that stand on a person or animal */std::vector<Vehicle> others;float night_=0;V slope_{};
 std::array<float,4> spin{18,18,18,18},groundShare{1,1,1,1};V wind_{};float gust=0,rain=0,rainHere=0;/* rainHere: on the own car, none under a roof */int sens=0;std::array<Ground,4> groundKind{};std::array<float,4> wet{};}; // tire speed over the road m/s, smoke for the ground under each tire, wind m/s, gusts 0-1, rain 0-1
inline void open_air(Scene&s){s.walls.clear();s.air.reset();s.closed=0;s.guessed=false;} // nothing is known of walls and roofs
struct Camera{V pos,rightward,upper,forward;float px=1,py=1;float a=0,b=0,vz=1;}; // px,py: projection scales; z=a/(depth-b)
struct Guides{ID3D12Resource*albedo=nullptr,*specular=nullptr,*normals=nullptr,*roughness=nullptr;bool packed=false;}; // what the game gives DLSS besides color and depth; any may be missing
struct Engine{
 enum{VEL,ADV,CURL,FORCED,DIV,PA,PB,MA,MB,PRED,TA,TB,OCC,OCCF,LIGHT,NOISE,LOW,LOWZ,AMB,COPY,IRA,IRB,OA,OB,REFL,LIT,CAST,HA,HB,LIGHTT,BEAM,HOT,GROUNDA,GROUNDB,AMBC,NVEL,NADV,NCURL,NFORCED,NDIV,NPA,NPB,NMA,NMB,NPRED,NGV,NGA,NGB,NLIGHT,CARD,CARE,CART,CARH,WALL,FADEA,FADEB,NB};
 enum Pass{Advect,Curl,Confine,Diverge,Clear1,Jacobi,Project,Predict,Transport,TrailStep,OccTrail,OccFine,Noise,Light,Ambient,MarchCS,Compose,ComposeOut,Irr,MarchFx,Lit,Deband,HazeStep,LightT,GlowMeasure,GlowVol,RealFit,RealVol,Cast,HotMap,WallMap,CarSee,CarTop,CarHull,CarDist,LightN,SunFit,SunFade,NearGuide,NearGaugeV,NearGaugeM,NearAdvect,NearCurl,NearConfine,NearDiverge,NearClear1,NearJacobi,NearProject,NearPredict,NearTransport,NP};
 ComPtr<ID3D12Device> dev;ComPtr<ID3D12RootSignature> rs;ComPtr<ID3D12PipelineState> pso[NP];
 ComPtr<ID3D12Resource> t[NB];D3D12_RESOURCE_STATES st[NB]{};DXGI_FORMAT fmt[NB]{};
 ComPtr<ID3D12DescriptorHeap> heap,cold;UINT inc=0;static constexpr UINT RING=16,PAR=4096,CBN=65536;UINT ring=0,pos=0;
 ComPtr<ID3D12Resource> cb;uint8_t* map=nullptr;std::vector<std::pair<int,ComPtr<ID3D12Resource>>> falling;
 UINT fw=0,fh=0,lw=0,lh=0;DXGI_FORMAT copyFmt{};bool ok=false,noise_tex=false,mPing=false,nPing=false,npPing=false,tPing=false,pPing=false,reset=true;std::string error_text;
 // What a tire gives off, as two amounts that never mix: smoke of burning rubber, and dust of loose ground. Each rises and fades on its own.
 // The dust stays dust of the ground it came from until the last of it is gone, also when the tire is already on asphalt.
 struct Gives{float rubber=0,dust=0,share=0;Ground kind=ASPHALT,on=ASPHALT;float all()const{return rubber+dust;}
  // For the shader: share of loose ground + 2 x its kind + 32 x where its color is kept + 2048 x the share that is rubber (63 is all). Below 0: the tire is no longer on that ground, so its color cannot be measured there now.
  float code(int place)const{const float r=all()>0?std::round(63*rubber/all()):0;const float c=std::clamp(share,0.f,1.f)+2.f*kind+32.f*place+2048.f*r;return kind!=on?-c:c;}
  // What a tire of this size gives instead of that of a car: smoke by the weight on it, dust by its width.
  Gives of(const Patch&p)const{Gives g=*this;g.rubber*=p.load;g.dust*=p.wide;return g;}};
 Tuning reg;Options opt;Const c{};double hot=-1e9,dusty=-1e9,snowy=-1e9,dustUntil=-1e9;float dustStay=0;double set_weather=0,simTime=0,last_one=-1e9;V vo{},to{};V prevForward{0,1,0};std::array<float,4> turns{};std::array<Gives,4> gives{};V wind_{};uint32_t image=0;float phase=0;std::array<V,4> prevWheel{};bool previousOk=false;double near_until=-1e9;float nearK=0;V lean{};Id car_id{~0ull,~0ull},own_id;V car_size{};float car_seen=0;float haze_held=0;double wall_seen=-1e9;bool wall_on=false;uint32_t finder_was=0;
 // Other vehicles: warmth and smoke of their tires, where those were a frame ago, and where the trail was last noted
 using Warm=Rubber;struct Other{std::array<Warm,10> heat_of{};std::array<Gives,10> gives{};std::array<V,10> previous{};uint64_t vu=0;V pt{};double tpt=-1e9;int place=-1;};std::unordered_map<Id,Other,IdHash> states;std::array<Warm,4> heat_of{};uint64_t round_no=0;int tires=0,places_=0;float hollow=0;
 struct Pt{V p;double t;};std::vector<Pt> track_;double ttrack=-1e9;UINT iter=24;ID3D12Resource*sun_map=nullptr,*sun_map2=nullptr;ComPtr<ID3D12Resource> sunBack;bool sunAsked[RING]{};struct{float sure=0,strength=0,match=0,places=0,pick[4]{},color[4]{};}sunSeen; /* what the picture itself shows of the sun, some frames ago */ID3D12Resource*scene=nullptr,*depth_=nullptr,*output=nullptr;Guides guides;bool glow_was=false,hPing=false,fPing=false,fade_on=false,calm=false,iPing=false,irrFresh=true,groundFresh=true;V io{},slope_{};
 ComPtr<ID3D12QueryHeap> qh;ComPtr<ID3D12Resource> qr;const UINT64*qm=nullptr;double freq=0;float gpuMs=0,brake=1;bool measure[16]{};
 bool failure(const char*w,HRESULT h){char b[160];snprintf(b,160,"%s (0x%08X)",w,(unsigned)h);error_text=b;ok=false;return false;}
 bool tex(int i,DXGI_FORMAT f,UINT w,UINT h,UINT d){D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_DEFAULT};D3D12_RESOURCE_DESC r{};
  r.Dimension=d?D3D12_RESOURCE_DIMENSION_TEXTURE3D:D3D12_RESOURCE_DIMENSION_TEXTURE2D;r.Width=w;r.Height=h;r.DepthOrArraySize=UINT16(d?d:1);r.MipLevels=1;r.Format=f;r.SampleDesc.Count=1;r.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
  if(t[i])falling.push_back({32,t[i]});t[i].Reset();HRESULT hr=dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&r,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,nullptr,IID_PPV_ARGS(&t[i]));
  if(FAILED(hr))return failure("texture",hr);st[i]=D3D12_RESOURCE_STATE_UNORDERED_ACCESS;fmt[i]=f;return true;}
 bool init(ID3D12Device*d){dev=d;
  D3D12_DESCRIPTOR_RANGE ra[2]{{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,49,0,0,0},{D3D12_DESCRIPTOR_RANGE_TYPE_UAV,3,0,0,0}};D3D12_ROOT_PARAMETER rp[4]{};rp[3].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;rp[3].Constants={1,0,1};
  rp[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_CBV;for(int i=0;i<2;i++){rp[1+i].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;rp[1+i].DescriptorTable={1,&ra[i]};}
  D3D12_STATIC_SAMPLER_DESC sa[2]{};for(int i=0;i<2;i++){sa[i].Filter=D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT;sa[i].AddressU=sa[i].AddressV=sa[i].AddressW=i?D3D12_TEXTURE_ADDRESS_MODE_WRAP:D3D12_TEXTURE_ADDRESS_MODE_CLAMP;sa[i].MaxLOD=D3D12_FLOAT32_MAX;sa[i].ShaderRegister=i;}
  D3D12_ROOT_SIGNATURE_DESC rd{4,rp,2,sa,D3D12_ROOT_SIGNATURE_FLAG_NONE};ComPtr<ID3DBlob> bl,er;
  auto ser=(PFN_D3D12_SERIALIZE_ROOT_SIGNATURE)GetProcAddress(LoadLibraryW(L"d3d12.dll"),"D3D12SerializeRootSignature");if(!ser)return failure("d3d12",0);
  HRESULT hr=ser(&rd,D3D_ROOT_SIGNATURE_VERSION_1,&bl,&er);if(FAILED(hr))return failure("signature",hr);
  if(FAILED(hr=dev->CreateRootSignature(0,bl->GetBufferPointer(),bl->GetBufferSize(),IID_PPV_ARGS(&rs))))return failure("signature",hr);
  struct{const void*p;size_t n;}co[NP]{
#define B(x) {g_##x,sizeof(g_##x)}
  B(Advect),B(Curl),B(Confine),B(Diverge),B(Clear1),B(Jacobi),B(Project),B(Predict),B(Transport),B(TrailStep),B(OccTrail),B(OccFine),B(Noise),B(Light),B(Ambient),B(MarchCS),B(Compose),B(ComposeOut),B(Irr),B(MarchFx),B(Lit),B(Deband),B(HazeStep),B(LightT),B(GlowMeasure),B(GlowVol),B(RealFit),B(RealVol),B(Cast),B(HotMap),B(WallMap),B(CarSee),B(CarTop),B(CarHull),B(CarDist),B(LightN),B(SunFit),B(SunFade),B(NearGuide),B(NearGaugeV),B(NearGaugeM),B(NearAdvect),B(NearCurl),B(NearConfine),B(NearDiverge),B(NearClear1),B(NearJacobi),B(NearProject),B(NearPredict),B(NearTransport)};
#undef B
  for(int i=0;i<NP;i++){D3D12_COMPUTE_PIPELINE_STATE_DESC pd{};pd.pRootSignature=rs.Get();pd.CS={co[i].p,co[i].n};if(FAILED(hr=dev->CreateComputePipelineState(&pd,IID_PPV_ARGS(&pso[i]))))return failure("shader program",hr);}
  D3D12_DESCRIPTOR_HEAP_DESC hd{D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,RING*PAR,D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE,0};
  if(FAILED(hr=dev->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&heap))))return failure("descriptors",hr);inc=dev->GetDescriptorHandleIncrementSize(hd.Type);
  D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_UPLOAD};D3D12_RESOURCE_DESC r{};r.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;r.Width=RING*CBN;r.Height=r.DepthOrArraySize=r.MipLevels=1;r.SampleDesc.Count=1;r.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  static_assert(sizeof(Const)<=CBN&&sizeof(Const)%16==0);if(FAILED(hr=dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&r,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&cb))))return failure("buffer",hr);cb->Map(0,nullptr,(void**)&map);
  auto q=DXGI_FORMAT_R16G16B16A16_FLOAT,s=DXGI_FORMAT_R16_FLOAT;
  for(int i:{VEL,ADV,CURL,FORCED,MA,MB,PRED})if(!tex(i,q,128,128,64))return false;for(int i:{DIV,PA,PB})if(!tex(i,s,128,128,64))return false;for(int i:{NVEL,NADV,NCURL,NFORCED,NMA,NMB,NPRED})if(!tex(i,q,128,128,48))return false;if(!tex(NLIGHT,q,64,64,24)||!tex(CARD,q,32,64,24)||!tex(CARE,q,32,64,24)||!tex(CART,q,32,64,0)||!tex(CARH,q,32,64,0))return false;for(int i:{NGV,NGA,NGB})if(!tex(i,q,16,16,6))return false;for(int i:{NDIV,NPA,NPB})if(!tex(i,s,128,128,48))return false;
  for(int i:{TA,TB,OA,OB})if(!tex(i,q,320,320,64))return false;for(int i:{GROUNDA,GROUNDB})if(!tex(i,q,320,320,64))return false;for(int i:{HA,HB})if(!tex(i,q,160,160,32))return false;if(!tex(LIGHTT,q,160,160,32)||!tex(BEAM,q,512,192,48)||!tex(HOT,DXGI_FORMAT_R32G32B32A32_FLOAT,1024,1024,0)||!tex(WALL,DXGI_FORMAT_R32G32B32A32_FLOAT,1024,1024,0)||!tex(FADEA,DXGI_FORMAT_R16G16_FLOAT,160,160,32)||!tex(FADEB,DXGI_FORMAT_R16G16_FLOAT,160,160,32))return false;
  if(!tex(OCC,DXGI_FORMAT_R8_UNORM,40,40,8)||!tex(OCCF,DXGI_FORMAT_R8_UNORM,16,16,8)||!tex(LIGHT,q,64,64,32)||!tex(NOISE,q,64,64,64)||!tex(AMB,DXGI_FORMAT_R32G32B32A32_FLOAT,512,1,1)||!tex(AMBC,DXGI_FORMAT_R32G32B32A32_FLOAT,512,1,1)||!tex(IRA,DXGI_FORMAT_R32G32B32A32_FLOAT,80,80,6)||!tex(IRB,DXGI_FORMAT_R32G32B32A32_FLOAT,80,80,6))return false;
  chrono();
  noise_tex=false;reset=true;return ok=true;}
 // Measures its own GPU time, so quality can drop before the game slows down. Works without it too.
 void chrono(){ComPtr<ID3D12CommandQueue> q;D3D12_COMMAND_QUEUE_DESC d{};UINT64 f=0;if(FAILED(dev->CreateCommandQueue(&d,IID_PPV_ARGS(&q)))||FAILED(q->GetTimestampFrequency(&f))||!f)return;
  D3D12_QUERY_HEAP_DESC h{D3D12_QUERY_HEAP_TYPE_TIMESTAMP,RING*2,0};if(FAILED(dev->CreateQueryHeap(&h,IID_PPV_ARGS(&qh))))return;D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_READBACK};D3D12_RESOURCE_DESC r{};r.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;r.Width=RING*16;r.Height=r.DepthOrArraySize=r.MipLevels=1;r.SampleDesc.Count=1;r.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  if(FAILED(dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&r,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&qr)))||FAILED(qr->Map(0,nullptr,(void**)&qm))){qh.Reset();qr.Reset();qm=nullptr;return;}freq=double(f);}
 void readTimers(){if(!qm||!measure[ring])return;double ms=double(int64_t(qm[ring*2+1]-qm[ring*2]))*1000/freq;if(!(ms>0&&ms<200))return;gpuMs+=(float(ms)-gpuMs)*.12f;
  float but=std::max(1.f,opt.budget);if(gpuMs>but)brake=std::max(.3f,brake*.985f);else if(gpuMs<but*.85f)brake=std::min(1.f,brake*1.004f);}
 void limit(ID3D12GraphicsCommandList*l,bool ending){if(!qh)return;l->EndQuery(qh.Get(),D3D12_QUERY_TYPE_TIMESTAMP,ring*2+(ending?1:0));if(ending){l->ResolveQueryData(qh.Get(),D3D12_QUERY_TYPE_TIMESTAMP,ring*2,2,qr.Get(),ring*16);measure[ring]=true;}}
 static DXGI_FORMAT readable(DXGI_FORMAT f){switch(f){case DXGI_FORMAT_R16G16B16A16_TYPELESS:return DXGI_FORMAT_R16G16B16A16_FLOAT;case DXGI_FORMAT_R32G32B32A32_TYPELESS:return DXGI_FORMAT_R32G32B32A32_FLOAT;
  case DXGI_FORMAT_R32_TYPELESS:case DXGI_FORMAT_D32_FLOAT:return DXGI_FORMAT_R32_FLOAT;case DXGI_FORMAT_R32G8X24_TYPELESS:case DXGI_FORMAT_D32_FLOAT_S8X24_UINT:return DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS;
  case DXGI_FORMAT_R24G8_TYPELESS:case DXGI_FORMAT_D24_UNORM_S8_UINT:return DXGI_FORMAT_R24_UNORM_X8_TYPELESS;case DXGI_FORMAT_R16_TYPELESS:case DXGI_FORMAT_D16_UNORM:return DXGI_FORMAT_R16_UNORM;
  case DXGI_FORMAT_R10G10B10A2_TYPELESS:return DXGI_FORMAT_R10G10B10A2_UNORM;case DXGI_FORMAT_R8G8B8A8_TYPELESS:return DXGI_FORMAT_R8G8B8A8_UNORM;default:return f;}}
 D3D12_CPU_DESCRIPTOR_HANDLE cpu(UINT i){auto h=heap->GetCPUDescriptorHandleForHeapStart();h.ptr+=SIZE_T(ring*PAR+i)*inc;return h;}
 D3D12_GPU_DESCRIPTOR_HANDLE gpu(UINT i){auto h=heap->GetGPUDescriptorHandleForHeapStart();h.ptr+=UINT64(ring*PAR+i)*inc;return h;}
 void srv(ID3D12Resource*r,DXGI_FORMAT f,bool d3){D3D12_SHADER_RESOURCE_VIEW_DESC d{};d.Format=f;d.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
  if(d3){d.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE3D;d.Texture3D.MipLevels=1;}else{d.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;d.Texture2D.MipLevels=1;}dev->CreateShaderResourceView(r,&d,cpu(pos++));}
 int M(bool previous){return (mPing!=previous)?MB:MA;} int T(bool previous){return (tPing!=previous)?TB:TA;} int NM(bool previous){return (nPing!=previous)?NMB:NMA;} int FD(bool other){return (fPing!=other)?FADEB:FADEA;} int IR(bool previous){return (iPing!=previous)?IRB:IRA;}
 void readings(ID3D12GraphicsCommandList*l,int mat,int trail,bool near_=false,int nearMat=-1){UINT b=pos;
  int o[]={VEL,ADV,CURL,FORCED,DIV,pPing?PB:PA,mat,PRED,trail,OCC,OCCF,LIGHT,NOISE};if(near_){const int n[]={NVEL,NADV,NCURL,NFORCED,NDIV,npPing?NPB:NPA,NM(false),NPRED};std::copy(n,n+8,o);}for(int i:o)srv(t[i].Get(),fmt[i],true);
  srv(scene,scene?readable(scene->GetDesc().Format):DXGI_FORMAT_R16G16B16A16_FLOAT,false);srv(depth_,depth_?readable(depth_->GetDesc().Format):DXGI_FORMAT_R32_FLOAT,false);
  srv(t[LOW].Get(),fmt[LOW],false);srv(t[LOWZ].Get(),fmt[LOWZ],false);srv(t[AMBC].Get(),fmt[AMB],true);
  for(auto*g:{guides.albedo,guides.specular,guides.normals,guides.roughness})srv(g,g?readable(g->GetDesc().Format):DXGI_FORMAT_R16G16B16A16_FLOAT,false);
  srv(t[IR(false)].Get(),fmt[IRA],true);srv(sun_map,sun_map?readable(sun_map->GetDesc().Format):DXGI_FORMAT_R16_UNORM,false);srv(t[trail==TA?OA:OB].Get(),fmt[OA],true);srv(t[REFL].Get(),fmt[REFL],false);srv(t[LIT].Get(),fmt[LIT],false);srv(sun_map2,sun_map2?readable(sun_map2->GetDesc().Format):DXGI_FORMAT_R16_UNORM,false);srv(t[CAST].Get(),fmt[CAST],false);srv(t[hPing?HB:HA].Get(),fmt[HA],true);srv(t[LIGHTT].Get(),fmt[LIGHTT],true);srv(t[BEAM].Get(),fmt[BEAM],true);srv(t[HOT].Get(),fmt[HOT],false);srv(t[trail==TA?GROUNDA:GROUNDB].Get(),fmt[GROUNDA],true);for(int i:{nearMat>=0?nearMat:NM(false),(int)NVEL,mat,(int)VEL,(int)PA,(int)NGV,(int)NGA,(int)NGB,(int)NLIGHT,(int)CARD,(int)CARE})srv(t[i].Get(),fmt[i],true);srv(t[CART].Get(),fmt[CART],false);srv(t[CARH].Get(),fmt[CARH],false);srv(t[WALL].Get(),fmt[WALL],false);srv(t[FD(false)].Get(),fmt[FADEA],true);l->SetComputeRootDescriptorTable(1,gpu(b));}
 void pass_no(ID3D12GraphicsCommandList*l,Pass p,std::initializer_list<int> out,UINT x,UINT y,UINT z,ID3D12Resource*ext=nullptr){
  D3D12_RESOURCE_BARRIER ba[NB+1];UINT n=0;auto tr=[&](int i,D3D12_RESOURCE_STATES s){if(!t[i])return;if(st[i]==s){if(s==D3D12_RESOURCE_STATE_UNORDERED_ACCESS){ba[n]={};ba[n].Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;ba[n++].UAV.pResource=t[i].Get();}return;}
   ba[n]={};ba[n].Transition={t[i].Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,st[i],s};st[i]=s;n++;};
  for(int i=0;i<NB;i++)tr(i,std::find(out.begin(),out.end(),i)!=out.end()?D3D12_RESOURCE_STATE_UNORDERED_ACCESS:D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
  if(ext){ba[n]={};ba[n].Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;ba[n++].UAV.pResource=ext;}
  if(n)l->ResourceBarrier(n,ba);UINT b=pos;D3D12_UNORDERED_ACCESS_VIEW_DESC d{};
  auto uav=[&](ID3D12Resource*r,DXGI_FORMAT f,int depth3){d={};d.Format=f;if(depth3){d.ViewDimension=D3D12_UAV_DIMENSION_TEXTURE3D;d.Texture3D.WSize=UINT(-1);}else d.ViewDimension=D3D12_UAV_DIMENSION_TEXTURE2D;dev->CreateUnorderedAccessView(r,nullptr,&d,cpu(pos++));};
  if(ext)uav(ext,readable(ext->GetDesc().Format),0);for(int i:out)uav(t[i].Get(),fmt[i],t[i]->GetDesc().Dimension==D3D12_RESOURCE_DIMENSION_TEXTURE3D);while(pos<b+3)uav(nullptr,DXGI_FORMAT_R16_FLOAT,0);
  l->SetComputeRootDescriptorTable(2,gpu(b));l->SetPipelineState(pso[p].Get());l->Dispatch(x,y,z);if(steps_heap&&steps_no<200){l->EndQuery(steps_heap,D3D12_QUERY_TYPE_TIMESTAMP,steps_no);steps_of[steps_no++]=p;} /* test only: time of every pass */if(ext){D3D12_RESOURCE_BARRIER u{};u.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;u.UAV.pResource=ext;l->ResourceBarrier(1,&u);}}
 // What was measured is read from a copy, so no pass reads what it is writing.
 void measured(ID3D12GraphicsCommandList*l){D3D12_RESOURCE_BARRIER b[2];int n=0;auto to=[&](int i,D3D12_RESOURCE_STATES s){if(st[i]==s)return;b[n]={};b[n++].Transition={t[i].Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,st[i],s};st[i]=s;};to(AMB,D3D12_RESOURCE_STATE_COPY_SOURCE);to(AMBC,D3D12_RESOURCE_STATE_COPY_DEST);if(n)l->ResourceBarrier(n,b);l->CopyResource(t[AMBC].Get(),t[AMB].Get());}
 // The small box around the car: the same steps as the fine grid, with half the cell size. Takes the air at its edges from there and agrees with it over blocks of 50 cm (Guide).
 void close_up(ID3D12GraphicsCommandList*l,int mat,int trail){const UINT x=16,y=16,z=6;const int m1=NM(true);auto rd=[&]{readings(l,mat,trail,true);};
  npPing=false;rd();pass_no(l,NearGaugeV,{NGV},4,4,2);pass_no(l,NearAdvect,{NADV},x,y,z);pass_no(l,NearCurl,{NCURL},x,y,z);pass_no(l,NearConfine,{NFORCED},x,y,z);pass_no(l,NearDiverge,{NDIV},x,y,z);pass_no(l,NearClear1,{NPA},x,y,z);
  UINT ta=pos;rd();npPing=true;UINT tb=pos;rd();npPing=false;const UINT n=reach_>0?8:std::max(8u,iter/2)&~1u;float w=1;for(UINT i=0;i<n;i++){over(l,i,w);l->SetComputeRootDescriptorTable(1,gpu(i&1?tb:ta));pass_no(l,NearJacobi,{i&1?NPA:NPB},x,y,z);}
  l->SetComputeRootDescriptorTable(1,gpu(ta));pass_no(l,NearProject,{NVEL},x,y,z);pass_no(l,NearPredict,{NPRED},x,y,z);pass_no(l,NearTransport,{m1},x,y,z);
  readings(l,mat,trail,true,m1);pass_no(l,NearGaugeM,{NGA,NGB},4,4,2);pass_no(l,NearGuide,{NM(false)},x,y,z);}
 struct{V pos,dir;bool on=false;}real_[16];
 Id glow_who;Vehicle glow_car;float glow_on=0; // the other car whose underglow is shown, and how far it has come on
 ID3D12QueryHeap*steps_heap=nullptr;UINT steps_no=0;int steps_of[200]{};
 // Each pressure step goes a little further than plain averaging would. 12 of these come closer to the true pressure than 32 plain ones, so the setting "Pressure Steps" is worth three eighths of its number.
 float reach_=.99f; // 0: plain averaging, to compare with
 void over(ID3D12GraphicsCommandList*l,UINT i,float&w){const float q=reach_*reach_;w=i==0?1.f:i==1?1/(1-q/2):1/(1-q*w/4);l->SetComputeRoot32BitConstants(3,1,&w,0);}
 static float max4(const std::array<float,4>&a){return std::max(std::max(a[0],a[1]),std::max(a[2],a[3]));}
 static float snap(float v,float p){return std::floor(v/p)*p;}
 // True when there is smoke to show this frame.
 bool output11=false; // the image DLSS writes has only 5-6 bits per color step
 // How hot the tread of a tire of another vehicle is, degrees above the air. Below 0: not known. For the write_log.
 // The game side asks for it while this side may be adding or removing vehicles, so it gets a copy of its own.
 struct TireState{Id id;float skin[10]{},core[10]{},smoke[10]{};};std::mutex told_mx;std::vector<TireState> told_;
 bool tire_state(Id id,TireState&o){std::lock_guard g(told_mx);for(auto&x:told_)if(x.id==id){o=x;return true;}return false;}
 float tread_heat(Id id,int i){TireState o;return i<0||i>9||!tire_state(id,o)?-1:o.skin[i];}
 void tell_states(){std::lock_guard g(told_mx);told_.clear();for(auto&e:states){TireState o;o.id=e.first;for(int i=0;i<10;i++){const bool mine=e.first==own_id&&i<4;const Warm&w=mine?heat_of[i]:e.second.heat_of[i];o.skin[i]=w.h.skin;o.core[i]=w.h.core;o.smoke[i]=mine?gives[i].rubber:e.second.gives[i].rubber;}told_.push_back(o);}
  if(own_id&&!states.count(own_id)){TireState o;o.id=own_id;for(int i=0;i<4;i++)o.skin[i]=heat_of[i].h.skin,o.core[i]=heat_of[i].h.core,o.smoke[i]=gives[i].rubber;told_.push_back(o);}}
 bool watch=false,only=false;UINT looks=0;
 bool prepare(const Scene&s,const Camera&cam,UINT W,UINT H_,DXGI_FORMAT f){
  for(size_t i=0;i<falling.size();)if(--falling[i].first<=0)falling.erase(falling.begin()+i);else i++;
  haze_held=std::max(opt.finder?std::clamp(s.closed,0.f,1.f):0.f,haze_held-std::clamp(s.dt,0.f,.05f)/(opt.finder?30:8)); /* a door that opens lets the haze out, it does not switch it off */
  const auto haze_=[&]{return opt.haze*haze_held;};
  float dt=std::clamp(s.dt,0.f,.1f);set_weather+=dt;const float sp=std::clamp(opt.speed,.1f,3.f);simTime+=dt*sp;const float sleeping=opt.sleeping/std::min(1.f,sp)*std::clamp(opt.linger,1.f,4.f);const Level&lv=LEVELS[std::clamp(int(opt.level+.5f),0,3)];bool emits=false;std::vector<Pt> tracked_all;std::array<float,4> em{},deposit{};
  // One tire: heats up while it slides, smokes by its heat, its speed and the ground. Returns the rubber it leaves on the road.
  const float tireStep=std::clamp(s.dt,0.f,.12f); // the simulation of the air never takes more than .05 s at once, but tires heat and cool by the whole time also at 15 pictures a second
  auto tire=[&](Warm&w,Gives&out,float g,float part,float spin,float roul,float dusts,Ground kind,float wet,float speed,float amount,float dustAmount,bool body,float scuff,float rub,float puff,float load){wet=std::clamp(wet,0.f,1.f);
   Rubber::In x;x.slides=g;x.speed=spin;x.scuffs=scuff;x.rub=rub;x.load=load;x.hold=(body?.25f:kind<=WOOD?1.f:.3f)*(1-.8f*wet);x.wet=wet;x.road=speed;x.puff=puff;x.part=part;x.amount=amount;x.heat=opt.tireHeat;x.warmUp=opt.warmUp;x.curve=opt.curve;x.rise=opt.climbing;
   w.out=out.rubber;const float laid=w.step(x,tireStep),dust=s.is_valid?std::clamp(roul*(kind==SNOW?1.f:opt.driveDust)*opt.dust[kind].amount,0.f,3.f)*dustAmount:0;
   auto follow=[&](float&x,float to){x+=(to-x)*(1-std::exp(-dt/std::max(.02f,to>x?opt.climbing:opt.climbing*.6f)));if(x<.004f&&to<=0)x=0;}; // rises and falls smoothly
   if(body){const float x=std::exp(-dt*40);out.rubber=out.rubber*x<.02f?0:out.rubber*x;out.dust=out.dust*x<.02f?0:out.dust*x;w.out=out.rubber;return 0.f;} /* neither road nor ground under it: nothing smokes, no dust, no track */
   out.rubber=w.out;follow(out.dust,dust);out.on=kind;if(out.dust<=0||kind==out.kind||(dust>0&&(kind>WOOD||out.kind<=WOOD))){out.kind=kind;out.share=dusts;}
   return s.is_valid&&g>.02f&&opt.hotTrack>0?laid*std::clamp(part,0.f,1.f)*std::clamp(1-dusts*1.6f,0.f,1.f)*(1-.9f*std::clamp(s.rainHere,0.f,1.f)):0.f;}; // rubber stays on hard, dry ground, as much as was burned
  // In another car now: the heat and the smoke of the tires stay with the car they belong to.
  if(s.is_valid&&s.own_car.id!=own_id){if(own_id){auto&e=states[own_id];for(int k=0;k<4;k++){e.heat_of[k]=heat_of[k];e.gives[k]=gives[k];}}heat_of={};gives={};if(auto e=states.find(s.own_car.id);s.own_car.id&&e!=states.end())for(int k=0;k<4;k++){heat_of[k]=e->second.heat_of[k];gives[k]=e->second.gives[k];}own_id=s.own_car.id;}
  for(int k=0;k<4;k++){float g=s.is_valid?std::clamp(s.slide_[k],0.f,1.f):0;deposit[k]=tire(heat_of[k],gives[k],g,s.groundShare[k],s.spin[k],s.rollDust[k],s.dustShare[k],s.groundKind[k],s.wet[k],len(s.own_car.velocity),1,1,s.body_[k],s.is_valid?s.scuff[k]:0,s.rub[k],s.is_valid?s.puff[k]:0,s.load[k]);
   turns[k]+=((g>.02f?s.spin[k]:0)-turns[k])*(1-std::exp(-dt*8));
   em[k]=gives[k].all();emits|=em[k]>.01f||(g>.1f&&s.groundShare[k]>0);}
  // The other vehicles, by the same rules. Those that slide go first, then the nearest; one that loses its place fades out.
  round_no++;tires=0;float bas=0,leaves=deposit[0]+deposit[1]+deposit[2]+deposit[3];{std::vector<std::pair<float,const Vehicle*>> v;const int places=std::clamp(int(opt.otherCars+.5f),0,16);
   if(s.own_car.id&&!s.own_car.tires.empty())v.push_back({-1e6f,&s.own_car});
   for(auto&a:s.others){if(!a.id)continue;auto e=states.find(a.id);bool gl=false,ro=false;if(s.is_valid)for(auto&p:a.tires){gl|=p.slide_>.02f||(opt.tireHeat&&p.scuff>.02f);ro|=p.rollDust*(p.ground_==SNOW?opt.dust[SNOW].amount:opt.driveDust)>.01f;}const bool fu=e!=states.end()&&std::any_of(e->second.gives.begin(),e->second.gives.end(),[](auto&x){return x.all()>0;}),ch=e!=states.end()&&std::any_of(e->second.heat_of.begin(),e->second.heat_of.end(),[](auto&w){return w.hot();});
    const float d=len(a.center-s.own_car.center);if((gl||ro||fu||ch)&&d<75)v.push_back({d+(gl?0:80)-(fu?6:0),&a});}
   std::sort(v.begin(),v.end(),[](auto&a,auto&b){return a.first<b.first;});
   int rank=0;for(auto&x:v){const Vehicle&a=*x.second;auto&e=states[a.id];const float vi=len(a.velocity),pas=1+(1/sp-1)*std::clamp(vi/8,0.f,1.f),far_off=std::clamp((70-len(a.center-s.own_car.center))/8,0.f,1.f);const bool ok_=&a==&s.own_car||rank++<places,next_part=e.vu+1==round_no;e.vu=round_no;if(e.place<0)e.place=4+places_++%60; /* where the color of the ground under it is kept */ 
    for(auto&w:a.tires){const int j=std::clamp(w.nr,0,9);float de=tire(e.heat_of[j],e.gives[j],s.is_valid&&ok_?std::clamp(w.slide_,0.f,1.f):0,w.part,w.spin,ok_?w.rollDust:0,w.dustShare,w.ground_,w.wet,vi,&a==&s.own_car?1.f:std::clamp(opt.othersAmount,0.f,2.f),&a==&s.own_car?1.f:std::clamp(opt.othersDust,0.f,2.f),w.body,s.is_valid&&ok_?w.scuff:0,w.rub,s.is_valid&&ok_?w.puff:0,w.load);const V p0=next_part&&len(e.previous[j])>0?e.previous[j]:w.p;e.previous[j]=w.p;
     const Gives gi=e.gives[j].of(w.patch);const float r=gi.all()*far_off;if((e.gives[j].all()*far_off<=.004f&&de<=0)||tires>=64)continue;leaves+=de;emits|=r>.01f;bas=std::max(bas,s.ground_-(w.p.z-.22f));
     const float se=w.sens?float(w.sens):dot(a.velocity,a.forward)<-.5f?-1.f:1.f;c.Size[4+tires]=F4(w.patch.wide,w.patch.length,w.patch.size,w.patch.load);c.Tires[tires*3]=F4(w.p,r*pas*(vi>2?reg.MovingEmission:1));c.Tires[tires*3+1]=F4(p0,gi.code(e.place));c.Tires[tires*3+2]=F4(a.forward.x*se,a.forward.y*se,w.slide_>.02f&&(e.gives[j].rubber>.01f||w.sens)?opt.jet*(.25f+w.spin/22):0,de)/* only burning or spinning rubber throws a jet, rolling dust does not */;tires++;
     if(r>.01f&&(set_weather-e.tpt>1||len(a.center-e.pt)>4)){e.tpt=set_weather;e.pt=a.center;tracked_all.push_back({a.center,set_weather});}}}
   for(auto i=states.begin();i!=states.end();)if(i->second.vu!=round_no)i=states.erase(i);else ++i;tell_states();}
  hollow+=std::clamp(std::clamp(bas,0.f,8.f)-hollow,-dt,dt*4); // the grid reaches down to a smoking car lower on the hill
  // Once the smoke itself is gone only the haze is left. The fine simulation rests then.
  const float burning=opt.hotTrack>0?std::clamp(opt.hotSeconds,.5f,120.f)*1.4f/sp:0;if(leaves>.02f)hot=set_weather+burning;
  // Light dust hangs in the air far longer than smoke. Nothing may be cleared while it can still be seen: six half-lives leave 1.5 %.
  const auto stays=[&](const Gives&g){if(g.dust<=.01f||g.kind<=WOOD)return;const float w=std::clamp(ground_weight(g.kind)*opt.weight_of(g.kind),0.f,1.f);
   const float t=std::min(6*reg.LowerHalfLife*lv.low*opt.linger*std::clamp(opt.dust[g.kind].linger,.2f,5.f)/(.18f+2.62f*std::pow(w,1.3f))/sp,std::max(5.f,opt.maxLife));
   if(set_weather+t>dustUntil){dustUntil=set_weather+t;dustStay=t;}};
  for(auto&g:gives)stays(g);for(auto&a:s.others)if(auto e=states.find(a.id);e!=states.end())for(auto&g:e->second.gives)stays(g);
  const float remaining=std::max(burning+(haze_()>0?std::max(sleeping,opt.hazeMinutes*60*6/std::max(.25f,sp)):sleeping),set_weather<dustUntil?dustStay:0.f);
  if(emits){if(set_weather-last_one>remaining){reset=true;track_.clear();}last_one=set_weather;}else if(set_weather<hot&&!reset&&opt.hotTrack>0)last_one=set_weather; // hot tracks still smoke
  only=false;if(set_weather-last_one>remaining){reset=true;if(!watch||!s.sun.on||++looks%4)return false;only=true;} /* no smoke: every fourth picture only the light is looked at */ const bool resting=set_weather-last_one>sleeping;
  UINT nlw=std::max(64u,UINT(W*opt.resolution)),nlh=std::max(64u,UINT(H_*opt.resolution));
  if(!t[LOW]||nlw!=lw||nlh!=lh){lw=nlw;lh=nlh;if(!tex(LOW,DXGI_FORMAT_R16G16B16A16_FLOAT,lw,lh,0)||!tex(LOWZ,DXGI_FORMAT_R32_FLOAT,lw,lh,0)||!tex(REFL,DXGI_FORMAT_R16G16B16A16_FLOAT,lw,lh,0)||!tex(CAST,DXGI_FORMAT_R16G16B16A16_FLOAT,lw,lh,0)||!tex(LIT,DXGI_FORMAT_R16G16B16A16_FLOAT,lw,lh,0))return false;}
  if(f!=DXGI_FORMAT_UNKNOWN&&(!t[COPY]||fw!=W||fh!=H_||copyFmt!=f)){if(!tex(COPY,f,W,H_,0))return false;copyFmt=f;}fw=W;fh=H_;
  const Vehicle&m=s.own_car;V no{snap(m.center.x-8,.125f),snap(m.center.y-8,.125f),snap(s.ground_-.5f,.125f)};if((!s.is_valid||s.dt<=0)&&!reset&&!calm)no=vo;
  V nt{snap(m.center.x-80,.5f),snap(m.center.y-80,.5f),snap(s.ground_-1.5f-hollow,.5f)};
  // Smoke that was left behind stays where it is: the space it lives in only moves with a car that makes more. A smoking car keeps 50 m of room on every side; with other smoking cars around it stays in the middle.
  if(!reset){if(!s.is_valid||s.dt<=0||!emits)nt=to;else{const float slack=tracked_all.empty()?30.f:8.f;nt.x=std::clamp(to.x,nt.x-slack,nt.x+slack);nt.y=std::clamp(to.y,nt.y-slack,nt.y+slack);}}
  if(!reset&&(std::abs(no.x-vo.x)>12||std::abs(no.y-vo.y)>12))reset=true; // teleport
  if(resting)no.z-=4096;calm=resting; // out of the way: smoke comes from the coarse grid only
  {// The small box sits around the car, a little towards the tires that smoke. It runs while they do and for a while after.
   float a=0;V q{};for(int k=0;k<4;k++){const float e=em[k];a+=e;q=q+(s.wheel_[k]-m.center)*e;}if(a>.01f)near_until=set_weather+3;const bool on=opt.closeUp&&!resting&&set_weather<near_until&&lv.top>0;
   if(a>.01f){q=q*(.8f/a);q.z=0;lean=lean+(q-lean)*(reset?1.f:1-std::exp(-dt*1.5f));}nearK=std::clamp(nearK+(on?dt:-dt)*3,0.f,1.f);const bool fresh=reset||c.NearO.w<=0;const V l0{c.NearO.x,c.NearO.y,c.NearO.z};
   V n1{snap(m.center.x+lean.x-4,.125f),snap(m.center.y+lean.y-4,.125f),snap(s.ground_-.375f,.125f)};if((!s.is_valid||s.dt<=0)&&!fresh)n1=l0;const float k=on&&dt>0?std::max(nearK,.02f):nearK;
   c.NearPrev=F4(fresh?n1:l0,fresh?1.f:0.f);c.NearO=F4(n1,k);c.WideCorner=F4(no);}
  {// The shape of the own car is measured while it hardly moves: only then does the picture show it exactly where the game says it is. It is kept for as long as it is the same car.
   const V e{m.halfWidth,m.halfLength,m.halfHeight};const bool fits=e.x>.4f&&e.x<2.f&&e.y>.8f&&e.y<6.f&&e.z>.3f&&e.z<2.2f,other=m.id!=car_id||len(e-car_size)>.02f;if(other){car_id=m.id;car_size=e;car_seen=0;}
   const V q=cam.pos-m.center,up=cross(m.rightward,m.forward);const bool inside=std::abs(dot(q,m.rightward))<e.x+.35f&&std::abs(dot(q,m.forward))<e.y+.35f&&std::abs(dot(q,up))<e.z+.35f;
   const bool look=opt.carShape&&fits&&s.is_valid&&dt>0&&!inside&&len(q)<14&&len(m.velocity)<1.5f&&std::abs(cross(prevForward,m.forward).z)<.15f*dt;if(look)car_seen=std::min(car_seen+dt,2.f);
   c.CarK=F4(look?1.f:0.f,opt.carShape&&fits?std::clamp((car_seen-.4f)/.6f,0.f,1.f):0.f,other?1.f:0.f,s.clock>0&&dt>0&&dt<s.clock*.97f?std::min(6.f,-std::log2(dt/s.clock)):0.f);} /* .w: slow motion, see Slow() in smoke.hlsl */
  if(s.finder!=finder_was){finder_was=s.finder;wall_seen=-1e9;wall_on=false;} /* switched off since the last picture, even if it is on again by now: the map of the walls starts anew */
  {int n=0;if(opt.finder&&opt.walls)for(auto&w:s.walls){if(n>=96)break;c.Walls[n*2]=F4(w.p.x,w.p.y,w.top,w.half);c.Walls[n*2+1]=F4(w.n.x,w.n.y,w.bottom,0);n++;}if(!opt.finder)wall_seen=-1e9;else if(n||(opt.walls&&s.guessed&&s.is_valid))wall_seen=set_weather;const AirOut*air=opt.finder&&s.air&&s.air->on?s.air.get():nullptr;c.AirO=F4(air?air->x:0,air?air->y:0,AirOut::S,air?1.f:0.f);if(air){wall_seen=set_weather;for(size_t i=0;i<air->c.size();i++){const auto&q=air->c[i];const float w=std::clamp(opt.weather,0.f,3.f);c.Air[i*3]=F4(q.wx*w,q.wy*w,q.ceil,q.closed);c.Air[i*3+1]=F4(q.floor,q.rain,q.ex,q.ey);c.Air[i*3+2]=F4(q.wallE,q.turnE,q.wallN,q.turnN);const auto&e=air->low[i];c.AirLow[i]=F4(e.ceil,e.top,q.top,e.floor);}}const bool on=opt.walls&&set_weather-wall_seen<120;c.WallK=F4(float(n),on?1.f:0.f,on&&(!wall_on||groundFresh)?1.f:0.f,opt.finder&&s.guessed?1.f:0.f);wall_on=on;}
  if(reset){track_.clear();previousOk=false;}
  c.VolPrev=reset?no:vo;vo=c.VolO=no;c.TrailPrev=reset?nt:to;to=c.TrailO=nt;
  if(max4(em)>.01f&&set_weather-ttrack>.2){ttrack=set_weather;track_.push_back({m.center,set_weather});}
  track_.insert(track_.end(),tracked_all.begin(),tracked_all.end());
  while(!track_.empty()&&set_weather-track_.front().t>remaining)track_.erase(track_.begin());
  V lo{m.center.x-8,m.center.y-8,to.z},hi{m.center.x+8,m.center.y+8,to.z+std::min(44.f,std::max(9.f,lv.top+3))};
  for(auto&p:track_){const float age=float(set_weather-p.t)*sp,b=12+std::min(age*.8f,30.f);V d{c.Wind.x*age*1.35f,c.Wind.y*age*1.35f,0};lo.x=std::min(lo.x,p.p.x-b+std::min(d.x,0.f));lo.y=std::min(lo.y,p.p.y-b+std::min(d.y,0.f));hi.x=std::max(hi.x,p.p.x+b+std::max(d.x,0.f));hi.y=std::max(hi.y,p.p.y+b+std::max(d.y,0.f));} // as far as the wind can have carried it
  if(opt.finder&&s.air&&s.air->on&&haze_()>0)for(size_t i=0;i<s.air->c.size();i++){const auto&q=s.air->c[i];if(q.closed<.03f)continue;const float x=s.air->x+float(i%AirOut::N)*AirOut::S,y=s.air->y+float(i/AirOut::N)*AirOut::S;lo.x=std::min(lo.x,x-2);lo.y=std::min(lo.y,y-2);hi.x=std::max(hi.x,x+AirOut::S+2);hi.y=std::max(hi.y,y+AirOut::S+2);hi.z=std::max(hi.z,std::min(q.ceil+1,to.z+44));} // haze fills the whole room
  c.BMin={std::max(lo.x,to.x+.5f),std::max(lo.y,to.y+.5f),lo.z};c.BMax={std::min(hi.x,to.x+159.5f),std::min(hi.y,to.y+159.5f),hi.z};
  c.P[1]=F4(m.center,s.ground_);const float body_=m.thin?std::min(m.halfWidth,.2f):m.halfWidth;c.P[2]=F4(m.rightward,body_);c.P[3]=F4(m.forward,m.halfLength);c.P[4]=F4(m.velocity,m.halfHeight);
  c.P[5]=F4(cam.pos);c.P[6]=F4(cam.rightward,.5f*cam.px);c.P[7]=F4(cam.upper,.5f*cam.py);c.P[8]=F4(cam.forward);c.DepthA=cam.a;c.DepthB=cam.b;
  for(int k=0;k<4;k++){const Patch&p=s.patch[k];const Gives g=gives[k].of(p);c.Size[k]=F4(p.wide,p.length,p.size,p.load);c.P[10+k]=F4(s.wheel_[k],g.all());c.PrevWheel[k]=F4(prevWheel[k],g.code(k));prevWheel[k]=s.wheel_[k];}
  c.WheelAct=F4(s.slide_[0],s.slide_[1],s.slide_[2],s.slide_[3]);c.PrevValid=previousOk?1.f:0.f;previousOk=s.is_valid;
  c.SimDelta=std::max(dt*sp,.001f);c.SimYaw=reset||dt<=0?0:std::clamp(cross(prevForward,m.forward).z/dt,-4.f,4.f);prevForward=m.forward;
  c.Time=float(std::fmod(simTime,4000.));c.AmbK=1-std::exp(-(s.clock<0?dt:std::clamp(s.clock,0.f,.05f))*3);c.Reset=reset?1.f:0.f;UINT n=0;
  std::vector<const Vehicle*> pr;for(auto&a:s.others)pr.push_back(&a);std::sort(pr.begin(),pr.end(),[&](auto x,auto y){return len(x->center-m.center)<len(y->center-m.center);}); // nearest first
  for(auto pa:pr){const Vehicle&a=*pa;if(n>=6)break;if(a.center.x<lo.x-6||a.center.x>hi.x+6||a.center.y<lo.y-6||a.center.y>hi.y+6)continue;c.Traffic[n*4]=F4(a.center,a.thin?std::min(a.halfWidth,.2f):a.halfWidth);c.Traffic[n*4+1]=F4(a.rightward,a.halfLength);c.Traffic[n*4+2]=F4(a.forward,a.halfHeight);c.Traffic[n*4+3]=F4(a.velocity,std::clamp(a.yaw,-4.f,4.f));n++;}
  c.TrafficCount=float(n);c.LowW=float(lw);c.LowH=float(lh);c.FullW=float(W);c.FullH=float(H_);c.Debug=(opt.debug?1.f:0.f)+(opt.showCeilings&&opt.finder?2.f:0.f);
  c.SurfaceSoftness=opt.softness;c.R=reg;c.R.EmissionRate*=lv.amount;c.R.HeatLifetime*=lv.heat;c.R.UpperHalfLife*=lv.life*opt.linger;c.R.LowerHalfLife*=lv.low*opt.linger;c.Dust=F4(s.groundColor,std::max({opt.tint_of(DIRT),opt.tint_of(SAND),opt.dust[SNOW].amount>0?.01f:0.f}));c.R.UpperLift*=lv.lift*opt.trim;c.R.Buoyancy*=lv.rise;c.R.UpperStart*=lv.start;c.R.UpperTransition*=lv.start;c.Tint=opt.colour;c.BurnJet=opt.jet;c.Young=opt.growing;{float lx=0;for(int k=0;k<4;k++)lx=std::max(lx,std::abs(dot(s.wheel_[k]-m.center,m.rightward)));
   c.Body=F4(std::clamp(lx+.15f,body_*.85f,body_*1.16f),m.halfLength/.95f,std::clamp(opt.body,0.f,1.f),std::clamp(opt.warmth,-1.f,1.f));} // the tires sit flush with the bodywork
  {float vi=dot(m.velocity,m.forward),se=s.sens?float(s.sens):vi<-.5f?-1.f:1.f;const float size=std::max(.3f,s.patch[std::max_element(turns.begin(),turns.end())-turns.begin()].size);phase=std::fmod(phase+dt*sp*std::min(max4(turns)*.34f,10.f)*.62f/(.42f*size)*.6f,62831.853f);c.Rolling={se,m.thin?1.f:0.f,opt.rolling_,phase};}c.Image=float(image++%64);
  {float mv=std::clamp(len(m.velocity)/8,0.f,1.f);c.P[0]=F4(opt.dispersion,opt.gravity,1+(1/sp-1)*mv,lv.top);} // a moving car leaves the same smoke per meter at any simulation speed
  c.Fx=F4(1,std::clamp(opt.lightLength,1.f,120.f),0,opt.reflections);c.Ql=F4(opt.quality*brake,opt.dropoff,opt.oldQuality,lv.cell);
  c.Gd=F4(guides.albedo?1.f:0.f,guides.specular?1.f:0.f,guides.normals?1.f:0.f,guides.normals&&guides.packed?2.f:guides.roughness?1.f:0.f);
  {V ni{snap(m.center.x-60,1.5f),snap(m.center.y-60,1.5f),snap(s.ground_-1.5f,1.5f)};if((!s.is_valid||s.dt<=0)&&!irrFresh)ni=io;if(irrFresh||reset)io=ni;c.IrrPrev=F4(io,opt.worldLight);c.IrrO=F4(ni,cam.vz);io=ni;irrFresh=false;}
  {if(s.is_valid)slope_=slope_+(s.slope_-slope_)*(reset?1.f:1-std::exp(-dt*6));V ar=(s.wheel_[2]+s.wheel_[3])*.5f;F4 g(std::clamp(slope_.x,-.35f,.35f),std::clamp(slope_.y,-.35f,.35f),ar.x,ar.y);c.GrOld=reset?g:c.Gr;c.GrMore=reset?F4(s.ground_,c.Ql.w,0,0):F4(c.GrMore.z,c.GrMore.w,0,0);c.Gr=g;c.GrMore.z=s.ground_;c.GrMore.w=c.Ql.w;}
  // The game's own lights. Each keeps its place in the table for as long as it is there, so what is known about the smoke around it stays with it.
  {std::array<bool,16> kept{};std::vector<int> at(s.real.size(),-1);for(size_t i=0;i<s.real.size()&&i<16;i++){float best=3;for(int k=0;k<16;k++)if(real_[k].on&&!kept[k]){const float d=len(real_[k].pos-s.real[i].pos)+3*len(real_[k].dir-s.real[i].dir)*.3f;if(d<best){best=d;at[i]=k;}}if(at[i]>=0)kept[at[i]]=true;}
   int n=0;std::array<bool,16> fresh{};for(size_t i=0;i<at.size()&&i<16;i++)if(at[i]<0)for(int k=0;k<16;k++)if(!kept[k]){kept[k]=fresh[k]=true;at[i]=k;break;}for(int k=0;k<16;k++){real_[k].on=kept[k];c.Real[k*3]=F4(0,0,-1e4f,.01f);c.Real[k*3+1]=F4(0,0,1,-1);c.Real[k*3+2]=F4();}
   uint32_t cars=0;bool fixed=false;for(size_t i=0;i<at.size()&&i<16;i++)if(const int k=at[i];k>=0){const auto&a=s.real[i];if(a.car)cars|=1u<<k;else fixed=true;real_[k].pos=a.pos;real_[k].dir=a.dir;c.Real[k*3]=F4(a.pos,a.reach);c.Real[k*3+1]=F4(a.dir,a.limit);const float g=std::max(a.air,1e-3f);c.Real[k*3+2]=F4(a.color,fresh[k]?-g:g);n=std::max(n,k+1);}c.RealK=F4(s.realShare>0?float(n):0.f,std::clamp(s.realShare,0.f,1.f),fixed?float(cars):0.f,0);} // z: the lamps on vehicles. Where there are no others, the headlights have to do
  {const float real_=s.clock<0?dt:std::clamp(s.clock,0.f,.1f);c.FadeK=F4(only?std::min(real_*4,.2f):real_,0,0,0);const auto cell=[](float x){return std::floor(x*2)*.5f;};const V now{cell(m.center.x)-40,cell(m.center.y)-40,cell(s.ground_)-2};const bool on=s.sun.on&&s.sun.maps[0]&&opt.sunFade>.01f&&!only;c.FadePrev=F4(V{c.FadeO.x,c.FadeO.y,c.FadeO.z},on&&fade_on&&!reset?0.f:1.f);c.FadeO=F4(now,on?std::clamp(1-std::exp(-real_*3/opt.sunFade),1e-4f,.999f):0.f);fade_on=on;} // the shade of the sun has gone 95% of the way after sunFade seconds
  {const auto&u=s.sun;sun_map=u.on?u.maps[0]:nullptr;sun_map2=u.on?u.maps[1]:nullptr;c.SunD=F4(u.to,.00463f);c.SunC=F4(u.color,sun_map?std::clamp(u.share,0.f,1.f):0.f);c.SunK=F4();for(auto&x:c.SunS)x=F4();for(auto&x:c.SunM)x=F4();if(sun_map){c.SunK=F4(float(sun_map->GetDesc().Width),1,float(u.newest),0);
   for(int i=0;i<4;i++){const auto&a=u.cams[u.cams[0].ok?0:1].s[i];if(!a.on)continue;c.SunS[i]=F4(a.wide,-1/a.za,1,0);for(int k=0;k<4;k++){const auto&q=u.cams[k].ok&&u.cams[k].s[i].on?u.cams[k].s[i]:a;for(int r=0;r<3;r++){const V x{q.axis[r][0],q.axis[r][1],q.axis[r][2]},o{q.at[0],q.at[1],q.at[2]};const float f=r<2?2/q.wide:q.za;c.SunM[(k*4+i)*3+r]=F4(x*f,(r<2?0:q.zb)-dot(x,o)*f);}}}}}
  c.Cam=F4(output11?1.f:0.f,lv.warm>0?lv.warm*opt.trim*opt.trim*reg.Buoyancy/1.1f:lv.warm/std::max(.2f,opt.trim*opt.trim*(.4f+.6f*reg.Buoyancy/1.1f)),opt.roll,opt.wake);
  {if(s.is_valid)wind_=wind_+(s.wind_-wind_)*(reset?1.f:1-std::exp(-dt*2));c.Wind=F4(wind_*std::clamp(opt.weather,0.f,3.f),std::clamp(s.rain,0.f,1.f));c.Wind.x+=reg.WindX;c.Wind.y+=reg.WindY;c.Wind.z=std::clamp(s.gust,0.f,1.f);int nm=0;std::vector<const Mover*> mb;for(auto&a:s.movers)if(a.center.x>c.BMin.x-2&&a.center.x<c.BMax.x+2&&a.center.y>c.BMin.y-2&&a.center.y<c.BMax.y+2)mb.push_back(&a);
   std::sort(mb.begin(),mb.end(),[&](auto x,auto y){return len(x->center-m.center)<len(y->center-m.center);});for(auto*a:mb){if(nm>=12)break;c.Movers[nm*2]=F4(a->center,a->radius_);c.Movers[nm*2+1]=F4(a->velocity,a->halfHeight);nm++;}c.Spin=F4(turns[0],turns[1],turns[2],turns[3]);c.Num=F4(float(nm),float(tires),0,0);{int odd=0;for(int i=0;i<4+tires;i++)odd+=c.Size[i].x!=1;c.SizeMore=F4(float(odd),4.85f/std::clamp(opt.maxLife,2.f,3600.f),opt.maxLife<599?4.85f/std::max(opt.maxLife,2.f):0.f,0);}c.Laid=F4(deposit[0],deposit[1],deposit[2],deposit[3]);}
  c.Hz=F4(haze_(),.6931f/std::max(6.f,opt.hazeMinutes*60),1,s.cold?1.f:0.f);
  {F4 o{std::floor(m.center.x/.125f)-512,std::floor(m.center.y/.125f)-512,0,0};if(!groundFresh){if(!s.is_valid||s.dt<=0||!emits)o={c.Sm.x,c.Sm.y,0,0};else o.x=std::clamp(c.Sm.x,o.x-192,o.x+192),o.y=std::clamp(c.Sm.y,o.y-192,o.y+192);} /* the hot tracks and the walls beside left-behind smoke stay as well */o.z=groundFresh?o.x+4096:c.Sm.x;o.w=groundFresh?o.y+4096:c.Sm.y;c.Sm=o;groundFresh=false;}
  // Underglow: two places, for the own car and the nearest other one, whether they have any or not. That is measured (GlowFit).
  {for(auto&x:c.GlowP)x=F4();bool glow=false;if(opt.underglow>0&&s.night_>.05f){auto soft=[](float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);};
    // softly out with the distance to the camera (24 to 40 m) and in with the evening
    auto put=[&](int b,const Vehicle&v,float front,float rear,float id,float on){on*=soft((40-len(v.center-cam.pos))/16)*soft((s.night_-.05f)/.15f);if(on<=0||v.halfLength<1.2f||v.halfLength>4.5f)return;glow=true;c.GlowP[b]=F4(v.center,4);c.GlowD[b*4]=F4(v.forward,v.halfLength);c.GlowD[b*4+1]=F4(v.rightward,v.halfWidth);c.GlowD[b*4+2]=F4(front,rear,v.center.z-v.halfHeight,std::clamp(opt.glowShadow,0.f,2.f));c.GlowD[b*4+3]=F4(opt.underglow*on,0,0,id);};auto name=[](const Vehicle&v){return 1.f+float(IdHash{}(v.id)%4093);};
    auto along=[](const Vehicle&v,V p){return dot(p-v.center,v.forward);};float f=0,r=0;for(int k=0;k<4;k++)(k<2?f:r)+=along(m,s.wheel_[k])*.5f;put(0,m,f,r,name(m),1);
    // One other car, the nearest. It keeps the place until another is clearly nearer; then its glow goes out before the other's comes on.
    const Vehicle*near_=nullptr,*have=nullptr;float d=22;for(auto&v:s.others){const float x=len(v.center-m.center);if(x<d){d=x;near_=&v;}if(v.id==glow_who)have=&v;}
    if(have)glow_car=*have;else glow_car.center=glow_car.center+glow_car.velocity*s.dt;   // no longer in the list: its glow still fades out where it would be
    const float x=len(glow_car.center-m.center);const bool stay=have&&x<22&&(!near_||near_==have||d>x-2);const float to=stay?soft((22-x)/7):0;glow_on=std::clamp(to,glow_on-s.dt*3,glow_on+s.dt*3);
    if(!stay&&glow_on<=0&&near_){glow_who=near_->id;glow_car=*near_;}
    if(glow_on>0){const auto&v=glow_car;f=v.halfLength*.6f;r=-f;if(v.tires.size()>=4){f=along(v,v.tires[0].p);r=along(v,v.tires[2].p);}put(1,v,f,r,name(v),glow_on);}}
   c.Rk=F4(c.R.ShadowStrength>0?1.f:0.f,0,glow?2.f:0.f,lv.climb*opt.trim);}
  c.LayLow=F4(opt.low.density,opt.low.brightness,opt.low.edges,std::clamp(std::round(opt.layering),0.f,2.f));c.LayHigh=F4(opt.high.density,opt.high.brightness,opt.high.edges,std::clamp(opt.whitest,.05f,2.f));
  {bool d=false;for(int k=0;k<4;k++){d|=gives[k].dust>.01f&&gives[k].kind>WOOD;if(gives[k].dust>.01f&&gives[k].kind==SNOW)snowy=set_weather+600;}for(auto&a:s.others)for(auto&p:a.tires){d|=p.ground_>WOOD&&(p.rollDust>0||p.slide_>.02f);if(p.ground_==SNOW&&(p.rollDust>0||p.slide_>.02f))snowy=set_weather+600;}if(d)dusty=set_weather+600;c.Num.w=set_weather<dusty?1.f:0.f;for(int i=0;i<GROUNDS;i++)c.DustOf_[i]=F4(opt.dust[i].density,1/std::clamp(opt.dust[i].linger,.2f,5.f),opt.weight_of(Ground(i)),opt.tint_of(Ground(i)));c.DustOf_[0].w=set_weather<snowy?2.f:1.f;} // dust in the air: only then its look is worked out
  // Num.z is the pull on all dust. What a kind has more or less of it than that goes into its own weight (falling grows with weight to the power of 1.5).
  const float pull=opt.dustWeight>0?std::clamp(opt.dustWeight,.4f,3.f):opt.sandWeight>0?std::clamp(opt.sandWeight,.4f,3.f):1.f;c.Num.z=pull;
  for(int i=0;i<GROUNDS;i++)c.Grounds[i]=F4(ground_color(Ground(i)),std::min(1.f,ground_weight(Ground(i))*std::pow(opt.weight_of(Ground(i))/pull,2/3.f)));
  c.Trk=F4(std::clamp(opt.hotTrack,0.f,10.f),2.3f/std::clamp(opt.hotSeconds,.5f,120.f),opt.trackColor?1.f:0.f,opt.soilUnderGrass?1.f:0.f);
  c.Dsp=F4(opt.expansion*opt.dispersion,opt.spread*opt.dispersion,std::clamp(s.night_,0.f,1.f),1/std::clamp(opt.lightDetail,.2f,1.f));
  return true;}
 void started(ID3D12GraphicsCommandList*l){ring=(ring+1)%RING;pos=0;readTimers();if(sunAsked[ring]&&sunBack){void*q;D3D12_RANGE a{ring*256,ring*256+48},none{0,0};if(SUCCEEDED(sunBack->Map(0,&a,&q))){memcpy(&sunSeen,(char*)q+ring*256,48);sunBack->Unmap(0,&none);}}sunAsked[ring]=false;limit(l,false);memcpy(map+ring*CBN,&c,sizeof c);ID3D12DescriptorHeap*h[]={heap.Get()};l->SetDescriptorHeaps(1,h);l->SetComputeRootSignature(rs.Get());l->SetComputeRootConstantBufferView(0,cb->GetGPUVirtualAddress()+ring*CBN);}
 // Forget everything: all smoke, haze, heat and measured light, here and on the graphics card. For when the mod is switched off and on again. The noise never changes and stays.
 bool wiping=false;float wipe_to=0; /* test only: something else than 0 */
 void wipe(){wiping=true;states.clear();gives={};heat_of={};last_one=hot=dusty=dustUntil=near_until=wall_seen=ttrack=-1e9;dustStay=nearK=haze_held=car_seen=glow_on=0;turns={};track_.clear();wall_on=calm=glow_was=previousOk=false;irrFresh=groundFresh=reset=true;car_id={~0ull,~0ull};sunSeen={};for(auto&a:sunAsked)a=false;for(auto&r:real_)r={};}
 void wipe_images(ID3D12GraphicsCommandList*l){if(!cold){D3D12_DESCRIPTOR_HEAP_DESC d{D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,NB,D3D12_DESCRIPTOR_HEAP_FLAG_NONE,0};if(FAILED(dev->CreateDescriptorHeap(&d,IID_PPV_ARGS(&cold))))return;}
  std::vector<D3D12_RESOURCE_BARRIER> b;for(int i=0;i<NB;i++)if(t[i]&&i!=NOISE&&st[i]!=D3D12_RESOURCE_STATE_UNORDERED_ACCESS){D3D12_RESOURCE_BARRIER x{};x.Transition={t[i].Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,st[i],D3D12_RESOURCE_STATE_UNORDERED_ACCESS};st[i]=D3D12_RESOURCE_STATE_UNORDERED_ACCESS;b.push_back(x);}if(!b.empty())l->ResourceBarrier(UINT(b.size()),b.data());
  const float to[4]={wipe_to,wipe_to,wipe_to,wipe_to};for(int i=0;i<NB;i++)if(t[i]&&i!=NOISE){D3D12_UNORDERED_ACCESS_VIEW_DESC d{};d.Format=fmt[i];if(t[i]->GetDesc().Dimension==D3D12_RESOURCE_DIMENSION_TEXTURE3D){d.ViewDimension=D3D12_UAV_DIMENSION_TEXTURE3D;d.Texture3D.WSize=UINT(-1);}else d.ViewDimension=D3D12_UAV_DIMENSION_TEXTURE2D;
   auto h=cold->GetCPUDescriptorHandleForHeapStart();h.ptr+=SIZE_T(i)*inc;dev->CreateUnorderedAccessView(t[i].Get(),nullptr,&d,h);dev->CreateUnorderedAccessView(t[i].Get(),nullptr,&d,cpu(pos));l->ClearUnorderedAccessViewFloat(gpu(pos++),h,t[i].Get(),to,0,nullptr);}wiping=false;}
 void simulate(ID3D12GraphicsCommandList*l,bool step_forward){if(wiping)wipe_images(l);
  const UINT x=16,y=16,z=8;if(!noise_tex){readings(l,M(false),T(false));pass_no(l,Noise,{NOISE},8,8,8);noise_tex=true;}
  if(!step_forward)return;
  if(c.CarK.x>0||c.CarK.z>0){readings(l,M(false),T(false));pass_no(l,CarSee,{CARE},8,16,6);pass_no(l,CarTop,{CART},4,8,1);pass_no(l,CarHull,{CARH},4,8,1);pass_no(l,CarDist,{CARD},8,16,6);}
  readings(l,M(false),T(false));pass_no(l,HotMap,{HOT},128,128,1);if(c.WallK.y>0)pass_no(l,WallMap,{WALL},128,128,1);
  auto sheet=[&](int mat,int tr){readings(l,mat,tr);pass_no(l,HazeStep,{hPing?HA:HB},20,20,8);hPing=!hPing;readings(l,mat,tr);pass_no(l,OccTrail,{OCC},10,10,2);};
  if(calm){int m=M(false),t0=T(false),t1=T(true);readings(l,m,t0);pass_no(l,TrailStep,{t1,t1==TA?OA:OB,t1==TA?GROUNDA:GROUNDB},40,40,16);sheet(m,t1);readings(l,m,t1);pass_no(l,LightT,{LIGHTT},20,20,4);tPing=!tPing;reset=false;return;}
  int m0=M(false),m1=M(true),t0=T(false),t1=T(true);
  readings(l,m0,t0);pass_no(l,Advect,{ADV},x,y,z);pass_no(l,Curl,{CURL},x,y,z);pass_no(l,Confine,{FORCED},x,y,z);pass_no(l,Diverge,{DIV},x,y,z);
  pPing=false;pass_no(l,Clear1,{PA},x,y,z);UINT ta=pos;readings(l,m0,t0);pPing=true;UINT tb=pos;readings(l,m0,t0);pPing=false;
  float w=1;const UINT wide=reach_>0?std::max(8u,iter*3/8)&~1u:iter&~1u;for(UINT i=0;i<wide;i++){over(l,i,w);l->SetComputeRootDescriptorTable(1,gpu(i&1?tb:ta));pass_no(l,Jacobi,{i&1?PA:PB},x,y,z);}
  l->SetComputeRootDescriptorTable(1,gpu(ta));pass_no(l,Project,{VEL},x,y,z);pass_no(l,Predict,{PRED},x,y,z);pass_no(l,Transport,{m1},x,y,z);
  if(c.NearO.w>0)close_up(l,m1,t0);
  readings(l,m1,t0);pass_no(l,TrailStep,{t1,t1==TA?OA:OB,t1==TA?GROUNDA:GROUNDB},40,40,16);sheet(m1,t1);readings(l,m1,t1);pass_no(l,OccFine,{OCCF},4,4,2);pass_no(l,Light,{LIGHT},8,8,4);if(c.NearO.w>0)pass_no(l,LightN,{NLIGHT},8,8,3);pass_no(l,LightT,{LIGHTT},20,20,4);
  mPing=!mPing;tPing=!tPing;reset=false;}
 void sun_state(ID3D12GraphicsCommandList*l,bool in){if(!sun_map)return;D3D12_RESOURCE_BARRIER b{};b.Transition={sun_map,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE};if(!in)std::swap(b.Transition.StateBefore,b.Transition.StateAfter);l->ResourceBarrier(1,&b);if(sun_map2&&sun_map2!=sun_map){b.Transition.pResource=sun_map2;l->ResourceBarrier(1,&b);}}
 void sun_check(ID3D12GraphicsCommandList*l){pass_no(l,SunFit,{AMB},1,1,1);if(!sunBack){D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_READBACK};D3D12_RESOURCE_DESC d{};d.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;d.Width=RING*256;d.Height=d.DepthOrArraySize=d.MipLevels=1;d.SampleDesc.Count=1;d.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;if(FAILED(dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&d,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&sunBack))))sunBack.Reset();}measured(l);
  if(sunBack){D3D12_TEXTURE_COPY_LOCATION a{sunBack.Get(),D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT},b{t[AMB].Get(),D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};a.PlacedFootprint={0,{DXGI_FORMAT_R32G32B32A32_FLOAT,3,RING,1,256}};const D3D12_BOX x{490,0,0,493,1,1};l->CopyTextureRegion(&a,0,ring,0,&b,&x);sunAsked[ring]=true;}} // one row of the buffer for each picture in flight
 void lights_up(ID3D12GraphicsCommandList*l){auto rd=[&]{readings(l,M(false),T(false));};const bool real=c.RealK.x>0,glow=c.Rk.z>0;rd();pass_no(l,Lit,{LIT},(lw+7)/8,(lh+7)/8,1);rd();if(sun_map)sun_check(l);if(c.FadeO.w>0&&c.FadeO.w<1){rd();pass_no(l,SunFade,{FD(true)},20,20,4);fPing=!fPing;}
  if(real){pass_no(l,RealFit,{AMB},1,1,1);measured(l);}if(glow||glow_was){pass_no(l,GlowMeasure,{AMB},2,1,1);measured(l);}glow_was=glow;pass_no(l,Ambient,{AMB},1,1,1);measured(l);rd();
  if(glow){pass_no(l,GlowVol,{BEAM},16,8,1);rd();}if(real){pass_no(l,RealVol,{BEAM},64,8*((UINT(c.RealK.x)+7)/8),1);rd();}
  pass_no(l,Irr,{IR(true)},10,10,1);iPing=!iPing;rd();pass_no(l,Cast,{CAST},(lw+7)/8,(lh+7)/8,1);rd();pass_no(l,MarchFx,{REFL},(lw+7)/8,(lh+7)/8,1);
  pass_no(l,MarchCS,{LOW,LOWZ},(lw+7)/8,(lh+7)/8,1);}
 // Before DLSS: returns a copy of the image with the smoke. The game's image is not touched.
 void look(ID3D12GraphicsCommandList*l,ID3D12Resource*colorv,ID3D12Resource*pr){scene=colorv;depth_=pr;started(l);sun_state(l,true);readings(l,M(false),T(false));pass_no(l,Lit,{LIT},(lw+7)/8,(lh+7)/8,1);readings(l,M(false),T(false));if(sun_map)sun_check(l);pass_no(l,Ambient,{AMB},1,1,1);measured(l);sun_state(l,false);limit(l,true);reset=true;}
 ID3D12Resource* forward(ID3D12GraphicsCommandList*l,ID3D12Resource*colorv,ID3D12Resource*pr,bool step_forward){scene=colorv;depth_=pr;started(l);sun_state(l,true);simulate(l,step_forward);lights_up(l);sun_state(l,false);pass_no(l,Compose,{COPY},(fw+7)/8,(fh+7)/8,1);
  D3D12_RESOURCE_BARRIER b{};b.Transition={t[COPY].Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,st[COPY],D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE};st[COPY]=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;l->ResourceBarrier(1,&b);limit(l,true);return t[COPY].Get();}
 // After DLSS wrote the final image: takes the color steps out of the smoke, in place. Same frame as before_dlss() or after_dlss().
 void smooth_out(ID3D12GraphicsCommandList*l,ID3D12Resource*out){ID3D12DescriptorHeap*h[]={heap.Get()};l->SetDescriptorHeaps(1,h);l->SetComputeRootSignature(rs.Get());l->SetComputeRootConstantBufferView(0,cb->GetGPUVirtualAddress()+ring*CBN);
  readings(l,M(false),T(false));auto d=out->GetDesc();pass_no(l,Deband,{},UINT(d.Width+7)/8,(d.Height+7)/8,1,out);}
 // After DLSS: adds the smoke to the output image.
 void after_dlss(ID3D12GraphicsCommandList*l,ID3D12Resource*colorv,ID3D12Resource*pr,ID3D12Resource*out,bool step_forward){scene=colorv;depth_=pr;started(l);sun_state(l,true);simulate(l,step_forward);lights_up(l);sun_state(l,false);auto d=out->GetDesc();pass_no(l,ComposeOut,{},UINT(d.Width+7)/8,(d.Height+7)/8,1,out);limit(l,true);}
};
}
