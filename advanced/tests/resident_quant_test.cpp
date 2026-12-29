#include "resident_quant.h"
#include "quantized.h"
#include <iostream>
#include <stdexcept>
int main(){
    auto d=cg::makeChain(1024,4);
    auto a=cg::referenceChain(d,4);
    cg::Quantized q;q.n=d.n;q.bits=4;q.x.resize(d.n);
    for(unsigned l=0;l<4;++l){
        q.weights.assign(d.weights.begin()+l*d.layerBytes(),d.weights.begin()+(l+1)*d.layerBytes());
        auto &x=l?a[l-1]:d.input;
        for(unsigned i=0;i<q.n;++i)q.x[i]=int8_t(x[i]);
        auto y=cg::quantMatvec(q,4,true);
        for(unsigned i=0;i<q.n;++i)if(cg::requantChain(y[i],q.n)!=a[l][i])throw std::runtime_error("chain reference mismatch");
    }
    if(cg::requantChain(-64,1024)!=-1||cg::requantChain(64,1024)!=1||cg::requantChain(999999,4096)!=127||cg::requantChain(-999999,4096)!=-127)throw std::runtime_error("requant rounding");
    std::cout<<"Distinct packed layers, exact chain, rounding and clipping PASS\n";
    std::wcout<<cg::persistentCpuReport([](){return true;},true);
}
