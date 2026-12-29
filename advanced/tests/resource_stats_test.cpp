#include "resource_stats.h"
#include <cassert>
#include <iostream>
int main(){
    cg::ResourceStats fresh,reuse;
    for(unsigned i=0;i<40;++i)for(unsigned h=1;h<=3;++h)fresh.record(h,1048576,true,0,0.25);
    for(unsigned i=0;i<5;++i)for(unsigned h=1;h<=3;++h)reuse.record(h,1048576,true,0,0.25);
    for(unsigned h=1;h<=3;++h){
        assert(fresh.heaps[h].attempts==40);
        assert(fresh.heaps[h].successful==40ull*1048576);
        assert(reuse.heaps[h].attempts==5);
        assert(reuse.heaps[h].successful==5ull*1048576);
        assert(fresh.heaps[h].successes==40);
    }
    fresh.record(1,1048576,false,0x8007000eu,1.0);
    assert(fresh.heaps[1].attempts==41);
    assert(fresh.heaps[1].successes==40);
    assert(fresh.heaps[1].requested==41ull*1048576);
    assert(fresh.heaps[1].successful==40ull*1048576);
    assert(fresh.heaps[1].lastFailure==0x8007000eu);
    assert(fresh.heaps[1].allocationMs==11.0);
    assert(fresh.report().find(L"8007000e")!=std::wstring::npos);
    assert(reuse.report().find(L"5/5 successful")!=std::wstring::npos);
    fresh.record(999,123,true,0,0.0);
    assert(fresh.heaps[4].successful==123);
    std::cout<<"Resource stats PASS\n";
}
