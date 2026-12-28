#pragma once
#include <string>
#include <vector>
#include <cstdint>
namespace cg {
std::wstring gpuReport(const std::vector<uint8_t>& matmul, const std::vector<uint8_t>& add);
}
