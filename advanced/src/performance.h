#pragma once
#include "core.h"
#include <functional>
namespace cg {
// Caller must verify AVX2/FMA and OS YMM support before executing this TU.
bool avx2Available();
std::vector<float> multiplyAvx2(const Matrices& m,unsigned threads);
std::wstring cpuPerformanceReport(const std::function<bool()>& go);
}
