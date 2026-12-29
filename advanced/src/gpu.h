#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <functional>
namespace cg {
struct MonteResult { std::vector<uint32_t> inside; double dispatch,total,gpu; };
MonteResult monteCarlo(const std::vector<uint8_t>& shader,unsigned samples,unsigned jobs,uint32_t seed);
void monteSession(const std::vector<uint8_t>& shader,unsigned rounds,
    const std::function<void(unsigned&,unsigned&,uint32_t&)>& receive,
    const std::function<void(const MonteResult&)>& result,unsigned batches=1);
struct RemoteResult { std::vector<float> output; double dispatch,total,gpu; };
RemoteResult residentGemm(const std::vector<uint8_t>& relu,unsigned n,unsigned layers,const std::vector<float>& x,const std::vector<float>& w,unsigned block=16);
// Bounded session: one immutable weight upload, reused device, pipeline and buffers.
void residentSession(const std::vector<uint8_t>& shader,unsigned n,unsigned layers,const std::vector<float>& weights,unsigned jobs,
    const std::function<void(double)>& ready,
    const std::function<std::vector<float>(unsigned)>& receive,
    const std::function<void(unsigned,const RemoteResult&)>& result);
void digitsSession(const std::vector<std::vector<uint8_t>>& shader,const std::vector<float>& w,const std::vector<uint32_t>& q,const std::vector<float>& x,unsigned rows,unsigned rounds,
    const std::function<void(double)>& ready,
    const std::function<bool(unsigned&,unsigned&,unsigned&,std::vector<float>&)>& receive,
    const std::function<void(const RemoteResult&)>& result);
// Bounded transformer primitives: op=0 RMSNorm, 1 RoPE, 2 attention, 3 SwiGLU.
struct TransformerShape {
    unsigned op,tokens,heads,dim,offset;
    unsigned count() const;
    unsigned secondCount() const;
    unsigned packed() const;
};
void transformerSession(const std::vector<uint8_t>& shader,unsigned rounds,
    const std::function<void(TransformerShape&,std::vector<float>&,std::vector<float>&)>& receive,
    const std::function<void(const RemoteResult&)>& result);
// Fixed synthetic decoder block, one-session immutable weights and KV cache.
void blockSession(const std::vector<uint8_t>& shader,const std::vector<float>& weights,unsigned rounds,
    const std::function<void(double)>& ready,
    const std::function<void(unsigned&,unsigned&,std::vector<float>&)>& receive,
    const std::function<void(const RemoteResult&)>& result);
void stackSession(const std::vector<uint8_t>& shader,const std::vector<float>& weights,unsigned layers,unsigned rounds,
    const std::function<void(double)>& ready,
    const std::function<void(unsigned&,unsigned&,std::vector<float>&)>& receive,
    const std::function<void(const RemoteResult&)>& result);
RemoteResult remoteGemm(const std::vector<uint8_t>& matmul,unsigned n,const std::vector<float>& a,const std::vector<float>& b);
std::wstring traceGpuWork(const std::function<std::wstring()>& work);
std::wstring resourceReport(const std::function<bool()>& budgetOK,const std::function<std::wstring()>& appSnapshot);
std::wstring gpuPerformanceReport(const std::vector<uint8_t>& baseline,const std::vector<uint8_t>& blocked,const std::function<bool()>& appGuard);
std::wstring gpuReport(const std::vector<uint8_t>& matmul, const std::vector<uint8_t>& add);
}

