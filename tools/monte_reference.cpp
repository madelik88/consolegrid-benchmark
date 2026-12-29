// MIT — deterministic 32-bit integer quarter-circle reference.
#include <cstdint>
#include <thread>
#include <vector>
static inline uint32_t mix32(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    return x ^ (x >> 16);
}
static uint32_t count(uint32_t begin,uint32_t end,uint32_t seed) {
    uint32_t inside=0;
    for(uint32_t i=begin;i<end;++i){
        uint32_t x=mix32(seed+2u*i)&32767u;
        uint32_t y=mix32(seed+2u*i+1u)&32767u;
        inside += (x*x+y*y <= 1073741824u) ? 1u : 0u;
    }
    return inside;
}
extern "C" int cg_monte(uint32_t samples,uint32_t seed,uint32_t threads,uint32_t* result) {
    if(!result||!samples||samples>(1u<<26)||threads<1||threads>8||threads>samples)return 1;
    try {
        std::vector<uint32_t> parts(threads);
        std::vector<std::thread> pool;
        pool.reserve(threads-1);
        auto worker=[&](uint32_t t){
            auto begin=uint32_t(uint64_t(samples)*t/threads);
            auto end=uint32_t(uint64_t(samples)*(t+1)/threads);
            parts[t]=count(begin,end,seed);
        };
        try {
            for(uint32_t t=1;t<threads;++t)pool.emplace_back(worker,t);
            worker(0);
        } catch(...) {
            for(auto& t:pool)if(t.joinable())t.join();
            return 2;
        }
        for(auto& t:pool)t.join();
        uint32_t total=0;for(auto v:parts)total+=v;
        *result=total;return 0;
    } catch(...) {return 2;}
}
