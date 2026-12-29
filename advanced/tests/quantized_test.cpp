#include "quantized.h"
#include <iostream>
#include <cmath>
#include <stdexcept>
int main(){
    for(unsigned n:{1u,3u,31u,32u,33u,65u,128u,257u}){
        std::vector<float>w,x;cg::syntheticMatvec(n,w,x);
        for(unsigned bits:{4u,8u}){
            auto q=cg::quantize(n,w,x,bits);
            auto ref=cg::quantMatvec(q,1,false);
            for(unsigned t:{1u,4u,8u})if(cg::quantMatvec(q,t,true)!=ref)throw std::runtime_error("int SIMD mismatch");
            for(auto& v:x)v=-1;for(auto& v:w)v=1;
            q=cg::quantize(n,w,x,bits);ref=cg::quantMatvec(q,1,false);
            int32_t expected=-int32_t(n)*127*(bits==4?7:127);
            for(auto v:ref)if(v!=expected)throw std::runtime_error("scale/sign");
            if(cg::quantMatvec(q,4,true)!=ref)throw std::runtime_error("worst case sign");
        }
        auto a=cg::floatMatvec(w,x,n,1,false),b=cg::floatMatvec(w,x,n,4,true);
        for(unsigned i=0;i<n;++i)if(std::abs(a[i]-b[i])>0.001f)throw std::runtime_error("FP32 mismatch");
    }
    std::cout<<"Q4/Q8 packing, exact SIMD, odd tails, signs, thread partition PASS\n";
    std::wcout<<cg::quantizedReport([](){return true;},true);
}
