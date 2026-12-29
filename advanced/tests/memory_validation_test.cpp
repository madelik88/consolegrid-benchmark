#include "memory_validation.h"
#include <cassert>
#include <iostream>
using namespace cg;
int main(){
    const auto M=memoryMiB;
    assert(higherBudgetRequest(3168*M)==4096*M);
    assert(higherBudgetRequest(4096*M)==0);
    assert(higherBudgetRequest(5000*M)==0);
    assert(hasValidationHeadroom(30*M,3168*M,30*M,0,validationBlock));
    assert(hasValidationHeadroom(31*M,3168*M,30*M,1504*M,validationBlock));
    assert(!hasValidationHeadroom(30*M,3168*M,30*M,1536*M,validationBlock));
    assert(!hasValidationHeadroom(600*M,1024*M,30*M,0,validationBlock));
    assert(!hasValidationHeadroom(30*M,1024*M,30*M,512*M,validationBlock));
    assert(!hasValidationHeadroom(30*M,128*M,30*M,0,validationBlock));
    assert(!hasValidationHeadroom(30*M,0,30*M,0,validationBlock));
    assert(!hasValidationHeadroom(30*M,UINT64_MAX,UINT64_MAX,1,1));
    assert(!hasValidationHeadroom(30*M,3168*M,30*M,UINT64_MAX,1));
    assert(pagePattern(1,1)!=pagePattern(0,1));
    assert(pagePattern(0,1)!=pagePattern(0,0));
    std::cout<<"Memory validation policy PASS\n";
}
