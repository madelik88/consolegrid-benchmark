#include "tiny_llm.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <iterator>
#include <stdexcept>
using namespace cg::tiny;
Bytes read(const char* path){std::ifstream f(path,std::ios::binary);if(!f)throw std::runtime_error("file");return Bytes(std::istreambuf_iterator<char>(f),{});}
int main(int argc,char** argv){
    assert(argc==4);
    auto bytes=read(argv[1]);auto vocab=read(argv[2]);
    Model m(bytes);Tokenizer tok(vocab,m.c.vocab);
    assert((tok.encode("ab")==std::vector<int>{1,7}));
    assert(tok.decode(1,7)=="ab");
    State scalar(m,scalarDot),simd(m,simdDot);
    std::ifstream expected(argv[3]);
    for(int id:{1,7,5,6}){
        auto& a=scalar.step(id);auto& b=simd.step(id);
        for(size_t i=0;i<a.size();++i){float e;assert(bool(expected>>e));assert(std::abs(a[i]-e)<2e-5);assert(std::abs(a[i]-b[i])<2e-5);}
    }
    assert(scalar.cacheBytes()==size_t(2)*m.c.l*m.c.seq*(m.c.d/m.c.heads)*m.c.kv*4);
    for(int i=4;i<m.c.seq;++i)scalar.step(5);
    bool rejected=false;try{scalar.step(5);}catch(const std::runtime_error&){rejected=true;}assert(rejected);
    bytes.pop_back();rejected=false;try{Model bad(bytes);}catch(const std::runtime_error&){rejected=true;}assert(rejected);
    vocab.pop_back();rejected=false;try{Tokenizer bad(vocab,m.c.vocab);}catch(const std::runtime_error&){rejected=true;}assert(rejected);
    float a[37],b[37];for(int i=0;i<37;++i){a[i]=float(i-11)/13;b[i]=float(9-i)/7;}
    for(int n=1;n<=37;++n)assert(std::abs(scalarDot(a,b,n)-simdDot(a,b,n))<1e-4);
    std::cout<<"PASS: independent logits (GQA, RoPE, KV cache, RMSNorm, SwiGLU), tokenizer, SIMD tails, context and truncated data\n";
}
