#include "performance.h"
#include "system_profile.h"
#include <intrin.h>
#include <chrono>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <thread>
#include <stdexcept>
#include <numeric>
namespace cg {
bool avx2Available(){
    int r[4]{};__cpuid(r,0);if(r[0]<7)return false;
    __cpuid(r,1);uint32_t ecx=r[2],edx=r[3];
    if(!(ecx&(1u<<27)))return false;
    auto xcr=_xgetbv(0);__cpuidex(r,7,0);
    auto f=decodeCpu(ecx,edx,uint32_t(r[1]),xcr);
    return f.avx2&&f.fma;
}
std::wstring cpuPerformanceReport(const std::function<bool()>& go){
    std::wostringstream o;o<<std::fixed<<std::setprecision(3);
    o<<L"--- CPU FP32 GEMM, original vs AVX2/FMA ---\n";
    if(!avx2Available()){o<<L"AVX2/FMA unavailable with current OS state; skipped.\n";return o.str();}
    if(!go()){o<<L"Stopped before CPU tests.\n";return o.str();}
    auto m=matrices(512);
    auto ref=multiply(m,1);
    auto hc=std::thread::hardware_concurrency();
    for(unsigned t:{1u,4u,8u}){
        if(t>1&&t>hc){o<<L"Threads "<<t<<L": skipped (concurrency hint).\n";continue;}
        std::vector<double> base,simd;
        // Interleave order to reduce thermal/order bias; one warm-up then 3 samples.
        for(unsigned r=0;r<4;++r){
            for(unsigned k=0;k<2;++k){
                if(!go()){o<<L"Stopped by budget/lifecycle.\n";return o.str();}
                bool fast=(k+r)%2!=0;
                auto start=std::chrono::steady_clock::now();
                auto out=fast?multiplyAvx2(m,t):multiply(m,t);
                auto secs=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
                if(!equal(out,ref)){o<<L"FAIL: CPU result mismatch, threads "<<t<<L"\n";return o.str();}
                if(r)(fast?simd:base).push_back(secs);
            }
        }
        auto b=median(base),a=median(simd);
        if(b<=0||a<=0){o<<L"Invalid timer.\n";return o.str();}
        constexpr double ops=2.0*512*512*512/1e9;
        o<<L"512 x 512; threads "<<t<<L"; baseline "<<ops/b<<L" GFLOP/s ("<<b*1000
         <<L" ms); AVX2/FMA "<<ops/a<<L" GFLOP/s ("<<a*1000<<L" ms); speedup "
         <<b/a<<L"x; all output elements PASS; median 3\n";
    }
    o<<L"Wall time includes output allocation, baseline transpose and thread creation; not a pure SIMD instruction comparison.\n";
    return o.str();
}
}
