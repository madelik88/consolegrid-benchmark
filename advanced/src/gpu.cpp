#include "gpu.h"
#include "core.h"
#include "quantized.h"
#include "resident_quant.h"
#include "tiny_llm_quant.h"
#include "resource_stats.h"
#include <windows.h>
#include <d3d12.h>
#include <d3d11.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include <chrono>
#include <cstring>
#include <sstream>
#include <iomanip>
#include <stdexcept>
#include <algorithm>
#include <cmath>
#include <utility>
#include <memory>
using Microsoft::WRL::ComPtr;
namespace cg {
namespace {
using Clock=std::chrono::steady_clock;
thread_local ResourceStats* activeStats=nullptr;
struct TraceScope {
    ResourceStats* old;
    explicit TraceScope(ResourceStats& stats):old(activeStats){activeStats=&stats;}
    ~TraceScope(){activeStats=old;}
};
double elapsedMs(Clock::time_point start){return std::chrono::duration<double,std::milli>(Clock::now()-start).count();}

void check(HRESULT hr,const char* op){
    if(FAILED(hr)){std::ostringstream s;s<<op<<" HRESULT=0x"<<std::hex<<static_cast<unsigned long>(hr);throw std::runtime_error(s.str());}
}
std::wstring widen(const char* x){std::string s(x);return std::wstring(s.begin(),s.end());}
struct Event { HANDLE h=CreateEventEx(nullptr,nullptr,0,EVENT_MODIFY_STATE|SYNCHRONIZE); ~Event(){if(h)CloseHandle(h);} };
struct Engine {
    ComPtr<ID3D12Device> device;
    D3D12_COMMAND_LIST_TYPE queueType;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> list;
    ComPtr<ID3D12Fence> fence;
    ComPtr<ID3D12RootSignature> root;
    Event event;
    UINT64 ticket=0;
    Engine(ComPtr<ID3D12Device> d,D3D12_COMMAND_LIST_TYPE type=D3D12_COMMAND_LIST_TYPE_DIRECT):device(d),queueType(type){
        if(!event.h)throw std::runtime_error("CreateEventEx");
        D3D12_COMMAND_QUEUE_DESC q{};q.Type=type;
        check(device->CreateCommandQueue(&q,IID_PPV_ARGS(&queue)),"CreateCommandQueue");
        check(device->CreateCommandAllocator(q.Type,IID_PPV_ARGS(&allocator)),"CreateCommandAllocator");
        check(device->CreateCommandList(0,q.Type,allocator.Get(),nullptr,IID_PPV_ARGS(&list)),"CreateCommandList");
        check(list->Close(),"initial Close");
        check(device->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)),"CreateFence");
        D3D12_ROOT_PARAMETER p[4]{};
        p[0].ParameterType=p[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;
        p[0].Descriptor.ShaderRegister=0;p[1].Descriptor.ShaderRegister=1;
        p[2].ParameterType=D3D12_ROOT_PARAMETER_TYPE_UAV;p[2].Descriptor.ShaderRegister=0;
        p[3].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        p[3].Constants.ShaderRegister=0;p[3].Constants.Num32BitValues=1;
        for(auto& x:p)x.ShaderVisibility=D3D12_SHADER_VISIBILITY_ALL;
        D3D12_ROOT_SIGNATURE_DESC rd{};rd.NumParameters=4;rd.pParameters=p;
        ComPtr<ID3DBlob> blob,error;
        check(D3D12SerializeRootSignature(&rd,D3D_ROOT_SIGNATURE_VERSION_1,&blob,&error),"SerializeRootSignature");
        check(device->CreateRootSignature(0,blob->GetBufferPointer(),blob->GetBufferSize(),IID_PPV_ARGS(&root)),"CreateRootSignature");
    }
    void begin(){
        check(allocator->Reset(),"Allocator Reset");
        check(list->Reset(allocator.Get(),nullptr),"List Reset");
    }
    double submit(){
        check(list->Close(),"List Close");
        ID3D12CommandList* cmds[]={list.Get()};
        auto start=Clock::now();
        queue->ExecuteCommandLists(1,cmds);
        check(queue->Signal(fence.Get(),++ticket),"Signal");
        check(fence->SetEventOnCompletion(ticket,event.h),"SetEventOnCompletion");
        if(WaitForSingleObjectEx(event.h,15000,FALSE)!=WAIT_OBJECT_0)
            throw std::runtime_error("GPU wait timeout/failure");
        check(device->GetDeviceRemovedReason(),"device removed");
        return std::chrono::duration<double>(Clock::now()-start).count();
    }
    ComPtr<ID3D12Resource> buffer(UINT64 bytes,D3D12_HEAP_TYPE heap,D3D12_RESOURCE_STATES state,D3D12_RESOURCE_FLAGS flags=D3D12_RESOURCE_FLAG_NONE){
        D3D12_HEAP_PROPERTIES h{};h.Type=heap;h.CreationNodeMask=1;h.VisibleNodeMask=1;
        D3D12_RESOURCE_DESC d{};d.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;d.Width=bytes;d.Height=1;d.DepthOrArraySize=1;d.MipLevels=1;d.SampleDesc.Count=1;d.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;d.Flags=flags;
        ComPtr<ID3D12Resource> r;
        if(activeStats){
            auto start=Clock::now();
            HRESULT hr=device->CreateCommittedResource(&h,D3D12_HEAP_FLAG_NONE,&d,state,nullptr,IID_PPV_ARGS(&r));
            activeStats->record(unsigned(heap),bytes,SUCCEEDED(hr),static_cast<uint32_t>(hr),elapsedMs(start));
            check(hr,"CreateCommittedResource");
        }else check(device->CreateCommittedResource(&h,D3D12_HEAP_FLAG_NONE,&d,state,nullptr,IID_PPV_ARGS(&r)),"CreateCommittedResource");
        return r;
    }
    void transition(ID3D12Resource* r,D3D12_RESOURCE_STATES a,D3D12_RESOURCE_STATES b){
        D3D12_RESOURCE_BARRIER x{};x.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;x.Transition.pResource=r;x.Transition.StateBefore=a;x.Transition.StateAfter=b;x.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;list->ResourceBarrier(1,&x);
    }
    void uav(ID3D12Resource* r){D3D12_RESOURCE_BARRIER x{};x.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;x.UAV.pResource=r;list->ResourceBarrier(1,&x);}
    template<typename T> void upload(ID3D12Resource* r,const std::vector<T>& data){
        void* p=nullptr;D3D12_RANGE noRead{0,0};check(r->Map(0,&noRead,&p),"upload Map");
        size_t bytes=data.size()*sizeof(T);std::memcpy(p,data.data(),bytes);D3D12_RANGE written{0,bytes};r->Unmap(0,&written);
    }
    template<typename T> void read(ID3D12Resource* r,T* out,size_t count){
        void* p=nullptr;D3D12_RANGE range{0,count*sizeof(T)};check(r->Map(0,&range,&p),"readback Map");
        std::memcpy(out,p,range.End);D3D12_RANGE noWrite{0,0};r->Unmap(0,&noWrite);
    }

    RemoteResult resident(const std::vector<uint8_t>& shader,const std::vector<float>& x,const std::vector<float>& w,unsigned n,unsigned layers,unsigned block){
        if(block!=16&&block!=32)throw std::invalid_argument("Resident block size");
        if(shader.empty())throw std::invalid_argument("Resident shader missing");
        auto bytes=UINT64(x.size())*sizeof(float);
        auto ux=buffer(bytes,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
        auto uw=buffer(bytes,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
        auto ping=buffer(bytes,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
        auto pong=buffer(bytes,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
        auto weight=buffer(bytes,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COPY_DEST);
        auto rb=buffer(bytes,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
        upload(ux.Get(),x);upload(uw.Get(),w);
        D3D12_COMPUTE_PIPELINE_STATE_DESC ps{};ps.pRootSignature=root.Get();ps.CS={shader.data(),shader.size()};
        ComPtr<ID3D12PipelineState> pipeline;
        check(device->CreateComputePipelineState(&ps,IID_PPV_ARGS(&pipeline)),"Resident pipeline");
        UINT64 freq=0;ComPtr<ID3D12QueryHeap> queries;ComPtr<ID3D12Resource> ticks;
        D3D12_QUERY_HEAP_DESC qd{};qd.Type=D3D12_QUERY_HEAP_TYPE_TIMESTAMP;qd.Count=2;
        bool timestamps=SUCCEEDED(queue->GetTimestampFrequency(&freq))&&freq&&SUCCEEDED(device->CreateQueryHeap(&qd,IID_PPV_ARGS(&queries)));
        if(timestamps)ticks=buffer(16,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
        // Keep the entire chain in one command list. Only initial input/weight and final output cross the GPU boundary.
        begin();list->CopyBufferRegion(ping.Get(),0,ux.Get(),0,bytes);list->CopyBufferRegion(weight.Get(),0,uw.Get(),0,bytes);
        transition(ping.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        transition(weight.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        list->SetPipelineState(pipeline.Get());list->SetComputeRootSignature(root.Get());
        list->SetComputeRootShaderResourceView(1,weight->GetGPUVirtualAddress());
        list->SetComputeRoot32BitConstant(3,n,0);
        auto src=ping.Get();auto dst=pong.Get();
        if(timestamps)list->EndQuery(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0);
        for(unsigned i=0;i<layers;++i){
            list->SetComputeRootShaderResourceView(0,src->GetGPUVirtualAddress());
            list->SetComputeRootUnorderedAccessView(2,dst->GetGPUVirtualAddress());
            list->Dispatch((n+block-1)/block,(n+block-1)/block,1);
            if(i+1<layers){
                transition(dst,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
                transition(src,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                std::swap(src,dst);
            }
        }
        uav(dst);
        if(timestamps)list->EndQuery(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,1);
        transition(dst,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE);
        list->CopyBufferRegion(rb.Get(),0,dst,0,bytes);
        if(timestamps)list->ResolveQueryData(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,2,ticks.Get(),0);
        auto wall=submit();
        double gpuSeconds=0;
        if(timestamps){UINT64 ts[2]{};read(ticks.Get(),ts,2);if(ts[1]>ts[0])gpuSeconds=double(ts[1]-ts[0])/double(freq);}
        std::vector<float> output(x.size());read(rb.Get(),output.data(),output.size());
        return {std::move(output),wall,0,gpuSeconds};
    }
    void session(const std::vector<uint8_t>& shader,const std::vector<float>& w,unsigned n,unsigned layers,unsigned jobs,Clock::time_point start,
        const std::function<void(double)>& ready,
        const std::function<std::vector<float>(unsigned)>& receive,
        const std::function<void(unsigned,const RemoteResult&)>& result){
        if(shader.empty())throw std::invalid_argument("Session shader missing");
        auto bytes=UINT64(w.size())*sizeof(float);
        auto ux=buffer(bytes,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
        auto uw=buffer(bytes,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
        auto ping=buffer(bytes,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
        auto pong=buffer(bytes,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
        auto weight=buffer(bytes,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON);
        auto rb=buffer(bytes,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
        D3D12_COMPUTE_PIPELINE_STATE_DESC ps{};ps.pRootSignature=root.Get();ps.CS={shader.data(),shader.size()};
        ComPtr<ID3D12PipelineState> pipeline;
        check(device->CreateComputePipelineState(&ps,IID_PPV_ARGS(&pipeline)),"Session pipeline");
        UINT64 freq=0;ComPtr<ID3D12QueryHeap> queries;ComPtr<ID3D12Resource> ticks;
        D3D12_QUERY_HEAP_DESC qd{};qd.Type=D3D12_QUERY_HEAP_TYPE_TIMESTAMP;qd.Count=2;
        bool timestamps=SUCCEEDED(queue->GetTimestampFrequency(&freq))&&freq&&SUCCEEDED(device->CreateQueryHeap(&qd,IID_PPV_ARGS(&queries)));
        if(timestamps)ticks=buffer(16,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
        upload(uw.Get(),w);
        begin();list->CopyBufferRegion(weight.Get(),0,uw.Get(),0,bytes);submit();
        // Wait for the upload before releasing its staging buffer. Default buffers
        // decay to COMMON after each completed ExecuteCommandLists submission.
        uw.Reset();
        ready(std::chrono::duration<double>(Clock::now()-start).count());
        for(unsigned j=0;j<jobs;++j){
            auto x=receive(j);
            auto jobStart=Clock::now();
            if(x.size()!=w.size())throw std::invalid_argument("Session input shape");
            for(float v:x)if(!std::isfinite(v)||std::abs(v)>8.0f)throw std::invalid_argument("Session input value");
            upload(ux.Get(),x);
            begin();
            list->CopyBufferRegion(ping.Get(),0,ux.Get(),0,bytes);
            transition(ping.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            transition(pong.Get(),D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            list->SetPipelineState(pipeline.Get());list->SetComputeRootSignature(root.Get());
            list->SetComputeRootShaderResourceView(1,weight->GetGPUVirtualAddress());
            list->SetComputeRoot32BitConstant(3,n,0);
            auto src=ping.Get();auto dst=pong.Get();
            if(timestamps)list->EndQuery(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0);
            for(unsigned k=0;k<layers;++k){
                list->SetComputeRootShaderResourceView(0,src->GetGPUVirtualAddress());
                list->SetComputeRootUnorderedAccessView(2,dst->GetGPUVirtualAddress());
                list->Dispatch((n+31)/32,(n+31)/32,1);
                if(k+1<layers){
                    transition(dst,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
                    transition(src,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                    std::swap(src,dst);
                }
            }
            uav(dst);
            if(timestamps)list->EndQuery(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,1);
            transition(dst,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE);
            list->CopyBufferRegion(rb.Get(),0,dst,0,bytes);
            if(timestamps)list->ResolveQueryData(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,2,ticks.Get(),0);
            auto wall=submit(); // fence ensures allocator, buffers and queries can be reused
            double gpu=0;
            if(timestamps){UINT64 ts[2]{};read(ticks.Get(),ts,2);if(ts[1]>ts[0])gpu=double(ts[1]-ts[0])/double(freq);}
            std::vector<float> output(x.size());read(rb.Get(),output.data(),output.size());
            for(float v:output)if(!std::isfinite(v)||v<0)throw std::runtime_error("Invalid session output");
            auto total=std::chrono::duration<double>(Clock::now()-jobStart).count();
            result(j,RemoteResult{std::move(output),wall,total,gpu});
        }
    }
    ComPtr<ID3D12Resource> monteCounts,monteReadback,monteTicks;
    ComPtr<ID3D12PipelineState> montePipeline;
    ComPtr<ID3D12QueryHeap> monteQueries;
    UINT64 monteFreq=0;
    bool monteTimestamps=false;
    MonteResult monte(const std::vector<uint8_t>& shader,unsigned samples,unsigned jobs,uint32_t seed,unsigned batches=1){
        if(shader.empty())throw std::invalid_argument("Monte Carlo shader missing");
        unsigned totalJobs=jobs*batches;
        auto groups=samples/8192u;UINT64 bytes=UINT64(groups)*sizeof(uint32_t);
        if(!montePipeline){
            constexpr UINT64 capacity=8192u*sizeof(uint32_t);
            monteCounts=buffer(capacity,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
            monteReadback=buffer(capacity*64,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
            D3D12_COMPUTE_PIPELINE_STATE_DESC ps{};ps.pRootSignature=root.Get();ps.CS={shader.data(),shader.size()};
            check(device->CreateComputePipelineState(&ps,IID_PPV_ARGS(&montePipeline)),"Monte Carlo pipeline");
            D3D12_QUERY_HEAP_DESC qd{};qd.Type=D3D12_QUERY_HEAP_TYPE_TIMESTAMP;qd.Count=2;
            monteTimestamps=SUCCEEDED(queue->GetTimestampFrequency(&monteFreq))&&monteFreq&&SUCCEEDED(device->CreateQueryHeap(&qd,IID_PPV_ARGS(&monteQueries)));
            if(monteTimestamps)monteTicks=buffer(16,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
        }
        auto& pipeline=montePipeline;auto& counts=monteCounts;auto& rb=monteReadback;
        auto& ticks=monteTicks;auto& queries=monteQueries;auto freq=monteFreq;auto timestamps=monteTimestamps;
        begin();list->SetPipelineState(pipeline.Get());list->SetComputeRootSignature(root.Get());
        list->SetComputeRootUnorderedAccessView(2,counts->GetGPUVirtualAddress());
        if(timestamps)list->EndQuery(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0);
        for(unsigned j=0;j<totalJobs;++j){
            list->SetComputeRoot32BitConstant(3,seed+0x10000000u*(j%jobs),0);
            list->Dispatch(groups,1,1);
            transition(counts.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE);
            list->CopyBufferRegion(rb.Get(),bytes*j,counts.Get(),0,bytes);
            transition(counts.Get(),D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        }
        if(timestamps){list->EndQuery(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,1);list->ResolveQueryData(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,2,ticks.Get(),0);}
        double wall=submit(),gpu=0;
        if(timestamps){UINT64 ts[2]{};read(ticks.Get(),ts,2);if(ts[1]>ts[0])gpu=double(ts[1]-ts[0])/double(freq);}
        std::vector<uint32_t> blocks(size_t(groups)*totalJobs),inside(totalJobs);
        read(rb.Get(),blocks.data(),blocks.size());
        for(unsigned j=0;j<totalJobs;++j){
            uint64_t sum=0;
            for(unsigned g=0;g<groups;++g){
                auto c=blocks[size_t(j)*groups+g];if(c>8192)throw std::runtime_error("Invalid Monte Carlo group count");sum+=c;
            }
            if(sum>samples)throw std::runtime_error("Invalid Monte Carlo count");
            inside[j]=static_cast<uint32_t>(sum);
        }
        return {std::move(inside),wall,0,gpu};
    }
    void digits(const std::vector<std::vector<uint8_t>>& shader,const std::vector<float>& w,const std::vector<uint32_t>& q,const std::vector<float>& x,unsigned rows,unsigned rounds,Clock::time_point start,
        const std::function<void(double)>& ready,
        const std::function<bool(unsigned&,unsigned&,unsigned&,std::vector<float>&)>& receive,
        const std::function<void(const RemoteResult&)>& result){
        UINT64 xb=UINT64(x.size())*4,wb=UINT64(w.size())*4,ob=UINT64(rows)*10*4,qb=UINT64(q.size())*4;
        auto ux=buffer(xb,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
        auto uw=buffer(wb,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
        auto uq=buffer(qb,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
        auto dq=buffer(qb,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COPY_DEST);
        auto dx=buffer(xb,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COPY_DEST);
        auto dw=buffer(wb,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COPY_DEST);
        auto out=buffer(ob,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
        auto rb=buffer(ob,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
        auto h1=buffer(UINT64(rows)*1024*4,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
        auto h2=buffer(UINT64(rows)*1024*4,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
        upload(ux.Get(),x);upload(uw.Get(),w);upload(uq.Get(),q);
        D3D12_COMPUTE_PIPELINE_STATE_DESC ps{};ps.pRootSignature=root.Get();ComPtr<ID3D12PipelineState> pipelines[5];
        for(unsigned j=0;j<5;++j){
            ps.CS={shader[j].data(),shader[j].size()};
            check(device->CreateComputePipelineState(&ps,IID_PPV_ARGS(&pipelines[j])),"Digits MLP pipeline");
        }
        UINT64 freq=0;ComPtr<ID3D12QueryHeap> queries;ComPtr<ID3D12Resource> ticks;
        D3D12_QUERY_HEAP_DESC qd{};qd.Type=D3D12_QUERY_HEAP_TYPE_TIMESTAMP;qd.Count=2;
        bool timestamps=SUCCEEDED(queue->GetTimestampFrequency(&freq))&&freq&&SUCCEEDED(device->CreateQueryHeap(&qd,IID_PPV_ARGS(&queries)));
        if(timestamps)ticks=buffer(16,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
        begin();list->CopyBufferRegion(dx.Get(),0,ux.Get(),0,xb);list->CopyBufferRegion(dw.Get(),0,uw.Get(),0,wb);list->CopyBufferRegion(dq.Get(),0,uq.Get(),0,qb);
        transition(dq.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        transition(dx.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        transition(dw.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        submit();ready(std::chrono::duration<double>(Clock::now()-start).count());
        for(unsigned i=0;i<rounds;++i){
            unsigned first=0,n=0,kernel=0;std::vector<float> fresh;
            if(!receive(first,n,kernel,fresh))break;
            if(kernel>1)throw std::invalid_argument("Digits MLP kernel");
            if(!n||first>=rows||n>rows-first)throw std::invalid_argument("Digits MLP range");
            auto t=Clock::now();
            if(!fresh.empty()){
                if(first||fresh.size()!=size_t(n)*64)throw std::invalid_argument("Streaming MLP input size");
                for(float v:fresh)if(!std::isfinite(v)||v<0||v>1)throw std::invalid_argument("Invalid streaming input");
                upload(ux.Get(),fresh);
            }
            begin();
            if(!fresh.empty()){
                transition(dx.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST);
                list->CopyBufferRegion(dx.Get(),0,ux.Get(),0,UINT64(fresh.size())*4);
                transition(dx.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            }
            list->SetComputeRootSignature(root.Get());
            list->SetComputeRoot32BitConstant(3,(n<<16)|first,0);
            if(timestamps)list->EndQuery(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0);
            auto layer=[&](unsigned j,ID3D12Resource* input,ID3D12Resource* output,unsigned cols){
                unsigned index=(kernel&&j<2)?j+3:j;
                unsigned tile=j<2?32:16;
                list->SetComputeRootShaderResourceView(1,(kernel&&j<2)?dq->GetGPUVirtualAddress():dw->GetGPUVirtualAddress());
                list->SetPipelineState(pipelines[index].Get());
                list->SetComputeRootShaderResourceView(0,input->GetGPUVirtualAddress());
                list->SetComputeRootUnorderedAccessView(2,output->GetGPUVirtualAddress());
                list->Dispatch((cols+tile-1)/tile,(n+tile-1)/tile,1);
            };
            layer(0,dx.Get(),h1.Get(),1024);
            transition(h1.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            layer(1,h1.Get(),h2.Get(),1024);
            transition(h1.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            transition(h2.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            layer(2,h2.Get(),out.Get(),10);
            transition(h2.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            if(timestamps){list->EndQuery(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,1);list->ResolveQueryData(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,2,ticks.Get(),0);}
            transition(out.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE);
            list->CopyBufferRegion(rb.Get(),0,out.Get(),0,UINT64(n)*10*4);
            transition(out.Get(),D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            double wall=submit(),gpu=0;
            if(timestamps){UINT64 ts[2]{};read(ticks.Get(),ts,2);if(ts[1]>ts[0])gpu=double(ts[1]-ts[0])/double(freq);}
            std::vector<float> logits(size_t(n)*10);read(rb.Get(),logits.data(),logits.size());
            for(float v:logits)if(!std::isfinite(v))throw std::runtime_error("Non-finite MLP output");
            result(RemoteResult{std::move(logits),wall,std::chrono::duration<double>(Clock::now()-t).count(),gpu});
        }
    }

    void transformer(const std::vector<uint8_t>& shader,unsigned rounds,
        const std::function<void(TransformerShape&,std::vector<float>&,std::vector<float>&)>& receive,
        const std::function<void(const RemoteResult&)>& result){
        constexpr UINT64 bytes=128ull*8*128*4;
        auto ua=buffer(bytes,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
        auto ub=buffer(bytes*2,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
        auto da=buffer(bytes,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON);
        auto db=buffer(bytes*2,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON);
        auto dc=buffer(bytes,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
        auto rb=buffer(bytes,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
        D3D12_COMPUTE_PIPELINE_STATE_DESC ps{};ps.pRootSignature=root.Get();ps.CS={shader.data(),shader.size()};
        ComPtr<ID3D12PipelineState> pipeline;
        check(device->CreateComputePipelineState(&ps,IID_PPV_ARGS(&pipeline)),"Transformer pipeline");
        UINT64 freq=0;ComPtr<ID3D12QueryHeap> queries;ComPtr<ID3D12Resource> ticks;
        D3D12_QUERY_HEAP_DESC qd{};qd.Type=D3D12_QUERY_HEAP_TYPE_TIMESTAMP;qd.Count=2;
        bool timestamps=SUCCEEDED(queue->GetTimestampFrequency(&freq))&&freq&&SUCCEEDED(device->CreateQueryHeap(&qd,IID_PPV_ARGS(&queries)));
        if(timestamps)ticks=buffer(16,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
        for(unsigned i=0;i<rounds;++i){
            TransformerShape sh{};std::vector<float> a,b;
            receive(sh,a,b);
            auto count=sh.count();auto bc=sh.secondCount();
            if(a.size()!=count||b.size()!=bc)throw std::invalid_argument("Transformer operand length");
            for(float x:a)if(!std::isfinite(x)||std::abs(x)>8.0f)throw std::invalid_argument("Transformer A value");
            for(float x:b)if(!std::isfinite(x)||(sh.op==1?(x<0||x>4096||std::floor(x)!=x):std::abs(x)>8.0f))throw std::invalid_argument("Transformer B value");
            auto t=Clock::now();
            upload(ua.Get(),a);upload(ub.Get(),b);
            begin();
            // Buffers decay to COMMON after completed submissions. COPY_DEST promotes implicitly.
            list->CopyBufferRegion(da.Get(),0,ua.Get(),0,UINT64(count)*4);
            list->CopyBufferRegion(db.Get(),0,ub.Get(),0,UINT64(bc)*4);
            transition(da.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            transition(db.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            transition(dc.Get(),D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            list->SetPipelineState(pipeline.Get());list->SetComputeRootSignature(root.Get());
            list->SetComputeRootShaderResourceView(0,da->GetGPUVirtualAddress());list->SetComputeRootShaderResourceView(1,db->GetGPUVirtualAddress());
            list->SetComputeRootUnorderedAccessView(2,dc->GetGPUVirtualAddress());list->SetComputeRoot32BitConstant(3,sh.packed(),0);
            if(timestamps)list->EndQuery(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0);
            list->Dispatch(sh.tokens,sh.op==0?1:sh.heads,1);
            if(timestamps){list->EndQuery(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,1);list->ResolveQueryData(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,2,ticks.Get(),0);}
            transition(dc.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE);
            list->CopyBufferRegion(rb.Get(),0,dc.Get(),0,UINT64(count)*4);
            double wall=submit(),gpu=0;
            if(timestamps){UINT64 ts[2]{};read(ticks.Get(),ts,2);if(ts[1]>ts[0])gpu=double(ts[1]-ts[0])/double(freq);}
            std::vector<float> output(count);read(rb.Get(),output.data(),count);
            for(float x:output)if(!std::isfinite(x))throw std::runtime_error("Transformer non-finite result");
            result(RemoteResult{std::move(output),wall,std::chrono::duration<double>(Clock::now()-t).count(),gpu});
        }
    }

    void block(const std::vector<uint8_t>& shader,const std::vector<float>& weights,unsigned rounds,
        const std::function<void(double)>& ready,
        const std::function<void(unsigned&,unsigned&,std::vector<float>&)>& receive,
        const std::function<void(const RemoteResult&)>& result){
        constexpr UINT64 bytes=64ull*128*4, weightBytes=164096ull*4, scratchBytes=73728ull*4;
        auto t=Clock::now();
        auto uw=buffer(weightBytes,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
        auto dw=buffer(weightBytes,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COPY_DEST);
        auto ux=buffer(bytes,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
        auto dx=buffer(bytes,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON);
        auto scratch=buffer(scratchBytes,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
        auto rb=buffer(bytes,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
        D3D12_COMPUTE_PIPELINE_STATE_DESC ps{};ps.pRootSignature=root.Get();ps.CS={shader.data(),shader.size()};
        ComPtr<ID3D12PipelineState> pipeline;
        check(device->CreateComputePipelineState(&ps,IID_PPV_ARGS(&pipeline)),"Block pipeline");
        UINT64 freq=0;ComPtr<ID3D12QueryHeap> queries;ComPtr<ID3D12Resource> ticks;
        D3D12_QUERY_HEAP_DESC qd{};qd.Type=D3D12_QUERY_HEAP_TYPE_TIMESTAMP;qd.Count=2;
        bool timestamps=SUCCEEDED(queue->GetTimestampFrequency(&freq))&&freq&&SUCCEEDED(device->CreateQueryHeap(&qd,IID_PPV_ARGS(&queries)));
        if(timestamps)ticks=buffer(16,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
        upload(uw.Get(),weights);begin();list->CopyBufferRegion(dw.Get(),0,uw.Get(),0,weightBytes);
        transition(dw.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);submit();
        ready(std::chrono::duration<double>(Clock::now()-t).count());
        unsigned cached=0;
        for(unsigned i=0;i<rounds;++i){
            unsigned tokens=0,offset=0;std::vector<float> x;
            receive(tokens,offset,x);
            if(!tokens||tokens>64||offset>=64||tokens+offset>64||(offset&&offset!=cached)||x.size()!=size_t(tokens)*128)
                throw std::invalid_argument("Invalid block cache append");
            for(float v:x)if(!std::isfinite(v)||std::abs(v)>8)throw std::invalid_argument("Invalid block input");
            t=Clock::now();upload(ux.Get(),x);begin();
            list->CopyBufferRegion(dx.Get(),0,ux.Get(),0,UINT64(x.size())*4);
            transition(dx.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            transition(scratch.Get(),D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            list->SetPipelineState(pipeline.Get());list->SetComputeRootSignature(root.Get());
            list->SetComputeRootShaderResourceView(0,dx->GetGPUVirtualAddress());
            list->SetComputeRootShaderResourceView(1,dw->GetGPUVirtualAddress());
            list->SetComputeRootUnorderedAccessView(2,scratch->GetGPUVirtualAddress());
            if(timestamps)list->EndQuery(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0);
            for(unsigned op=0;op<8;++op){
                list->SetComputeRoot32BitConstant(3,op|((tokens-1)<<4)|(offset<<11),0);
                list->Dispatch(tokens,op==3?4:1,1);
                uav(scratch.Get());
            }
            if(timestamps){list->EndQuery(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,1);list->ResolveQueryData(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,2,ticks.Get(),0);}
            transition(scratch.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE);
            list->CopyBufferRegion(rb.Get(),0,scratch.Get(),0,UINT64(x.size())*4);
            double wall=submit(),gpu=0;
            if(timestamps){UINT64 ts[2]{};read(ticks.Get(),ts,2);if(ts[1]>ts[0])gpu=double(ts[1]-ts[0])/double(freq);}
            std::vector<float> y(x.size());read(rb.Get(),y.data(),y.size());
            for(float v:y)if(!std::isfinite(v))throw std::runtime_error("Non-finite block output");
            cached=offset+tokens;
            result(RemoteResult{std::move(y),wall,std::chrono::duration<double>(Clock::now()-t).count(),gpu});
        }
    }

    void stack(const std::vector<uint8_t>& shader,const std::vector<float>& weights,unsigned layers,unsigned rounds,
        const std::function<void(double)>& ready,
        const std::function<void(unsigned&,unsigned&,std::vector<float>&)>& receive,
        const std::function<void(const RemoteResult&)>& result){
        const UINT64 bytes=128ull*128*4, weightBytes=164096ull*4*layers, scratchBytes=(114688ull+32768ull*layers)*4;
        auto t=Clock::now();
        auto uw=buffer(weightBytes,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
        auto dw=buffer(weightBytes,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COPY_DEST);
        auto ux=buffer(bytes,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
        auto dx=buffer(bytes,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON);
        auto scratch=buffer(scratchBytes,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
        auto rb=buffer(bytes,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
        D3D12_COMPUTE_PIPELINE_STATE_DESC ps{};ps.pRootSignature=root.Get();ps.CS={shader.data(),shader.size()};
        ComPtr<ID3D12PipelineState> pipeline;
        check(device->CreateComputePipelineState(&ps,IID_PPV_ARGS(&pipeline)),"Stack pipeline");
        UINT64 freq=0;ComPtr<ID3D12QueryHeap> queries;ComPtr<ID3D12Resource> ticks;
        D3D12_QUERY_HEAP_DESC qd{};qd.Type=D3D12_QUERY_HEAP_TYPE_TIMESTAMP;qd.Count=2;
        bool timestamps=SUCCEEDED(queue->GetTimestampFrequency(&freq))&&freq&&SUCCEEDED(device->CreateQueryHeap(&qd,IID_PPV_ARGS(&queries)));
        if(timestamps)ticks=buffer(16,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
        upload(uw.Get(),weights);begin();list->CopyBufferRegion(dw.Get(),0,uw.Get(),0,weightBytes);
        transition(dw.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);submit();
        ready(std::chrono::duration<double>(Clock::now()-t).count());
        unsigned cached=0;
        for(unsigned i=0;i<rounds;++i){
            unsigned tokens=0,offset=0;std::vector<float> x;
            receive(tokens,offset,x);
            if(!tokens||tokens>128||offset>=128||tokens+offset>128||(offset&&offset!=cached)||x.size()!=size_t(tokens)*128)
                throw std::invalid_argument("Invalid stack cache append");
            for(float v:x)if(!std::isfinite(v)||std::abs(v)>8)throw std::invalid_argument("Invalid stack input");
            t=Clock::now();upload(ux.Get(),x);begin();
            list->CopyBufferRegion(dx.Get(),0,ux.Get(),0,UINT64(x.size())*4);
            transition(dx.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            transition(scratch.Get(),D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            list->SetPipelineState(pipeline.Get());list->SetComputeRootSignature(root.Get());
            list->SetComputeRootShaderResourceView(0,dx->GetGPUVirtualAddress());
            list->SetComputeRootShaderResourceView(1,dw->GetGPUVirtualAddress());
            list->SetComputeRootUnorderedAccessView(2,scratch->GetGPUVirtualAddress());
            if(timestamps)list->EndQuery(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0);
            for(unsigned layer=0;layer<layers;++layer)for(unsigned op=0;op<8;++op){
                list->SetComputeRoot32BitConstant(3,op|((tokens-1)<<4)|(offset<<11)|(layer<<18),0);
                list->Dispatch(tokens,op==3?4:1,1);
                uav(scratch.Get());
            }
            if(timestamps){list->EndQuery(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,1);list->ResolveQueryData(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,2,ticks.Get(),0);}
            transition(scratch.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE);
            list->CopyBufferRegion(rb.Get(),0,scratch.Get(),0,UINT64(x.size())*4);
            double wall=submit(),gpu=0;
            if(timestamps){UINT64 ts[2]{};read(ticks.Get(),ts,2);if(ts[1]>ts[0])gpu=double(ts[1]-ts[0])/double(freq);}
            std::vector<float> y(x.size());read(rb.Get(),y.data(),y.size());
            for(float v:y)if(!std::isfinite(v))throw std::runtime_error("Non-finite stack output");
            cached=offset+tokens;
            result(RemoteResult{std::move(y),wall,std::chrono::duration<double>(Clock::now()-t).count(),gpu});
        }
    }

    std::wstring residentChain(const std::vector<uint8_t>& shader,const ChainData& data,
        const std::vector<std::vector<int32_t>>& refs,const std::function<bool()>& go){
        const unsigned n=data.n;const UINT64 vecBytes=n*4ull;
        if(!go()||shader.empty()||data.layers!=8||refs.size()!=data.layers)throw std::runtime_error("Resident preflight");
        auto setupStart=Clock::now();
        auto up=buffer(data.weights.size(),D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
        auto weights=buffer(data.weights.size(),D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COPY_DEST);
        upload(up.Get(),data.weights);
        auto inUp=buffer(vecBytes,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
        auto input=buffer(vecBytes,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COPY_DEST);
        upload(inUp.Get(),data.input);
        auto ping=buffer(vecBytes,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
        auto pong=buffer(vecBytes,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
        auto rb=buffer(vecBytes,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
        begin();
        list->CopyBufferRegion(weights.Get(),0,up.Get(),0,data.weights.size());
        list->CopyBufferRegion(input.Get(),0,inUp.Get(),0,vecBytes);
        transition(weights.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_COMMON);
        transition(input.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_COMMON);
        submit();up.Reset();inUp.Reset();
        D3D12_COMPUTE_PIPELINE_STATE_DESC ps{};ps.pRootSignature=root.Get();ps.CS={shader.data(),shader.size()};
        ComPtr<ID3D12PipelineState> pipeline;
        check(device->CreateComputePipelineState(&ps,IID_PPV_ARGS(&pipeline)),"Resident chain pipeline");
        double setup=std::chrono::duration<double>(Clock::now()-setupStart).count();
        auto outputAt=[&](unsigned layer){return layer%2?pong.Get():ping.Get();};
        auto record=[&](unsigned layer){
            auto a=layer?outputAt(layer-1):input.Get();auto y=outputAt(layer);
            // Begin/end each stage at COMMON. The transition from UAV to COMMON
            // orders the write before the next stage's SRV read.
            transition(a,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            transition(y,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            list->SetPipelineState(pipeline.Get());list->SetComputeRootSignature(root.Get());
            list->SetComputeRootShaderResourceView(0,a->GetGPUVirtualAddress());
            list->SetComputeRootShaderResourceView(1,weights->GetGPUVirtualAddress()+layer*data.layerBytes());
            list->SetComputeRootUnorderedAccessView(2,y->GetGPUVirtualAddress());
            list->SetComputeRoot32BitConstant(3,n,0);
            list->Dispatch(n,1,1);
            transition(y,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COMMON);
            transition(a,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COMMON);
        };
        auto verify=[&](unsigned layer){
            if(!go())throw std::runtime_error("Resident readback guard");
            auto y=outputAt(layer);
            begin();
            transition(y,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_COPY_SOURCE);
            list->CopyBufferRegion(rb.Get(),0,y,0,vecBytes);
            transition(y,D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_COMMON);
            submit();
            std::vector<int32_t> result(n);read(rb.Get(),result.data(),result.size());
            if(result!=refs[layer])throw std::runtime_error("Resident layer output mismatch");
        };
        // Full intermediate-layer validation in a separate, untimed run.
        for(unsigned l=0;l<data.layers;++l){
            if(!go())throw std::runtime_error("Resident validation guard");
            begin();record(l);submit();verify(l);
        }
        std::wostringstream o;o<<std::fixed<<std::setprecision(3);
        o<<L"N="<<n<<L"; "<<data.layers<<L" distinct resident layers; packed weights "<<data.weights.size()/1048576.0<<L" MiB; setup/upload/pipeline "<<setup*1000<<L" ms; all intermediate vectors exact PASS\n";
        // Same immutable input, fresh ping-pong results each run. Compare
        // per-layer queue waits to a single submission without CPU readbacks.
        for(unsigned layers:{1u,4u,8u}){
            std::vector<double> times[2];
            for(unsigned iter=0;iter<6;++iter)for(unsigned j=0;j<2;++j){
                unsigned batched=(iter+j)%2;
                if(!go())throw std::runtime_error("Resident timing guard");
                auto start=Clock::now();
                if(batched){
                    begin();for(unsigned l=0;l<layers;++l)record(l);submit();
                }else{
                    for(unsigned l=0;l<layers;++l){begin();record(l);submit();}
                }
                double elapsed=std::chrono::duration<double>(Clock::now()-start).count();
                // Verify both modes for every sample; outside the timed interval.
                verify(layers-1);
                if(iter)times[batched].push_back(elapsed);
            }
            double a=median(times[0]),b=median(times[1]);
            if(a<=0||b<=0)throw std::runtime_error("Resident timing invalid");
            o<<L"layers "<<layers<<L"; separate "<<a*1000<<L" ms; batched "<<b*1000<<L" ms; speedup "<<a/b<<L"x; batched "<<2.0*n*n*layers/1e9/b<<L" GOP/s; "<<1/b<<L" synthetic chains/s; all output elements PASS\n";
        }
        return o.str();
    }

    double quantGpu(const std::vector<uint8_t>& shader,const Quantized& q,const std::vector<int32_t>& expected,bool uploadOnly,const std::function<bool()>& go){
        if(q.n%8||shader.empty()||!go())throw std::runtime_error("Quant GPU preflight");
        // Both packed input byte counts are divisible by 4, and naturally aligned
        // in the resource. Use upload heap directly only as an explicit experiment.
        std::vector<uint32_t> x(q.x.size()/4),w(q.weights.size()/4);
        std::memcpy(x.data(),q.x.data(),q.x.size());std::memcpy(w.data(),q.weights.data(),q.weights.size());
        auto ax=buffer(q.x.size(),D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
        auto aw=buffer(q.weights.size(),D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
        upload(ax.Get(),x);upload(aw.Get(),w);
        ComPtr<ID3D12Resource> dx=ax,dw=aw;
        if(!uploadOnly){
            dx=buffer(q.x.size(),D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COPY_DEST);
            dw=buffer(q.weights.size(),D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COPY_DEST);
            begin();list->CopyBufferRegion(dx.Get(),0,ax.Get(),0,q.x.size());list->CopyBufferRegion(dw.Get(),0,aw.Get(),0,q.weights.size());
            transition(dx.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            transition(dw.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);submit();
        }
        auto out=buffer(q.n*4ull,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
        auto rb=buffer(q.n*4ull,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
        D3D12_COMPUTE_PIPELINE_STATE_DESC ps{};ps.pRootSignature=root.Get();ps.CS={shader.data(),shader.size()};
        ComPtr<ID3D12PipelineState> pipeline;check(device->CreateComputePipelineState(&ps,IID_PPV_ARGS(&pipeline)),"quant pipeline");
        std::vector<double> times;
        for(unsigned i=0;i<6;++i){
            if(!go())throw std::runtime_error("Quant GPU budget/lifecycle stop");
            begin();list->SetPipelineState(pipeline.Get());list->SetComputeRootSignature(root.Get());
            list->SetComputeRootShaderResourceView(0,dx->GetGPUVirtualAddress());list->SetComputeRootShaderResourceView(1,dw->GetGPUVirtualAddress());
            list->SetComputeRootUnorderedAccessView(2,out->GetGPUVirtualAddress());list->SetComputeRoot32BitConstant(3,q.n,0);
            list->Dispatch(q.n,1,1);uav(out.Get());auto t=submit();if(i)times.push_back(t);
        }
        if(!go())throw std::runtime_error("Quant GPU readback guard");
        begin();list->CopyBufferRegion(rb.Get(),0,out.Get(),0,q.n*4ull);submit();
        std::vector<int32_t> y(q.n);read(rb.Get(),y.data(),y.size());
        if(y!=expected)throw std::runtime_error("Quant GPU integer mismatch");
        auto t=median(times);if(t<=0)throw std::runtime_error("Invalid wall timer");return t;
    }

    struct Result { double wall=0,gpu=0; bool timestamps=false,valid=false; };
    Result run(const std::vector<uint8_t>& shader,const std::vector<float>& a,const std::vector<float>& b,const std::vector<float>& expected,unsigned n,unsigned gx,unsigned gy,std::vector<float>* remoteOut=nullptr,unsigned dispatches=1,const std::function<bool()>& go={}){
        if(!dispatches||dispatches>4||(remoteOut&&dispatches!=1))throw std::invalid_argument("Dispatch batch size");
        if(go&&!go())throw std::runtime_error("Memory/lifecycle guard before allocation");
        if(shader.empty()||a.empty()||a.size()!=b.size()||(!remoteOut&&a.size()!=expected.size()))throw std::invalid_argument("GPU input");
        UINT64 bytes=a.size()*sizeof(float);
        auto ua=buffer(bytes,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
        auto ub=buffer(bytes,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
        auto da=buffer(bytes,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COPY_DEST);
        auto db=buffer(bytes,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COPY_DEST);
        auto dc=buffer(bytes,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
        auto rb=buffer(bytes,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
        upload(ua.Get(),a);upload(ub.Get(),b);
        D3D12_COMPUTE_PIPELINE_STATE_DESC ps{};ps.pRootSignature=root.Get();ps.CS={shader.data(),shader.size()};
        ComPtr<ID3D12PipelineState> pipeline;
        check(device->CreateComputePipelineState(&ps,IID_PPV_ARGS(&pipeline)),"CreateComputePipelineState");
        begin();list->CopyBufferRegion(da.Get(),0,ua.Get(),0,bytes);list->CopyBufferRegion(db.Get(),0,ub.Get(),0,bytes);
        transition(da.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        transition(db.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);submit();
        UINT64 freq=0;ComPtr<ID3D12QueryHeap> queries;ComPtr<ID3D12Resource> ticks;
        D3D12_QUERY_HEAP_DESC qd{};qd.Type=D3D12_QUERY_HEAP_TYPE_TIMESTAMP;qd.Count=2;
        bool timestamps=!remoteOut&&queueType==D3D12_COMMAND_LIST_TYPE_DIRECT&&SUCCEEDED(queue->GetTimestampFrequency(&freq))&&freq&&SUCCEEDED(device->CreateQueryHeap(&qd,IID_PPV_ARGS(&queries)));
        if(timestamps)ticks=buffer(16,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
        std::vector<double> wall,gpu;
        for(int iter=0;iter<(remoteOut?1:6);++iter){
            if(go&&!go())throw std::runtime_error("Memory/lifecycle guard before dispatch");
            begin();list->SetPipelineState(pipeline.Get());list->SetComputeRootSignature(root.Get());
            list->SetComputeRootShaderResourceView(0,da->GetGPUVirtualAddress());list->SetComputeRootShaderResourceView(1,db->GetGPUVirtualAddress());
            list->SetComputeRootUnorderedAccessView(2,dc->GetGPUVirtualAddress());list->SetComputeRoot32BitConstant(3,n,0);
            if(timestamps)list->EndQuery(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0);
            for(unsigned batch=0;batch<dispatches;++batch){list->Dispatch(gx,gy,1);uav(dc.Get());}
            if(timestamps){list->EndQuery(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,1);list->ResolveQueryData(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,2,ticks.Get(),0);}
            double seconds=submit();
            if(remoteOut||iter)wall.push_back(seconds);
            if(timestamps&&iter){UINT64 ts[2]{};read(ticks.Get(),ts,2);if(ts[1]>ts[0]){double g=double(ts[1]-ts[0])/double(freq);if(g>=seconds*0.05&&g<=seconds*1.05)gpu.push_back(g);}}
        }
        if(go&&!go())throw std::runtime_error("Memory/lifecycle guard before readback");
        // The buffer has decayed to COMMON after the completed prior submission.
        // CopyBufferRegion implicitly promotes it to COPY_SOURCE.
        begin();
        list->CopyBufferRegion(rb.Get(),0,dc.Get(),0,bytes);submit();
        std::vector<float> output(a.size());read(rb.Get(),output.data(),output.size());
        if(remoteOut){*remoteOut=std::move(output);return {median(wall),0,false,true};}
        return {median(wall),gpu.size()==5?median(gpu):0,gpu.size()==5,equal(output,expected)};
    }
};
}


RemoteResult residentGemm(const std::vector<uint8_t>& relu,unsigned n,unsigned layers,const std::vector<float>& x,const std::vector<float>& w,unsigned block){
    if((n!=128&&n!=256&&n!=512&&n!=1024)||(layers!=1&&layers!=4&&layers!=8&&layers!=16&&layers!=32)||x.size()!=size_t(n)*n||w.size()!=x.size())
        throw std::invalid_argument("Resident chain shape");
    for(float a:x)if(!std::isfinite(a)||std::abs(a)>8.0f)throw std::invalid_argument("Resident input out of range");
    for(unsigned i=0;i<n;++i){
        double sum=0;
        for(unsigned j=0;j<n;++j){float a=w[size_t(i)*n+j];if(!std::isfinite(a)||a<0||a>1)throw std::invalid_argument("Resident weight out of range");sum+=a;}
        if(sum>1.001)throw std::invalid_argument("Resident row sum exceeds bound");
    }
    // The host weights are also column-stochastic, keeping every output bounded.
    for(unsigned j=0;j<n;++j){double sum=0;for(unsigned i=0;i<n;++i)sum+=w[size_t(i)*n+j];if(sum>1.001)throw std::invalid_argument("Resident column sum exceeds bound");}
    auto start=Clock::now();
    ComPtr<ID3D12Device> d;check(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d)),"Resident D3D12CreateDevice");
    ComPtr<IDXGIFactory4> factory;ComPtr<IDXGIAdapter1> adapter;DXGI_ADAPTER_DESC1 desc{};
    check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)),"Resident DXGI factory");
    check(factory->EnumAdapterByLuid(d->GetAdapterLuid(),IID_PPV_ARGS(&adapter)),"Resident adapter");
    check(adapter->GetDesc1(&desc),"Resident adapter description");
    if(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)throw std::runtime_error("Software adapter refused");
    Engine e(d);auto r=e.resident(relu,x,w,n,layers,block);
    r.total=std::chrono::duration<double>(Clock::now()-start).count();
    for(float a:r.output)if(!std::isfinite(a)||a<0)throw std::runtime_error("Invalid resident output");
    return r;
}

void residentSession(const std::vector<uint8_t>& shader,unsigned n,unsigned layers,const std::vector<float>& w,unsigned jobs,
    const std::function<void(double)>& ready,
    const std::function<std::vector<float>(unsigned)>& receive,
    const std::function<void(unsigned,const RemoteResult&)>& result){
    if((n!=128&&n!=256&&n!=512&&n!=1024)||(layers!=1&&layers!=4&&layers!=8&&layers!=16&&layers!=32)||jobs<1||jobs>8||w.size()!=size_t(n)*n)
        throw std::invalid_argument("Session shape");
    auto start=Clock::now();
    for(unsigned i=0;i<n;++i){
        double row=0,col=0;
        for(unsigned j=0;j<n;++j){
            float v=w[size_t(i)*n+j];
            if(!std::isfinite(v)||v<0||v>1)throw std::invalid_argument("Session weight value");
            row+=v;col+=w[size_t(j)*n+i];
        }
        if(row>1.001||col>1.001)throw std::invalid_argument("Session weight sum");
    }
    ComPtr<ID3D12Device> d;check(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d)),"Session D3D12CreateDevice");
    ComPtr<IDXGIFactory4> factory;ComPtr<IDXGIAdapter1> adapter;DXGI_ADAPTER_DESC1 desc{};
    check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)),"Session DXGI factory");
    check(factory->EnumAdapterByLuid(d->GetAdapterLuid(),IID_PPV_ARGS(&adapter)),"Session adapter");
    check(adapter->GetDesc1(&desc),"Session adapter description");
    if(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)throw std::runtime_error("Software adapter refused");
    Engine e(d);e.session(shader,w,n,layers,jobs,start,ready,receive,result);
}

static ComPtr<ID3D12Device> monteDevice(){
    ComPtr<ID3D12Device> d;check(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d)),"Monte D3D12CreateDevice");
    ComPtr<IDXGIFactory4> factory;ComPtr<IDXGIAdapter1> adapter;DXGI_ADAPTER_DESC1 desc{};
    check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)),"Monte DXGI factory");
    check(factory->EnumAdapterByLuid(d->GetAdapterLuid(),IID_PPV_ARGS(&adapter)),"Monte adapter");
    check(adapter->GetDesc1(&desc),"Monte adapter description");
    if(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)throw std::runtime_error("Software adapter refused");
    return d;
}
MonteResult monteCarlo(const std::vector<uint8_t>& shader,unsigned samples,unsigned jobs,uint32_t seed){
    if((samples!=(1u<<20)&&samples!=(1u<<22)&&samples!=(1u<<24)&&samples!=(1u<<26))||jobs<1||jobs>8)
        throw std::invalid_argument("Monte Carlo shape");
    auto start=Clock::now();
    auto d=monteDevice();
    Engine e(d);auto r=e.monte(shader,samples,jobs,seed);
    r.total=std::chrono::duration<double>(Clock::now()-start).count();
    return r;
}

void monteSession(const std::vector<uint8_t>& shader,unsigned rounds,
    const std::function<void(unsigned&,unsigned&,uint32_t&)>& receive,
    const std::function<void(const MonteResult&)>& result,unsigned batches){
    if(rounds<1||rounds>32||batches<1||batches>8)throw std::invalid_argument("Monte session rounds");
    std::unique_ptr<Engine> engine;
    for(unsigned i=0;i<rounds;++i){
        unsigned samples=0,jobs=0;uint32_t seed=0;
        receive(samples,jobs,seed);
        if((samples!=(1u<<20)&&samples!=(1u<<22)&&samples!=(1u<<24)&&samples!=(1u<<26))||jobs<1||jobs>8)
            throw std::invalid_argument("Monte session shape");
        auto start=Clock::now();
        if(!engine)engine.reset(new Engine(monteDevice()));
        auto r=engine->monte(shader,samples,jobs,seed,batches);
        r.total=std::chrono::duration<double>(Clock::now()-start).count();
        result(r);
    }
}

void digitsSession(const std::vector<std::vector<uint8_t>>& shader,const std::vector<float>& w,const std::vector<uint32_t>& q,const std::vector<float>& x,unsigned rows,unsigned rounds,
    const std::function<void(double)>& ready,
    const std::function<bool(unsigned&,unsigned&,unsigned&,std::vector<float>&)>& receive,
    const std::function<void(const RemoteResult&)>& result){
    if(shader.size()!=5||std::any_of(shader.begin(),shader.end(),[](const std::vector<uint8_t>& s){return s.empty();})||rows<1||rows>8192||rounds<1||rounds>64||w.size()!=1126410||q.size()!=282624||x.size()!=size_t(rows)*64)
        throw std::invalid_argument("Digits MLP shape");
    for(float v:w)if(!std::isfinite(v)||std::abs(v)>100.0f)throw std::invalid_argument("Invalid MLP weight");
    for(float v:x)if(!std::isfinite(v)||v<0||v>1)throw std::invalid_argument("Invalid MLP input");
    for(unsigned base:{16384u,280576u}){
        for(unsigned j=0;j<2048;++j){
            float v=0;std::memcpy(&v,&q[base+j],4);
            if(!std::isfinite(v)||std::abs(v)>100.0f||(j<1024&&v<=0))
                throw std::invalid_argument("Invalid INT8 scale/bias");
        }
    }
    auto start=Clock::now();Engine e(monteDevice());e.digits(shader,w,q,x,rows,rounds,start,ready,receive,result);
}

unsigned TransformerShape::count() const {
    if(op>3||!tokens||tokens>128||!heads||heads>8||!dim||dim>128||
       (op==1&&(dim<2||dim%2))||offset>127||(op!=2&&offset)||offset+tokens>128)
        throw std::invalid_argument("Transformer shape");
    return tokens*heads*dim;
}
unsigned TransformerShape::secondCount() const {
    auto n=count();
    return op==0?heads*dim:op==1?tokens:op==2?2*(tokens+offset)*heads*dim:n;
}
unsigned TransformerShape::packed() const {
    count();
    return op|((tokens-1)<<2)|((heads-1)<<9)|((dim-1)<<12)|(offset<<19);
}
void transformerSession(const std::vector<uint8_t>& shader,unsigned rounds,
    const std::function<void(TransformerShape&,std::vector<float>&,std::vector<float>&)>& receive,
    const std::function<void(const RemoteResult&)>& result){
    if(shader.empty()||!rounds||rounds>32)throw std::invalid_argument("Transformer session");
    Engine e(monteDevice());e.transformer(shader,rounds,receive,result);
}

void blockSession(const std::vector<uint8_t>& shader,const std::vector<float>& weights,unsigned rounds,
    const std::function<void(double)>& ready,
    const std::function<void(unsigned&,unsigned&,std::vector<float>&)>& receive,
    const std::function<void(const RemoteResult&)>& result){
    if(shader.empty()||weights.size()!=164096||!rounds||rounds>32)throw std::invalid_argument("Block session shape");
    for(float v:weights)if(!std::isfinite(v)||std::abs(v)>2)throw std::invalid_argument("Invalid block weight");
    Engine e(monteDevice());e.block(shader,weights,rounds,ready,receive,result);
}

void stackSession(const std::vector<uint8_t>& shader,const std::vector<float>& weights,unsigned layers,unsigned rounds,
    const std::function<void(double)>& ready,
    const std::function<void(unsigned&,unsigned&,std::vector<float>&)>& receive,
    const std::function<void(const RemoteResult&)>& result){
    if(shader.empty()||(!layers||layers>8||weights.size()!=164096ull*layers)||!rounds||rounds>32)throw std::invalid_argument("Stack session shape");
    for(float v:weights)if(!std::isfinite(v)||std::abs(v)>2)throw std::invalid_argument("Invalid stack weight");
    Engine e(monteDevice());e.stack(shader,weights,layers,rounds,ready,receive,result);
}

RemoteResult remoteGemm(const std::vector<uint8_t>& matmul,unsigned n,const std::vector<float>& a,const std::vector<float>& b){
    if((n!=128&&n!=256&&n!=512&&n!=1024)||a.size()!=size_t(n)*n||b.size()!=a.size())throw std::invalid_argument("Remote matrix shape");
    for(float x:a)if(!std::isfinite(x)||std::abs(x)>8.0f)throw std::invalid_argument("Remote matrix value");
    for(float x:b)if(!std::isfinite(x)||std::abs(x)>8.0f)throw std::invalid_argument("Remote matrix value");
    auto start=Clock::now();
    ComPtr<ID3D12Device> d;
    check(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d)),"Remote D3D12CreateDevice");
    ComPtr<IDXGIFactory4> factory;ComPtr<IDXGIAdapter1> adapter;DXGI_ADAPTER_DESC1 desc{};
    check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)),"Remote DXGI factory");
    check(factory->EnumAdapterByLuid(d->GetAdapterLuid(),IID_PPV_ARGS(&adapter)),"Remote adapter");
    check(adapter->GetDesc1(&desc),"Remote adapter description");
    if(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)throw std::runtime_error("Software adapter refused");
    Engine e(d);
    std::vector<float> output;
    auto r=e.run(matmul,a,b,{},n,(n+15)/16,(n+15)/16,&output);
    auto total=std::chrono::duration<double>(Clock::now()-start).count();
    for(float x:output)if(!std::isfinite(x))throw std::runtime_error("Remote non-finite result");
    return {std::move(output),r.wall,total,0};
}

std::wstring traceGpuWork(const std::function<std::wstring()>& work){
    ResourceStats stats;TraceScope trace(stats);
    auto result=work();
    return result+L"\nAllocation trace (cumulative, not peak memory):\n"+stats.report();
}
// A small, fixed copy workload, not a maximum-memory stress test.
std::wstring resourceReport(const std::function<bool()>& budgetOK,
                            const std::function<std::wstring()>& appSnapshot){
    std::wostringstream o;o<<std::fixed<<std::setprecision(3);
    const UINT64 bytes=1048576;
    const unsigned rounds=8, repeats=5;
    ResourceStats freshStats,reuseStats;
    try {
        if(!budgetOK())throw std::runtime_error("Insufficient app budget (128 MiB reserve)");
        auto d=monteDevice();
        ComPtr<IDXGIFactory4> factory;ComPtr<IDXGIAdapter1> adapter;ComPtr<IDXGIAdapter3> adapter3;
        DXGI_ADAPTER_DESC1 desc{};
        check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)),"Monitor DXGI factory");
        check(factory->EnumAdapterByLuid(d->GetAdapterLuid(),IID_PPV_ARGS(&adapter)),"Monitor adapter");
        check(adapter->GetDesc1(&desc),"Monitor adapter description");
        o<<L"Adapter: "<<desc.Description<<L"\n";
        adapter.As(&adapter3);
        auto snapshot=[&](const wchar_t* phase){
            o<<phase<<L": "<<appSnapshot()<<L"\n";
            if(!adapter3){o<<L"DXGI budget unavailable (IDXGIAdapter3 unsupported)\n";return;}
            for(auto group:{DXGI_MEMORY_SEGMENT_GROUP_LOCAL,DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL}){
                DXGI_QUERY_VIDEO_MEMORY_INFO info{};
                HRESULT hr=adapter3->QueryVideoMemoryInfo(0,group,&info);
                o<<(group==DXGI_MEMORY_SEGMENT_GROUP_LOCAL?L"DXGI LOCAL":L"DXGI NON_LOCAL")<<L": ";
                if(SUCCEEDED(hr))o<<L"usage "<<double(info.CurrentUsage)/bytes<<L" MiB; budget "<<double(info.Budget)/bytes<<L" MiB\n";
                else o<<L"unavailable, HRESULT 0x"<<std::hex<<static_cast<uint32_t>(hr)<<std::dec<<L"\n";
            }
        };
        auto guardBudget=[&](){
            if(!budgetOK())throw std::runtime_error("App budget low; stopping probe");
            if(adapter3){
                DXGI_QUERY_VIDEO_MEMORY_INFO info{};
                if(SUCCEEDED(adapter3->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&info))
                   && info.Budget && (info.CurrentUsage>=info.Budget || info.Budget-info.CurrentUsage<8*bytes))
                    throw std::runtime_error("DXGI local budget low; stopping probe");
            }
        };
        snapshot(L"Before engine");
        guardBudget();
        Engine e(d);
        // Keep buffers alive for each synchronized copy; no concurrent jobs.
        struct Buffers{ComPtr<ID3D12Resource> up,gpu,back;};
        auto allocate=[&](){
            Buffers b;
            b.up=e.buffer(bytes,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
            b.gpu=e.buffer(bytes,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COPY_DEST);
            b.back=e.buffer(bytes,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
            return b;
        };
        std::vector<uint32_t> input(bytes/4),output(bytes/4);
        unsigned serial=0;
        auto transfer=[&](Buffers& b){
            ++serial;
            for(size_t i=0;i<input.size();++i)input[i]=uint32_t(i)*2654435761u+serial;
            e.upload(b.up.Get(),input);
            e.begin();
            e.list->CopyBufferRegion(b.gpu.Get(),0,b.up.Get(),0,bytes);
            e.transition(b.gpu.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_COPY_SOURCE);
            e.list->CopyBufferRegion(b.back.Get(),0,b.gpu.Get(),0,bytes);
            e.transition(b.gpu.Get(),D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_COPY_DEST);
            auto copyWall=e.submit()*1000;
            e.read(b.back.Get(),output.data(),output.size());
            if(input!=output)throw std::runtime_error("Copy verification failed");
            return copyWall;
        };
        {guardBudget();auto b=allocate();transfer(b);snapshot(L"Warmup with 3 live buffers");}
        std::vector<double> fresh,reuse;double freshCopy=0,reuseCopy=0;
        auto batch=[&](bool persistent){
            guardBudget();
            TraceScope trace(persistent?reuseStats:freshStats);
            auto start=Clock::now();double copy=0;
            {
                Buffers b;
                if(persistent)b=allocate();
                for(unsigned i=0;i<rounds;++i){
                    if(!persistent)b=allocate();
                    copy+=transfer(b);
                    if(!persistent)b=Buffers{};
                }
            }
            double ms=elapsedMs(start);
            (persistent?reuse:fresh).push_back(ms);
            (persistent?reuseCopy:freshCopy)+=copy;
        };
        for(unsigned i=0;i<repeats;++i){batch(i%2!=0);batch(i%2==0);}
        snapshot(L"After buffer release (engine still alive)");
        std::sort(fresh.begin(),fresh.end());std::sort(reuse.begin(),reuse.end());
        double a=fresh[repeats/2],b=reuse[repeats/2];
        o<<L"\nCopy validation: PASS (all bytes, all rounds)\n"
         <<L"Logical peak payload: 3 MiB (one buffer per heap; not physical usage)\n"
         <<L"5 batches x 8 copies per method; 1 MiB each direction, per copy\n"
         <<L"Fresh allocations: median batch "<<a<<L" ms; submit+wait/copy "<<freshCopy/(rounds*repeats)<<L" ms\n"
         <<L"Reused buffers: median batch "<<b<<L" ms; submit+wait/copy "<<reuseCopy/(rounds*repeats)<<L" ms\n";
        if(b>0)o<<L"Reuse speedup (fresh/reused batch): "<<a/b<<L"x\n";
    }catch(const std::exception& ex){o<<L"Monitor stopped: "<<widen(ex.what())<<L"\n";}catch(...){o<<L"Monitor stopped: unexpected exception\n";}
    o<<L"\nFresh allocation trace:\n"<<freshStats.report()<<L"\nReuse allocation trace:\n"<<reuseStats.report()
     <<L"\nCumulative logical payload is not live or physical memory. DXGI and app budgets are separate observations, not additive.\n"
     <<L"Timing: CPU wall clock; includes validation, allocation and synchronization. Not model inference throughput.\n";
    return o.str();
}

std::wstring residentGpuReport(const std::vector<uint8_t>& shader,const std::function<bool()>& appGuard){
    std::wostringstream o;o<<std::fixed<<std::setprecision(3);
    o<<L"GPU resident packed W4A8 dense network: integer accumulation, fixed-point scaling/rounding/clipping on GPU; DIRECT, wall time only.\n";
    if(shader.empty()){o<<L"Optional quant_chain_sm6.cso missing; run Compile-GPU-shaders.cmd before opening project.\n";return o.str();}
    ComPtr<ID3D12Device> d;
    try{
        if(!appGuard())throw std::runtime_error("App guard");
        check(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d)),"Resident GPU device");
        D3D12_FEATURE_DATA_SHADER_MODEL sm{D3D_SHADER_MODEL_6_4};
        if(FAILED(d->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL,&sm,sizeof(sm)))||sm.HighestShaderModel<D3D_SHADER_MODEL_6_4)throw std::runtime_error("SM6.4 unavailable");
        ComPtr<IDXGIFactory4> factory;ComPtr<IDXGIAdapter1> adapter;ComPtr<IDXGIAdapter3> adapter3;DXGI_ADAPTER_DESC1 desc{};
        check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)),"Resident DXGI factory");check(factory->EnumAdapterByLuid(d->GetAdapterLuid(),IID_PPV_ARGS(&adapter)),"Resident adapter");
        check(adapter->GetDesc1(&desc),"Resident adapter desc");if(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)throw std::runtime_error("Software adapter refused");
        check(adapter.As(&adapter3),"Resident adapter budget");
        auto go=[&](){DXGI_QUERY_VIDEO_MEMORY_INFO info{};return appGuard()&&SUCCEEDED(adapter3->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&info))&&info.Budget>info.CurrentUsage&&info.Budget-info.CurrentUsage>=128ull*1048576;};
        Engine e(d);
        for(unsigned n:{1024u,4096u}){
            if(!go())throw std::runtime_error("Resident guard before dataset");
            auto data=makeChain(n,8);auto refs=referenceChain(data,8);
            // Scan reference outputs: report saturation and check model isn't trivial.
            unsigned sat=0,nonzero=0;for(auto v:refs.back()){if(v==-127||v==127)++sat;if(v)++nonzero;}
            o<<L"N="<<n<<L"; final reference nonzero "<<nonzero<<L"/"<<n<<L"; saturated "<<sat<<L"/"<<n<<L"\n";
            if(!nonzero)throw std::runtime_error("Degenerate synthetic chain");
            o<<e.residentChain(shader,data,refs,go);
        }
    }catch(const std::exception& ex){o<<L"Resident GPU stopped: "<<widen(ex.what())<<L"\n";if(d)o<<L"Device reason: 0x"<<std::hex<<static_cast<uint32_t>(d->GetDeviceRemovedReason())<<std::dec<<L"\n";}
    o<<L"CPU reference uses the exact same fixed-point arithmetic. Times include CPU command recording + queue waits, exclude setup, uploads, verification readback. Repeated same input, synthetic dense chains per second, NOT LLM tokens/s; no attention, KV cache, normalization, real scales or tokenizer.\n";
    return o.str();
}

std::wstring gpuQuantizedReport(const std::vector<std::vector<uint8_t>>& shaders,const std::function<bool()>& appGuard){
    std::wostringstream o;o<<std::fixed<<std::setprecision(3);
    o<<L"GPU packed W8A8/W4A8, exact integer GEMV; DIRECT queue; no GPU timestamps.\n";
    if(shaders.size()!=4)throw std::invalid_argument("Shader list");
    bool any=false;for(auto& s:shaders)any=any||!s.empty();
    if(!any){o<<L"No optional shaders compiled. Run Compile-GPU-shaders.cmd before opening project.\n";return o.str();}
    ComPtr<ID3D12Device> d;
    try{
        if(!appGuard())throw std::runtime_error("app guard");
        check(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d)),"Quant GPU device");
        ComPtr<IDXGIFactory4> factory;ComPtr<IDXGIAdapter1> adapter;ComPtr<IDXGIAdapter3> adapter3;DXGI_ADAPTER_DESC1 desc{};
        check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)),"Quant DXGI factory");check(factory->EnumAdapterByLuid(d->GetAdapterLuid(),IID_PPV_ARGS(&adapter)),"Quant adapter");
        check(adapter->GetDesc1(&desc),"Quant adapter desc");if(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)throw std::runtime_error("Software adapter refused");
        check(adapter.As(&adapter3),"Quant adapter budget");
        auto go=[&](){DXGI_QUERY_VIDEO_MEMORY_INFO info{};return appGuard()&&SUCCEEDED(adapter3->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&info))&&info.Budget>info.CurrentUsage&&info.Budget-info.CurrentUsage>=128ull*1048576;};
        D3D12_FEATURE_DATA_SHADER_MODEL sm{D3D_SHADER_MODEL_6_4};
        bool sm6=SUCCEEDED(d->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL,&sm,sizeof(sm)))&&sm.HighestShaderModel>=D3D_SHADER_MODEL_6_4;
        D3D12_FEATURE_DATA_ARCHITECTURE a{};bool uma=SUCCEEDED(d->CheckFeatureSupport(D3D12_FEATURE_ARCHITECTURE,&a,sizeof(a)))&&a.UMA&&a.CacheCoherentUMA;
        o<<L"SM6.4 feature "<<(sm6?L"YES":L"NO")<<L"; cache-coherent UMA "<<(uma?L"YES":L"NO")<<L"\n";
        Engine e(d);
        for(unsigned n:{1024u,4096u}){
            if(!go())throw std::runtime_error("GPU budget/lifecycle stop before dataset");
            std::vector<float>w,x;syntheticMatvec(n,w,x);
            for(unsigned bits:{8u,4u}){
                if(!go())throw std::runtime_error("GPU budget/lifecycle stop before quantization");
                auto q=quantize(n,w,x,bits);auto expected=quantMatvec(q,1,false);
                for(unsigned version=0;version<2;++version){
                    auto& s=shaders[version*2+(bits==4?1:0)];
                    if(s.empty()||(version&&!sm6)){o<<L"N="<<n<<L"; W"<<bits<<L"A8; SM"<<(version?L"6.4":L"5.1")<<L" skipped (shader missing or unsupported)\n";continue;}
                    for(unsigned mode=0;mode<(uma?2u:1u);++mode){
                        auto seconds=e.quantGpu(s,q,expected,mode!=0,go);
                        o<<L"N="<<n<<L"; W"<<bits<<L"A8; SM"<<(version?L"6.4":L"5.1")<<L"; "<<(mode?L"direct UPLOAD SRV":L"DEFAULT copied weights")<<L"; "<<seconds*1000<<L" ms; "<<2.0*n*n/1e9/seconds<<L" wall GOP/s; all integer outputs PASS\n";
                    }
                }
            }
        }
    }catch(const std::exception& ex){o<<L"GPU stopped: "<<widen(ex.what())<<L"\n";if(d)o<<L"Device reason: 0x"<<std::hex<<static_cast<uint32_t>(d->GetDeviceRemovedReason())<<std::dec<<L"\n";}
    o<<L"Five measured dispatches after warm-up; excludes uploads, setup, readback and dequantization. Direct UPLOAD SRV avoids explicit input copy but does not prove physical zero-copy. Packed dot intrinsic does not prove native acceleration.\n";
    return o.str();
}

std::wstring gpuPerformanceReport(const std::vector<uint8_t>& baseline,
    const std::vector<uint8_t>& blocked,const std::function<bool()>& appGuard){
    std::wostringstream o;o<<std::fixed<<std::setprecision(3);
    o<<L"--- GPU FP32 GEMM+ReLU: 16x16 vs 32x32 register-blocked (64 lanes) ---\n";
    o<<L"Existing cs_5_1 shaders; no new Shader Model 6 feature required.\n";
    if(!appGuard()){o<<L"Stopped before GPU tests (app guard).\n";return o.str();}
    // Fresh device per queue experiment. Do not exercise the COPY queue.
    for(auto type:{D3D12_COMMAND_LIST_TYPE_DIRECT,D3D12_COMMAND_LIST_TYPE_COMPUTE}){
        if(!appGuard()){o<<L"Stopped by app guard.\n";break;}
        o<<L"Queue: "<<(type==D3D12_COMMAND_LIST_TYPE_DIRECT?L"DIRECT":L"COMPUTE")<<L"\n";
        ComPtr<ID3D12Device> d;
        try{
            check(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d)),"Performance D3D12 device");
            ComPtr<IDXGIFactory4> factory;ComPtr<IDXGIAdapter1> adapter;ComPtr<IDXGIAdapter3> adapter3;
            DXGI_ADAPTER_DESC1 desc{};
            check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)),"Performance DXGI factory");
            check(factory->EnumAdapterByLuid(d->GetAdapterLuid(),IID_PPV_ARGS(&adapter)),"Performance adapter");
            check(adapter->GetDesc1(&desc),"Performance adapter description");
            if(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)throw std::runtime_error("Software adapter refused");
            if(FAILED(adapter.As(&adapter3)))throw std::runtime_error("DXGI budget interface unavailable");
            auto go=[&](){
                if(!appGuard())return false;
                DXGI_QUERY_VIDEO_MEMORY_INFO info{};
                return SUCCEEDED(adapter3->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&info))
                    &&info.Budget>info.CurrentUsage&&info.Budget-info.CurrentUsage>=128ull*1048576;
            };
            if(!go())throw std::runtime_error("Insufficient GPU budget");
            Engine e(d,type);
            for(unsigned n:{512u,1024u}){
                if(!go())throw std::runtime_error("Stopped before matrix generation");
                auto m=matrices(n);auto ref=multiply(m,1);
                for(auto& x:ref)x=std::max(0.f,x);
                double baselineWall=0,baselineGpu=0;
                for(unsigned variant=0;variant<3;++variant){
                    unsigned tile=variant==0?16:32, batch=variant==2?4:1;
                    auto start=Clock::now();
                    auto r=e.run(variant==0?baseline:blocked,m.a,m.b,ref,n,(n+tile-1)/tile,(n+tile-1)/tile,nullptr,batch,go);
                    auto total=std::chrono::duration<double>(Clock::now()-start).count();
                    o<<L"N="<<n<<L"; "<<(variant==0?L"baseline16":L"blocked32")<<L"; dispatches/submission "<<batch
                     <<L"; final full-matrix result "<<(r.valid?L"PASS":L"FAIL")<<L"; test total "<<total*1000<<L" ms";
                    if(!r.valid){o<<L"\nStopped after invalid output.\n";return o.str();}
                    if(r.wall<=0)throw std::runtime_error("Invalid wall timer");
                    double op=2.0*n*n*n*batch/1e9;
                    double wall=op/r.wall;
                    o<<L"; median submit+wait "<<r.wall*1000<<L" ms; "<<wall<<L" wall GFLOP/s";
                    if(r.timestamps&&r.gpu>0)o<<L"; median GPU "<<r.gpu*1000<<L" ms; "<<op/r.gpu<<L" GPU GFLOP/s";
                    else o<<L"; GPU timestamp unavailable/disabled (COMPUTE unreliable in v0.23)";
                    if(variant==0){baselineWall=wall;baselineGpu=r.timestamps&&r.gpu>0?op/r.gpu:0;}
                    else{
                        o<<L"; wall speedup vs baseline "<<wall/baselineWall<<L"x";
                        if(baselineGpu>0&&r.timestamps&&r.gpu>0)o<<L"; GPU speedup "<<(op/r.gpu)/baselineGpu<<L"x";
                    }
                    o<<L"\n";
                }
            }
        }catch(const std::exception& ex){
            o<<L"GPU stage stopped: "<<widen(ex.what())<<L"\n";
            if(d)o<<L"GetDeviceRemovedReason: 0x"<<std::hex<<static_cast<uint32_t>(d->GetDeviceRemovedReason())<<std::dec<<L"\n";
            o<<L"No further GPU stages after an error.\n";break;
        }
    }
    o<<L"Median of five submissions after warm-up; batch repeats the same workload, not independent inference requests.\n"
     <<L"Final complete output readback verified for each variant; rates exclude allocation, upload and readback.\n";
    return o.str();
}
std::wstring gpuReport(const std::vector<uint8_t>& matmul,const std::vector<uint8_t>& add){
    std::wostringstream o;o<<std::fixed<<std::setprecision(3);
    ComPtr<ID3D11Device> d11;D3D_FEATURE_LEVEL got{};D3D_FEATURE_LEVEL fl[]={D3D_FEATURE_LEVEL_11_0};
    HRESULT hr11=D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,fl,1,D3D11_SDK_VERSION,&d11,&got,nullptr);
    o<<L"D3D11 FL11.0 hardware probe: "<<(SUCCEEDED(hr11)?L"PASS":L"FAIL")<<L" (0x"<<std::hex<<static_cast<unsigned long>(hr11)<<std::dec<<L")\n";
    d11.Reset();
    ResourceStats benchmarkStats;TraceScope trace(benchmarkStats);
    try {
        ComPtr<ID3D12Device> d;
        check(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d)),"D3D12CreateDevice FL11.0");
        o<<L"D3D12 FL11.0 device: PASS\n";
        ComPtr<IDXGIFactory4> factory;ComPtr<IDXGIAdapter1> adapter;DXGI_ADAPTER_DESC1 desc{};
        if(SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))&&SUCCEEDED(factory->EnumAdapterByLuid(d->GetAdapterLuid(),IID_PPV_ARGS(&adapter)))&&SUCCEEDED(adapter->GetDesc1(&desc))){
            o<<L"DXGI adapter: "<<desc.Description<<L"; vendor 0x"<<std::hex<<desc.VendorId<<std::dec<<L"\n";
            if(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE){o<<L"Software adapter detected; skipping GPU benchmarks.\n";return o.str();}
        }else o<<L"DXGI adapter identity unavailable; hardware identity unconfirmed.\n";
        D3D12_FEATURE_DATA_SHADER_MODEL sm{D3D_SHADER_MODEL_6_0};
        HRESULT smhr=d->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL,&sm,sizeof(sm));
        o<<L"Shader model 6.0 probe: "<<(SUCCEEDED(smhr)&&sm.HighestShaderModel>=D3D_SHADER_MODEL_6_0?L"supported":L"not confirmed")<<L"; benchmarks use cs_5_1\n";
        D3D12_FEATURE_DATA_D3D12_OPTIONS4 opt4{};
        HRESULT fp16hr=d->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS4,&opt4,sizeof(opt4));
        o<<L"Native 16-bit shader ops: "<<(SUCCEEDED(fp16hr)?(opt4.Native16BitShaderOpsSupported?L"reported supported":L"reported unavailable"):L"not confirmed")<<L" (no FP16 throughput test)\n";
        Engine e(d);
        // Preserve the v0.1.0 size first, then explore smaller and larger workloads.
        for(unsigned n:{512u,256u,1024u}){
        auto m=matrices(n);auto ref=multiply(m,1);
        auto r=e.run(matmul,m.a,m.b,ref,n,(n+15)/16,(n+15)/16);
        o<<L"GPU FP32 GEMM "<<n<<L": "<<(r.valid?L"PASS":L"FAIL")<<L"; submit+wait "<<r.wall*1000<<L" ms";
        if(r.valid)o<<L"; "<<2.0*n*n*n/r.wall/1e9<<L" wall GFLOP/s";
        if(r.timestamps&&r.valid)o<<L"; GPU timestamp "<<r.gpu*1000<<L" ms; "<<2.0*n*n*n/r.gpu/1e9<<L" GFLOP/s";else o<<L"; GPU rate not reported";
        o<<L"\n";
        }
        unsigned count=1u<<20;std::vector<float>a(count),b(count),ref2(count);
        for(unsigned i=0;i<count;++i){a[i]=float(i%251)/8.f;b[i]=float(i%117)/8.f;ref2[i]=a[i]+b[i];}
        auto v=e.run(add,a,b,ref2,count,(count+255)/256,1);
        o<<L"GPU vector add (1M floats): "<<(v.valid?L"PASS":L"FAIL")<<L"; submit+wait "<<v.wall*1000<<L" ms";
        if(v.valid)o<<L"; "<<12.0*count/v.wall/1e9<<L" effective wall GB/s";
        if(v.timestamps&&v.valid)o<<L"; GPU timestamp "<<v.gpu*1000<<L" ms; "<<12.0*count/v.gpu/1e9<<L" effective GB/s";
        else o<<L"; GPU rate not reported";
        o<<L"\n";
    }catch(const std::exception& e){o<<L"GPU stage stopped: "<<widen(e.what())<<L"\n";}catch(...){o<<L"GPU stage stopped: unknown exception\n";}
    o<<L"\nAllocation trace (cumulative, not peak memory):\n"<<benchmarkStats.report();
    return o.str();
}
// Real-model classifier experiment: rectangular GEMV with existing packed SM6.4
// shader. Each invocation is one submission with full readback, not a timestamp.
tiny::GpuRun tiny::residentClassifier(const PackedMatrix& m,const Bytes& shader,const std::function<bool()>& appGuard){
    if(m.bits!=4||m.cols!=288||m.rows!=32000||m.weights.size()!=size_t(m.rows)*m.stride()||shader.empty())
        throw std::invalid_argument("Classifier expects W4A8 32000x288 and SM6.4 shader");
    if(!appGuard())throw std::runtime_error("Classifier app guard");
    ComPtr<ID3D12Device> d;check(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d)),"Classifier D3D12 device");
    D3D12_FEATURE_DATA_SHADER_MODEL sm{D3D_SHADER_MODEL_6_4};
    if(FAILED(d->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL,&sm,sizeof(sm)))||sm.HighestShaderModel<D3D_SHADER_MODEL_6_4)
        throw std::runtime_error("Classifier SM6.4 unavailable");
    ComPtr<IDXGIFactory4> factory;ComPtr<IDXGIAdapter1> adapter;ComPtr<IDXGIAdapter3> budget;
    DXGI_ADAPTER_DESC1 desc{};
    check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)),"Classifier DXGI factory");
    check(factory->EnumAdapterByLuid(d->GetAdapterLuid(),IID_PPV_ARGS(&adapter)),"Classifier adapter");
    check(adapter->GetDesc1(&desc),"Classifier adapter desc");
    if(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)throw std::runtime_error("Software adapter refused");
    check(adapter.As(&budget),"Classifier memory budget");
    auto go=[budget,appGuard](){
        DXGI_QUERY_VIDEO_MEMORY_INFO info{};
        return appGuard()&&SUCCEEDED(budget->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&info))&&
            info.Budget>info.CurrentUsage&&info.Budget-info.CurrentUsage>=128ull*1048576;
    };
    if(!go())throw std::runtime_error("Classifier GPU budget guard");
    struct Session {
        Engine e;
        ComPtr<ID3D12Resource> weights,activation,output,readback;
        ComPtr<ID3D12PipelineState> pipeline;
        std::function<bool()> go;
        int cols,rows;
        Session(ComPtr<ID3D12Device> dev,const PackedMatrix& m,const Bytes& shader,const std::function<bool()>& guard)
          :e(dev),go(guard),cols(m.cols),rows(m.rows){
            const UINT64 wb=m.weights.size(),ob=UINT64(rows)*4;
            auto stage=e.buffer(wb,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
            weights=e.buffer(wb,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON);
            activation=e.buffer(cols,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
            output=e.buffer(ob,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
            readback=e.buffer(ob,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
            e.upload(stage.Get(),m.weights);
            D3D12_COMPUTE_PIPELINE_STATE_DESC ps{};ps.pRootSignature=e.root.Get();ps.CS={shader.data(),shader.size()};
            check(e.device->CreateComputePipelineState(&ps,IID_PPV_ARGS(&pipeline)),"Classifier pipeline");
            e.begin();e.list->CopyBufferRegion(weights.Get(),0,stage.Get(),0,wb);e.submit();
        }
        void run(const std::vector<int8_t>& x,std::vector<int32_t>& y){
            if(x.size()!=size_t(cols)||!go())throw std::runtime_error("Classifier input/budget guard");
            y.resize(rows);e.upload(activation.Get(),x);e.begin();
            // Buffers decay to COMMON between completed submissions; implicit read promotion for W.
            e.transition(output.Get(),D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            e.list->SetPipelineState(pipeline.Get());e.list->SetComputeRootSignature(e.root.Get());
            e.list->SetComputeRootShaderResourceView(0,activation->GetGPUVirtualAddress());
            e.list->SetComputeRootShaderResourceView(1,weights->GetGPUVirtualAddress());
            e.list->SetComputeRootUnorderedAccessView(2,output->GetGPUVirtualAddress());
            e.list->SetComputeRoot32BitConstant(3,UINT(cols),0);
            e.list->Dispatch(UINT(rows),1,1);
            e.transition(output.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE);
            e.list->CopyBufferRegion(readback.Get(),0,output.Get(),0,UINT64(rows)*4);
            e.submit();e.read(readback.Get(),y.data(),y.size());
        }
    };
    auto session=std::make_shared<Session>(d,m,shader,go);
    return [session](const std::vector<int8_t>& x,std::vector<int32_t>& y){session->run(x,y);};
}

tiny::TopRun tiny::residentClassifierTop(const PackedMatrix& m,const Bytes& shader,const std::function<bool()>& appGuard){
    if(m.bits!=4||m.group!=0||m.scales.size()!=32000||m.cols!=288||m.rows!=32000||m.weights.size()!=size_t(m.rows)*m.stride()||shader.empty())
        throw std::invalid_argument("Classifier expects W4A8 32000x288 and SM6.4 shader");
    if(!appGuard())throw std::runtime_error("Classifier app guard");
    ComPtr<ID3D12Device> d;check(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d)),"Classifier D3D12 device");
    D3D12_FEATURE_DATA_SHADER_MODEL sm{D3D_SHADER_MODEL_6_4};
    if(FAILED(d->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL,&sm,sizeof(sm)))||sm.HighestShaderModel<D3D_SHADER_MODEL_6_4)
        throw std::runtime_error("Classifier SM6.4 unavailable");
    ComPtr<IDXGIFactory4> factory;ComPtr<IDXGIAdapter1> adapter;ComPtr<IDXGIAdapter3> budget;
    DXGI_ADAPTER_DESC1 desc{};
    check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)),"Classifier DXGI factory");
    check(factory->EnumAdapterByLuid(d->GetAdapterLuid(),IID_PPV_ARGS(&adapter)),"Classifier adapter");
    check(adapter->GetDesc1(&desc),"Classifier adapter desc");
    if(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)throw std::runtime_error("Software adapter refused");
    check(adapter.As(&budget),"Classifier memory budget");
    auto go=[budget,appGuard](){
        DXGI_QUERY_VIDEO_MEMORY_INFO info{};
        return appGuard()&&SUCCEEDED(budget->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&info))&&
            info.Budget>info.CurrentUsage&&info.Budget-info.CurrentUsage>=128ull*1048576;
    };
    if(!go())throw std::runtime_error("Classifier GPU budget guard");
    struct Session {
        Engine e;
        ComPtr<ID3D12Resource> weights,activation,output,readback;
        ComPtr<ID3D12PipelineState> pipeline;
        std::function<bool()> go;
        int cols,rows;
        Session(ComPtr<ID3D12Device> dev,const PackedMatrix& m,const Bytes& shader,const std::function<bool()>& guard)
          :e(dev),go(guard),cols(m.cols),rows(m.rows){
            std::vector<uint8_t> combined=m.weights;
            const auto* scales=reinterpret_cast<const uint8_t*>(m.scales.data());
            combined.insert(combined.end(),scales,scales+m.scales.size()*4);
            const UINT64 wb=combined.size(),ob=UINT64(rows/16)*8;
            auto stage=e.buffer(wb,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
            weights=e.buffer(wb,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON);
            activation=e.buffer(cols+4,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
            output=e.buffer(ob,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
            readback=e.buffer(ob,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
            e.upload(stage.Get(),combined);
            D3D12_COMPUTE_PIPELINE_STATE_DESC ps{};ps.pRootSignature=e.root.Get();ps.CS={shader.data(),shader.size()};
            check(e.device->CreateComputePipelineState(&ps,IID_PPV_ARGS(&pipeline)),"Classifier pipeline");
            e.begin();e.list->CopyBufferRegion(weights.Get(),0,stage.Get(),0,wb);e.submit();
        }
        int run(const std::vector<int8_t>& x,float xs){
            if(x.size()!=size_t(cols)||!go())throw std::runtime_error("Classifier input/budget guard");
            std::vector<uint8_t> packed(cols+4);
            std::memcpy(packed.data(),x.data(),cols);
            std::memcpy(packed.data()+cols,&xs,4);
            e.upload(activation.Get(),packed);e.begin();
            // Buffers decay to COMMON between completed submissions; implicit read promotion for W.
            e.transition(output.Get(),D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            e.list->SetPipelineState(pipeline.Get());e.list->SetComputeRootSignature(e.root.Get());
            e.list->SetComputeRootShaderResourceView(0,activation->GetGPUVirtualAddress());
            e.list->SetComputeRootShaderResourceView(1,weights->GetGPUVirtualAddress());
            e.list->SetComputeRootUnorderedAccessView(2,output->GetGPUVirtualAddress());
            e.list->SetComputeRoot32BitConstant(3,UINT(cols),0);
            e.list->Dispatch(UINT(rows/16),1,1);
            e.transition(output.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE);
            e.list->CopyBufferRegion(readback.Get(),0,output.Get(),0,UINT64(rows/16)*8);
            e.submit();
            std::vector<uint32_t> pairs(size_t(rows/16)*2);e.read(readback.Get(),pairs.data(),pairs.size());
            float best=0;uint32_t id=0;bool first=true;
            for(size_t i=0;i<pairs.size();i+=2){
                float score;std::memcpy(&score,&pairs[i],4);uint32_t row=pairs[i+1];
                if(!std::isfinite(score)||row>=uint32_t(rows)||row/16!=i/2)throw std::runtime_error("Invalid classifier maximum");
                if(first||score>best||(score==best&&row<id)){first=false;best=score;id=row;}
            }
            return int(id);
        }
    };
    auto session=std::make_shared<Session>(d,m,shader,go);
    return [session](const std::vector<int8_t>& x,float xs){return session->run(x,xs);};
}

tiny::GroupTopRun tiny::residentClassifierReduced(const PackedMatrix& m,const Bytes& shader,const Bytes& reduction,const std::function<bool()>& appGuard){
    if(m.bits!=4||(m.group!=0&&m.group!=32)||m.scales.size()!=size_t(32000)*m.groups()||m.cols!=288||m.rows!=32000||m.weights.size()!=size_t(m.rows)*m.stride()||shader.empty()||reduction.empty())
        throw std::invalid_argument("Classifier expects W4A8 32000x288 and SM6.4 shader");
    if(!appGuard())throw std::runtime_error("Classifier app guard");
    ComPtr<ID3D12Device> d;check(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d)),"Classifier D3D12 device");
    D3D12_FEATURE_DATA_SHADER_MODEL sm{D3D_SHADER_MODEL_6_4};
    if(FAILED(d->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL,&sm,sizeof(sm)))||sm.HighestShaderModel<D3D_SHADER_MODEL_6_4)
        throw std::runtime_error("Classifier SM6.4 unavailable");
    ComPtr<IDXGIFactory4> factory;ComPtr<IDXGIAdapter1> adapter;ComPtr<IDXGIAdapter3> budget;
    DXGI_ADAPTER_DESC1 desc{};
    check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)),"Classifier DXGI factory");
    check(factory->EnumAdapterByLuid(d->GetAdapterLuid(),IID_PPV_ARGS(&adapter)),"Classifier adapter");
    check(adapter->GetDesc1(&desc),"Classifier adapter desc");
    if(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)throw std::runtime_error("Software adapter refused");
    check(adapter.As(&budget),"Classifier memory budget");
    auto go=[budget,appGuard](){
        DXGI_QUERY_VIDEO_MEMORY_INFO info{};
        return appGuard()&&SUCCEEDED(budget->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&info))&&
            info.Budget>info.CurrentUsage&&info.Budget-info.CurrentUsage>=128ull*1048576;
    };
    if(!go())throw std::runtime_error("Classifier GPU budget guard");
    struct Session {
        Engine e;
        ComPtr<ID3D12Resource> weights,activation,output,finalOutput,readback;
        ComPtr<ID3D12PipelineState> pipeline,reducePipeline;
        std::function<bool()> go;
        int cols,rows,groups;
        Session(ComPtr<ID3D12Device> dev,const PackedMatrix& m,const Bytes& shader,const Bytes& reduction,const std::function<bool()>& guard)
          :e(dev),go(guard),cols(m.cols),rows(m.rows),groups(m.groups()){
            std::vector<uint8_t> combined=m.weights;
            const auto* scales=reinterpret_cast<const uint8_t*>(m.scales.data());
            combined.insert(combined.end(),scales,scales+m.scales.size()*4);
            const UINT64 wb=combined.size(),ob=UINT64(rows/16)*8;
            auto stage=e.buffer(wb,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
            weights=e.buffer(wb,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON);
            activation=e.buffer(cols+4*groups,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
            output=e.buffer(ob,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
            finalOutput=e.buffer(8,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
            readback=e.buffer(8,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
            e.upload(stage.Get(),combined);
            D3D12_COMPUTE_PIPELINE_STATE_DESC ps{};ps.pRootSignature=e.root.Get();ps.CS={shader.data(),shader.size()};
            check(e.device->CreateComputePipelineState(&ps,IID_PPV_ARGS(&pipeline)),"Classifier pipeline");
            ps.CS={reduction.data(),reduction.size()};
            check(e.device->CreateComputePipelineState(&ps,IID_PPV_ARGS(&reducePipeline)),"Classifier reduction pipeline");
            e.begin();e.list->CopyBufferRegion(weights.Get(),0,stage.Get(),0,wb);e.submit();
        }
        int run(const std::vector<int8_t>& x,const std::vector<float>& xs){
            if(x.size()!=size_t(cols)||xs.size()!=size_t(groups)||!go())throw std::runtime_error("Classifier input/budget guard");
            std::vector<uint8_t> packed(cols+4*groups);
            std::memcpy(packed.data(),x.data(),cols);
            std::memcpy(packed.data()+cols,xs.data(),4*groups);
            e.upload(activation.Get(),packed);e.begin();
            // Buffers decay to COMMON between completed submissions; implicit read promotion for W.
            e.transition(output.Get(),D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            e.list->SetPipelineState(pipeline.Get());e.list->SetComputeRootSignature(e.root.Get());
            e.list->SetComputeRootShaderResourceView(0,activation->GetGPUVirtualAddress());
            e.list->SetComputeRootShaderResourceView(1,weights->GetGPUVirtualAddress());
            e.list->SetComputeRootUnorderedAccessView(2,output->GetGPUVirtualAddress());
            e.list->SetComputeRoot32BitConstant(3,UINT(cols),0);
            e.list->Dispatch(UINT(rows/16),1,1);
            e.transition(output.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            e.transition(finalOutput.Get(),D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            e.list->SetPipelineState(reducePipeline.Get());
            e.list->SetComputeRootShaderResourceView(0,output->GetGPUVirtualAddress());
            e.list->SetComputeRootUnorderedAccessView(2,finalOutput->GetGPUVirtualAddress());
            e.list->SetComputeRoot32BitConstant(3,UINT(rows/16),0);
            e.list->Dispatch(1,1,1);
            e.transition(finalOutput.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE);
            e.list->CopyBufferRegion(readback.Get(),0,finalOutput.Get(),0,8);
            e.submit();
            uint32_t pairs[2];e.read(readback.Get(),pairs,2);
            float score;std::memcpy(&score,&pairs[0],4);uint32_t id=pairs[1];
            if(!std::isfinite(score)||id>=uint32_t(rows))throw std::runtime_error("Invalid reduced classifier maximum");
            return int(id);
        }
    };
    auto session=std::make_shared<Session>(d,m,shader,reduction,go);
    return [session](const std::vector<int8_t>& x,const std::vector<float>& xs){return session->run(x,xs);};
}

uint64_t tiny::dynamicGpuBudget(){
    ComPtr<ID3D12Device> d;ComPtr<IDXGIFactory4> f;ComPtr<IDXGIAdapter3> adapter;
    if(FAILED(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d)))||
       FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&f)))||
       FAILED(f->EnumAdapterByLuid(d->GetAdapterLuid(),IID_PPV_ARGS(&adapter))))return 0;
    DXGI_QUERY_VIDEO_MEMORY_INFO info{};
    if(FAILED(adapter->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&info))||info.Budget<=info.CurrentUsage)return 0;
    uint64_t free=info.Budget-info.CurrentUsage;
    // Leave room for transient uploads, GPU runtime and other processes.
    return free>256ull*1048576?std::min<uint64_t>(1536ull*1048576,free-256ull*1048576):0;
}
tiny::DynamicRun tiny::dynamicGpuBank(const std::map<size_t,PackedMatrix>& bank,const std::vector<size_t>& selected,size_t cls,const Bytes& shader,const Bytes& reduction,const std::function<bool()>& appGuard,DynamicBatch* batchOut,uint64_t cap,const Bytes& ffnShader,DynamicFfn* ffnOut){
    if(shader.empty()||reduction.empty()||selected.empty()||!appGuard())throw std::runtime_error("Dynamic GPU unavailable");
    ComPtr<ID3D12Device> d;check(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d)),"Dynamic D3D12 device");
    D3D12_FEATURE_DATA_SHADER_MODEL sm{D3D_SHADER_MODEL_6_4};
    if(FAILED(d->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL,&sm,sizeof(sm)))||sm.HighestShaderModel<D3D_SHADER_MODEL_6_4)
        throw std::runtime_error("Dynamic GPU SM6.4 unavailable");
    ComPtr<IDXGIFactory4> factory;ComPtr<IDXGIAdapter1> adapter;ComPtr<IDXGIAdapter3> budget;
    DXGI_ADAPTER_DESC1 desc{};
    check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)),"Dynamic DXGI factory");
    check(factory->EnumAdapterByLuid(d->GetAdapterLuid(),IID_PPV_ARGS(&adapter)),"Dynamic adapter");
    check(adapter->GetDesc1(&desc),"Dynamic adapter desc");
    if(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)throw std::runtime_error("Software adapter refused");
    check(adapter.As(&budget),"Dynamic memory budget");
    auto go=[budget,appGuard](){
        DXGI_QUERY_VIDEO_MEMORY_INFO info{};
        return appGuard()&&SUCCEEDED(budget->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&info))&&
            info.Budget>info.CurrentUsage&&info.Budget-info.CurrentUsage>=128ull*1048576;
    };
    struct Session {
        Engine e;std::function<bool()> go;size_t cls;
        struct Entry {ComPtr<ID3D12Resource> weights;int rows,cols;};
        std::map<size_t,Entry> entries;
        ComPtr<ID3D12Resource> activation,output,finalOutput,readback,gateOutput,upOutput,packedFfn;
        ComPtr<ID3D12PipelineState> pipeline,reducePipeline,ffnPipeline;
        UINT64 activationStride=0;UINT64 readbackCapacity=0;
        Session(ComPtr<ID3D12Device> dev,const std::map<size_t,PackedMatrix>& bank,const std::vector<size_t>& selected,size_t classifier,const Bytes& shader,const Bytes& reduction,const std::function<bool()>& guard,uint64_t cap,const Bytes& ffnShader):e(dev),go(guard),cls(classifier){
            int maxRows=0,maxCols=0;uint64_t total=0;
            for(size_t key:selected){
                const auto& m=bank.at(key);
                if(m.bits!=4||m.group!=32||m.cols<=0||m.cols%32||m.rows<=0||m.rows>32000||
                    m.weights.size()!=size_t(m.rows)*m.stride()||m.scales.size()!=size_t(m.rows)*m.groups())
                    throw std::runtime_error("Invalid dynamic matrix");
                maxRows=std::max(maxRows,m.rows);maxCols=std::max(maxCols,m.cols);
                total+=(uint64_t(m.weights.size())+m.scales.size()*4+65535)&~uint64_t(65535);
            }
            if(total>cap)throw std::runtime_error("GPU resident weights exceed measured cap");
            D3D12_COMPUTE_PIPELINE_STATE_DESC ps{};ps.pRootSignature=e.root.Get();ps.CS={shader.data(),shader.size()};
            check(e.device->CreateComputePipelineState(&ps,IID_PPV_ARGS(&pipeline)),"Dynamic pipeline");
            ps.CS={reduction.data(),reduction.size()};check(e.device->CreateComputePipelineState(&ps,IID_PPV_ARGS(&reducePipeline)),"Dynamic reduce pipeline");
            activationStride=(8+maxCols+4*(maxCols/32)+255)&~UINT64(255);
            activation=e.buffer(3*activationStride,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
            output=e.buffer(UINT64(maxRows)*4+8,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
            finalOutput=e.buffer(8,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
            readbackCapacity=3*(UINT64(maxRows)*4+8);
            readback=e.buffer(readbackCapacity,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
            if(!ffnShader.empty()){
                ps.CS={ffnShader.data(),ffnShader.size()};check(e.device->CreateComputePipelineState(&ps,IID_PPV_ARGS(&ffnPipeline)),"Fused FFN pack pipeline");
                gateOutput=e.buffer(UINT64(maxRows)*4,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
                upOutput=e.buffer(UINT64(maxRows)*4,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
                packedFfn=e.buffer(activationStride,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
            }
            for(size_t key:selected){
                if(!go())throw std::runtime_error("Dynamic upload budget guard");
                const auto& m=bank.at(key);const UINT64 bytes=m.weights.size()+m.scales.size()*4;
                auto stage=e.buffer(bytes,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
                Entry entry;entry.rows=m.rows;entry.cols=m.cols;entry.weights=e.buffer(bytes,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON);
                void* p=nullptr;D3D12_RANGE noRead{0,0};check(stage->Map(0,&noRead,&p),"Dynamic upload map");
                std::memcpy(p,m.weights.data(),m.weights.size());std::memcpy(static_cast<uint8_t*>(p)+m.weights.size(),m.scales.data(),m.scales.size()*4);
                D3D12_RANGE written{0,size_t(bytes)};stage->Unmap(0,&written);
                e.begin();e.list->CopyBufferRegion(entry.weights.Get(),0,stage.Get(),0,bytes);e.submit();
                entries.emplace(key,std::move(entry));
            }
        }
        void batch(const std::vector<Projection>& projections,const std::vector<int8_t>& x,const std::vector<float>& scales){
            if(!go()||projections.empty()||projections.size()>3)throw std::runtime_error("Dynamic batch guard");
            std::vector<uint8_t> data(size_t(activationStride)*projections.size(),0);
            UINT64 total=0;
            for(size_t i=0;i<projections.size();++i){
                auto& p=projections[i];const auto& m=entries.at(p.offset);
                if(!p.out||p.rows!=m.rows||p.cols!=m.cols||x.size()!=size_t(m.cols)||scales.size()!=size_t(m.cols/32))throw std::runtime_error("Dynamic batch shape");
                auto dst=data.data()+size_t(activationStride)*i;uint32_t dims[2]={uint32_t(m.rows),uint32_t(m.cols)};
                std::memcpy(dst,dims,8);std::memcpy(dst+8,x.data(),x.size());std::memcpy(dst+8+x.size(),scales.data(),scales.size()*4);
                total+=UINT64(m.rows)*4;
            }
            if(total>readbackCapacity)throw std::runtime_error("Dynamic batch output cap");
            e.upload(activation.Get(),data);e.begin();
            e.list->SetPipelineState(pipeline.Get());e.list->SetComputeRootSignature(e.root.Get());
            UINT64 offset=0;
            for(size_t i=0;i<projections.size();++i){
                auto& p=projections[i];const auto& m=entries.at(p.offset);
                e.transition(output.Get(),D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                e.list->SetComputeRootShaderResourceView(0,activation->GetGPUVirtualAddress()+activationStride*i);
                e.list->SetComputeRootShaderResourceView(1,m.weights->GetGPUVirtualAddress());
                e.list->SetComputeRootUnorderedAccessView(2,output->GetGPUVirtualAddress());e.list->SetComputeRoot32BitConstant(3,0,0);
                e.list->Dispatch((m.rows+63)/64,1,1);
                e.transition(output.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE);
                e.list->CopyBufferRegion(readback.Get(),offset,output.Get(),0,UINT64(m.rows)*4);
                e.transition(output.Get(),D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_COMMON);
                offset+=UINT64(m.rows)*4;
            }
            e.submit();std::vector<float> results(size_t(total/4));e.read(readback.Get(),results.data(),results.size());
            size_t at=0;for(auto& p:projections){for(int j=0;j<p.rows;++j)if(!std::isfinite(results[at+j]))throw std::runtime_error("Nonfinite batch projection");std::copy_n(results.data()+at,p.rows,p.out);at+=p.rows;}
        }
        void fused(float* out,size_t gate,size_t up,size_t down,const std::vector<int8_t>& x,const std::vector<float>& scales){
            const auto& g=entries.at(gate);const auto& u=entries.at(up);const auto& w=entries.at(down);
            if(!go()||!ffnPipeline||!out||g.rows!=u.rows||g.cols!=u.cols||w.cols!=g.rows||w.rows!=g.cols||
               g.rows%32||x.size()!=size_t(g.cols)||scales.size()!=size_t(g.cols/32))throw std::runtime_error("Fused FFN shape/guard");
            std::vector<uint8_t> a(8+x.size()+scales.size()*4);uint32_t dims[2]={uint32_t(g.rows),uint32_t(g.cols)};
            std::memcpy(a.data(),dims,8);std::memcpy(a.data()+8,x.data(),x.size());std::memcpy(a.data()+8+x.size(),scales.data(),scales.size()*4);
            e.upload(activation.Get(),a);e.begin();
            e.list->SetComputeRootSignature(e.root.Get());e.list->SetPipelineState(pipeline.Get());
            auto gemv=[&](const Entry& entry,ID3D12Resource* input,ID3D12Resource* target){
                e.transition(target,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                e.list->SetComputeRootShaderResourceView(0,input->GetGPUVirtualAddress());
                e.list->SetComputeRootShaderResourceView(1,entry.weights->GetGPUVirtualAddress());
                e.list->SetComputeRootUnorderedAccessView(2,target->GetGPUVirtualAddress());e.list->SetComputeRoot32BitConstant(3,0,0);
                e.list->Dispatch((entry.rows+63)/64,1,1);
            };
            gemv(g,activation.Get(),gateOutput.Get());gemv(u,activation.Get(),upOutput.Get());
            e.transition(gateOutput.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            e.transition(upOutput.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            e.transition(packedFfn.Get(),D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            e.list->SetPipelineState(ffnPipeline.Get());
            e.list->SetComputeRootShaderResourceView(0,gateOutput->GetGPUVirtualAddress());
            e.list->SetComputeRootShaderResourceView(1,upOutput->GetGPUVirtualAddress());
            e.list->SetComputeRootUnorderedAccessView(2,packedFfn->GetGPUVirtualAddress());
            e.list->SetComputeRoot32BitConstant(3,UINT(g.rows)|(UINT(w.rows)<<16),0);
            e.list->Dispatch(g.rows/32,1,1);
            e.transition(packedFfn.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            e.list->SetPipelineState(pipeline.Get());gemv(w,packedFfn.Get(),output.Get());
            e.transition(output.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE);
            e.list->CopyBufferRegion(readback.Get(),0,output.Get(),0,UINT64(w.rows)*4);
            e.transition(output.Get(),D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_COMMON);
            e.transition(gateOutput.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COMMON);
            e.transition(upOutput.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COMMON);
            e.transition(packedFfn.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COMMON);
            e.submit();e.read(readback.Get(),out,w.rows);
            for(int i=0;i<w.rows;++i)if(!std::isfinite(out[i]))throw std::runtime_error("Nonfinite fused FFN");
        }
        int run(size_t key,const std::vector<int8_t>& x,const std::vector<float>& scales,float* out){
            const auto& m=entries.at(key);if(!go()||x.size()!=size_t(m.cols)||scales.size()!=size_t(m.cols/32)||(!out&&key!=cls))throw std::runtime_error("Dynamic input/budget guard");
            std::vector<uint8_t> a(8+x.size()+scales.size()*4);uint32_t dims[2]={uint32_t(m.rows),uint32_t(m.cols)};
            std::memcpy(a.data(),dims,8);std::memcpy(a.data()+8,x.data(),x.size());std::memcpy(a.data()+8+x.size(),scales.data(),scales.size()*4);
            e.upload(activation.Get(),a);e.begin();
            e.transition(output.Get(),D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            e.list->SetPipelineState(pipeline.Get());e.list->SetComputeRootSignature(e.root.Get());
            e.list->SetComputeRootShaderResourceView(0,activation->GetGPUVirtualAddress());e.list->SetComputeRootShaderResourceView(1,m.weights->GetGPUVirtualAddress());
            e.list->SetComputeRootUnorderedAccessView(2,output->GetGPUVirtualAddress());e.list->SetComputeRoot32BitConstant(3,out?0:1,0);
            UINT tiles=(m.rows+63)/64;e.list->Dispatch(tiles,1,1);
            if(out){
                e.transition(output.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE);
                e.list->CopyBufferRegion(readback.Get(),0,output.Get(),0,UINT64(m.rows)*4);e.submit();e.read(readback.Get(),out,m.rows);
                for(int j=0;j<m.rows;++j)if(!std::isfinite(out[j]))throw std::runtime_error("Nonfinite GPU projection");
                return -1;
            }
            e.transition(output.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            e.transition(finalOutput.Get(),D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            e.list->SetPipelineState(reducePipeline.Get());e.list->SetComputeRootShaderResourceView(0,output->GetGPUVirtualAddress());
            e.list->SetComputeRootUnorderedAccessView(2,finalOutput->GetGPUVirtualAddress());e.list->SetComputeRoot32BitConstant(3,tiles,0);
            e.list->Dispatch(1,1,1);e.transition(finalOutput.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE);
            e.list->CopyBufferRegion(readback.Get(),0,finalOutput.Get(),0,8);e.submit();
            uint32_t pair[2];e.read(readback.Get(),pair,2);float score;std::memcpy(&score,pair,4);
            if(!std::isfinite(score)||pair[1]>=uint32_t(m.rows))throw std::runtime_error("Invalid dynamic GPU top");
            return int(pair[1]);
        }
    };
    auto session=std::make_shared<Session>(d,bank,selected,cls,shader,reduction,go,cap,ffnShader);
    if(ffnOut&&!ffnShader.empty())*ffnOut=[session](float* y,size_t g,size_t u,size_t d,const std::vector<int8_t>& x,const std::vector<float>& s){session->fused(y,g,u,d,x,s);};
    if(batchOut)*batchOut=[session](const std::vector<Projection>& p,const std::vector<int8_t>& x,const std::vector<float>& s){session->batch(p,x,s);};
    return [session](size_t key,const std::vector<int8_t>& x,const std::vector<float>& s,float* out){return session->run(key,x,s,out);};
}

}

