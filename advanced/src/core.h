#pragma once
#include <vector>
#include <string>
namespace cg {
struct Matrices { unsigned n; std::vector<float> a,b; };
Matrices matrices(unsigned n);
std::vector<float> multiply(const Matrices& m, unsigned threads);
double median(std::vector<double> samples);
struct CpuResult { unsigned n, threads; double seconds, gflops, checksum; };
CpuResult cpu(unsigned n, unsigned threads);
struct MemoryResult { unsigned mib; double seconds, gbps; unsigned checksum; };
MemoryResult memory(unsigned mib);
bool equal(const std::vector<float>& a, const std::vector<float>& b, float tolerance=0.001f);
std::wstring cpuReport();
}
