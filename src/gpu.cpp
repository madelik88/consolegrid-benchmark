#include "gpu.h"
#include "core.h"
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
void check(HRESULT hr,const char* op){
    if(FAILED(hr)){std::ostringstream s;s<<op<<" HRESULT=0x"<<std::hex<<static_cast<unsigned long>(hr);throw std::runtime_error(s.str());}
}
std::wstring widen(const char* x){std::string s(x);return std::wstring(s.begin(),s.end());}
struct Event { HANDLE h=CreateEventEx(nullptr,nullptr,0,EVENT_MODIFY_STATE|SYNCHRONIZE); ~Event(){if(h)CloseHandle(h);} };
struct Engine {
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> list;
    ComPtr<ID3D12Fence> fence;
    ComPtr<ID3D12RootSignature> root;
    Event event;
    UINT64 ticket=0;
    Engine(ComPtr<ID3D12Device> d):device(d){
        if(!event.h)throw std::runtime_error("CreateEventEx");
        D3D12_COMMAND_QUEUE_DESC q{};q.Type=D3D12_COMMAND_LIST_TYPE_DIRECT;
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
        check(device->CreateCommittedResource(&h,D3D12_HEAP_FLAG_NONE,&d,state,nullptr,IID_PPV_ARGS(&r)),"CreateCommittedResource");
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
        const std::function<void(const RemoteResult&)>& result,bool stories=false){
        const unsigned dim=stories?64u:128u, heads=stories?8u:4u;
        const UINT64 bytes=128ull*dim*4, weightBytes=(stories?45440ull:164096ull)*4*layers, scratchBytes=(stories?(62976ull+8192ull*layers):(114688ull+32768ull*layers))*4;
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
            if(!tokens||tokens>128||offset>=128||tokens+offset>128||(offset&&offset!=cached)||x.size()!=size_t(tokens)*dim)
                throw std::invalid_argument("Invalid stack cache append");
            for(float v:x)if(!std::isfinite(v)||std::abs(v)>(stories?100.0f:8.0f))throw std::invalid_argument("Invalid stack input");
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
                list->Dispatch(tokens,op==3?heads:1,1);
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

    struct Result { double wall=0,gpu=0; bool timestamps=false,valid=false; };
    Result run(const std::vector<uint8_t>& shader,const std::vector<float>& a,const std::vector<float>& b,const std::vector<float>& expected,unsigned n,unsigned gx,unsigned gy,std::vector<float>* remoteOut=nullptr){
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
        bool timestamps=!remoteOut&&SUCCEEDED(queue->GetTimestampFrequency(&freq))&&freq&&SUCCEEDED(device->CreateQueryHeap(&qd,IID_PPV_ARGS(&queries)));
        if(timestamps)ticks=buffer(16,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
        std::vector<double> wall,gpu;
        for(int iter=0;iter<(remoteOut?1:6);++iter){
            begin();list->SetPipelineState(pipeline.Get());list->SetComputeRootSignature(root.Get());
            list->SetComputeRootShaderResourceView(0,da->GetGPUVirtualAddress());list->SetComputeRootShaderResourceView(1,db->GetGPUVirtualAddress());
            list->SetComputeRootUnorderedAccessView(2,dc->GetGPUVirtualAddress());list->SetComputeRoot32BitConstant(3,n,0);
            if(timestamps)list->EndQuery(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0);
            list->Dispatch(gx,gy,1);uav(dc.Get());
            if(timestamps){list->EndQuery(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,1);list->ResolveQueryData(queries.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,2,ticks.Get(),0);}
            double seconds=submit();
            if(remoteOut||iter)wall.push_back(seconds);
            if(timestamps&&iter){UINT64 ts[2]{};read(ticks.Get(),ts,2);if(ts[1]>ts[0])gpu.push_back(double(ts[1]-ts[0])/double(freq));}
        }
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

void storiesSession(const std::vector<uint8_t>& shader,const std::vector<float>& weights,unsigned rounds,
    const std::function<void(double)>& ready,
    const std::function<void(unsigned&,unsigned&,std::vector<float>&)>& receive,
    const std::function<void(const RemoteResult&)>& result){
    if(shader.empty()||weights.size()!=45440ull*5||!rounds||rounds>32)throw std::invalid_argument("Stories session shape");
    for(float v:weights)if(!std::isfinite(v)||std::abs(v)>100.0f)throw std::invalid_argument("Stories invalid weight");
    Engine e(monteDevice());e.stack(shader,weights,5,rounds,ready,receive,result,true);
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

std::wstring gpuReport(const std::vector<uint8_t>& matmul,const std::vector<uint8_t>& add){
    std::wostringstream o;o<<std::fixed<<std::setprecision(3);
    ComPtr<ID3D11Device> d11;D3D_FEATURE_LEVEL got{};D3D_FEATURE_LEVEL fl[]={D3D_FEATURE_LEVEL_11_0};
    HRESULT hr11=D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,fl,1,D3D11_SDK_VERSION,&d11,&got,nullptr);
    o<<L"D3D11 FL11.0 hardware probe: "<<(SUCCEEDED(hr11)?L"PASS":L"FAIL")<<L" (0x"<<std::hex<<static_cast<unsigned long>(hr11)<<std::dec<<L")\n";
    d11.Reset();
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
    return o.str();
}
}

