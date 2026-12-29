#include "resident_quant.h"
#include "quantized.h"
#include "core.h"
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <thread>
namespace cg {
namespace {
using Clock=std::chrono::steady_clock;
class WorkerPool {
    const Quantized& q;
    bool simd;
    std::vector<int32_t> result;
    std::vector<std::thread> workers;
    std::mutex mutex;
    std::condition_variable start,done;
    unsigned epoch=0,complete=0,count;
    bool stopping=false;
public:
    WorkerPool(const Quantized& q_,unsigned count_,bool simd_):q(q_),simd(simd_),result(q.n),count(count_){
        if(!count||count>8||count>q.n)throw std::invalid_argument("worker count");
        try{
            for(unsigned id=0;id<count;++id)workers.emplace_back([this,id](){
                unsigned seen=0;
                for(;;){
                    {std::unique_lock<std::mutex> l(mutex);start.wait(l,[&](){return stopping||epoch!=seen;});if(stopping)return;seen=epoch;}
                    for(unsigned r=q.n*id/count;r<q.n*(id+1)/count;++r)
                        result[r]=simd?quantDotAvx2(q,r):quantDotScalar(q,r);
                    {std::lock_guard<std::mutex> l(mutex);++complete;if(complete==count)done.notify_one();}
                }
            });
        }catch(...){stop();throw;}
    }
    WorkerPool(const WorkerPool&)=delete;
    WorkerPool& operator=(const WorkerPool&)=delete;
    ~WorkerPool(){stop();}
    void stop(){
        {std::lock_guard<std::mutex> l(mutex);stopping=true;}
        start.notify_all();for(auto& t:workers)if(t.joinable())t.join();
    }
    const std::vector<int32_t>& run(){
        std::unique_lock<std::mutex> l(mutex);complete=0;++epoch;start.notify_all();
        done.wait(l,[&](){return complete==count;});return result;
    }
};
}
ChainData makeChain(unsigned n,unsigned layers){
    if((n!=1024&&n!=4096)||!layers||layers>8)throw std::invalid_argument("chain shape");
    ChainData d;d.n=n;d.layers=layers;d.input.resize(n);d.weights.resize(d.layerBytes()*layers);
    uint32_t s=0x9ea17u;
    auto random=[&](){s^=s<<13;s^=s>>17;s^=s<<5;return s;};
    for(auto& x:d.input)x=int32_t(random()%255)-127;
    for(auto& b:d.weights){int a=int(random()%15)-7,c=int(random()%15)-7;b=uint8_t((a&15)|((c&15)<<4));}
    return d;
}
int32_t requantChain(int32_t sum,unsigned n){
    int32_t div=n==1024?128:256;
    int32_t v=sum>=0?(sum+div/2)/div:-((-sum+div/2)/div);
    return std::max(-127,std::min(127,int(v)));
}
std::vector<std::vector<int32_t>> referenceChain(const ChainData& d,unsigned layers){
    if((d.n!=1024&&d.n!=4096)||!layers||layers>d.layers||d.layers>8||d.weights.size()!=d.layerBytes()*d.layers||d.input.size()!=d.n)
        throw std::invalid_argument("reference chain shape");
    auto x=d.input;std::vector<std::vector<int32_t>> out;
    for(unsigned l=0;l<layers;++l){
        std::vector<int32_t> y(d.n);
        for(unsigned r=0;r<d.n;++r){
            auto p=d.weights.data()+l*d.layerBytes()+size_t(r)*d.n/2;
            int32_t acc=0;
            for(unsigned k=0;k<d.n;k+=2){
                unsigned b=p[k/2];int a=b&15u,c=b>>4;if(a>=8)a-=16;if(c>=8)c-=16;
                acc+=a*x[k]+c*x[k+1];
            }
            y[r]=requantChain(acc,d.n);
        }
        out.push_back(y);x=std::move(y);
    }
    return out;
}
std::wstring persistentCpuReport(const std::function<bool()>& go,bool simd){
    std::wostringstream o;o<<std::fixed<<std::setprecision(3);
    o<<L"CPU W4A8: identical integer GEMV, fresh threads vs persistent workers; preallocated result in pool.\n";
    for(unsigned n:{1024u,4096u}){
        if(!go()){o<<L"CPU budget/lifecycle stop\n";break;}
        std::vector<float>w,x;syntheticMatvec(n,w,x);auto q=quantize(n,w,x,4);
        auto reference=quantMatvec(q,1,false);
        for(unsigned count:{1u,4u,8u}){
            if(count>1&&count>std::thread::hardware_concurrency())continue;
            if(!go()){o<<L"CPU budget/lifecycle stop\n";return o.str();}
            auto start=Clock::now();
            WorkerPool pool(q,count,simd);
            if(pool.run()!=reference)throw std::runtime_error("Worker pool warmup mismatch");
            double startup=std::chrono::duration<double>(Clock::now()-start).count();
            std::vector<double> fresh,steady;
            for(unsigned i=0;i<6;++i)for(unsigned j=0;j<2;++j){
                if(!go()){o<<L"CPU budget/lifecycle stop\n";return o.str();}
                auto t=Clock::now();
                if((j+i)%2){
                    auto& y=pool.run();double sec=std::chrono::duration<double>(Clock::now()-t).count();
                    if(y!=reference)throw std::runtime_error("Persistent mismatch");if(i)steady.push_back(sec);
                }else {
                    auto y=quantMatvec(q,count,simd);double sec=std::chrono::duration<double>(Clock::now()-t).count();
                    if(y!=reference)throw std::runtime_error("Fresh mismatch");if(i)fresh.push_back(sec);
                }
            }
            double a=median(fresh),b=median(steady);if(a<=0||b<=0)throw std::runtime_error("CPU timer invalid");
            o<<L"N="<<n<<L"; workers "<<count<<L"; startup + first job "<<startup*1000<<L" ms; fresh "<<a*1000<<L" ms; persistent "<<b*1000<<L" ms; speedup "<<a/b<<L"x; persistent "<<2.0*n*n/1e9/b<<L" GOP/s; PASS\n";
        }
    }
    o<<L"Fresh 1 thread executes inline; persistent 1 uses a worker. Medians 5 after warm-up; excludes pool startup, quantization and dequantization. Different result allocation policy also contributes to measured difference.\n";
    return o.str();
}
}
