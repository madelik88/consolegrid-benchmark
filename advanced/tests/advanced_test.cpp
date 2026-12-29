#include "tiny_llm_quant.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <cstring>
#include <stdexcept>
#include <cmath>
#include <algorithm>
using namespace cg::tiny;
Bytes file(const char* name){std::ifstream f(name,std::ios::binary);if(!f)throw std::runtime_error("file");return Bytes(std::istreambuf_iterator<char>(f),{});}
int main(int argc,char** argv){
    if(argc!=3)return 2;
    auto model=file(argv[1]),tok=file(argv[2]);size_t pos=0;std::wostringstream report;unsigned saves=0;
    DynamicFactory mock=[](const std::map<size_t,PackedMatrix>& bank,const std::vector<size_t>& selected,size_t cls,const std::function<bool()>&){
        if(selected.empty()||selected[0]!=cls)throw std::runtime_error("selection");
        return [&bank,selected](size_t key,const std::vector<int8_t>& x,const std::vector<float>& s,float* out){
            if(std::find(selected.begin(),selected.end(),key)==selected.end())throw std::runtime_error("not resident");
            const auto& m=bank.at(key);float best=0;int id=0;
            for(int r=0;r<m.rows;++r){
                float score=0;auto w=m.weights.data()+size_t(r)*m.stride();
                for(int j=0;j<m.groups();++j){volatile float term=float(packedScalar(w+j*16,x.data()+j*32,32,4))*s[j]*m.scales[size_t(r)*m.groups()+j];score+=term;}
                if(out)out[r]=score;
                if(r==0||score>best){best=score;id=r;}
            }
            return id;
        };
    };
    BatchFactory mockBatch=[&](const std::map<size_t,PackedMatrix>& bank,const std::vector<size_t>& selected,size_t cls,const std::function<bool()>& go,DynamicBatch* out){
        auto run=mock(bank,selected,cls,go);
        *out=[run](const std::vector<Projection>& p,const std::vector<int8_t>& x,const std::vector<float>& scales){for(const auto& item:p)run(item.offset,x,scales,item.out);};
        return run;
    };
    FusedFactory mockFused=[&](const std::map<size_t,PackedMatrix>& bank,const std::vector<size_t>& selected,size_t cls,const std::function<bool()>& go,DynamicBatch* batch,DynamicFfn* ffn){
        auto run=mockBatch(bank,selected,cls,go,batch);
        *ffn=[run,&bank](float* out,size_t gate,size_t up,size_t down,const std::vector<int8_t>& x,const std::vector<float>& scales){
            int h=bank.at(gate).rows;std::vector<float> g(h),u(h),ss(h/32);std::vector<int8_t> v(h),chunk;
            run(gate,x,scales,g.data());run(up,x,scales,u.data());
            for(int i=0;i<h;++i)g[i]=(g[i]/(1.f+std::exp(-g[i])))*u[i];
            for(int i=0;i<h/32;++i){ss[i]=packActivation(g.data()+i*32,32,chunk);std::copy(chunk.begin(),chunk.end(),v.begin()+i*32);}
            run(down,v,ss,out);
        };
        return run;
    };
    auto read=[&](uint8_t* d,size_t n){if(n>model.size()-pos)throw std::runtime_error("truncated");std::memcpy(d,model.data()+pos,n);pos+=n;};
    advancedReport(report,model.size(),read,tok,true,[]{return true;},mock,[&](const wchar_t*){++saves;},mockBatch,[]{return 8ull*65536;},mockFused);
    auto s=report.str();std::wcout<<s;
    if(s.find(L"GPU experimental path stopped")!=std::wstring::npos||s.find(L"GPU classifier + FFN-down projections")==std::wstring::npos||s.find(L"GPU all projections + batched QKV/gate-up")==std::wstring::npos||s.find(L"fused GPU FFN")==std::wstring::npos||saves<6||pos!=model.size())return 1;
    pos=0;bool rejected=false;try{advancedReport(report,model.size()-1,read,tok,true,[]{return true;});}catch(const std::exception&){rejected=true;}
    if(!rejected)return 1;
    std::cout<<"PASS advanced parser, CPU, mock GPU, checkpoints, truncated extent\n";
}
