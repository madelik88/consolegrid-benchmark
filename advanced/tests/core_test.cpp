#include "core.h"
#include <cassert>
#include <cmath>
#include <iostream>
int main(){
    cg::Matrices m{2,{1,2,3,4},{5,6,7,8}};
    const std::vector<float> expected{19,22,43,50};
    assert(cg::equal(cg::multiply(m,1),expected));
    assert(cg::equal(cg::multiply(m,4),expected));
    assert(!cg::equal({NAN},{0}));
    assert(cg::median({4,1,2,3})==2.5);
    assert(cg::equal(cg::multiply(cg::matrices(64),1),cg::multiply(cg::matrices(64),4)));
    auto cpu=cg::cpu(128,2); assert(cpu.gflops>0 && std::isfinite(cpu.checksum));
    auto mem=cg::memory(4); assert(mem.gbps>0 && mem.checksum==28);
    std::wcout<<L"Core tests PASS\n"<<cg::cpuReport();
    std::cout.flush();
}
