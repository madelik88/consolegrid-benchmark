#include "system_profile.h"
#include <cassert>
#include <iostream>
int main(){
    using cg::decodeCpu;
    auto a=decodeCpu(0,0,0,0);
    assert(!a.avx&&!a.avx2&&!a.fma&&!a.sse2);
    const uint32_t avxbits=(1u<<27)|(1u<<28)|(1u<<12)|(1u<<29);
    a=decodeCpu(avxbits,1u<<26,1u<<5,2);
    assert(a.sse2&&!a.avx&&!a.avx2&&!a.fma&&!a.f16c);
    a=decodeCpu(avxbits,1u<<26,(1u<<5)|(1u<<3)|(1u<<8),6);
    assert(a.avx&&a.avx2&&a.fma&&a.f16c&&a.bmi1&&a.bmi2);
    a=decodeCpu(avxbits&~(1u<<27),0,1u<<5,6);
    assert(!a.avx&&!a.avx2&&!a.ymmState);
    std::cout<<"CPUID feature decoding PASS\n";
}
