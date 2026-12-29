#include "core.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <numeric>
#include <sstream>
#include <iomanip>
#include <thread>
#include <stdexcept>
#include <cstdint>
namespace cg {
using Clock=std::chrono::steady_clock;
Matrices matrices(unsigned n) {
    if (!n || n>1024) throw std::invalid_argument("matrix size");
    Matrices m{n,std::vector<float>(size_t(n)*n),std::vector<float>(size_t(n)*n)};
    for(size_t i=0;i<m.a.size();++i) {
        m.a[i]=float(int((i*17+3)%19)-9)/8.f;
        m.b[i]=float(int((i*13+1)%17)-8)/8.f;
    }
    return m;
}
std::vector<float> multiply(const Matrices& m,unsigned threads) {
    const unsigned n=m.n;
    if (!n || m.a.size()!=size_t(n)*n || m.b.size()!=size_t(n)*n || !threads) throw std::invalid_argument("matrix dimensions");
    threads=std::min(n,threads);
    std::vector<float> bt(size_t(n)*n),c(size_t(n)*n);
    for(unsigned i=0;i<n;++i) for(unsigned j=0;j<n;++j) bt[size_t(j)*n+i]=m.b[size_t(i)*n+j];
    auto work=[&](unsigned begin,unsigned end){
        for(unsigned i=begin;i<end;++i) for(unsigned j=0;j<n;++j){
            float s=0; for(unsigned k=0;k<n;++k) s+=m.a[size_t(i)*n+k]*bt[size_t(j)*n+k];
            c[size_t(i)*n+j]=s;
        }
    };
    if(threads==1) work(0,n);
    else {
        std::vector<std::thread> workers;
        try { for(unsigned t=0;t<threads;++t) workers.emplace_back(work,n*t/threads,n*(t+1)/threads); }
        catch(...) { for(auto& t:workers) if(t.joinable()) t.join(); throw; }
        for(auto& t:workers) t.join();
    }
    return c;
}
double median(std::vector<double> s){
    if(s.empty()) throw std::invalid_argument("samples");
    std::sort(s.begin(),s.end()); size_t n=s.size();
    return n%2?s[n/2]:(s[n/2-1]+s[n/2])/2;
}
bool equal(const std::vector<float>& a,const std::vector<float>& b,float tol){
    if(a.size()!=b.size())return false;
    for(size_t i=0;i<a.size();++i) if(!std::isfinite(a[i])||!std::isfinite(b[i])||std::abs(a[i]-b[i])>tol) return false;
    return true;
}
CpuResult cpu(unsigned n,unsigned threads){
    auto m=matrices(n); auto ref=multiply(m,1);
    std::vector<double> times; double sum=0;
    for(int r=0;r<3;++r){
        auto t=Clock::now(); auto out=multiply(m,threads);
        times.push_back(std::chrono::duration<double>(Clock::now()-t).count());
        if(!equal(out,ref))throw std::runtime_error("CPU result mismatch");
        sum=std::accumulate(out.begin(),out.end(),0.0);
    }
    auto s=median(times); return {n,threads,s,2.0*n*n*n/s/1e9,sum};
}
#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((noinline))
#endif
static void copyBytes(void* dst,const void* src,size_t n){std::memcpy(dst,src,n);}
MemoryResult memory(unsigned mib){
    if(!mib||mib>64)throw std::invalid_argument("memory size");
    size_t bytes=size_t(mib)*1024*1024;
    std::vector<uint8_t>a(bytes,0x33),b(bytes,0);
    copyBytes(b.data(),a.data(),bytes);
    std::vector<double> times; unsigned checksum=0;
    for(unsigned r=0;r<7;++r){
        a[r]=uint8_t(r+1);
        auto t=Clock::now(); copyBytes(b.data(),a.data(),bytes);
        times.push_back(std::chrono::duration<double>(Clock::now()-t).count());
        checksum+=b[r];
    }
    if(a!=b||checksum!=28)throw std::runtime_error("memory copy mismatch");
    double s=median(times); return {mib,s,2.0*bytes/s/1e9,checksum};
}
std::wstring cpuReport(){
    std::wostringstream o; o<<std::fixed<<std::setprecision(3);
    auto hc=std::thread::hardware_concurrency();
    o<<L"CPU concurrency hint: "<<hc<<L" (not exclusive cores)\n";
    for(unsigned t:{1u,2u,4u,8u}){
        if(t==8 && hc<8){o<<L"CPU FP32 GEMM 512, 8 threads: SKIP (concurrency hint below 8)\n";continue;}
        auto r=cpu(512,t);
        o<<L"CPU FP32 GEMM 512, "<<t<<L" thread(s): "<<r.gflops<<L" GFLOP/s; "<<r.seconds*1000<<L" ms; checksum "<<r.checksum<<L"; PASS\n";
    }
    return o.str();
}
}
