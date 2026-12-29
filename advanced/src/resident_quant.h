#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include <functional>
namespace cg {
struct ChainData {
    unsigned n=0,layers=0;
    std::vector<uint8_t> weights; // layer-major packed INT4 [-7,7]
    std::vector<int32_t> input; // signed INT8 values in int32 slots
    size_t layerBytes()const{return size_t(n)*n/2;}
};
ChainData makeChain(unsigned n,unsigned layers);
int32_t requantChain(int32_t sum,unsigned n);
std::vector<std::vector<int32_t>> referenceChain(const ChainData& data,unsigned layers);
std::wstring persistentCpuReport(const std::function<bool()>& go,bool simd);
std::wstring residentGpuReport(const std::vector<uint8_t>& shader,const std::function<bool()>& go);
}
