#pragma once
#include <string>
#include <vector>
#include <cstdint>
namespace cg {
struct RemoteResult { std::vector<float> output; double dispatch,total,gpu; };
RemoteResult residentGemm(const std::vector<uint8_t>& relu,unsigned n,unsigned layers,const std::vector<float>& x,const std::vector<float>& w,unsigned block=16);
RemoteResult remoteGemm(const std::vector<uint8_t>& matmul,unsigned n,const std::vector<float>& a,const std::vector<float>& b);
std::wstring gpuReport(const std::vector<uint8_t>& matmul, const std::vector<uint8_t>& add);
}
