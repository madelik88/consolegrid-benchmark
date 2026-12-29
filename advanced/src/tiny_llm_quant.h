#pragma once
#include "tiny_llm.h"
#include <ostream>
#include <map>
namespace cg { namespace tiny {
struct PackedMatrix {
    int rows=0,cols=0,bits=0,group=0;
    int groups()const{return group?(cols+group-1)/group:1;}
    std::vector<uint8_t> weights;
    std::vector<float> scales;
    size_t stride()const{return bits==4?(cols+1)/2:cols;}
};
PackedMatrix packMatrix(const float*,int rows,int cols,int bits,int group=0);
float packActivation(const float*,int,std::vector<int8_t>&);
int32_t packedScalar(const uint8_t*,const int8_t*,int,int bits);
int32_t packedSimd(const uint8_t*,const int8_t*,int,int bits);
float groupedDotSimd(const uint8_t*,const int8_t*,const float*,const float*,int);
using GpuRun=std::function<void(const std::vector<int8_t>&,std::vector<int32_t>&)>;
using GpuFactory=std::function<GpuRun(const PackedMatrix&,const std::function<bool()>&)>;
// GPU factory uploads only output classifier; remaining model runs on CPU.
GpuRun residentClassifier(const PackedMatrix&,const Bytes&,const std::function<bool()>&);
using TopRun=std::function<int(const std::vector<int8_t>&,float)>;
using TopFactory=std::function<TopRun(const PackedMatrix&,const std::function<bool()>&)>;
TopRun residentClassifierTop(const PackedMatrix&,const Bytes&,const std::function<bool()>&);
using GroupTopRun=std::function<int(const std::vector<int8_t>&,const std::vector<float>&)>;
using GroupTopFactory=std::function<GroupTopRun(const PackedMatrix&,const std::function<bool()>&)>;
GroupTopRun residentClassifierReduced(const PackedMatrix&,const Bytes&,const Bytes&,const std::function<bool()>&);
using DynamicRun=std::function<int(size_t,const std::vector<int8_t>&,const std::vector<float>&,float*)>;
using DynamicBatch=std::function<void(const std::vector<Projection>&,const std::vector<int8_t>&,const std::vector<float>&)>;
using DynamicFfn=std::function<void(float*,size_t,size_t,size_t,const std::vector<int8_t>&,const std::vector<float>&)>;
using DynamicFactory=std::function<DynamicRun(const std::map<size_t,PackedMatrix>&,const std::vector<size_t>&,size_t,const std::function<bool()>&)>;
DynamicRun dynamicGpuBank(const std::map<size_t,PackedMatrix>&,const std::vector<size_t>&,size_t,const Bytes&,const Bytes&,const std::function<bool()>&,DynamicBatch* =nullptr,uint64_t cap=192ull*1048576,const Bytes& ffnShader={},DynamicFfn* ffnOut=nullptr);
uint64_t dynamicGpuBudget();
using BatchFactory=std::function<DynamicRun(const std::map<size_t,PackedMatrix>&,const std::vector<size_t>&,size_t,const std::function<bool()>&,DynamicBatch*)>;
using FusedFactory=std::function<DynamicRun(const std::map<size_t,PackedMatrix>&,const std::vector<size_t>&,size_t,const std::function<bool()>&,DynamicBatch*,DynamicFfn*)>;
using GpuBudget=std::function<uint64_t()>;
using ReadExact=std::function<void(uint8_t*,size_t)>;
using Checkpoint=std::function<void(const wchar_t*)>;
void advancedReport(std::wostream&,uint64_t,const ReadExact&,const Bytes&,bool,const std::function<bool()>&,const DynamicFactory& ={},const Checkpoint& ={},const BatchFactory& ={},const GpuBudget& ={},const FusedFactory& ={});
void quantReport(std::wostream&,Bytes&,const Bytes&,bool,const std::function<bool()>&,const GpuFactory&,const TopFactory& ={},const std::function<void(const wchar_t*)>& ={},const GroupTopFactory& ={});
}}
