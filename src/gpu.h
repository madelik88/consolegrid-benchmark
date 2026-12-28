#pragma once
#include <string>
#include <vector>
#include <cstdint>
namespace cg {
struct RemoteResult { std::vector<float> output; double dispatch,total; };
RemoteResult remoteGemm(const std::vector<uint8_t>& matmul,unsigned n,const std::vector<float>& a,const std::vector<float>& b);
std::wstring gpuReport(const std::vector<uint8_t>& matmul, const std::vector<uint8_t>& add);
}
