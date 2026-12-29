#include "tiny_llm_quant.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <iomanip>
#include <map>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <cstring>
#include <set>
namespace cg { namespace tiny {
namespace {
using Clock=std::chrono::steady_clock;
double elapsed(Clock::time_point t){return std::chrono::duration<double>(Clock::now()-t).count();}
void must(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
int quant(float v,float s,int max){return std::max(-max,std::min(max,int(std::round(v/s))));}
std::wstring wide(const std::string& s){
    std::wstring out;for(unsigned char c:s)out+=wchar_t(c==10||c==9||(c>=32&&c<127)?c:'?');return out;
}
int argmax(const std::vector<float>& x){return int(std::max_element(x.begin(),x.end())-x.begin());}
class Pool {
    unsigned count;std::vector<std::thread> threads;std::mutex mu;
    std::condition_variable start,done;bool stop=false;uint64_t epoch=0;unsigned complete=0;
    int rows=0;std::function<void(int,int)> work;
    void finish(){ {std::lock_guard<std::mutex> l(mu);stop=true;}start.notify_all();for(auto& t:threads)if(t.joinable())t.join(); }
public:
    explicit Pool(unsigned n):count(n){
        must(n>=1&&n<=8,"Invalid worker count");
        if(n==1)return;
        try{for(unsigned id=0;id<n;++id)threads.emplace_back([this,id](){
            uint64_t seen=0;
            for(;;){
                {std::unique_lock<std::mutex> l(mu);start.wait(l,[&]{return stop||seen!=epoch;});if(stop)return;seen=epoch;}
                work(int(int64_t(rows)*id/count),int(int64_t(rows)*(id+1)/count));
                {std::lock_guard<std::mutex> l(mu);if(++complete==count)done.notify_one();}
            }
        });}catch(...){finish();throw;}
    }
    ~Pool(){finish();}
    void run(int n,const std::function<void(int,int)>& f){
        if(count==1){f(0,n);return;}
        std::unique_lock<std::mutex> l(mu);rows=n;work=f;complete=0;++epoch;start.notify_all();
        done.wait(l,[&]{return complete==count;});work={};
    }
};
class Bank {
public:
    std::map<size_t,PackedMatrix> matrices;
    Bank()=default;
    explicit Bank(const Model& m,int bits,const std::function<bool()>& go,int group=0){
        const auto& c=m.c;int d=c.d,h=c.h,kvd=d/c.heads*c.kv;
        auto add=[&](size_t off,int rows,int cols){must(go(),"Stopped during quantization");matrices.emplace(off,packMatrix(m.data.data()+off,rows,cols,bits,group));};
        for(int i=0;i<c.l;++i){
            size_t l=i;add(m.q+l*d*d,d,d);add(m.k+l*kvd*d,kvd,d);add(m.v+l*kvd*d,kvd,d);add(m.o+l*d*d,d,d);
            add(m.w1+l*h*d,h,d);add(m.w2+l*d*h,d,h);add(m.w3+l*h*d,h,d);
        }
        add(m.cls,c.vocab,d);
    }
    void embed(float* y,size_t offset,int token) const {
        const auto& m=matrices.at(offset);
        const auto* p=m.weights.data()+size_t(token)*m.stride();
        for(int i=0;i<m.cols;++i){
            int q=m.bits==4?(p[i/2]>>((i&1)*4))&15:p[i];
            int half=m.bits==4?8:128;
            if(q>=half)q-=2*half;
            y[i]=q*m.scales[size_t(token)*m.groups()+(m.group?i/m.group:0)];
        }
    }
    size_t bytes() const {size_t n=0;for(auto& p:matrices)n+=p.second.weights.size()+p.second.scales.size()*4;return n;}
};
class Backend {
    const Model& model;const Bank* bank;Pool pool;Dot dot;bool simd;
    std::vector<int8_t> input,chunk;std::vector<float> actScales;std::vector<int32_t> result;
public:
    DynamicRun dynamicGpu;DynamicBatch dynamicBatch;DynamicFfn dynamicFfn;std::set<size_t> dynamicOffsets;
    GpuRun gpu;TopRun topGpu;GroupTopRun reducedGpu;bool compact=false;bool verify=false;size_t exactChecks=0,gpuCalls=0;double gpuSeconds=0;
    Backend(const Model& m,const Bank* b,unsigned n,bool avx):model(m),bank(b),pool(n),dot(avx?simdDot:scalarDot),simd(avx){
        input.reserve(std::max(m.c.d,m.c.h));result.resize(m.c.vocab);
    }
    void packGroups(const float* x,int cols,int group){
        int groups=(cols+group-1)/group;
            input.resize(cols);actScales.resize(groups);
            for(int j=0;j<groups;++j){
                int off=j*group,len=std::min(group,cols-off);
                actScales[j]=packActivation(x+off,len,chunk);
                std::copy(chunk.begin(),chunk.end(),input.begin()+off);
            }
    }
    void run(float* y,size_t offset,const float* x,int rows,int cols){
        if(!bank){const float* w=model.data.data()+offset;pool.run(rows,[&](int a,int b){for(int r=a;r<b;++r)y[r]=dot(w+size_t(r)*cols,x,cols);});return;}
        auto& m=bank->matrices.at(offset);must(m.rows==rows&&m.cols==cols,"Packed matrix shape mismatch");
        if(m.group){
            const auto group=m.group,groups=m.groups();
            packGroups(x,cols,group);
            if(dynamicGpu&&dynamicOffsets.count(offset)){auto t=Clock::now();dynamicGpu(offset,input,actScales,y);gpuSeconds+=elapsed(t);++gpuCalls;return;}
            pool.run(rows,[&](int a,int b){
                for(int r=a;r<b;++r){
                    const auto* w=m.weights.data()+size_t(r)*m.stride();
                    if(simd&&group==32&&cols%32==0){y[r]=groupedDotSimd(w,input.data(),actScales.data(),m.scales.data()+size_t(r)*groups,cols);continue;}
                    float sum=0;
                    for(int j=0;j<groups;++j){
                        int off=j*group,len=std::min(group,cols-off);
                        int q=(simd?packedSimd:packedScalar)(w+off/2,input.data()+off,len,4);
                        volatile float term=float(q)*actScales[j]*m.scales[size_t(r)*groups+j];sum+=term;
                    }
                    y[r]=sum;
                }
            });
            return;
        }
        float xs=packActivation(x,cols,input);
        auto row=[&](int r){return (simd?packedSimd:packedScalar)(m.weights.data()+size_t(r)*m.stride(),input.data(),cols,m.bits);};
        if(gpu&&offset==model.cls){
            auto t=Clock::now();gpu(input,result);gpuSeconds+=elapsed(t);++gpuCalls;
            must(result.size()==size_t(rows),"GPU output extent");
            if(verify){
                for(int r=0;r<rows;++r)must(result[r]==row(r),"GPU integer classifier mismatch");
                ++exactChecks;
            }
            for(int r=0;r<rows;++r)y[r]=float(result[r])*xs*m.scales[r];
        } else pool.run(rows,[&](int a,int b){for(int r=a;r<b;++r)y[r]=float(row(r))*xs*m.scales[r];});
    }
    Embed embedding(){if(!compact)return {};return [this](float* y,int token){bank->embed(y,model.emb,token);};}
    ClassifyTop topFunction(){if(!topGpu&&!reducedGpu&&!dynamicGpu)return {};return [this](const float* x,int cols){
        auto t=Clock::now();int id;
        if(dynamicGpu){packGroups(x,cols,32);id=dynamicGpu(model.cls,input,actScales,nullptr);}
        else if(reducedGpu){
            const auto group=bank->matrices.at(model.cls).group;
            if(group)packGroups(x,cols,group);
            else {actScales.resize(1);actScales[0]=packActivation(x,cols,input);}
            id=reducedGpu(input,actScales);
        }else {float xs=packActivation(x,cols,input);id=topGpu(input,xs);}gpuSeconds+=elapsed(t);++gpuCalls;
        return id;
    };}
    BatchMatMul batchFunction(){if(!dynamicBatch)return {};return [this](const std::vector<Projection>& p,const float* x){
        must(!p.empty(),"Empty projection batch");
        bool resident=true;for(const auto& a:p)resident=resident&&a.cols==p.front().cols&&dynamicOffsets.count(a.offset);
        if(!resident){for(const auto& a:p)run(a.out,a.offset,x,a.rows,a.cols);return;}
        packGroups(x,p.front().cols,32);auto t=Clock::now();dynamicBatch(p,input,actScales);gpuSeconds+=elapsed(t);++gpuCalls;
    };}
    FfnMatMul ffnFunction(){if(!dynamicFfn)return {};return [this](float* y,size_t g,size_t u,size_t d,const float* x,int cols,int){
        if(!dynamicOffsets.count(g)||!dynamicOffsets.count(u)||!dynamicOffsets.count(d))return false;
        packGroups(x,cols,32);auto t=Clock::now();dynamicFfn(y,g,u,d,input,actScales);gpuSeconds+=elapsed(t);++gpuCalls;return true;
    };}
    MatMul function(){return [this](float* y,size_t o,const float* x,int r,int c){run(y,o,x,r,c);};}
};
struct Ref {std::vector<int> ids;std::vector<std::vector<float>> logits;};
struct Generation{std::vector<int> ids;std::string text;double prefill=0,decode=0;unsigned passes=0;};
Generation generate(const Model& m,Backend& b,Dot dot,const Tokenizer& tok,const std::vector<int>& prompt,const std::function<bool()>& go){
    State state(m,dot,b.function(),b.embedding(),b.topFunction(),b.batchFunction(),b.ffnFunction());Generation g;
    int next=0;auto t=Clock::now();
    for(int id:prompt){must(go(),"Stopped during prefill");next=state.stepTop(id);}
    g.prefill=elapsed(t);t=Clock::now();int prev=prompt.back();
    for(unsigned i=0;i<64;++i){
        must(go(),"Stopped during decode");if(next==1||next==2)break;g.ids.push_back(next);g.text+=tok.decode(prev,next);prev=next;
        if(i+1<64){next=state.stepTop(next);++g.passes;}
    }
    g.decode=elapsed(t);return g;
}
void printGeneration(std::wostream& o,const Generation& g,const std::vector<int>& prompt,const std::string& text){
    o<<L"Prefill: "<<prompt.size()/std::max(g.prefill,1e-9)<<L" tok/s; "<<g.prefill*1000<<L" ms\n"
      <<L"Decode: "<<g.passes/std::max(g.decode,1e-9)<<L" tok/s; "<<g.decode*1000<<L" ms; "<<g.passes<<L" forwards; "<<g.ids.size()<<L" generated tokens\nIDs:";
    for(int id:g.ids)o<<L" "<<id;
    o<<L"\nStory: "<<wide(text+g.text)<<L"\n";
}
void validate(std::wostream& o,const Model& m,Backend& b,Dot dot,const std::vector<int>& feed,const Ref& ref,const std::function<bool()>& go,bool exact){
    State state(m,dot,b.function(),b.embedding());double maxRel=0,avgRel=0,maxAbs=0;unsigned top=0;
    b.verify=true;
    for(size_t p=0;p<feed.size();++p){
        must(go(),"Stopped during teacher-forced validation");const auto& y=state.step(feed[p]);const auto& x=ref.logits[p];
        double err=0,mag=0;
        for(size_t j=0;j<x.size();++j){double d=double(y[j])-x[j];err+=d*d;mag+=double(x[j])*x[j];maxAbs=std::max(maxAbs,std::abs(d));}
        double rel=std::sqrt(err/std::max(mag,1e-20));maxRel=std::max(maxRel,rel);avgRel+=rel;top+=argmax(x)==argmax(y);
    }
    b.verify=false;
    o<<L"Teacher-forced logits: "<<feed.size()<<L" positions; top-1 "<<top<<L"/"<<feed.size()<<L"; mean relative L2 "<<std::scientific<<avgRel/feed.size()<<L"; max "<<maxRel<<L"; max abs "<<maxAbs<<std::fixed<<L"\n";
    if(exact)must(maxRel<1e-5&&maxAbs<1e-3&&top==feed.size(),"FP32 parallel numerical mismatch");
    if(b.gpu)o<<L"GPU exact integer classifier comparisons: "<<b.exactChecks<<L" PASS (all rows each position)\n";
}
}
PackedMatrix packMatrix(const float* w,int rows,int cols,int bits,int group){
    must(rows>0&&rows<=32000&&cols>0&&cols<=2048&&(bits==4||bits==8),"Packed matrix dimensions");
    must(group==0||(bits==4&&group==32),"Unsupported group");
    PackedMatrix m;m.rows=rows;m.cols=cols;m.bits=bits;m.group=group;m.scales.resize(size_t(rows)*m.groups());m.weights.resize(size_t(rows)*m.stride());
    int max=bits==4?7:127;
    for(int r=0;r<rows;++r){
        const float* p=w+size_t(r)*cols;
        auto* dst=m.weights.data()+size_t(r)*m.stride();
        for(int j=0;j<m.groups();++j){
            int lo=group?j*group:0,hi=group?std::min(cols,lo+group):cols;
            float a=0;
            for(int i=lo;i<hi;++i){must(std::isfinite(p[i]),"Invalid weight");a=std::max(a,std::abs(p[i]));}
            float scale=a>0?a/max:1;if(scale==0)scale=1;m.scales[size_t(r)*m.groups()+j]=scale;
            for(int i=lo;i<hi;++i){int v=quant(p[i],scale,max);if(bits==8)dst[i]=uint8_t(v);else dst[i/2]|=uint8_t((v&15)<<((i&1)*4));}
        }
    }
    return m;
}
float packActivation(const float* x,int n,std::vector<int8_t>& out){
    out.resize(n);float a=0;for(int i=0;i<n;++i){must(std::isfinite(x[i]),"Invalid activation");a=std::max(a,std::abs(x[i]));}
    float s=a>0?a/127:1;if(s==0)s=1;for(int i=0;i<n;++i)out[i]=int8_t(quant(x[i],s,127));return s;
}
int32_t packedScalar(const uint8_t* w,const int8_t* x,int n,int bits){
    int32_t sum=0;for(int i=0;i<n;++i){int v=bits==8?w[i]:(w[i/2]>>((i&1)*4))&15;int half=bits==8?128:8;if(v>=half)v-=2*half;sum+=v*int(x[i]);}return sum;
}
void quantReport(std::wostream& o,Bytes& bytes,const Bytes& tokenizer,bool simd,const std::function<bool()>& go,const GpuFactory& factory,const TopFactory& topFactory,const std::function<void(const wchar_t*)>& snapshot,const GroupTopFactory& reducedFactory){
    must(go(),"App memory guard");auto start=Clock::now();Model m(bytes);auto& c=m.c;
    must(c.d==288&&c.h==768&&c.l==6&&c.heads==6&&c.kv==6&&c.vocab==32000&&c.seq==256&&c.tied,"Expected stories15M legacy FP32");
    Tokenizer tok(tokenizer,c.vocab);const std::string text="Once upon a time, there was a little robot";auto prompt=tok.encode(text);
    must(prompt.size()+64<=size_t(c.seq),"Context");
    Dot dot=simd?simdDot:scalarDot;
    o<<std::fixed<<std::setprecision(3)<<L"TinyStories 15M, real pretrained weights. CPU "<<(simd?L"AVX2/FMA":L"scalar")<<L".\nParse/tokenizer: "<<elapsed(start)*1000<<L" ms\n";
    Ref ref;std::vector<int> feed=prompt;
    {Backend b(m,nullptr,1,simd);State s(m,dot,b.function());
     for(int id:prompt){must(go(),"Stopped in reference prompt");ref.logits.push_back(s.step(id));}
     for(unsigned i=0;i<16;++i){int id=argmax(ref.logits.back());if(id==1||id==2)break;feed.push_back(id);must(go(),"Stopped in reference decode");ref.logits.push_back(s.step(id));}
     o<<L"\nFP32 CPU 1 thread (reference)\n";auto g=generate(m,b,dot,tok,prompt,go);ref.ids=g.ids;printGeneration(o,g,prompt,text);}
    unsigned available=std::max(1u,std::min(8u,std::thread::hardware_concurrency()));
    std::vector<int> cpuW4Ids;
    auto reduced=[&](const Bank& bank,bool compact,const std::vector<int>& expected){
        if(!reducedFactory)return;
        o<<L"\nGPU two-stage greedy classifier, "<<(compact?L"compact group32":L"rowwise")<<L"; 8-byte readback\n";
        for(unsigned n:{1u,2u,4u,8u})if(n<=available){
            try{
                must(go(),"App memory guard");
                Backend cpu(m,&bank,n,simd),gpu(m,&bank,n,simd);cpu.compact=gpu.compact=compact;
                gpu.reducedGpu=reducedFactory(bank.matrices.at(m.cls),go);
                must(bool(gpu.reducedGpu),"Reduced classifier unavailable");
                State cs(m,dot,cpu.function(),cpu.embedding()),gs(m,dot,gpu.function(),gpu.embedding(),gpu.topFunction());
                for(int id:feed){must(go(),"Guard during reduced validation");must(cs.stepTop(id)==gs.stepTop(id),"Reduced GPU top token mismatch");}
                o<<L"GPU top token validation: "<<feed.size()<<L" PASS against same CPU quantization; workers "<<n<<L"\n";
                gpu.gpuCalls=0;gpu.gpuSeconds=0;
                auto g=generate(m,gpu,dot,tok,prompt,go);printGeneration(o,g,prompt,text);
                o<<L"Greedy sequence identical to same CPU quantization: "<<(g.ids==expected?L"YES":L"NO")<<L"\n";
                o<<L"GPU classifier wall: "<<gpu.gpuSeconds*1000<<L" ms; calls "<<gpu.gpuCalls<<L"; readback 8 bytes/token\n";
                must(g.ids==expected,"Reduced GPU generated sequence mismatch");
            }catch(const std::exception& e){o<<L"GPU reduced experiment stopped: "<<wide(e.what())<<L"\n";break;}
        }
    };
    auto run=[&](const Bank* bank,unsigned n, const GpuFactory& gpu){
        must(go(),"App memory guard");auto t=Clock::now();Backend b(m,bank,n,simd);
        if(gpu)b.gpu=gpu(bank->matrices.at(m.cls),go);
        o<<L"Workers/setup: "<<n<<L"; "<<elapsed(t)*1000<<L" ms\n";
        validate(o,m,b,dot,feed,ref,go,!bank);
        b.gpuCalls=0;b.gpuSeconds=0;auto g=generate(m,b,dot,tok,prompt,go);
        printGeneration(o,g,prompt,text);o<<L"Greedy sequence identical to FP32: "<<(g.ids==ref.ids?L"YES":L"NO")<<L"\n";
        if(bank&&!b.gpu&&bank->matrices.at(m.cls).bits==4&&n==1)cpuW4Ids=g.ids;
        if(b.gpu)o<<L"Greedy sequence identical to CPU W4A8: "<<(g.ids==cpuW4Ids?L"YES":L"NO")<<L"\n";
        if(b.gpu)o<<L"GPU classifier calls "<<b.gpuCalls<<L"; cumulative classifier wall (input/dispatch/readback) "<<b.gpuSeconds*1000<<L" ms\n";
    };
    for(unsigned n:{4u,8u})if(n<=available){o<<L"\nFP32 CPU persistent "<<n<<L" workers\n";run(nullptr,n,{});}
    for(int bits:{8,4}){
        must(go(),"Guard before quantization");auto t=Clock::now();Bank bank(m,bits,go);
        o<<L"\nW"<<bits<<L"A8: packed matrix weights + row scales "<<bank.bytes()/1048576.0<<L" MiB; quantization "<<elapsed(t)*1000<<L" ms\n";
        o<<L"FP32 embeddings/norm/KV; original checkpoint retained for comparisons (not compressed total resident memory).\n";
        for(unsigned n:{1u,2u,4u,8u})if(n<=available){o<<L"CPU W"<<bits<<L"A8 persistent "<<n<<L" workers\n";run(&bank,n,{});}
        if(bits==4&&!factory)o<<L"GPU classifier skipped: SM6.4 shader unavailable.\n";
        if(bits==4&&factory){
            o<<L"\nHYBRID W4A8: GPU classifier (32000 x 288), CPU other projections/attention\n";
            try{run(&bank,std::min(4u,available),factory);}
            catch(const std::exception& e){o<<L"GPU experiment stopped: "<<wide(e.what())<<L"\n";}
        }
        if(bits==4&&topFactory){
            o<<L"\nHYBRID W4A8 GPU tiled classifier, partial maxima readback (greedy only)\n";
            try{
                Backend cpu(m,&bank,1,simd),gpu(m,&bank,std::min(2u,available),simd);
                gpu.topGpu=topFactory(bank.matrices.at(m.cls),go);
                State cs(m,dot,cpu.function()),gs(m,dot,gpu.function(),{},gpu.topFunction());
                for(int id:feed){
                    must(go(),"Stopped during GPU top validation");
                    must(cs.stepTop(id)==gs.stepTop(id),"GPU top token mismatch");
                }
                o<<L"GPU top token validation: "<<feed.size()<<L" PASS against CPU W4A8\n";
                gpu.gpuCalls=0;gpu.gpuSeconds=0;
                auto g=generate(m,gpu,dot,tok,prompt,go);printGeneration(o,g,prompt,text);
                o<<L"Greedy sequence identical to CPU W4A8: "<<(g.ids==cpuW4Ids?L"YES":L"NO")<<L"\n";
                o<<L"GPU classifier wall: "<<gpu.gpuSeconds*1000<<L" ms; calls "<<gpu.gpuCalls<<L"; readback 16000 bytes/token vs 128000\n";
            }catch(const std::exception& e){o<<L"GPU top experiment stopped: "<<wide(e.what())<<L"\n";}
        }
        if(bits==4)reduced(bank,false,cpuW4Ids);
    }
    // Final experiment: compact model has only norm vectors in FP32, groupwise packed
    // projections AND tied token embeddings. Old offsets remain the packed bank keys.
    {
        must(go(),"Guard before compact quantization");auto t=Clock::now();Bank bank(m,4,go,32);
        if(snapshot)snapshot(L"Before release of FP32 checkpoint");
        std::vector<float> norms;
        for(size_t off:{m.an,m.fn})norms.insert(norms.end(),m.data.begin()+off,m.data.begin()+off+size_t(c.l)*c.d);
        norms.insert(norms.end(),m.data.begin()+m.norm,m.data.begin()+m.norm+c.d);
        m.an=0;m.fn=size_t(c.l)*c.d;m.norm=2*size_t(c.l)*c.d;
        m.data.swap(norms);std::vector<float>().swap(norms);Bytes().swap(bytes);
        if(snapshot)snapshot(L"After release of FP32 checkpoint");
        o<<L"\nCOMPACT W4A8 group32: quantized tied embeddings, weights and per-group scales; FP32 norms/KV\n"
          <<L"Packed weights + scales + norms: "<<(bank.bytes()+m.data.size()*4)/1048576.0<<L" MiB; conversion "<<elapsed(t)*1000<<L" ms\n"
          <<L"Original checkpoint bytes retained: "<<bytes.size()<<L"; FP32 norm floats retained: "<<m.data.size()<<L"\n";
        std::vector<int> compactIds;
        for(unsigned n:{1u,2u,4u,8u})if(n<=available){
            Backend b(m,&bank,n,simd);b.compact=true;
            o<<L"CPU compact group32 workers: "<<n<<L"\n";
            validate(o,m,b,dot,feed,ref,go,false);
            auto g=generate(m,b,dot,tok,prompt,go);printGeneration(o,g,prompt,text);
            if(n==1)compactIds=g.ids;
            o<<L"Greedy sequence identical to FP32: "<<(g.ids==ref.ids?L"YES":L"NO")<<L"\n";
        }
        reduced(bank,true,compactIds);
    }
    o<<L"Timing: wall clock forward tokens/s, same prompt, greedy; excludes model load, quantization and validation. Quality diagnostics are one fixed trajectory, not general model accuracy.\n";
}
void advancedReport(std::wostream& o,uint64_t size,const ReadExact& read,const Bytes& tokenizer,bool simd,const std::function<bool()>& go,const DynamicFactory& factory,const Checkpoint& checkpoint,const BatchFactory& batchFactory,const GpuBudget& budget,const FusedFactory& fusedFactory){
    auto save=[&](const wchar_t* label){if(checkpoint)checkpoint(label);};
    must(size>=36&&size<=2304ull*1048576,"Compact file size outside 2304 MiB cap");
    uint64_t remaining=size;
    auto get=[&](void* p,size_t n){must(n<=remaining&&go(),"Truncated compact file or memory guard");read(static_cast<uint8_t*>(p),n);remaining-=n;};
    char magic[8];get(magic,8);bool extended=std::memcmp(magic,"CGQ03101",8)==0;must(extended||std::memcmp(magic,"CGQ03001",8)==0,"Invalid compact magic");
    int32_t hdr[7];get(hdr,sizeof(hdr));must(hdr[5]>=-32000&&hdr[5]<=32000&&hdr[5]!=0,"Invalid compact vocabulary");
    Config c{hdr[0],hdr[1],hdr[2],hdr[3],hdr[4],std::abs(hdr[5]),hdr[6],hdr[5]>0};if(extended){get(&c.eps,4);get(&c.rope,4);}Model m(c);
    Bank bank;struct Shape{size_t key;int rows,cols;};std::vector<Shape> shapes;
    const size_t d=c.d,h=c.h,kvd=d/c.heads*c.kv;
    auto add=[&](size_t key,int rows,int cols){shapes.push_back({key,rows,cols});};
    add(m.emb,c.vocab,c.d);
    std::vector<size_t> extra;
    for(int i=0;i<c.l;++i){
        size_t l=i;add(m.q+l*d*d,c.d,c.d);add(m.k+l*kvd*d,int(kvd),c.d);add(m.v+l*kvd*d,int(kvd),c.d);add(m.o+l*d*d,c.d,c.d);
        add(m.w1+l*h*d,c.h,c.d);add(m.w2+l*d*h,c.d,c.h);add(m.w3+l*h*d,c.h,c.d);extra.push_back(m.w2+l*d*h);
    }
    if(!c.tied)add(m.cls,c.vocab,c.d);
    uint64_t expected=m.data.size()*4,params=m.data.size();
    for(auto& sh:shapes){uint64_t count=uint64_t(sh.rows)*sh.cols;params+=count;expected+=count/2+count/32*4;}
    must(expected==remaining,"Compact file layout/size mismatch");
    const uint64_t kvBytes=uint64_t(c.l)*c.seq*kvd*8;
    must(kvBytes<=192ull*1048576,"KV cache exceeds 192 MiB cap");
    o<<std::fixed<<std::setprecision(3)<<(extended?L"CGQ03101 | ":L"CGQ03001 | ")<<params/1000000.0<<L" M parameters | "<<c.l<<L" layers; hidden "<<c.d<<L"; FFN "<<c.h<<L"; vocab "<<c.vocab<<L"; context "<<c.seq<<L"\n"
      <<L"RMS epsilon "<<std::scientific<<c.eps<<std::fixed<<L"; RoPE base "<<c.rope<<L"\n"
      <<L"Packed weights + scales + norms: "<<expected/1048576.0<<L" MiB; KV cache "<<kvBytes/1048576.0<<L" MiB\n";
    save(L"Header validated; loading compact weights");
    get(m.data.data(),m.data.size()*4);for(float f:m.data)must(std::isfinite(f),"Nonfinite norm");
    for(auto& sh:shapes){
        must(go(),"Guard before packed allocation");
        PackedMatrix p;p.rows=sh.rows;p.cols=sh.cols;p.bits=4;p.group=32;
        p.weights.resize(size_t(p.rows)*p.stride());p.scales.resize(size_t(p.rows)*p.groups());
        get(p.weights.data(),p.weights.size());get(p.scales.data(),p.scales.size()*4);
        for(float f:p.scales)must(std::isfinite(f)&&f>0,"Invalid group scale");
        must(bank.matrices.emplace(sh.key,std::move(p)).second,"Duplicate matrix");
    }
    must(remaining==0,"Trailing compact bytes");
    Tokenizer tok(tokenizer,c.vocab);const std::string text="Once upon a time, there was a little robot";auto prompt=tok.encode(text);
    must(prompt.size()+64<=size_t(c.seq),"Context too short");
    auto dot=simd?simdDot:scalarDot;unsigned available=std::max(1u,std::min(8u,std::thread::hardware_concurrency()));
    std::vector<int> reference;std::vector<int> feed=prompt;std::vector<std::vector<float>> truth;
    double best=0;unsigned winner=1;
    auto bench=[&](Backend& b){auto g=generate(m,b,dot,tok,prompt,go);printGeneration(o,g,prompt,text);return g;};
    for(unsigned n:{1u,2u,4u,8u})if(n<=available){
        o<<L"\nCPU compact group32 workers "<<n<<L"\n";save(L"Starting CPU configuration");
        Backend b(m,&bank,n,simd);b.compact=true;
        auto g=bench(b);
        if(n==1){reference=g.ids;for(size_t i=0;i<std::min<size_t>(8,g.ids.size());++i)feed.push_back(g.ids[i]);}
        else must(reference==g.ids,"CPU worker sequence mismatch");
        double speed=g.passes/std::max(g.decode,1e-9);if(speed>best){best=speed;winner=n;}
        save(L"CPU configuration complete");
    }
    o<<L"Best CPU workers "<<winner<<L"; "<<best<<L" tok/s\n";
    std::wstring bestPath=L"CPU only";double bestOverall=best;
    // Capture full CPU logits on a fixed teacher-forced trajectory. Compare GPU projections before timing.
    if(factory||batchFactory){Backend b(m,&bank,winner,simd);b.compact=true;State state(m,dot,b.function(),b.embedding());
     for(int id:feed){must(go(),"Guard during reference");truth.push_back(state.step(id));}}
    if(factory||batchFactory)for(int mode=0;mode<(fusedFactory?4:batchFactory?3:2);++mode){
        if(mode<2&&!factory)continue;
        try{
            std::vector<size_t> selected{m.cls};if(mode==1)selected.insert(selected.end(),extra.begin(),extra.end());
            if(mode>=2)for(auto& sh:shapes)if(sh.key!=m.cls&&sh.key!=m.emb)selected.push_back(sh.key);
            // Match on whole layers for QKV and FFN batching, not arbitrary matrices.
            auto bytes=[&](size_t k){const auto& p=bank.matrices.at(k);return (uint64_t(p.weights.size())+p.scales.size()*4+65535)&~uint64_t(65535);};
            uint64_t cap=budget?budget():UINT64_MAX, used=bytes(m.cls);
            must(used<=cap,"Classifier exceeds current GPU residency headroom");
            size_t keep=1, stride=mode>=2?7:1;
            while(keep+stride<=selected.size()){uint64_t chunk=0;for(size_t j=0;j<stride;++j)chunk+=bytes(selected[keep+j]);if(chunk>cap-used)break;used+=chunk;keep+=stride;}
            selected.resize(keep);
            if(mode>0)must(keep>1,"No additional projection group fits current GPU budget");
            o<<L"GPU resident weights (aligned) "<<used/1048576.0<<L" MiB; available cap "<<(budget?cap/1048576.0:0)<<L" MiB; selected matrices "<<keep<<L"; offloaded layers "<<(keep-1)/stride<<L"/"<<c.l<<L"\n";
            o<<L"\nGPU "<<(mode==3?L"fused GPU FFN + batched QKV":mode==2?L"all projections + batched QKV/gate-up":mode==1?L"classifier + FFN-down projections":L"classifier only")<<L"; CPU workers "<<winner<<L"\n";
            save(L"Starting GPU upload");
            Backend b(m,&bank,winner,simd);b.compact=true;b.dynamicGpu=mode==3?fusedFactory(bank.matrices,selected,m.cls,go,&b.dynamicBatch,&b.dynamicFfn):mode==2?batchFactory(bank.matrices,selected,m.cls,go,&b.dynamicBatch):factory(bank.matrices,selected,m.cls,go);
            if(mode==3)must(bool(b.dynamicFfn),"Fused FFN unavailable");
            if(mode>=2)must(bool(b.dynamicBatch),"GPU batch path unavailable");
            must(bool(b.dynamicGpu),"GPU session unavailable");b.dynamicOffsets.insert(selected.begin(),selected.end());
            {State state(m,dot,b.function(),b.embedding(),{},b.batchFunction(),b.ffnFunction());double worst=0,absMax=0;unsigned match=0;
             for(size_t i=0;i<feed.size();++i){must(go(),"Guard during GPU validation");const auto& y=state.step(feed[i]);const auto& x=truth[i];double err=0,mag=0;
                for(size_t j=0;j<x.size();++j){double delta=double(y[j])-x[j];err+=delta*delta;mag+=double(x[j])*x[j];absMax=std::max(absMax,std::abs(delta));}
                worst=std::max(worst,std::sqrt(err/std::max(mag,1e-20)));match+=argmax(x)==argmax(y);
             }
             o<<L"Full logits GPU vs same compact CPU: top-1 "<<match<<L"/"<<feed.size()<<L"; max rel L2 "<<std::scientific<<worst<<L"; max abs "<<absMax<<std::fixed<<L"\n";
             must(worst<1e-4&&absMax<1e-2&&match==feed.size(),"GPU full-logit mismatch");}
            {State state(m,dot,b.function(),b.embedding(),b.topFunction(),b.batchFunction(),b.ffnFunction());
             for(size_t i=0;i<feed.size();++i){must(go(),"Guard during top validation");must(state.stepTop(feed[i])==argmax(truth[i]),"GPU top mismatch");}}
            o<<L"GPU top validation PASS\n";save(L"GPU validation complete");
            b.gpuCalls=0;b.gpuSeconds=0;auto g=bench(b);o<<L"Greedy sequence identical to compact CPU: "<<(g.ids==reference?L"YES":L"NO")<<L"\n";
            o<<L"GPU submissions (inference) "<<b.gpuCalls<<L"; dispatch/upload/readback wall "<<b.gpuSeconds*1000<<L" ms\n";
            must(g.ids==reference,"GPU greedy mismatch");
            double speed=g.passes/std::max(g.decode,1e-9);if(speed>bestOverall){bestOverall=speed;bestPath=mode==3?L"GPU fused FFN (resident layers)":mode==2?L"GPU batched resident layers":mode==1?L"GPU classifier + FFN-down":L"GPU classifier only";}
            save(L"GPU configuration complete");
        }catch(const std::exception& e){o<<L"GPU experimental path stopped: "<<wide(e.what())<<L"\n";save(L"GPU path stopped; CPU result retained");}
    }else o<<L"GPU shaders unavailable; CPU only\n";
    o<<L"Fastest validated configuration: "<<bestPath<<L"; "<<bestOverall<<L" tok/s\n";
    o<<L"Completed compact inference. Agreement measures implementation consistency, not FP32 model quality.\n";save(L"Complete");
}

}}
