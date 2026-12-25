// Burnout with the formats the real game uses (from the mod's own record): 2000x832, RGBA16F color,
// R32G8X24 depth/stencil, several frames in flight. Checks every shader access on the GPU.
//   game_formats [frames in flight] [frames] [gbv]
#include "renderer.hpp"
#include <d3d12sdklayers.h>
#include <dxgi1_6.h>
#include <cstdio>
#include <map>
using namespace smoke;
#define HR(x) do{HRESULT h_=(x);if(FAILED(h_)){printf("FAILED %s 0x%08X\n",#x,(unsigned)h_);return 1;}}while(0)
int main(int ac,char**av){
    setvbuf(stdout,nullptr,_IONBF,0);
    const int F=ac>1?atoi(av[1]):3,total=ac>2?atoi(av[2]):300;const bool gbv=ac>3;const UINT W=2000,H=832;
    ComPtr<ID3D12Debug1> dbg;if(gbv&&SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&dbg)))){dbg->EnableDebugLayer();dbg->SetEnableGPUBasedValidation(TRUE);}
    ComPtr<IDXGIFactory6> fa;HR(CreateDXGIFactory1(IID_PPV_ARGS(&fa)));ComPtr<IDXGIAdapter1> ad;HR(fa->EnumAdapterByGpuPreference(0,DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,IID_PPV_ARGS(&ad)));
    ComPtr<ID3D12Device> dev;HR(D3D12CreateDevice(ad.Get(),D3D_FEATURE_LEVEL_12_0,IID_PPV_ARGS(&dev)));
    ComPtr<ID3D12CommandQueue> q;D3D12_COMMAND_QUEUE_DESC qd{};HR(dev->CreateCommandQueue(&qd,IID_PPV_ARGS(&q)));
    std::vector<ComPtr<ID3D12CommandAllocator>> al(F);for(auto&a:al)HR(dev->CreateCommandAllocator(qd.Type,IID_PPV_ARGS(&a)));
    ComPtr<ID3D12GraphicsCommandList> l;HR(dev->CreateCommandList(0,qd.Type,al[0].Get(),nullptr,IID_PPV_ARGS(&l)));ComPtr<ID3D12Fence> fe;HR(dev->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fe)));
    auto mk=[&](DXGI_FORMAT f,D3D12_RESOURCE_FLAGS fl,D3D12_RESOURCE_STATES s){ComPtr<ID3D12Resource> r;D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_DEFAULT};D3D12_RESOURCE_DESC d{};d.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;d.Width=W;d.Height=H;d.DepthOrArraySize=d.MipLevels=1;d.Format=f;d.SampleDesc.Count=1;d.Flags=fl;dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&d,s,nullptr,IID_PPV_ARGS(&r));return r;};
    auto col=mk(DXGI_FORMAT_R16G16B16A16_FLOAT,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,D3D12_RESOURCE_STATE_RENDER_TARGET);
    auto dep=mk(DXGI_FORMAT_R32G8X24_TYPELESS,D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL,D3D12_RESOURCE_STATE_DEPTH_WRITE);if(!col||!dep){printf("FAILED textures\n");return 1;}
    ComPtr<ID3D12DescriptorHeap> rh,dh;D3D12_DESCRIPTOR_HEAP_DESC hd{D3D12_DESCRIPTOR_HEAP_TYPE_RTV,1};HR(dev->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&rh)));hd.Type=D3D12_DESCRIPTOR_HEAP_TYPE_DSV;HR(dev->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&dh)));
    auto rt=rh->GetCPUDescriptorHandleForHeapStart(),ds=dh->GetCPUDescriptorHandleForHeapStart();dev->CreateRenderTargetView(col.Get(),nullptr,rt);
    D3D12_DEPTH_STENCIL_VIEW_DESC dv{};dv.Format=DXGI_FORMAT_D32_FLOAT_S8X24_UINT;dv.ViewDimension=D3D12_DSV_DIMENSION_TEXTURE2D;dev->CreateDepthStencilView(dep.Get(),&dv,ds);
    Engine mo;if(!mo.init(dev.Get())){printf("FAILED init %s\n",mo.error_text.c_str());return 1;}
    HANDLE ev=CreateEvent(0,0,0,0);std::vector<UINT64> val(F);UINT64 fv=0;int shown=0;const V p{6200,-3100,12};
    Scene s;s.is_valid=true;s.dt=1/60.f;s.ground_=p.z;s.own_car={{p.x,p.y,p.z+.75f},{1,0,0},{0,1,0},{},.86f,2.15f,.5f};for(int k=0;k<4;k++){s.wheel_[k]={p.x+(k&1?.8f:-.8f),p.y+(k<2?1.35f:-1.35f),p.z+.22f};s.slide_[k]=k>1?1.f:0.f;}
    Camera c;V f=V{.8f,.6f,-.25f};f=f*(1/len(f));c.pos=p+f*-9.f+V{0,0,1};c.forward=f;c.rightward=cross(f,V{0,0,1});c.rightward=c.rightward*(1/len(c.rightward));c.upper=cross(c.rightward,f);c.py=2.2f;c.px=c.py*H/W;c.b=-.1f/4999.9f;c.a=500/4999.9f;
    for(int n=0;n<total;n++){int i=n%F;
        if(fe->GetCompletedValue()<val[i]){fe->SetEventOnCompletion(val[i],ev);if(WaitForSingleObject(ev,20000)!=WAIT_OBJECT_0){printf("FAILED frame %d: GPU hung\n",n);break;}}
        if(!n)HR(l->Close());HR(al[i]->Reset());HR(l->Reset(al[i].Get(),nullptr));
        auto R=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;auto swap=[&](bool in){D3D12_RESOURCE_BARRIER b[2]{};auto x=D3D12_RESOURCE_STATE_RENDER_TARGET,y=D3D12_RESOURCE_STATE_DEPTH_WRITE;b[0].Transition={col.Get(),0xffffffff,in?x:R,in?R:x};b[1].Transition={dep.Get(),0xffffffff,in?y:R,in?R:y};l->ResourceBarrier(2,b);};
        float g[4]={.15f,.15f,.15f,1};l->ClearRenderTargetView(rt,g,0,nullptr);l->ClearDepthStencilView(ds,D3D12_CLEAR_FLAG_DEPTH|D3D12_CLEAR_FLAG_STENCIL,.004f,0,0,nullptr);swap(true);
        if(mo.prepare(s,c,W,H,DXGI_FORMAT_R16G16B16A16_FLOAT)){mo.forward(l.Get(),col.Get(),dep.Get(),true);shown++;}
        swap(false);HR(l->Close());ID3D12CommandList*ls[]={l.Get()};q->ExecuteCommandLists(1,ls);q->Signal(fe.Get(),val[i]=++fv);
        HRESULT rem=dev->GetDeviceRemovedReason();if(FAILED(rem)){printf("FAILED frame %d: GPU device removed 0x%08X\n",n,(unsigned)rem);break;}
    }
    fe->SetEventOnCompletion(fv,ev);WaitForSingleObject(ev,20000);HRESULT rem=dev->GetDeviceRemovedReason();printf("%d in flight: %d of %d frames with smoke, device 0x%08X\n",F,shown,total,(unsigned)rem);
    ComPtr<ID3D12InfoQueue> iq;if(gbv&&SUCCEEDED(dev.As(&iq))){std::map<int,int> seen;for(UINT64 i=0;i<iq->GetNumStoredMessages();i++){SIZE_T z=0;iq->GetMessage(i,nullptr,&z);std::vector<char> b(z);auto*m=(D3D12_MESSAGE*)b.data();iq->GetMessage(i,m,&z);if(m->Severity<=D3D12_MESSAGE_SEVERITY_WARNING&&!seen[m->ID]++)printf("D3D12 %d: %.700s\n",m->ID,m->pDescription);}int e=0;for(auto&x:seen){e+=x.second;printf("  message %d x%d\n",x.first,x.second);}printf("GPU checks: %d complaint(s)\n",e);}
    fflush(stdout);ExitProcess(FAILED(rem));
}
