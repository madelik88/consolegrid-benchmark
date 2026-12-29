#pragma once
#include <cstdint>
#include <algorithm>
namespace cg {
constexpr uint64_t memoryMiB=1048576ull;
constexpr uint64_t validationBlock=32*memoryMiB;
constexpr uint64_t validationReserve=512*memoryMiB;
constexpr uint64_t validationMax=1536*memoryMiB;
constexpr uint64_t requestCap=4096*memoryMiB;
// Account for retained blocks even if the OS counter lags. Never use expected
// budget to authorize allocations, only the current measured limit.
inline bool hasValidationHeadroom(uint64_t current,uint64_t limit,
    uint64_t initial,uint64_t retained,uint64_t next){
    if(retained>validationMax||next>validationMax-retained)return false;
    if(initial>UINT64_MAX-retained)return false;
    uint64_t used=(std::max)(current,initial+retained);
    return limit>used&&limit-used>=validationReserve&&
        next<=limit-used-validationReserve;
}
inline uint64_t higherBudgetRequest(uint64_t current){
    return current<requestCap?requestCap:0;
}
inline uint8_t pagePattern(uint64_t block,uint64_t page){
    return static_cast<uint8_t>((block*73+page*131+17)%251+1);
}
}
