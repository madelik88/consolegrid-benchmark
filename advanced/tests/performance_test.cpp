#include "performance.h"
#include <cassert>
#include <iostream>
int main(){
    for(unsigned n:{1u,3u,4u,7u,8u,9u,15u,16u,17u,31u,32u,33u,65u,128u}){
        auto m=cg::matrices(n);
        auto ref=cg::multiply(m,1);
        for(unsigned t:{1u,2u,4u,8u})assert(cg::equal(ref,cg::multiplyAvx2(m,t)));
    }
    auto m=cg::matrices(16);m.b.pop_back();
    bool threw=false;try{cg::multiplyAvx2(m,1);}catch(...){threw=true;}assert(threw);
    std::cout<<"AVX2/FMA math, thread partition and tails PASS\n";
}
