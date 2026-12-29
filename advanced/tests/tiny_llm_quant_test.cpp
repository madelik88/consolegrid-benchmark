#include "tiny_llm_quant.h"
#include <cassert>
#include <cmath>
#include <cstring>
#include <iostream>
#include <sstream>
#include <random>
#include <algorithm>
using namespace cg::tiny;
template<class T> void append(Bytes& b,const T& a){auto p=reinterpret_cast<const uint8_t*>(&a);b.insert(b.end(),p,p+sizeof(T));}
int main(){
    std::mt19937 rng(12345);std::uniform_real_distribution<float> f(-1,1);
    for(int bits:{4,8})for(int cols:{1,7,31,32,33,288,768}){
        int rows=11;std::vector<float> w(size_t(rows)*cols),x(cols);
        for(float& a:w)a=f(rng);
        for(float& a:x)a=f(rng);
        std::fill(w.begin(),w.begin()+cols,0.f);
        auto m=packMatrix(w.data(),rows,cols,bits);std::vector<int8_t> a;
        auto s=packActivation(x.data(),cols,a);assert(s>0);
        for(int r=0;r<rows;++r){
            auto p=m.weights.data()+size_t(r)*m.stride();
            int32_t expected=0;int qmax=bits==4?7:127;
            for(int j=0;j<cols;++j){int q=int(std::round(w[size_t(r)*cols+j]/m.scales[r]));q=std::max(-qmax,std::min(qmax,q));expected+=q*int(a[j]);}
            assert(packedScalar(p,a.data(),cols,bits)==expected);
            assert(packedSimd(p,a.data(),cols,bits)==expected);
        }
    }
    // Full production shape synthetic fixture: exercises worker pool,
    // quantization bank, teacher-forced validation and GPU callback plumbing.
    const int d=288,h=768,l=6,v=32000,seq=256,heads=6;
    size_t count=size_t(v)*d+2*l*d+4*l*d*d+3*l*h*d+d+seq*(d/heads);
    Bytes model;for(int a:{d,h,l,heads,heads,v,seq})append(model,int32_t(a));
    std::vector<float> weights(count);
    for(float& a:weights)a=.04f*f(rng);
    size_t an=size_t(v)*d,fn=an+l*d+4*l*d*d,norm=fn+l*d+3*l*h*d;
    std::fill(weights.begin()+an,weights.begin()+an+l*d,1.f);
    std::fill(weights.begin()+fn,weights.begin()+fn+l*d,1.f);
    std::fill(weights.begin()+norm,weights.begin()+norm+d,1.f);
    const auto* raw=reinterpret_cast<const uint8_t*>(weights.data());model.insert(model.end(),raw,raw+weights.size()*4);
    Bytes tokenizer;append(tokenizer,uint32_t(16));
    for(int i=0;i<v;++i){
        std::string s=i==0?"<unk>":i==1?"<s>":i==2?"</s>":i<98?std::string(1,char(i+29)):"T"+std::to_string(i);
        append(tokenizer,float(i));append(tokenizer,uint32_t(s.size()));tokenizer.insert(tokenizer.end(),s.begin(),s.end());
    }
    GpuFactory mock=[](const PackedMatrix& m,const std::function<bool()>&){
        return [&m](const std::vector<int8_t>& x,std::vector<int32_t>& y){
            y.resize(m.rows);for(int r=0;r<m.rows;++r)y[r]=packedSimd(m.weights.data()+size_t(r)*m.stride(),x.data(),m.cols,m.bits);
        };
    };
    TopFactory topMock=[](const PackedMatrix& m,const std::function<bool()>&){
        return [&m](const std::vector<int8_t>& x,float xs){
            int id=0;float best=0;
            for(int r=0;r<m.rows;++r){
                float score=float(packedScalar(m.weights.data()+size_t(r)*m.stride(),x.data(),m.cols,4))*xs*m.scales[r];
                if(r==0||score>best){best=score;id=r;}
            }
            return id;
        };
    };
    // groupwise encoding including partial last group and distinct row scales
    {std::vector<float> w(2*65);for(float& a:w)a=f(rng);
     w[0]=10.f;auto p=packMatrix(w.data(),2,65,4,32);assert(p.groups()==3);
     for(int r=0;r<2;++r)for(int j=0;j<65;++j){
         int q=(p.weights[size_t(r)*p.stride()+j/2]>>((j&1)*4))&15;
         if(q>=8)q-=16;
         assert(std::abs(w[r*65+j]-q*p.scales[r*3+j/32])<=p.scales[r*3+j/32]*0.501f);
     }}
    for(int cols:{32,288,768}){
        std::vector<float> w(cols),x(cols),as(cols/32);std::vector<int8_t> a(cols),part;
        for(float& z:w)z=f(rng);
        for(float& z:x)z=f(rng);
        auto m=packMatrix(w.data(),1,cols,4,32);float expected=0;
        for(int j=0;j<cols/32;++j){
            as[j]=packActivation(x.data()+j*32,32,part);
            std::copy(part.begin(),part.end(),a.begin()+j*32);
            volatile float term=float(packedScalar(m.weights.data()+j*16,a.data()+j*32,32,4))*as[j]*m.scales[j];
            expected+=term;
        }
        assert(groupedDotSimd(m.weights.data(),a.data(),as.data(),m.scales.data(),cols)==expected);
    }
    GroupTopFactory reducedMock=[](const PackedMatrix& m,const std::function<bool()>&){
        return [&m](const std::vector<int8_t>& x,const std::vector<float>& scales){
            std::vector<float> tileScores;std::vector<int> tileIds;
            for(int t=0;t<m.rows/16;++t){
                float best=0;int id=t*16;
                for(int r=t*16;r<t*16+16;++r){
                    float score=0;auto w=m.weights.data()+size_t(r)*m.stride();
                    if(m.group){
                        for(int j=0;j<m.groups();++j){
                            volatile float term=float(packedScalar(w+j*16,x.data()+j*32,32,4))*scales[j]*m.scales[size_t(r)*m.groups()+j];
                            score+=term;
                        }
                    }else score=float(packedScalar(w,x.data(),m.cols,4))*scales[0]*m.scales[r];
                    if(r==t*16||score>best){best=score;id=r;}
                }
                tileScores.push_back(best);tileIds.push_back(id);
            }
            return tileIds[std::max_element(tileScores.begin(),tileScores.end())-tileScores.begin()];
        };
    };
    std::wostringstream report;quantReport(report,model,tokenizer,true,[]{return true;},mock,topMock,{},reducedMock);
    assert(report.str().find(L"GPU reduced experiment stopped")==std::wstring::npos);
    assert(report.str().find(L"Greedy sequence identical to same CPU quantization: YES")!=std::wstring::npos);
    assert(report.str().find(L"compact group32; 8-byte readback")!=std::wstring::npos);
    assert(model.empty()&&model.capacity()==0);
    auto s=report.str();
    assert(s.find(L"GPU exact integer classifier comparisons:")!=std::wstring::npos);
    assert(s.find(L"GPU top token validation:")!=std::wstring::npos);
    assert(s.find(L"GPU top experiment stopped")==std::wstring::npos);
    assert(s.find(L"COMPACT W4A8 group32")!=std::wstring::npos);
    assert(s.find(L"GPU experiment stopped")==std::wstring::npos);
    assert(s.find(L"Greedy sequence identical to CPU W4A8: YES")!=std::wstring::npos);
    assert(s.find(L"CPU W4A8 persistent")!=std::wstring::npos);
    assert(s.find(L"CPU W8A8 persistent")!=std::wstring::npos);
    std::wcout<<s<<L"\nPASS full-shape synthetic CPU and mocked classifier pipeline. No D3D12 tested.\n";
}
