#pragma once
#include <vector>
#include <string>
#include <functional>
#include <cstdint>
namespace cg { namespace tiny {
using Bytes=std::vector<uint8_t>;
using Embed=std::function<void(float*,int)>;
using ClassifyTop=std::function<int(const float*,int)>;
using Dot=float(*)(const float*,const float*,int);
struct Projection { float* out; size_t offset; int rows,cols; };
using BatchMatMul=std::function<void(const std::vector<Projection>&,const float*)>;
using FfnMatMul=std::function<bool(float*,size_t,size_t,size_t,const float*,int,int)>;
using MatMul=std::function<void(float*,size_t,const float*,int,int)>;
float scalarDot(const float*,const float*,int);
float simdDot(const float*,const float*,int);
// Legacy llama2.c FP32 format only. No GGUF or executable/pickle input.
struct Config { int d,h,l,heads,kv,vocab,seq; bool tied; float eps=1e-5f, rope=10000.f; };
struct Model {
    Config c{};
    std::vector<float> data;
    size_t emb,an,q,k,v,o,fn,w1,w2,w3,norm,cls;
    explicit Model(const Bytes&);
    explicit Model(Config); // compact storage: logical matrix offsets and FP32 norms only
};
struct Tokenizer {
    std::vector<std::string> pieces;
    std::vector<float> scores;
    explicit Tokenizer(const Bytes&,int vocab);
    std::vector<int> encode(const std::string&) const;
    std::string decode(int prev,int token) const;
};
class State {
    const Model& m;
    Dot dot;
    MatMul backend;
    BatchMatMul batch;
    FfnMatMul ffn;
    Embed embedding;
    ClassifyTop top;
    void forward(int);
    void multiply(float*,size_t,const float*,int,int);
    int position=0;
    std::vector<float> x,n,q,a,r,u,g,logits,keys,values,att,cosines,sines;
public:
    State(const Model&,Dot,MatMul backend={},Embed embedding={},ClassifyTop top={},BatchMatMul batch={},FfnMatMul ffn={});
    const std::vector<float>& step(int token);
    int stepTop(int token);
    size_t cacheBytes() const {return (keys.size()+values.size())*sizeof(float);}
};
// Fixed English prompt, repeatable greedy generation, scalar/SIMD comparison.
std::wstring report(const Bytes&,const Bytes&,bool simd,const std::function<bool()>& go);
}}
