// Independent C++ implementation of the original llama2.c legacy file layout.
// Format reference: https://github.com/karpathy/llama2.c (MIT).
#include "tiny_llm.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
namespace cg { namespace tiny {
namespace {
using Clock=std::chrono::steady_clock;
double elapsed(Clock::time_point t){return std::chrono::duration<double>(Clock::now()-t).count();}
void require(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
struct Reader {
    const Bytes& bytes; size_t p=0;
    template<class T>T get(){require(p<=bytes.size()&&sizeof(T)<=bytes.size()-p,"Truncated binary");T x;std::memcpy(&x,bytes.data()+p,sizeof(T));p+=sizeof(T);return x;}
    std::string str(size_t n){require(p<=bytes.size()&&n<=bytes.size()-p,"Truncated tokenizer");std::string s(reinterpret_cast<const char*>(bytes.data()+p),n);p+=n;return s;}
};
void mat(float* out,const float* w,const float* x,int rows,int cols,Dot dot){
    for(int i=0;i<rows;++i)out[i]=dot(w+size_t(i)*cols,x,cols);
}
void rms(float* out,const float* x,const float* w,int n,float eps){
    double sum=0;for(int i=0;i<n;++i)sum+=double(x[i])*x[i];
    float scale=float(1.0/std::sqrt(sum/n+eps));
    for(int i=0;i<n;++i)out[i]=x[i]*scale*w[i];
}
std::wstring printable(const std::string& s){
    // Report carries ASCII safely; preserve other bytes as hex escapes.
    std::wostringstream o;
    for(unsigned char b:s){if(b>=32&&b<127)o<<wchar_t(b);else if(b==10)o<<L'\n';else if(b==9)o<<L' ';else o<<L"\\x"<<std::hex<<std::setw(2)<<std::setfill(L'0')<<unsigned(b)<<std::dec;}
    return o.str();
}
int argmax(const std::vector<float>& a){return int(std::max_element(a.begin(),a.end())-a.begin());}
}
float scalarDot(const float* a,const float* b,int n){float sum=0;for(int i=0;i<n;++i)sum+=a[i]*b[i];return sum;}
Model::Model(const Bytes& bytes){
    require(sizeof(float)==4&&sizeof(int32_t)==4,"Unsupported numeric format");
    require(bytes.size()<=128u*1024*1024,"Checkpoint exceeds 128 MiB cap");
    Reader rd{bytes};
    c.d=rd.get<int32_t>();c.h=rd.get<int32_t>();c.l=rd.get<int32_t>();c.heads=rd.get<int32_t>();c.kv=rd.get<int32_t>();
    const int vsize=rd.get<int32_t>();c.seq=rd.get<int32_t>();
    require(vsize!=0&&vsize>=-32000&&vsize<=32000,"Invalid vocabulary");
    c.tied=vsize>0;c.vocab=vsize>0?vsize:-vsize;
    require(c.d>0&&c.d<=768&&c.h>0&&c.h<=2048&&c.l>0&&c.l<=12&&c.heads>0&&c.heads<=32&&c.kv>0&&c.kv<=c.heads&&c.d%c.heads==0&&c.heads%c.kv==0&&(c.d/c.heads)%2==0&&c.vocab>=3&&c.seq>0&&c.seq<=512,"Unsupported checkpoint dimensions");
    const size_t d=c.d,h=c.h,l=c.l,kvd=size_t(c.d/c.heads)*c.kv;
    size_t p=0;auto take=[&](size_t n){size_t off=p;p+=n;return off;};
    emb=take(size_t(c.vocab)*d);an=take(l*d);q=take(l*d*d);k=take(l*kvd*d);v=take(l*kvd*d);o=take(l*d*d);
    fn=take(l*d);w1=take(l*h*d);w2=take(l*d*h);w3=take(l*h*d);norm=take(d);
    take(size_t(c.seq)*(c.d/c.heads)); // legacy RoPE tables, recomputed
    cls=c.tied?emb:take(size_t(c.vocab)*d);
    require(p==(bytes.size()-rd.p)/4&&(bytes.size()-rd.p)%4==0,"Checkpoint size/layout mismatch");
    data.resize(p);std::memcpy(data.data(),bytes.data()+rd.p,p*4);
    for(float f:data)require(std::isfinite(f),"Nonfinite checkpoint value");
}
Model::Model(Config cfg):c(cfg){
    require(c.d>=32&&c.d<=4096&&c.d%32==0&&c.h>=32&&c.h<=12288&&c.h%32==0&&c.l>=1&&c.l<=48&&c.heads>=1&&c.heads<=64&&c.kv>=1&&c.kv<=c.heads&&c.d%c.heads==0&&c.heads%c.kv==0&&(c.d/c.heads)%2==0&&c.vocab>=3&&c.vocab<=32000&&c.seq>=32&&c.seq<=512&&std::isfinite(c.eps)&&c.eps>0&&c.eps<=0.01f&&std::isfinite(c.rope)&&c.rope>=1000.f&&c.rope<=10000000.f,"Unsupported compact dimensions");
    const size_t d=c.d,h=c.h,l=c.l,kvd=size_t(c.d/c.heads)*c.kv;
    size_t p=0;auto take=[&](size_t n){size_t off=p;p+=n;return off;};
    emb=take(size_t(c.vocab)*d);take(l*d);q=take(l*d*d);k=take(l*kvd*d);v=take(l*kvd*d);o=take(l*d*d);
    take(l*d);w1=take(l*h*d);w2=take(l*d*h);w3=take(l*h*d);take(d);take(size_t(c.seq)*(c.d/c.heads));
    cls=c.tied?emb:take(size_t(c.vocab)*d);
    an=0;fn=l*d;norm=2*l*d;
    data.resize(2*l*d+d);
}
Tokenizer::Tokenizer(const Bytes& bytes,int vocab){
    require(vocab>=3&&vocab<=32000&&bytes.size()<=8u*1024*1024,"Invalid tokenizer size");
    Reader rd{bytes};auto longest=rd.get<uint32_t>();require(longest>0&&longest<=4096,"Invalid max token length");
    pieces.reserve(vocab);scores.reserve(vocab);
    for(int i=0;i<vocab;++i){auto s=rd.get<float>();auto n=rd.get<uint32_t>();require(std::isfinite(s)&&n<=longest,"Invalid tokenizer entry");scores.push_back(s);pieces.push_back(rd.str(n));}
    require(rd.p==bytes.size(),"Unexpected trailing tokenizer data");
}
std::vector<int> Tokenizer::encode(const std::string& prompt)const{
    require(prompt.size()<=256,"Prompt exceeds 256 bytes");
    std::unordered_map<std::string,int> ids;
    for(int i=0;i<int(pieces.size());++i)ids.emplace(pieces[i],i);
    auto lookup=[&](const std::string& s){auto it=ids.find(s);return it==ids.end()?-1:it->second;};
    std::vector<int> toks{1};
    if(prompt.empty())return toks;
    int space=lookup(" ");require(space>=0,"Tokenizer missing space");toks.push_back(space);
    // This experiment accepts an ASCII prompt only; raw byte fallback matches Llama vocab.
    for(unsigned char ch:prompt){require(ch>=32&&ch<127,"Only printable ASCII prompt supported");int id=lookup(std::string(1,char(ch)));if(id<0){id=ch+3;require(id<int(pieces.size()),"Tokenizer missing byte fallback");}toks.push_back(id);}
    while(true){
        int best=-1,at=-1;float score=-std::numeric_limits<float>::infinity();
        for(size_t i=1;i+1<toks.size();++i){int id=lookup(pieces[toks[i]]+pieces[toks[i+1]]);if(id>=3&&scores[id]>score){score=scores[id];best=id;at=int(i);}}
        if(at<0)break;
        toks[at]=best;toks.erase(toks.begin()+at+1);
    }
    return toks;
}
std::string Tokenizer::decode(int prev,int token)const{
    require(token>=0&&token<int(pieces.size()),"Invalid token");
    if(token<=2)return {};
    auto s=pieces[token];
    if(prev==1&&!s.empty()&&s[0]==' ')s.erase(0,1);
    if(s.size()==6&&s.compare(0,3,"<0x")==0&&s[5]=='>'){
        auto hex=[](char c){return c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:c>='a'&&c<='f'?c-'a'+10:-1;};
        int hi=hex(s[3]),lo=hex(s[4]);if(hi>=0&&lo>=0)return std::string(1,char(hi*16+lo));
    }
    return s;
}
State::State(const Model& model,Dot f,MatMul b,Embed e,ClassifyTop t,BatchMatMul bm,FfnMatMul fm):m(model),dot(f),backend(std::move(b)),batch(std::move(bm)),ffn(std::move(fm)),embedding(std::move(e)),top(std::move(t)){
    const auto& c=m.c;int hs=c.d/c.heads,kvd=hs*c.kv;
    x.resize(c.d);n.resize(c.d);q.resize(c.d);a.resize(c.d);r.resize(c.d);u.resize(c.h);g.resize(c.h);logits.resize(c.vocab);
    keys.resize(size_t(c.l)*c.seq*kvd);values.resize(keys.size());att.resize(c.seq);
    cosines.resize(size_t(c.seq)*hs/2);sines.resize(cosines.size());
    for(int p=0;p<c.seq;++p)for(int j=0;j<hs/2;++j){float angle=float(p)/std::pow(c.rope,float(2*j)/hs);cosines[size_t(p)*(hs/2)+j]=std::cos(angle);sines[size_t(p)*(hs/2)+j]=std::sin(angle);}
}
void State::multiply(float* out,size_t off,const float* x,int rows,int cols){
    if(backend)backend(out,off,x,rows,cols);else mat(out,m.data.data()+off,x,rows,cols,dot);
}
void State::forward(int token){
    auto& c=m.c;const auto* w=m.data.data();int d=c.d,h=c.h,hs=d/c.heads,kvd=hs*c.kv,pos=position;
    require(pos<c.seq&&token>=0&&token<c.vocab,"Context or token out of range");
    if(embedding)embedding(x.data(),token);
    else std::copy(w+m.emb+size_t(token)*d,w+m.emb+size_t(token+1)*d,x.begin());
    for(int layer=0;layer<c.l;++layer){
        size_t l=layer,base=l*c.seq*kvd;float* key=keys.data()+base+size_t(pos)*kvd;float* val=values.data()+base+size_t(pos)*kvd;
        rms(n.data(),x.data(),w+m.an+l*d,d,c.eps);
        if(batch)batch({{q.data(),m.q+l*d*d,d,d},{key,m.k+l*kvd*d,kvd,d},{val,m.v+l*kvd*d,kvd,d}},n.data());
        else {multiply(q.data(),m.q+l*d*d,n.data(),d,d);multiply(key,m.k+l*kvd*d,n.data(),kvd,d);multiply(val,m.v+l*kvd*d,n.data(),kvd,d);}
        auto rotate=[&](float* arr,int count){for(int i=0;i<count;i+=2){auto idx=size_t(pos)*(hs/2)+(i%hs)/2;float re=arr[i],im=arr[i+1],cs=cosines[idx],sn=sines[idx];arr[i]=re*cs-im*sn;arr[i+1]=re*sn+im*cs;}};
        rotate(q.data(),d);rotate(key,kvd);
        for(int head=0;head<c.heads;++head){
            const int kvhead=head/(c.heads/c.kv);
            const float* query=q.data()+head*hs;
            for(int t=0;t<=pos;++t)att[t]=dot(query,keys.data()+base+size_t(t)*kvd+kvhead*hs,hs)/std::sqrt(float(hs));
            float maxv=*std::max_element(att.begin(),att.begin()+pos+1),total=0;
            for(int t=0;t<=pos;++t){att[t]=std::exp(att[t]-maxv);total+=att[t];}
            require(std::isfinite(total)&&total>0,"Invalid attention");
            float* out=a.data()+head*hs;std::fill(out,out+hs,0.f);
            for(int t=0;t<=pos;++t){const float* value=values.data()+base+size_t(t)*kvd+kvhead*hs;float weight=att[t]/total;for(int j=0;j<hs;++j)out[j]+=weight*value[j];}
        }
        multiply(r.data(),m.o+l*d*d,a.data(),d,d);for(int i=0;i<d;++i)x[i]+=r[i];
        rms(n.data(),x.data(),w+m.fn+l*d,d,c.eps);
        if(!ffn||!ffn(r.data(),m.w1+l*h*d,m.w3+l*h*d,m.w2+l*d*h,n.data(),d,h)){
        if(batch)batch({{u.data(),m.w1+l*h*d,h,d},{g.data(),m.w3+l*h*d,h,d}},n.data());
        else {multiply(u.data(),m.w1+l*h*d,n.data(),h,d);multiply(g.data(),m.w3+l*h*d,n.data(),h,d);}
        for(int i=0;i<h;++i)u[i]=(u[i]/(1.f+std::exp(-u[i])))*g[i];
        multiply(r.data(),m.w2+l*d*h,u.data(),d,h);}
        for(int i=0;i<d;++i)x[i]+=r[i];
    }
    rms(n.data(),x.data(),w+m.norm,d,c.eps);
    ++position;
}
const std::vector<float>& State::step(int token){
    forward(token);const auto& c=m.c;
    multiply(logits.data(),m.cls,n.data(),c.vocab,c.d);
    for(float f:logits)require(std::isfinite(f),"Nonfinite output logit");
    return logits;
}
int State::stepTop(int token){
    if(!top)return argmax(step(token));
    forward(token);int id=top(n.data(),m.c.d);require(id>=0&&id<m.c.vocab,"Invalid top token");return id;
}
std::wstring report(const Bytes& modelBytes,const Bytes& tokenizerBytes,bool simd,const std::function<bool()>& go){
    require(go(),"Stopped before model parse by memory/lifecycle");
    auto start=Clock::now();Model model(modelBytes);
    auto& c=model.c;
    require(c.d==288&&c.h==768&&c.l==6&&c.heads==6&&c.kv==6&&c.vocab==32000&&c.seq==256&&c.tied,"Expected stories15M legacy FP32 checkpoint");
    Tokenizer tokenizer(tokenizerBytes,c.vocab);
    const std::string prompt="Once upon a time, there was a little robot";
    auto tokens=tokenizer.encode(prompt);
    require(tokens.size()+64<=size_t(c.seq),"Prompt exceeds context");
    std::wostringstream out;out<<std::fixed<<std::setprecision(3);
    out<<L"Model: TinyStories 15M / karpathy/tinyllamas / legacy FP32\n"
       <<L"Architecture: "<<c.l<<L" layers; hidden "<<c.d<<L"; FFN "<<c.h<<L"; heads "<<c.heads<<L"; vocab "<<c.vocab<<L"; context "<<c.seq<<L"\n"
       <<L"Read/parse excluded from token timing. Parse + tokenizer: "<<elapsed(start)*1000<<L" ms\n"
       <<L"Checkpoint: "<<modelBytes.size()/1048576.0<<L" MiB\nPrompt: "<<printable(prompt)<<L"\nPrompt IDs:";
    for(int t:tokens)out<<L" "<<t;
    out<<L"\n";
    // Compare all logits after the same prompt, not just generated text.
    if(simd){
        State ref(model,scalarDot),fast(model,simdDot);
        double worst=0,rel=0;bool same=true;
        for(int t:tokens){require(go(),"Stopped in reference comparison");const auto& a=ref.step(t);const auto& b=fast.step(t);double err=0,mag=0;
            for(size_t i=0;i<a.size();++i){double delta=double(a[i])-b[i];worst=std::max(worst,std::abs(delta));err+=delta*delta;mag+=double(a[i])*a[i];}
            rel=std::max(rel,std::sqrt(err/std::max(mag,1e-20)));same=same&&argmax(a)==argmax(b);
        }
        out<<L"SIMD vs scalar prompt logits: max abs "<<worst<<L"; max rel L2 "<<std::scientific<<rel<<std::fixed<<L"; argmax agreement "<<(same?L"YES":L"NO")<<L"\n";
        if(rel>1e-4||worst>1e-2||!same){out<<L"SIMD validation FAILED; using scalar fallback\n";simd=false;}
        else out<<L"SIMD validation PASS\n";
    }
    std::vector<int> referenceIds;
    for(int pass=0;pass<(simd?2:1);++pass){
        require(go(),"Stopped before generation");bool fast=pass==1;
        State state(model,fast?simdDot:scalarDot);const std::vector<float>* logits=nullptr;
        auto t0=Clock::now();for(int token:tokens){require(go(),"Stopped during prompt");logits=&state.step(token);}
        double prefill=elapsed(t0);auto t1=Clock::now();
        std::string generated;std::vector<int> ids;int prev=tokens.back(),next=argmax(*logits);unsigned decodeSteps=0;bool eos=false;
        for(int i=0;i<64;++i){
            require(go(),"Stopped during generation");if(next==1||next==2){eos=true;break;}
            ids.push_back(next);generated+=tokenizer.decode(prev,next);prev=next;
            if(i+1<64){logits=&state.step(next);++decodeSteps;next=argmax(*logits);}
        }
        double secs=elapsed(t1);
        out<<L"\nBackend: CPU "<<(fast?L"AVX2/FMA":L"scalar")<<L" / 1 thread / FP32\n"
           <<L"KV cache: "<<state.cacheBytes()/1048576.0<<L" MiB\n"
           <<L"Prefill: "<<tokens.size()<<L" tokens; "<<prefill*1000<<L" ms; "<<tokens.size()/std::max(prefill,1e-9)<<L" tok/s\n"
           <<L"Generated: "<<ids.size()<<L" text tokens; "<<decodeSteps<<L" decode forward passes; "<<secs*1000<<L" ms\n"
           <<L"Decode throughput: "<<decodeSteps/std::max(secs,1e-9)<<L" forward tokens/s (includes greedy selection and text decode; first token produced by prefill)\n"
           <<L"Stop: "<<(eos?L"EOS/BOS":L"64-token cap")<<L"\nGenerated IDs:";
        for(int id:ids)out<<L" "<<id;
        out<<L"\nStory: "<<printable(prompt+generated)<<L"\n";
        if(!fast)referenceIds=ids;else out<<L"Greedy token sequence equals scalar: "<<(referenceIds==ids?L"YES":L"NO (floating point differences may change greedy choice)")<<L"\n";
    }
    out<<L"Completed real-model CPU inference; not a GPU benchmark. Greedy, no sampling or chat tuning.\n";
    return out.str();
}
}}
