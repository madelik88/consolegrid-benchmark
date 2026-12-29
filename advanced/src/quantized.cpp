#include "quantized.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <thread>
#include <chrono>
#include <sstream>
#include <iomanip>
#include "core.h"
namespace cg {
namespace {
template<class F> void parallelRows(unsigned n,unsigned threads,F f){
    if(!threads)throw std::invalid_argument("threads");
    threads=std::min(n,threads);
    if(threads==1){f(0,n);return;}
    std::vector<std::thread> pool;
    try{for(unsigned i=0;i<threads;++i)pool.emplace_back(f,n*i/threads,n*(i+1)/threads);}
    catch(...){for(auto& t:pool)if(t.joinable())t.join();throw;}
    for(auto& t:pool)t.join();
}
int quant(float v,float s,int max){return std::max(-max,std::min(max,int(std::round(v/s))));}
float scale(const float* p,unsigned n,int max){
    float m=0;for(unsigned i=0;i<n;++i){if(!std::isfinite(p[i]))throw std::invalid_argument("nonfinite");m=std::max(m,std::abs(p[i]));}
    float s=m/max;return s>0?s:1;
}
}
Quantized quantize(unsigned n,const std::vector<float>& w,const std::vector<float>& x,unsigned bits){
    if(!n||n>4096||w.size()!=size_t(n)*n||x.size()!=n||(bits!=4&&bits!=8))throw std::invalid_argument("quant shape");
    Quantized q;q.n=n;q.bits=bits;q.xScale=scale(x.data(),n,127);q.x.resize(n);q.scales.resize(n);q.weights.resize(n*q.stride());
    for(unsigned k=0;k<n;++k)q.x[k]=int8_t(quant(x[k],q.xScale,127));
    const int max=bits==4?7:127;
    for(unsigned r=0;r<n;++r){
        auto row=w.data()+size_t(r)*n;auto out=q.weights.data()+r*q.stride();
        q.scales[r]=scale(row,n,max);
        for(unsigned k=0;k<n;++k){int v=quant(row[k],q.scales[r],max);
            if(bits==8)out[k]=uint8_t(v);else out[k/2]|=uint8_t((v&15)<<((k&1)*4));}
    }
    return q;
}
int32_t quantDotScalar(const Quantized& q,unsigned r){
    int32_t sum=0;auto w=q.weights.data()+r*q.stride();
    for(unsigned k=0;k<q.n;++k){
        int v=q.bits==8?int(w[k]):int((w[k/2]>>((k&1)*4))&15);
        const int half=q.bits==8?128:8;if(v>=half)v-=2*half;
        sum+=v*int(q.x[k]);
    }
    return sum;
}
std::vector<int32_t> quantMatvec(const Quantized& q,unsigned threads,bool avx){
    std::vector<int32_t> y(q.n);parallelRows(q.n,threads,[&](unsigned a,unsigned b){
        for(unsigned r=a;r<b;++r)y[r]=avx?quantDotAvx2(q,r):quantDotScalar(q,r);
    });return y;
}
std::vector<float> floatMatvec(const std::vector<float>& w,const std::vector<float>& x,unsigned n,unsigned threads,bool avx){
    std::vector<float> y(n);parallelRows(n,threads,[&](unsigned a,unsigned b){
        for(unsigned r=a;r<b;++r){const auto row=w.data()+size_t(r)*n;
            if(avx)y[r]=floatDotAvx2(row,x.data(),n);
            else {float s=0;for(unsigned k=0;k<n;++k)s+=row[k]*x[k];y[r]=s;}
        }
    });return y;
}
void syntheticMatvec(unsigned n,std::vector<float>& w,std::vector<float>& x){
    uint32_t s=0x613985u;
    auto next=[&](){s=s*1664525u+1013904223u;return (float((s>>12)&65535u)-32768.f)/32768.f;};
    x.resize(n);w.resize(size_t(n)*n);for(auto& v:x)v=next();for(auto& v:w)v=next();
}
std::wstring quantizedReport(const std::function<bool()>& go,bool simd){
    std::wostringstream o;o<<std::fixed<<std::setprecision(3);
    o<<L"CPU decode-like GEMV: FP32 vs W8A8 vs W4A8; symmetric per-row scale, integer accumulation. Synthetic data only.\n";
    if(!simd){o<<L"AVX2/FMA unavailable; scalar fallback.\n";}
    for(unsigned n:{1024u,4096u}){
        if(!go()){o<<L"Stopped by budget/lifecycle.\n";break;}
        std::vector<float> w,x;syntheticMatvec(n,w,x);
        auto ref=floatMatvec(w,x,n,1,false);
        auto q8=quantize(n,w,x,8),q4=quantize(n,w,x,4);
        auto r8=quantMatvec(q8,1,false),r4=quantMatvec(q4,1,false);
        o<<L"N="<<n<<L"; FP32 weights "<<w.size()*sizeof(float)/1048576.0<<L" MiB; Q8 incl scales "<<(q8.weights.size()+q8.scales.size()*4)/1048576.0<<L" MiB; Q4 incl scales "<<(q4.weights.size()+q4.scales.size()*4)/1048576.0<<L" MiB\n";
        for(auto q:{&q8,&q4}){
            const auto& r=q->bits==8?r8:r4;double err=0,norm=0,maxErr=0;
            for(unsigned i=0;i<n;++i){double approx=double(r[i])*q->xScale*q->scales[i];double e=approx-ref[i];err+=e*e;norm+=double(ref[i])*ref[i];maxErr=std::max(maxErr,std::abs(e));}
            o<<L"W"<<q->bits<<L"A8 approximation relative L2 error "<<(norm?100*std::sqrt(err/norm):0)<<L"%; max absolute error "<<maxErr<<L"\n";
        }
        for(unsigned t:{1u,4u,8u}){
            if(t>1&&t>std::thread::hardware_concurrency())continue;
            std::vector<double> times[3];
            for(unsigned round=0;round<4;++round)for(unsigned j=0;j<3;++j){
                if(!go()){o<<L"Stopped by budget/lifecycle.\n";return o.str();}
                unsigned mode=(j+round)%3;
                auto start=std::chrono::steady_clock::now();
                if(mode==0){
                    auto y=floatMatvec(w,x,n,t,simd);
                    auto sec=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
                    for(unsigned i=0;i<n;++i)if(std::abs(y[i]-ref[i])>0.005f+0.0001f*std::abs(ref[i])){o<<L"FP32 mismatch; stopped\n";return o.str();}
                    if(round)times[mode].push_back(sec);
                }else{
                    auto y=quantMatvec(mode==1?q8:q4,t,simd);
                    auto sec=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
                    if(y!=(mode==1?r8:r4)){o<<L"Integer mismatch; stopped\n";return o.str();}
                    if(round)times[mode].push_back(sec);
                }
            }
            double a=median(times[0]),b=median(times[1]),c=median(times[2]);
            if(a<=0||b<=0||c<=0){o<<L"Invalid timer\n";return o.str();}
            double ops=2.0*n*n/1e9;
            o<<L"Threads "<<t<<L"; FP32 "<<a*1000<<L" ms ("<<ops/a<<L" GFLOP/s); W8A8 "<<b*1000<<L" ms ("<<ops/b<<L" GOP/s, "<<a/b<<L"x); W4A8 "<<c*1000<<L" ms ("<<ops/c<<L" GOP/s, "<<a/c<<L"x); integer exact PASS, FP32 tolerance PASS\n";
        }
    }
    o<<L"Median of 3 after warm-up. Includes output allocation and thread creation; excludes quantization/dequantization. GOP/s counts integer multiply+add, not FP32 FLOPS or tokens/s.\n";
    return o.str();
}
}
