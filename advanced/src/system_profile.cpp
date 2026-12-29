#include "system_profile.h"
#include <windows.h>
#include <intrin.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include <thread>
#include <chrono>
#include <sstream>
#include <iomanip>
#include <cstring>

using Microsoft::WRL::ComPtr;
namespace cg {
namespace {
const wchar_t* yn(bool b){return b?L"YES":L"NO";}
void status(std::wostringstream& o,HRESULT hr){
    o<<(SUCCEEDED(hr)?L"OK":L"UNAVAILABLE")<<L" (HRESULT 0x"
     <<std::hex<<static_cast<uint32_t>(hr)<<std::dec<<L")";
}
constexpr double mib=1048576.0;
}
std::wstring cpuSystemProfile(){
    std::wostringstream o;
    SYSTEM_INFO si{};GetNativeSystemInfo(&si);
    o<<L"\n--- CPU / process-visible topology ---\n"
     <<L"OS-reported logical processor count: "<<si.dwNumberOfProcessors<<L"\n"
     <<L"std::thread concurrency hint: "<<std::thread::hardware_concurrency()<<L" (not exclusive cores)\n"
     <<L"OS page size: "<<si.dwPageSize<<L" bytes\n"
     <<L"Allocation granularity: "<<si.dwAllocationGranularity<<L" bytes\n";
    int r[4]{};__cpuid(r,0);const auto maxLeaf=static_cast<uint32_t>(r[0]);
    char vendor[13]{};std::memcpy(vendor,r+1,4);std::memcpy(vendor+4,r+3,4);std::memcpy(vendor+8,r+2,4);
    std::string v(vendor);o<<L"CPUID vendor: "<<std::wstring(v.begin(),v.end())<<L"\n";
    uint32_t ecx=0,edx=0,ebx7=0;uint64_t xcr=0;
    if(maxLeaf>=1){__cpuid(r,1);ecx=uint32_t(r[2]);edx=uint32_t(r[3]);
        if(ecx&(1u<<27))xcr=_xgetbv(0);}
    if(maxLeaf>=7){__cpuidex(r,7,0);ebx7=uint32_t(r[1]);}
    auto f=decodeCpu(ecx,edx,ebx7,xcr);
    o<<L"SSE2: "<<yn(f.sse2)<<L"; SSE4.1: "<<yn(f.sse41)<<L"; SSE4.2: "<<yn(f.sse42)
     <<L"\nOSXSAVE: "<<yn(f.osxsave)<<L"; OS XMM/YMM state: "<<yn(f.ymmState)
     <<L"\nAVX: "<<yn(f.avx)<<L"; AVX2: "<<yn(f.avx2)<<L"; FMA: "<<yn(f.fma)
     <<L"; F16C: "<<yn(f.f16c)<<L"\nBMI1: "<<yn(f.bmi1)<<L"; BMI2: "<<yn(f.bmi2)
     <<L"\nCPUID/OS indicators only; no SIMD performance claim.\n";
    return o.str();
}
std::wstring gpuSystemProfile(const std::function<bool()>& go,const std::function<std::wstring()>& appSnapshot){
    std::wostringstream o;o<<std::fixed<<std::setprecision(3);
    o<<L"\n--- Direct3D 12 feature queries ---\n";
    if(!go()){o<<L"Skipped: lifecycle or app budget.\n";return o.str();}
    ComPtr<ID3D12Device> d;
    auto hr=D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d));
    o<<L"D3D12 device FL11.0: ";status(o,hr);o<<L"\n";
    if(FAILED(hr))return o.str();
    ComPtr<IDXGIFactory4> factory;ComPtr<IDXGIAdapter1> adapter;ComPtr<IDXGIAdapter3> adapter3;
    DXGI_ADAPTER_DESC1 desc{};
    hr=CreateDXGIFactory1(IID_PPV_ARGS(&factory));
    if(SUCCEEDED(hr))hr=factory->EnumAdapterByLuid(d->GetAdapterLuid(),IID_PPV_ARGS(&adapter));
    if(SUCCEEDED(hr))hr=adapter->GetDesc1(&desc);
    o<<L"Active adapter description: ";status(o,hr);o<<L"\n";
    if(SUCCEEDED(hr)){
        o<<L"Adapter: "<<desc.Description<<L"; vendor 0x"<<std::hex<<desc.VendorId<<L"; device 0x"<<desc.DeviceId<<std::dec<<L"\n"
         <<L"Software adapter flag: "<<yn((desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)!=0)<<L"\n"
         <<L"DXGI advertised dedicated video MiB: "<<double(desc.DedicatedVideoMemory)/mib
         <<L"; dedicated system MiB: "<<double(desc.DedicatedSystemMemory)/mib
         <<L"; shared system MiB: "<<double(desc.SharedSystemMemory)/mib
         <<L" (not allocatable budget)\n";
        adapter.As(&adapter3);
    }
    const D3D_FEATURE_LEVEL levels[]={D3D_FEATURE_LEVEL_12_1,D3D_FEATURE_LEVEL_12_0,D3D_FEATURE_LEVEL_11_1,D3D_FEATURE_LEVEL_11_0};
    D3D12_FEATURE_DATA_FEATURE_LEVELS fl{};fl.NumFeatureLevels=4;fl.pFeatureLevelsRequested=levels;
    hr=d->CheckFeatureSupport(D3D12_FEATURE_FEATURE_LEVELS,&fl,sizeof(fl));
    o<<L"Highest feature level among 11.0-12.1: ";status(o,hr);
    if(SUCCEEDED(hr))o<<L"; enum 0x"<<std::hex<<fl.MaxSupportedFeatureLevel<<std::dec;o<<L"\n";
    // Query progressively lower versions if the runtime rejects newer enum values.
    const D3D_SHADER_MODEL models[]={D3D_SHADER_MODEL_6_6,D3D_SHADER_MODEL_6_5,D3D_SHADER_MODEL_6_4,D3D_SHADER_MODEL_6_3,D3D_SHADER_MODEL_6_2,D3D_SHADER_MODEL_6_1,D3D_SHADER_MODEL_6_0,D3D_SHADER_MODEL_5_1};
    bool found=false;
    for(auto sm:models){D3D12_FEATURE_DATA_SHADER_MODEL data{sm};
        hr=d->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL,&data,sizeof(data));
        o<<L"Shader model requested 0x"<<std::hex<<sm<<std::dec<<L": ";status(o,hr);
        if(SUCCEEDED(hr)){o<<L"; highest returned 0x"<<std::hex<<data.HighestShaderModel<<std::dec;found=true;}
        o<<L"\n";if(found)break;
    }
    if(!found)o<<L"No shader model query succeeded.\n";
    D3D12_FEATURE_DATA_D3D12_OPTIONS opt{};
    hr=d->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS,&opt,sizeof(opt));
    o<<L"Options: ";status(o,hr);o<<L"\n";
    if(SUCCEEDED(hr))o<<L"DoublePrecisionFloatShaderOps: "<<yn(opt.DoublePrecisionFloatShaderOps)
        <<L"; resource binding tier: "<<opt.ResourceBindingTier<<L"; resource heap tier: "<<opt.ResourceHeapTier
        <<L"; tiled resource tier: "<<opt.TiledResourcesTier<<L"\n";
    D3D12_FEATURE_DATA_D3D12_OPTIONS1 opt1{};
    hr=d->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS1,&opt1,sizeof(opt1));
    o<<L"Options1: ";status(o,hr);o<<L"\n";
    if(SUCCEEDED(hr))o<<L"WaveOps: "<<yn(opt1.WaveOps)<<L"; wave lanes min/max: "<<opt1.WaveLaneCountMin<<L"/"<<opt1.WaveLaneCountMax
        <<L"; reported total lanes: "<<opt1.TotalLaneCount<<L" (not CU count); Int64ShaderOps: "<<yn(opt1.Int64ShaderOps)<<L"\n";
    D3D12_FEATURE_DATA_D3D12_OPTIONS4 opt4{};
    hr=d->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS4,&opt4,sizeof(opt4));
    o<<L"Options4: ";status(o,hr);o<<L"\n";
    if(SUCCEEDED(hr))o<<L"Native16BitShaderOpsSupported: "<<yn(opt4.Native16BitShaderOpsSupported)<<L"\n";
    o<<L"Feature flags do not prove FP16/INT8/INT4 throughput.\n";
    o<<L"Reported node count: "<<d->GetNodeCount()<<L"\n";
    D3D12_FEATURE_DATA_ARCHITECTURE arch{};arch.NodeIndex=0;
    hr=d->CheckFeatureSupport(D3D12_FEATURE_ARCHITECTURE,&arch,sizeof(arch));
    o<<L"Node 0 architecture: ";status(o,hr);o<<L"\n";
    if(SUCCEEDED(hr))o<<L"UMA: "<<yn(arch.UMA)<<L"; CacheCoherentUMA: "<<yn(arch.CacheCoherentUMA)<<L"; TileBasedRenderer: "<<yn(arch.TileBasedRenderer)<<L"\n";
    o<<L"\n--- Queue probes (normal priority, no commands submitted) ---\n";
    for(auto type:{D3D12_COMMAND_LIST_TYPE_DIRECT,D3D12_COMMAND_LIST_TYPE_COMPUTE,D3D12_COMMAND_LIST_TYPE_COPY}){
        if(!go()){o<<L"Queue probes stopped by lifecycle/budget.\n";break;}
        D3D12_COMMAND_QUEUE_DESC q{};q.Type=type;q.Priority=D3D12_COMMAND_QUEUE_PRIORITY_NORMAL;
        ComPtr<ID3D12CommandQueue> queue;
        hr=d->CreateCommandQueue(&q,IID_PPV_ARGS(&queue));
        o<<(type==D3D12_COMMAND_LIST_TYPE_DIRECT?L"DIRECT":type==D3D12_COMMAND_LIST_TYPE_COMPUTE?L"COMPUTE":L"COPY")<<L": ";
        status(o,hr);
        if(SUCCEEDED(hr)){UINT64 freq=0;auto th=queue->GetTimestampFrequency(&freq);
            o<<L"; timestamp clock: ";status(o,th);if(SUCCEEDED(th))o<<L"; "<<freq<<L" Hz";}
        o<<L"\n";
    }
    o<<L"\n--- Budget observation (15 s, no large allocations) ---\n";
    auto start=std::chrono::steady_clock::now();
    for(unsigned i=0;i<=15;++i){
        if(!go()){o<<L"Budget observation stopped by lifecycle/budget.\n";break;}
        auto t=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
        o<<L"t="<<t<<L"s "<<appSnapshot()<<L"\n";
        if(adapter3){
            for(auto group:{DXGI_MEMORY_SEGMENT_GROUP_LOCAL,DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL}){
                DXGI_QUERY_VIDEO_MEMORY_INFO info{};hr=adapter3->QueryVideoMemoryInfo(0,group,&info);
                o<<L"  "<<(group==DXGI_MEMORY_SEGMENT_GROUP_LOCAL?L"LOCAL":L"NON_LOCAL")<<L": ";status(o,hr);
                if(SUCCEEDED(hr))o<<L"; budget "<<double(info.Budget)/mib<<L"; usage "<<double(info.CurrentUsage)/mib
                    <<L"; reservation "<<double(info.CurrentReservation)/mib<<L"; available for reservation "<<double(info.AvailableForReservation)/mib<<L" MiB";
                o<<L"\n";
            }
        }else if(i==0)o<<L"DXGI budget interface unavailable.\n";
        if(i<15)std::this_thread::sleep_until(start+std::chrono::seconds(i+1));
    }
    o<<L"App and DXGI budgets are not additive. No reservations, priority changes, large allocations or OS changes were made.\n";
    return o.str();
}
}
