#pragma once
#include <vector>
#include <cstdint>
#include <functional>
#include <string>
namespace cg {
// Symmetric quantization, signed activation [-127,127]; packed weight Q4 [-7,7]
// or Q8 [-127,127]. Even/odd columns occupy low/high nibbles (two's complement).
struct Quantized {
    unsigned n=0,bits=0;
    float xScale=1;
    std::vector<float> scales;
    std::vector<int8_t> x;
    std::vector<uint8_t> weights;
    size_t stride()const{return bits==4?(n+1)/2:n;}
};
Quantized quantize(unsigned n,const std::vector<float>& w,const std::vector<float>& x,unsigned bits);
int32_t quantDotScalar(const Quantized& q,unsigned row);
int32_t quantDotAvx2(const Quantized& q,unsigned row); // requires AVX2
std::vector<int32_t> quantMatvec(const Quantized& q,unsigned threads,bool avx);
std::vector<float> floatMatvec(const std::vector<float>& w,const std::vector<float>& x,unsigned n,unsigned threads,bool avx);
float floatDotAvx2(const float* w,const float* x,unsigned n); // requires AVX2/FMA
void syntheticMatvec(unsigned n,std::vector<float>& w,std::vector<float>& x);
std::wstring quantizedReport(const std::function<bool()>& go,bool simd);
std::wstring gpuQuantizedReport(const std::vector<std::vector<uint8_t>>& shaders,const std::function<bool()>& go);
}
