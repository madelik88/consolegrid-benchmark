#pragma once
#include <cstdint>
#include <array>
#include <sstream>
#include <iomanip>
namespace cg {
struct HeapStats {
    uint64_t attempts=0, successes=0, requested=0, successful=0;
    uint32_t lastFailure=0;
    double allocationMs=0;
    void record(uint64_t bytes, bool ok, uint32_t hr, double ms) {
        ++attempts; requested+=bytes; allocationMs+=ms;
        if(ok){++successes;successful+=bytes;}else lastFailure=hr;
    }
};
struct ResourceStats {
    std::array<HeapStats,5> heaps{};
    void record(unsigned heap,uint64_t bytes,bool ok,uint32_t hr,double ms) {
        heaps[heap<4?heap:4].record(bytes,ok,hr,ms);
    }
    std::wstring report() const {
        std::wostringstream o; o<<std::fixed<<std::setprecision(3);
        const wchar_t* names[]={L"UNKNOWN",L"DEFAULT",L"UPLOAD",L"READBACK",L"OTHER"};
        for(unsigned i=0;i<heaps.size();++i){
            const auto& h=heaps[i];if(!h.attempts)continue;
            o<<names[i]<<L": "<<h.successes<<L"/"<<h.attempts<<L" successful; requested/successful "
             <<double(h.requested)/1048576<<L"/"<<double(h.successful)/1048576<<L" MiB cumulative; allocation CPU "<<h.allocationMs<<L" ms";
            if(h.attempts!=h.successes)o<<L"; last failed HRESULT 0x"<<std::hex<<h.lastFailure<<std::dec;
            o<<L"\n";
        }return o.str();
    }
};
}
