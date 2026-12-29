#pragma once
#include <string>
#include <functional>
#include <cstdint>
namespace cg {
struct CpuFeatures {
    bool sse2, sse41, sse42, avx, avx2, fma, f16c, bmi1, bmi2;
    bool osxsave, ymmState;
};
// Only report AVX-family instructions as usable when XMM and YMM state
// is enabled by the OS. Missing CPUID leaves are supplied as zero.
inline CpuFeatures decodeCpu(uint32_t ecx1,uint32_t edx1,uint32_t ebx7,uint64_t xcr0){
    const bool osxsave=(ecx1&(1u<<27))!=0;
    const bool ymm=osxsave&&(xcr0&6)==6;
    const bool avx=ymm&&(ecx1&(1u<<28))!=0;
    return {(edx1&(1u<<26))!=0,(ecx1&(1u<<19))!=0,(ecx1&(1u<<20))!=0,
        avx,avx&&(ebx7&(1u<<5))!=0,avx&&(ecx1&(1u<<12))!=0,
        avx&&(ecx1&(1u<<29))!=0,(ebx7&(1u<<3))!=0,(ebx7&(1u<<8))!=0,osxsave,ymm};
}
std::wstring cpuSystemProfile();
std::wstring gpuSystemProfile(const std::function<bool()>& continueProbe,
    const std::function<std::wstring()>& appSnapshot);
}
