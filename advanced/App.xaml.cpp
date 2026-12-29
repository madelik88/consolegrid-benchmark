#include "App.xaml.h"
#include "core.h"
#include "gpu.h"
#include "memory_validation.h"
#include "system_profile.h"
#include "performance.h"
#include "quantized.h"
#include "resident_quant.h"
#include "tiny_llm.h"
#include "tiny_llm_quant.h"
#include <windows.h>
#include <thread>
#include <memory>
#include <atomic>
#include <ppltasks.h>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <vector>
#include <cstdint>
#include <stdexcept>
#include <chrono>
#include <cstring>
using namespace Platform;
using namespace concurrency;
using namespace Windows::ApplicationModel;
using namespace Windows::Storage;
using namespace Windows::Storage::Streams;
using namespace Windows::System;
using namespace Windows::System::Threading;
using namespace Windows::UI::Core;
using namespace Windows::UI::Xaml;
using namespace Windows::UI::Xaml::Controls;
using namespace Windows::UI::Xaml::Media;
namespace {
constexpr uint64_t MiB=1024ull*1024;
std::atomic<bool> memoryInterrupted(false);
std::atomic<bool> budgetRequested(false);
std::wstring expectedLimit(){
    try{
        std::wostringstream o;o<<double(MemoryManager::ExpectedAppMemoryUsageLimit)/MiB<<L" MiB";
        return o.str();
    }catch(...){return L"unavailable";}
}
void memorySnapshot(std::wostringstream& o,const wchar_t* phase){
    o<<phase<<L": debugger "<<(IsDebuggerPresent()?L"attached":L"not attached")
     <<L"; usage "<<double(MemoryManager::AppMemoryUsage)/MiB
     <<L" MiB; current limit "<<double(MemoryManager::AppMemoryUsageLimit)/MiB
     <<L" MiB; expected limit "<<expectedLimit()<<L"\n";
}
void observeBudget(std::wostringstream& o,unsigned seconds){
    for(unsigned i=0;i<=seconds;++i){
        if(memoryInterrupted.load()){o<<L"Stopped: app lost foreground or memory limit dropped.\n";break;}
        o<<L"t="<<i<<L"s ";
        memorySnapshot(o,L"sample");
        if(i<seconds)std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}
void requestBudget(std::wostringstream& o){
    observeBudget(o,5);
    if(memoryInterrupted.load())return;
    uint64_t before=MemoryManager::AppMemoryUsageLimit;
    const auto request=cg::higherBudgetRequest(before);
    if(!IsDebuggerPresent()){o<<L"No request: debugger not attached. Use normal observation mode.\n";return;}
    if(!request){o<<L"No request: current budget already at least 4096 MiB.\n";return;}
    if(budgetRequested.exchange(true)){o<<L"Request already attempted in this process; relaunch to repeat.\n";return;}
    o<<L"Request to OS via documented TrySetAppMemoryUsageLimit: "<<request/MiB<<L" MiB\n";
    try{
        bool accepted=MemoryManager::TrySetAppMemoryUsageLimit(request);
        o<<L"API returned: "<<(accepted?L"true":L"false")<<L"\n";
    }catch(Exception^ e){o<<L"API error: "<<e->Message->Data()<<L"\n";}
    memorySnapshot(o,L"Immediately after request");
    observeBudget(o,10);
    o<<L"Final change in reported limit (MiB): "<<(double(MemoryManager::AppMemoryUsageLimit)-double(before))/MiB
     <<L"\nNo large allocation attempted; an accepted request is not proof of usable memory.\n";
}
void validateMemory(std::wostringstream& o){
    using namespace cg;
    memorySnapshot(o,L"Before validation");
    if(!IsDebuggerPresent()){o<<L"Skipped: attach debugger for this experimental validation.\n";return;}
    const uint64_t initial=MemoryManager::AppMemoryUsage;
    uint64_t retained=0,verified=0;
    std::vector<std::unique_ptr<uint8_t[]>> blocks;
    blocks.reserve(static_cast<size_t>(validationMax/validationBlock));
    auto safe=[&](uint64_t next){
        if(memoryInterrupted.load()||!IsDebuggerPresent())return false;
        auto level=MemoryManager::AppMemoryUsageLevel;
        if(level==AppMemoryUsageLevel::High||level==AppMemoryUsageLevel::OverLimit)return false;
        return hasValidationHeadroom(MemoryManager::AppMemoryUsage,MemoryManager::AppMemoryUsageLimit,initial,retained,next);
    };
    try{
        while(retained<validationMax){
            if(!safe(validationBlock)){o<<L"Stopped at safety reserve, pressure or lifecycle change.\n";break;}
            std::unique_ptr<uint8_t[]> block(new uint8_t[static_cast<size_t>(validationBlock)]);
            blocks.push_back(std::move(block));
            retained+=validationBlock;
            volatile uint8_t* p=blocks.back().get();
            const uint64_t index=blocks.size()-1;
            // Write one changing byte per 4 KiB page; no virtual reservation-only claim.
            for(uint64_t offset=0;offset<validationBlock;offset+=4096){
                if(offset%memoryMiB==0&&!safe(0))throw std::runtime_error("Memory pressure or lifecycle change during page write");
                p[offset]=pagePattern(index,offset/4096);
            }
            if(!safe(0))throw std::runtime_error("Memory pressure after write");
            o<<L"Touched retained payload "<<retained/MiB<<L" MiB; measured app usage "<<double(MemoryManager::AppMemoryUsage)/MiB<<L" MiB\n";
        }
        // Verify retained blocks together, rather than only testing each new allocation.
        if(!safe(0))throw std::runtime_error("Stopped before readback for safety");
        for(size_t i=0;i<blocks.size();++i){
            volatile uint8_t* p=blocks[i].get();
            for(uint64_t offset=0;offset<validationBlock;offset+=4096){
                if(offset%memoryMiB==0&&!safe(0))throw std::runtime_error("Memory pressure or lifecycle change during verification");
                if(p[offset]!=pagePattern(i,offset/4096))throw std::runtime_error("Page verification failed");
            }
            verified+=validationBlock;
        }
        o<<L"Page validation "<<(verified?L"PASS":L"SKIPPED")<<L"\n";
    }catch(const std::exception& ex){std::string what(ex.what());o<<L"Validation interrupted: "<<std::wstring(what.begin(),what.end())<<L"\n";}
    catch(...){o<<L"Validation interrupted by runtime.\n";}
    o<<L"Verified simultaneous CPU payload: "<<verified/MiB<<L" MiB out of "<<retained/MiB<<L" MiB allocated; target 1536 MiB, reserve 512 MiB.\n";
    blocks.clear();
    memorySnapshot(o,L"After release");
    o<<L"Page sampling only; not a full byte test or physical RAM inventory.\n";
}

std::vector<uint8_t> shader(String^ name){
    auto f=create_task(Package::Current->InstalledLocation->GetFileAsync(name)).get();
    auto buf=create_task(FileIO::ReadBufferAsync(f)).get();
    auto reader=DataReader::FromBuffer(buf);
    auto arr=ref new Array<unsigned char>(buf->Length);
    reader->ReadBytes(arr);
    return std::vector<uint8_t>(arr->Data,arr->Data+arr->Length);
}
std::wstring werror(const char* x){std::string s(x);return std::wstring(s.begin(),s.end());}

bool validPrivateHost(String^ value){
    std::wstring s(value->Data());
    if(s.empty()||s.size()>15)return false;
    unsigned octets[4]={};unsigned part=0,digits=0;
    for(wchar_t c:s){
        if(c==L'.'){if(!digits||part==3)return false;++part;digits=0;continue;}
        if(c<L'0'||c>L'9'||++digits>3)return false;
        octets[part]=octets[part]*10+unsigned(c-L'0');
        if(octets[part]>255)return false;
    }
    if(part!=3||!digits)return false;
    return octets[0]==10||(octets[0]==172&&octets[1]>=16&&octets[1]<=31)||(octets[0]==192&&octets[1]==168);
}
bool validCode(String^ value){
    if(value->Length()!=8)return false;
    for(wchar_t c:std::wstring(value->Data()))if(c<L'0'||c>L'9')return false;
    return true;
}
// Keep a single app-private record, tied to the exact private Mac address.
using namespace Windows::Security::Cryptography;
using namespace Windows::Security::Cryptography::Core;
String^ setting(String^ name){
    auto values=ApplicationData::Current->LocalSettings->Values;
    return values->HasKey(name)?dynamic_cast<String^>(values->Lookup(name)):nullptr;
}
Array<unsigned char>^ savedSecret(String^ host){
    auto record=setting(L"PairingV2");
    if(!record)return nullptr;
    std::wstring value(record->Data()),prefix=std::wstring(host->Data())+L"|";
    if(value.compare(0,prefix.size(),prefix)!=0)return nullptr;
    try{
        auto buffer=CryptographicBuffer::DecodeFromBase64String(ref new String(value.substr(prefix.size()).c_str()));
        Array<unsigned char>^ key=nullptr;CryptographicBuffer::CopyToByteArray(buffer,&key);
        return key&&key->Length==32?key:nullptr;
    }catch(...){return nullptr;}
}
void saveSecret(String^ host,Array<unsigned char>^ key){
    auto encoded=CryptographicBuffer::EncodeToBase64String(CryptographicBuffer::CreateFromByteArray(key));
    std::wstring value=std::wstring(host->Data())+L"|"+encoded->Data();
    ApplicationData::Current->LocalSettings->Values->Insert(L"PairingV2",ref new String(value.c_str()));
}
Array<unsigned char>^ proof(Array<unsigned char>^ key,Array<unsigned char>^ hello,
    Array<unsigned char>^ xnonce,Array<unsigned char>^ mnonce,unsigned char role){
    auto data=ref new Array<unsigned char>(77);
    std::memcpy(data->Data,"CGPAIR2|",8);
    std::memcpy(data->Data+8,hello->Data,4);
    std::memcpy(data->Data+12,xnonce->Data,32);
    std::memcpy(data->Data+44,mnonce->Data,32);
    data[76]=role;
    auto provider=MacAlgorithmProvider::OpenAlgorithm(MacAlgorithmNames::HmacSha256);
    auto signing=provider->CreateKey(CryptographicBuffer::CreateFromByteArray(key));
    auto signature=CryptographicEngine::Sign(signing,CryptographicBuffer::CreateFromByteArray(data));
    Array<unsigned char>^ out=nullptr;CryptographicBuffer::CopyToByteArray(signature,&out);return out;
}
bool sameProof(Array<unsigned char>^ a,Array<unsigned char>^ b){
    if(!a||!b||a->Length!=32||b->Length!=32)return false;
    unsigned diff=0;for(unsigned i=0;i<32;++i)diff|=a[i]^b[i];return diff==0;
}
std::wstring lanProbe(String^ host,String^ code,int mode){
    const bool remote=mode!=0,resident=mode>=2,blocked=mode==3,session=mode==4,monte=mode>=5&&mode<=7,montePersistent=mode==6||mode==7,monteGrouped=mode==7,digits=mode==8,transformer=mode==9,block=mode==10,stack=mode==11;
    using namespace Windows::Networking;
    using namespace Windows::Networking::Sockets;
    using Clock=std::chrono::steady_clock;
    if(!validPrivateHost(host))throw std::invalid_argument("Enter a private IPv4 address.");
    bool automatic=code->Length()==0;
    auto key=automatic?savedSecret(host):nullptr;
    if((automatic&&!key)||(!automatic&&!validCode(code)))throw std::invalid_argument("Enter a pairing code or use saved pairing.");
    auto socket=ref new StreamSocket();
    socket->Control->NoDelay=true;
    Windows::Foundation::TimeSpan deadline;deadline.Duration=remote?600000000LL:400000000LL;
    auto watchdog=ThreadPoolTimer::CreateTimer(ref new TimerElapsedHandler([socket](ThreadPoolTimer^){
        try{delete socket;}catch(...){}
    }),deadline);
    const char* phase="TCP connect";
    try{
        auto start=Clock::now();
        create_task(socket->ConnectAsync(ref new HostName(host),L"38421")).get();
        auto connectMs=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        auto writer=ref new DataWriter(socket->OutputStream);
        auto reader=ref new DataReader(socket->InputStream);
        reader->InputStreamOptions=InputStreamOptions::Partial;
        auto send=[writer](Array<unsigned char>^ bytes){
            unsigned offset=0;
            while(offset<bytes->Length){
                unsigned n=std::min(65536u,bytes->Length-offset);
                auto chunk=ref new Array<unsigned char>(n);
                std::memcpy(chunk->Data,bytes->Data+offset,n);
                writer->WriteBytes(chunk);
                if(create_task(writer->StoreAsync()).get()!=n)throw std::runtime_error("Incomplete send");
                offset+=n;
            }
        };
        auto receive=[reader](unsigned size){
            auto bytes=ref new Array<unsigned char>(size);
            unsigned offset=0;
            while(offset<size){
                unsigned request=std::min(65536u,size-offset);
                unsigned n=create_task(reader->LoadAsync(request)).get();
                if(!n||n>request)throw std::runtime_error("Peer closed before complete receive");
                auto chunk=ref new Array<unsigned char>(n);
                reader->ReadBytes(chunk);
                std::memcpy(bytes->Data+offset,chunk->Data,n);
                offset+=n;
            }
            return bytes;
        };
        phase="Pairing";
        auto hello=ref new Array<unsigned char>(12);
        hello[0]='C';hello[1]='G';hello[2]=stack?'S':block?'B':transformer?'F':digits?'I':monte?'C':(session?'P':(blocked?'T':(resident?'R':(remote?'M':'N'))));hello[3]=digits?'5':(monteGrouped?'3':(montePersistent?'2':'1'));
        if(automatic)std::memcpy(hello->Data+4,"AUTO0001",8);
        else for(unsigned i=0;i<8;++i)hello[4+i]=static_cast<unsigned char>(code->Data()[i]);
        send(hello);auto ack=receive(4);bool enrolled=false;
        if(automatic){
            if(std::memcmp(ack->Data,"CHL2",4)!=0)throw std::runtime_error("Saved pairing rejected; use --pair on Mac and enter the new code");
            auto mnonce=receive(32);Array<unsigned char>^ xnonce=nullptr;
            CryptographicBuffer::CopyToByteArray(CryptographicBuffer::GenerateRandom(32),&xnonce);
            send(xnonce);
            if(!sameProof(receive(32),proof(key,hello,xnonce,mnonce,'M')))throw std::runtime_error("Mac authentication failed; re-pair only on trusted LAN");
            send(proof(key,hello,xnonce,mnonce,'X'));ack=receive(4);
        }else if(std::memcmp(ack->Data,"KEY2",4)==0){
            key=receive(32);auto confirm=ref new Array<unsigned char>(4);
            std::memcpy(confirm->Data,"SAV2",4);send(confirm);ack=receive(4);enrolled=true;
        }
        if(ack[0]=='B'&&ack[1]=='A'&&ack[2]=='D'){
            if(ack[3]=='M')throw std::runtime_error("Mac helper and Xbox mode differ");
            if(ack[3]=='C')throw std::runtime_error("One-time code incorrect");
        }
        if(ack[0]!='O'||ack[1]!='K'||ack[2]!='A'||ack[3]!='Y')throw std::runtime_error("Pairing rejected");
        if(enrolled)saveSecret(host,key);
        ApplicationData::Current->LocalSettings->Values->Insert(L"MacAddress",host);

        if(stack){
            phase="Resident Transformer stack setup";
            auto h=receive(8);uint32_t rounds=0,layers=0;std::memcpy(&rounds,h->Data,4);std::memcpy(&layers,h->Data+4,4);
            if(!rounds||rounds>32||!layers||layers>8)throw std::runtime_error("Invalid stack rounds");
            auto usage=MemoryManager::AppMemoryUsage;auto cap=MemoryManager::AppMemoryUsageLimit;
            if(cap<=usage||cap-usage<128*MiB)throw std::runtime_error("Insufficient stack memory budget");
            std::vector<float> weights(164096u*layers);
            {auto data=receive(164096u*4*layers);std::memcpy(weights.data(),data->Data,164096u*4*layers);}
            unsigned cached=0,completed=0;uint64_t verified=0;
            auto us=[](double t){return static_cast<uint64_t>(t*1000000.0+0.5);};
            cg::stackSession(shader(L"transformer_stack.cso"),weights,layers,rounds,
                [&](double seconds){
                    auto msg=ref new Array<unsigned char>(12);uint64_t setup=us(seconds);
                    std::memcpy(msg->Data,"SRD1",4);std::memcpy(msg->Data+4,&setup,8);send(msg);
                },
                [&](unsigned& tokens,unsigned& offset,std::vector<float>& x){
                    phase="Stack input and cache position";auto req=receive(8);uint32_t fields[2]{};
                    std::memcpy(fields,req->Data,8);tokens=fields[0];offset=fields[1];
                    if(!tokens||tokens>128||offset>=128||tokens+offset>128||(offset&&offset!=cached))
                        throw std::runtime_error("Invalid stack cache append");
                    x.resize(tokens*128);auto data=receive(tokens*128u*4);std::memcpy(x.data(),data->Data,x.size()*4);
                    cached=offset+tokens;phase="Stack GPU dispatch";
                },
                [&](const cg::RemoteResult& r){
                    phase="Stack output";uint32_t n=static_cast<uint32_t>(r.output.size());
                    uint64_t dispatch=us(r.dispatch),total=us(r.total),gpu=us(r.gpu);
                    auto msg=ref new Array<unsigned char>(32);std::memcpy(msg->Data,"SOP1",4);
                    std::memcpy(msg->Data+4,&n,4);std::memcpy(msg->Data+8,&dispatch,8);std::memcpy(msg->Data+16,&total,8);std::memcpy(msg->Data+24,&gpu,8);send(msg);
                    auto data=ref new Array<unsigned char>(n*4);std::memcpy(data->Data,r.output.data(),n*4);send(data);
                    auto valid=receive(4);if(std::memcmp(valid->Data,"PASS",4)!=0)throw std::runtime_error("Stack result rejected");
                    ++completed;verified+=n;
                });
            auto done=ref new Array<unsigned char>(4);std::memcpy(done->Data,"DONE",4);send(done);
            watchdog->Cancel();std::wostringstream o;
            o<<L"Resident Transformer stack: PASS, "<<completed<<L" requests, "<<verified<<L" FP32 values. Synthetic weights, session KV cache; no LLM.";
            return o.str();
        }

        if(block){
            phase="Resident Transformer setup";
            auto h=receive(4);uint32_t rounds=0;std::memcpy(&rounds,h->Data,4);
            if(!rounds||rounds>32)throw std::runtime_error("Invalid block rounds");
            auto usage=MemoryManager::AppMemoryUsage;auto cap=MemoryManager::AppMemoryUsageLimit;
            if(cap<=usage||cap-usage<64*MiB)throw std::runtime_error("Insufficient block memory budget");
            std::vector<float> weights(164096);
            {auto data=receive(164096u*4);std::memcpy(weights.data(),data->Data,164096u*4);}
            unsigned cached=0,completed=0;uint64_t verified=0;
            auto us=[](double t){return static_cast<uint64_t>(t*1000000.0+0.5);};
            cg::blockSession(shader(L"transformer_block.cso"),weights,rounds,
                [&](double seconds){
                    auto msg=ref new Array<unsigned char>(12);uint64_t setup=us(seconds);
                    std::memcpy(msg->Data,"BRD1",4);std::memcpy(msg->Data+4,&setup,8);send(msg);
                },
                [&](unsigned& tokens,unsigned& offset,std::vector<float>& x){
                    phase="Block input and cache position";auto req=receive(8);uint32_t fields[2]{};
                    std::memcpy(fields,req->Data,8);tokens=fields[0];offset=fields[1];
                    if(!tokens||tokens>64||offset>=64||tokens+offset>64||(offset&&offset!=cached))
                        throw std::runtime_error("Invalid block cache append");
                    x.resize(tokens*128);auto data=receive(tokens*128u*4);std::memcpy(x.data(),data->Data,x.size()*4);
                    cached=offset+tokens;phase="Block GPU dispatch";
                },
                [&](const cg::RemoteResult& r){
                    phase="Block output";uint32_t n=static_cast<uint32_t>(r.output.size());
                    uint64_t dispatch=us(r.dispatch),total=us(r.total),gpu=us(r.gpu);
                    auto msg=ref new Array<unsigned char>(32);std::memcpy(msg->Data,"BOP1",4);
                    std::memcpy(msg->Data+4,&n,4);std::memcpy(msg->Data+8,&dispatch,8);std::memcpy(msg->Data+16,&total,8);std::memcpy(msg->Data+24,&gpu,8);send(msg);
                    auto data=ref new Array<unsigned char>(n*4);std::memcpy(data->Data,r.output.data(),n*4);send(data);
                    auto valid=receive(4);if(std::memcmp(valid->Data,"PASS",4)!=0)throw std::runtime_error("Block result rejected");
                    ++completed;verified+=n;
                });
            auto done=ref new Array<unsigned char>(4);std::memcpy(done->Data,"DONE",4);send(done);
            watchdog->Cancel();std::wostringstream o;
            o<<L"Resident Transformer block: PASS, "<<completed<<L" requests, "<<verified<<L" FP32 values. Synthetic weights, session KV cache; no LLM.";
            return o.str();
        }

        if(transformer){
            phase="Transformer session";
            auto h=receive(4);uint32_t rounds=0;std::memcpy(&rounds,h->Data,4);
            if(!rounds||rounds>32)throw std::runtime_error("Invalid Transformer rounds");
            auto usage=MemoryManager::AppMemoryUsage;auto cap=MemoryManager::AppMemoryUsageLimit;
            if(cap<=usage||cap-usage<64*MiB)throw std::runtime_error("Insufficient Transformer memory budget");
            unsigned completed=0;uint64_t verified=0;
            cg::transformerSession(shader(L"transformer_ops.cso"),rounds,
                [&](cg::TransformerShape& sh,std::vector<float>& a,std::vector<float>& b){
                    phase="Transformer operand header";auto req=receive(20);uint32_t fields[5]{};
                    std::memcpy(fields,req->Data,20);sh={fields[0],fields[1],fields[2],fields[3],fields[4]};
                    a.resize(sh.count());b.resize(sh.secondCount());
                    phase="Transformer operand data";
                    auto aa=receive(static_cast<unsigned>(a.size()*4));std::memcpy(a.data(),aa->Data,a.size()*4);
                    auto bb=receive(static_cast<unsigned>(b.size()*4));std::memcpy(b.data(),bb->Data,b.size()*4);
                    phase="Transformer GPU dispatch";
                },
                [&](const cg::RemoteResult& r){
                    phase="Transformer result";
                    auto us=[](double t){return static_cast<uint64_t>(t*1000000.0+0.5);};
                    uint32_t n=static_cast<uint32_t>(r.output.size());uint64_t dispatch=us(r.dispatch),total=us(r.total),gpu=us(r.gpu);
                    auto msg=ref new Array<unsigned char>(32);std::memcpy(msg->Data,"FOP1",4);
                    std::memcpy(msg->Data+4,&n,4);std::memcpy(msg->Data+8,&dispatch,8);std::memcpy(msg->Data+16,&total,8);std::memcpy(msg->Data+24,&gpu,8);send(msg);
                    auto data=ref new Array<unsigned char>(n*4);std::memcpy(data->Data,r.output.data(),n*4);send(data);
                    auto valid=receive(4);if(std::memcmp(valid->Data,"PASS",4)!=0)throw std::runtime_error("Transformer result rejected");
                    ++completed;verified+=n;
                });
            auto done=ref new Array<unsigned char>(4);std::memcpy(done->Data,"DONE",4);send(done);
            watchdog->Cancel();std::wostringstream o;
            o<<L"Transformer operators: PASS, "<<completed<<L" requests and "<<verified<<L" FP32 values accepted by Mac. Explicit KV prefix only; no LLM.";
            return o.str();
        }

        if(digits){
            phase="Digits MLP session header";auto h=receive(12);uint32_t rows=0,rounds=0,initial=0;
            std::memcpy(&rows,h->Data,4);std::memcpy(&rounds,h->Data+4,4);std::memcpy(&initial,h->Data+8,4);
            if(!rows||rows>8192||!rounds||rounds>64||initial>1)throw std::runtime_error("Invalid Digits MLP shape");
            auto usage=MemoryManager::AppMemoryUsage;auto cap=MemoryManager::AppMemoryUsageLimit;
            if(cap<=usage||cap-usage<192*MiB)throw std::runtime_error("Insufficient MLP memory budget");
            phase="Digits model and images";std::vector<float> w(1126410),x(size_t(rows)*64);std::vector<uint32_t> q(282624);
            {auto data=receive(1126410u*4);std::memcpy(w.data(),data->Data,1126410u*4);}
            {auto data=receive(282624u*4);std::memcpy(q.data(),data->Data,282624u*4);}
            if(initial){auto data=receive(rows*64u*4);std::memcpy(x.data(),data->Data,rows*64u*4);}
            uint32_t first=0,n=0,flags=0;uint64_t verified=0;unsigned completed=0;bool streamed=false;
            auto us=[](double t){return static_cast<uint64_t>(t*1000000.0+0.5);};
            cg::digitsSession({shader(L"digits_blocked1.cso"),shader(L"digits_blocked2.cso"),shader(L"digits_layer3.cso"),shader(L"digits_int8_1.cso"),shader(L"digits_int8_2.cso")},w,q,x,rows,rounds,
                [&](double seconds){
                    auto msg=ref new Array<unsigned char>(12);uint64_t t=us(seconds);
                    std::memcpy(msg->Data,"IRD1",4);std::memcpy(msg->Data+4,&t,8);send(msg);
                },
                [&](unsigned& rf,unsigned& rn,unsigned& kernel,std::vector<float>& fresh)->bool{
                    phase="Digits inference request";auto req=receive(12);
                    std::memcpy(&first,req->Data,4);std::memcpy(&n,req->Data+4,4);std::memcpy(&flags,req->Data+8,4);
                    if(!first&&!n&&!flags)return false;
                    if(flags>15||((flags&8u)&&!(flags&4u))||!n||first>=rows||n>rows-first)
                        throw std::runtime_error("Invalid digits request");
                    if(flags&4u){
                        if(first)throw std::runtime_error("Streaming offset must be zero");
                        fresh.resize(size_t(n)*64);
                        if(flags&8u){
                            auto data=receive(n*64u);
                            for(unsigned i=0;i<n*64u;++i){
                                if(data->Data[i]>16)throw std::runtime_error("Invalid compact pixel");
                                fresh[i]=float(data->Data[i])/16.0f;
                            }
                        }else{
                            auto data=receive(n*64u*4);std::memcpy(fresh.data(),data->Data,n*64u*4);
                        }
                        streamed=true;
                    }else if(!initial||streamed)throw std::runtime_error("Resident data not available");
                    rf=first;rn=n;kernel=flags&1u;
                    phase="Digits GPU inference";return true;
                },
                [&](const cg::RemoteResult& r){
                    uint64_t a=us(r.dispatch),b=us(r.total),g=us(r.gpu);
                    if(!a||b<a||g>b)throw std::runtime_error("Invalid MLP timing");
                    phase="Digits logits";auto msg=ref new Array<unsigned char>(36);
                    std::memcpy(msg->Data,(flags&2u)?"CLS5":"INF5",4);std::memcpy(msg->Data+4,&first,4);std::memcpy(msg->Data+8,&n,4);
                    std::memcpy(msg->Data+12,&a,8);std::memcpy(msg->Data+20,&b,8);std::memcpy(msg->Data+28,&g,8);send(msg);
                    if(flags&2u){
                        auto data=ref new Array<unsigned char>(n);
                        for(unsigned row=0;row<n;++row){
                            unsigned best=0;
                            for(unsigned c=1;c<10;++c)if(r.output[row*10+c]>r.output[row*10+best])best=c;
                            data[row]=static_cast<unsigned char>(best);
                        }
                        send(data);
                    }else{
                        auto data=ref new Array<unsigned char>(n*10u*4);std::memcpy(data->Data,r.output.data(),n*10u*4);send(data);
                    }
                    auto valid=receive(4);
                    if(std::memcmp(valid->Data,"PASS",4)!=0)throw std::runtime_error("MLP result not accepted");verified+=n;++completed;
                });
            if(!initial){
                auto done=ref new Array<unsigned char>(4);std::memcpy(done->Data,"DONE",4);send(done);
            }
            watchdog->Cancel();std::wostringstream o;
            o<<L"Digits MLP inference: PASS, "<<verified<<L" image outputs accepted by Mac across "<<completed<<L" requests.";
            return o.str();
        }

        if(montePersistent){
            phase="Monte session header";
            auto h=receive(monteGrouped?8:4);uint32_t rounds=0,batches=1;std::memcpy(&rounds,h->Data,4);
            if(monteGrouped)std::memcpy(&batches,h->Data+4,4);
            if(batches<1||batches>8)throw std::runtime_error("Invalid Monte group size");
            if(rounds<1||rounds>32)throw std::runtime_error("Invalid Monte session rounds");
            auto usage=MemoryManager::AppMemoryUsage;auto cap=MemoryManager::AppMemoryUsageLimit;
            if(cap<=usage||cap-usage<128*MiB)throw std::runtime_error("Insufficient Monte Carlo memory budget");
            unsigned n=0,jobs=0;uint32_t seed=0;
            uint64_t verified=0;
            auto us=[](double t){return static_cast<uint64_t>(t*1000000.0+0.5);};
            cg::monteSession(shader(L"monte_carlo.cso"),rounds,
                [&](unsigned& rn,unsigned& rj,uint32_t& rs){
                    phase="Monte session request";auto req=receive(12);
                    std::memcpy(&n,req->Data,4);std::memcpy(&jobs,req->Data+4,4);std::memcpy(&seed,req->Data+8,4);
                    rn=n;rj=jobs;rs=seed;phase="Monte session GPU";
                },
                [&](const cg::MonteResult& r){
                    uint64_t a=us(r.dispatch),b=us(r.total),g=us(r.gpu);
                    if(!a||b<a||g>b)throw std::runtime_error("Invalid Monte session timing");
                    phase="Monte session result";
                    auto msg=ref new Array<unsigned char>(40u+4u*jobs*batches);
                    std::memcpy(msg->Data,monteGrouped?"MC03":"MC01",4);std::memcpy(msg->Data+4,&n,4);std::memcpy(msg->Data+8,&jobs,4);std::memcpy(msg->Data+12,&seed,4);
                    std::memcpy(msg->Data+16,&a,8);std::memcpy(msg->Data+24,&b,8);std::memcpy(msg->Data+32,&g,8);
                    std::memcpy(msg->Data+40,r.inside.data(),4u*jobs*batches);send(msg);
                    auto valid=receive(4);
                    if(std::memcmp(valid->Data,"PASS",4)!=0)throw std::runtime_error("Monte session result not validated");
                    verified+=jobs*batches;
                },batches);
            watchdog->Cancel();std::wostringstream o;
            o<<L"Persistent Monte Carlo: PASS, "<<rounds*batches<<L" batches, "<<verified<<L" remote counts validated.";
            return o.str();
        }

        if(monte){
            phase="Monte Carlo header";
            auto header=receive(12);uint32_t n=0,jobs=0,seed=0;
            std::memcpy(&n,header->Data,4);std::memcpy(&jobs,header->Data+4,4);std::memcpy(&seed,header->Data+8,4);
            if((n!=(1u<<20)&&n!=(1u<<22)&&n!=(1u<<24)&&n!=(1u<<26))||jobs<1||jobs>8)
                throw std::runtime_error("Unsupported Monte Carlo shape");
            auto usage=MemoryManager::AppMemoryUsage;auto cap=MemoryManager::AppMemoryUsageLimit;
            if(cap<=usage||cap-usage<128*MiB)throw std::runtime_error("Insufficient Monte Carlo memory budget");
            phase="Monte Carlo GPU computation";
            auto r=cg::monteCarlo(shader(L"monte_carlo.cso"),n,jobs,seed);
            auto us=[](double t){return static_cast<uint64_t>(t*1000000.0+0.5);};
            uint64_t a=us(r.dispatch),b=us(r.total),g=us(r.gpu);
            if(!a||b<a||g>b)throw std::runtime_error("Invalid Monte Carlo timing");
            phase="Monte Carlo send counts";
            auto msg=ref new Array<unsigned char>(40u+4u*jobs);
            std::memcpy(msg->Data,"MC01",4);std::memcpy(msg->Data+4,&n,4);std::memcpy(msg->Data+8,&jobs,4);std::memcpy(msg->Data+12,&seed,4);
            std::memcpy(msg->Data+16,&a,8);std::memcpy(msg->Data+24,&b,8);std::memcpy(msg->Data+32,&g,8);
            std::memcpy(msg->Data+40,r.inside.data(),4u*jobs);send(msg);
            phase="Monte Carlo Mac validation";
            auto ack=receive(4);
            if(std::memcmp(ack->Data,"PASS",4)!=0)throw std::runtime_error("Monte Carlo counts not validated by Mac");
            watchdog->Cancel();std::wostringstream o;o<<std::fixed<<std::setprecision(3);
            o<<L"Monte Carlo GPU batch: PASS ("<<jobs<<L" exact counts validated)\n"
             <<L"Samples: "<<uint64_t(n)*jobs<<L"\nGPU batch timestamp: "<<r.gpu*1000<<L" ms (0 unavailable)\n"
             <<L"Setup/dispatch/readback: "<<r.total*1000<<L" ms\n";
            return o.str();
        }

        if(session){
            phase="Persistent session header";
            auto header=receive(12);uint32_t n=0,layers=0,jobs=0;
            std::memcpy(&n,header->Data,4);std::memcpy(&layers,header->Data+4,4);std::memcpy(&jobs,header->Data+8,4);
            if((n!=128&&n!=256&&n!=512&&n!=1024)||(layers!=1&&layers!=4&&layers!=8&&layers!=16&&layers!=32)||jobs<1||jobs>8)
                throw std::runtime_error("Unsupported session shape");
            auto usage=MemoryManager::AppMemoryUsage;auto cap=MemoryManager::AppMemoryUsageLimit;
            if(cap<=usage||cap-usage<128*MiB)throw std::runtime_error("Insufficient session memory budget");
            unsigned count=n*n,bytes=count*4;
            std::vector<float> w(count);
            phase="Session receive weights";
            {auto data=receive(bytes);std::memcpy(w.data(),data->Data,bytes);}
            auto us=[](double t){return static_cast<uint64_t>(t*1000000.0+0.5);};
            double setup=0,sum=0;
            phase="Session setup";
            cg::residentSession(shader(L"matmul_relu_blocked.cso"),n,layers,w,jobs,
                [&](double seconds){
                    setup=seconds;uint64_t t=us(seconds);
                    auto msg=ref new Array<unsigned char>(12);
                    std::memcpy(msg->Data,"RDY1",4);std::memcpy(msg->Data+4,&t,8);send(msg);
                },
                [&](unsigned){
                    phase="Session receive input";
                    std::vector<float> x(count);auto data=receive(bytes);std::memcpy(x.data(),data->Data,bytes);
                    phase="Session GPU computation";return x;
                },
                [&](unsigned index,const cg::RemoteResult& r){
                    phase="Session send result";
                    uint32_t i=index;uint64_t a=us(r.dispatch),b=us(r.total),g=us(r.gpu);
                    if(!a||b<a)throw std::runtime_error("Invalid session timing");
                    auto msg=ref new Array<unsigned char>(32);std::memcpy(msg->Data,"PJB1",4);
                    std::memcpy(msg->Data+4,&i,4);std::memcpy(msg->Data+8,&a,8);std::memcpy(msg->Data+16,&b,8);std::memcpy(msg->Data+24,&g,8);
                    send(msg);auto data=ref new Array<unsigned char>(bytes);std::memcpy(data->Data,r.output.data(),bytes);send(data);sum+=r.gpu;
                });
            phase="Session Mac validation";
            auto ack=receive(4);
            if(std::memcmp(ack->Data,"PASS",4)!=0)throw std::runtime_error("Session outputs not validated by Mac");
            watchdog->Cancel();std::wostringstream o;o<<std::fixed<<std::setprecision(3);
            o<<L"Persistent GPU session: PASS ("<<jobs<<L" jobs validated)\n"
             <<L"One weight upload and pipeline setup: "<<setup*1000<<L" ms\n"
             <<L"Total GPU chain timestamps: "<<sum*1000<<L" ms (0 unavailable)\n";
            return o.str();
        }

        if(remote){
            phase="Job header";
            auto header=receive(resident?8u:4u);
            uint32_t n=0,layers=1;std::memcpy(&n,header->Data,4);
            if(resident)std::memcpy(&layers,header->Data+4,4);
            if(resident&&layers!=1&&layers!=4&&layers!=8&&layers!=16&&layers!=32)throw std::runtime_error("Unsupported layer count");
            if(n!=128&&n!=256&&n!=512&&n!=1024)throw std::runtime_error("Unsupported remote matrix size");
            auto usage=MemoryManager::AppMemoryUsage;auto cap=MemoryManager::AppMemoryUsageLimit;
            if(cap<=usage||cap-usage<128*MiB)throw std::runtime_error("Insufficient remote GPU memory budget");
            unsigned count=n*n,bytes=count*4;
            std::vector<float> a(count),b(count);
            phase="Receive matrix A";
            {auto data=receive(bytes);std::memcpy(a.data(),data->Data,bytes);}
            phase="Receive matrix B";
            {auto data=receive(bytes);std::memcpy(b.data(),data->Data,bytes);}
            phase="GPU computation";
            auto result=resident?cg::residentGemm((blocked?shader(L"matmul_relu_blocked.cso"):shader(L"matmul_relu.cso")),n,layers,a,b,blocked?32u:16u):cg::remoteGemm(shader(L"matmul.cso"),n,a,b);
            uint64_t dispatchUs=static_cast<uint64_t>(result.dispatch*1000000.0+0.5);
            uint64_t totalUs=static_cast<uint64_t>(result.total*1000000.0+0.5);
            if(!dispatchUs||totalUs<dispatchUs)throw std::runtime_error("Remote timing invalid");
            auto meta=ref new Array<unsigned char>(resident?36u:24u);
            meta[0]='R';meta[1]=resident?'S':'E';meta[2]=resident?'L':'S';meta[3]='1';
            std::memcpy(meta->Data+4,&n,4);
            if(resident){
                uint64_t gpuUs=static_cast<uint64_t>(result.gpu*1000000.0+0.5);
                std::memcpy(meta->Data+8,&layers,4);std::memcpy(meta->Data+12,&dispatchUs,8);std::memcpy(meta->Data+20,&totalUs,8);std::memcpy(meta->Data+28,&gpuUs,8);
            }else{
                std::memcpy(meta->Data+8,&dispatchUs,8);std::memcpy(meta->Data+16,&totalUs,8);
            }
            phase="Send result";
            send(meta);
            auto data=ref new Array<unsigned char>(bytes);
            std::memcpy(data->Data,result.output.data(),bytes);send(data);
            phase="Mac validation";
            auto finalAck=receive(4);
            if(finalAck[0]!='P'||finalAck[1]!='A'||finalAck[2]!='S'||finalAck[3]!='S')throw std::runtime_error("Mac did not validate result");
            watchdog->Cancel();
            std::wostringstream o;o<<std::fixed<<std::setprecision(3);
            if(resident)o<<(blocked?L"Blocked 32x32":L"Baseline 16x16")<<L" resident layers "<<n<<L" x "<<n<<L", "<<layers<<L": PASS (Mac validated full result)\n"
               <<L"Submit+wait including copies: "<<result.dispatch*1000<<L" ms\n"
               <<L"GPU chain timestamp: "<<result.gpu*1000<<L" ms (0 unavailable)\n"
               <<L"GPU setup/submit/readback: "<<result.total*1000<<L" ms\n";
            else o<<L"Remote GEMM "<<n<<L" x "<<n<<L": PASS (Mac validated full result)\n"
             <<L"GPU dispatch+wait: "<<result.dispatch*1000<<L" ms\n"
             <<L"GPU setup/upload/dispatch/readback: "<<result.total*1000<<L" ms\n"
             <<L"See Mac for end-to-end time and local comparison.\n";
            return o.str();
        }
        phase="LAN echo";
        std::vector<double> rtts,rates;
        for(unsigned trial=0;trial<13;++trial){
            unsigned size=trial<10?64u:1048576u;
            auto data=ref new Array<unsigned char>(size);
            for(unsigned i=0;i<size;++i)data[i]=static_cast<unsigned char>(i&255);
            start=Clock::now();send(data);auto echo=receive(size);
            double seconds=std::chrono::duration<double>(Clock::now()-start).count();
            if(seconds<=0)throw std::runtime_error("Clock resolution");
            for(unsigned i=0;i<size;++i)if(echo[i]!=data[i])throw std::runtime_error("Echo mismatch");
            if(trial<10)rtts.push_back(seconds*1000);
            else rates.push_back(2.0*size*8/seconds/1e6);
        }
        watchdog->Cancel();
        std::wostringstream o;o<<std::fixed<<std::setprecision(3);
        o<<L"ConsoleGrid LAN probe: PASS\nTCP connect: "<<connectMs<<L" ms\n64-byte echo RTT median (10): "<<cg::median(rtts)
         <<L" ms\n1 MiB echo aggregate round-trip rate median (3): "<<cg::median(rates)
         <<L" Mbit/s\nAll synthetic bytes verified. Not one-way throughput; no GPU offload yet.\n";
        return o.str();
    }catch(const std::exception& e){watchdog->Cancel();throw std::runtime_error(std::string(phase)+": "+e.what());}
    catch(Platform::Exception^ e){watchdog->Cancel();std::ostringstream o;o<<phase<<": WinRT HRESULT 0x"<<std::hex<<static_cast<unsigned long>(e->HResult);throw std::runtime_error(o.str());}
    catch(...){watchdog->Cancel();throw;}
}
}
namespace ConsoleGrid {
App::App(){InitializeComponent();}
void App::OnLaunched(Windows::ApplicationModel::Activation::LaunchActivatedEventArgs^){
    auto panel=ref new StackPanel();
    panel->Margin=Thickness(48);
    auto title=ref new TextBlock();title->Text=L"ConsoleGrid Advanced 0.32.0";title->FontSize=36;
    title->TextWrapping=TextWrapping::Wrap;
    panel->Children->Append(title);
    auto subtitle=ref new TextBlock();subtitle->Text=L"Prequantized W4A8 group32 | dynamic GPU projections.";
    subtitle->FontSize=20;subtitle->TextWrapping=TextWrapping::Wrap;subtitle->Margin=Thickness(0,12,0,20);
    panel->Children->Append(subtitle);
    llmButton=ref new Button();llmButton->Content=L"Run Advanced inference (model.cgq)";llmButton->FontSize=26;
    llmButton->Click+=ref new RoutedEventHandler(this,&App::RunLLM);panel->Children->Append(llmButton);
    residentQuantButton=ref new Button();residentQuantButton->Content=L"Run resident INT4 chain";residentQuantButton->FontSize=26;
    residentQuantButton->Click+=ref new RoutedEventHandler(this,&App::RunResidentQuant);panel->Children->Append(residentQuantButton);
    quantButton=ref new Button();quantButton->Content=L"Run INT8 / INT4 benchmark";quantButton->FontSize=26;
    quantButton->Click+=ref new RoutedEventHandler(this,&App::RunQuantized);panel->Children->Append(quantButton);
    perfButton=ref new Button();perfButton->Content=L"Run high performance benchmark";perfButton->FontSize=26;
    perfButton->Click+=ref new RoutedEventHandler(this,&App::RunPerformance);
    panel->Children->Append(perfButton);
    profileButton=ref new Button();profileButton->Content=L"Run system profiler (15 s)";profileButton->FontSize=26;
    profileButton->Click+=ref new RoutedEventHandler(this,&App::RunProfile);
    panel->Children->Append(profileButton);
    runButton=ref new Button();runButton->Content=L"Run benchmark";runButton->FontSize=26;
    runButton->Click+=ref new RoutedEventHandler(this,&App::Run);
    panel->Children->Append(runButton);
    monitorButton=ref new Button();monitorButton->Content=L"Run resource monitor";
    monitorButton->FontSize=24;monitorButton->Click+=ref new RoutedEventHandler(this,&App::RunMonitor);
    panel->Children->Append(monitorButton);
    observeButton=ref new Button();observeButton->Content=L"Observe memory budget (15 s)";
    observeButton->Click+=ref new RoutedEventHandler(this,&App::RunObserve);
    panel->Children->Append(observeButton);
    requestButton=ref new Button();requestButton->Content=L"Request 4 GiB OS budget (debug)";
    requestButton->Click+=ref new RoutedEventHandler(this,&App::RunRequest);
    panel->Children->Append(requestButton);
    validateButton=ref new Button();validateButton->Content=L"Validate CPU memory (up to 1.5 GiB)";
    validateButton->Click+=ref new RoutedEventHandler(this,&App::RunValidate);
    panel->Children->Append(validateButton);
    output=ref new TextBlock();output->Text=L"Ready. Keep this app in the foreground.";output->FontSize=20;
    output->IsTextSelectionEnabled=false;output->TextWrapping=TextWrapping::Wrap;output->Margin=Thickness(0,20,0,0);
    panel->Children->Append(output);

    auto lanTitle=ref new TextBlock();lanTitle->Text=L"LAN, remote GEMM and resident layers (Mac helper running)";lanTitle->FontSize=22;lanTitle->Margin=Thickness(0,20,0,4);
    panel->Children->Append(lanTitle);
    hostBox=ref new TextBox();hostBox->Header=L"Mac private IPv4";hostBox->PlaceholderText=L"192.168.x.x";hostBox->MaxLength=15;panel->Children->Append(hostBox);
    auto remembered=setting(L"MacAddress");if(remembered&&validPrivateHost(remembered))hostBox->Text=remembered;
    codeBox=ref new PasswordBox();codeBox->Header=L"Pairing code (leave blank after pairing)";codeBox->MaxLength=8;panel->Children->Append(codeBox);
    forgetButton=ref new Button();forgetButton->Content=L"Forget saved pairing";forgetButton->Click+=ref new RoutedEventHandler(this,&App::ForgetPairing);
    panel->Children->Append(forgetButton);
    lanButton=ref new Button();lanButton->Content=L"Run LAN test";lanButton->Click+=ref new RoutedEventHandler(this,&App::RunLan);
    panel->Children->Append(lanButton);
    remoteButton=ref new Button();remoteButton->Content=L"Run remote GEMM";remoteButton->Click+=ref new RoutedEventHandler(this,&App::RunRemote);
    panel->Children->Append(remoteButton);
    residentButton=ref new Button();residentButton->Content=L"Run resident layers";residentButton->Click+=ref new RoutedEventHandler(this,&App::RunResident);
    panel->Children->Append(residentButton);
    blockedButton=ref new Button();blockedButton->Content=L"Run blocked GPU layers";blockedButton->Click+=ref new RoutedEventHandler(this,&App::RunBlocked);
    panel->Children->Append(blockedButton);
    sessionButton=ref new Button();sessionButton->Content=L"Run persistent GPU session";sessionButton->Click+=ref new RoutedEventHandler(this,&App::RunSession);
    panel->Children->Append(sessionButton);
    monteButton=ref new Button();monteButton->Content=L"Run Monte Carlo GPU";monteButton->Click+=ref new RoutedEventHandler(this,&App::RunMonte);
    panel->Children->Append(monteButton);
    montePersistentButton=ref new Button();montePersistentButton->Content=L"Run persistent Monte Carlo";montePersistentButton->Click+=ref new RoutedEventHandler(this,&App::RunMontePersistent);
    panel->Children->Append(montePersistentButton);
    monteGroupedButton=ref new Button();monteGroupedButton->Content=L"Run grouped Monte Carlo";monteGroupedButton->Click+=ref new RoutedEventHandler(this,&App::RunMonteGrouped);
    panel->Children->Append(monteGroupedButton);
    digitsButton=ref new Button();digitsButton->Content=L"Run digits AI inference";digitsButton->Click+=ref new RoutedEventHandler(this,&App::RunDigits);
    panel->Children->Append(digitsButton);
    transformerButton=ref new Button();transformerButton->Content=L"Run Transformer operators";transformerButton->Click+=ref new RoutedEventHandler(this,&App::RunTransformer);
    panel->Children->Append(transformerButton);
    blockButton=ref new Button();blockButton->Content=L"Run resident Transformer block";blockButton->Click+=ref new RoutedEventHandler(this,&App::RunBlock);
    panel->Children->Append(blockButton);
    stackButton=ref new Button();stackButton->Content=L"Run resident Transformer stack";stackButton->Click+=ref new RoutedEventHandler(this,&App::RunStack);
    panel->Children->Append(stackButton);
    lanOutput=ref new TextBlock();lanOutput->TextWrapping=TextWrapping::Wrap;panel->Children->Append(lanOutput);
    auto scroll=ref new ScrollViewer();scroll->Content=panel;
    scroll->VerticalScrollBarVisibility=ScrollBarVisibility::Auto;
    Window::Current->Content=scroll;dispatcher=Window::Current->Dispatcher;
    Window::Current->VisibilityChanged+=ref new WindowVisibilityChangedEventHandler(
        [](Object^,Windows::UI::Core::VisibilityChangedEventArgs^ e){
            if(!e->Visible)memoryInterrupted.store(true);
        });
    MemoryManager::AppMemoryUsageLimitChanging+=ref new Windows::Foundation::EventHandler<AppMemoryUsageLimitChangingEventArgs^>(
        [](Object^,AppMemoryUsageLimitChangingEventArgs^ e){
            try{if(e->NewLimit<MemoryManager::AppMemoryUsageLimit)memoryInterrupted.store(true);}
            catch(...){memoryInterrupted.store(true);}
        });
    Window::Current->Activate();llmButton->Focus(FocusState::Programmatic);
}
void App::Run(Object^,RoutedEventArgs^){StartLocal(0);}
void App::RunMonitor(Object^,RoutedEventArgs^){StartLocal(1);}
void App::RunObserve(Object^,RoutedEventArgs^){StartLocal(2);}
void App::RunRequest(Object^,RoutedEventArgs^){StartLocal(3);}
void App::RunValidate(Object^,RoutedEventArgs^){StartLocal(4);}
void App::RunProfile(Object^,RoutedEventArgs^){StartLocal(5);}
void App::RunLLM(Object^,RoutedEventArgs^){StartLocal(9);}
void App::RunResidentQuant(Object^,RoutedEventArgs^){StartLocal(8);}
void App::RunQuantized(Object^,RoutedEventArgs^){StartLocal(7);}
void App::RunPerformance(Object^,RoutedEventArgs^){StartLocal(6);}
void App::StartLocal(int mode){
    memoryInterrupted.store(false);
    bool monitor=mode==1;
    llmButton->IsEnabled=false;residentQuantButton->IsEnabled=false;quantButton->IsEnabled=false;perfButton->IsEnabled=false;profileButton->IsEnabled=false;observeButton->IsEnabled=false;requestButton->IsEnabled=false;validateButton->IsEnabled=false;monitorButton->IsEnabled=false;runButton->IsEnabled=false;lanButton->IsEnabled=false;remoteButton->IsEnabled=false;residentButton->IsEnabled=false;blockedButton->IsEnabled=false;sessionButton->IsEnabled=false;monteButton->IsEnabled=false;montePersistentButton->IsEnabled=false;monteGroupedButton->IsEnabled=false;digitsButton->IsEnabled=false;transformerButton->IsEnabled=false;blockButton->IsEnabled=false;stackButton->IsEnabled=false;forgetButton->IsEnabled=false;output->Text=mode==9?L"Running Advanced compact inference. Keep app visible.":mode==8?L"Running persistent CPU and resident GPU chain. Keep app visible.":mode==7?L"Running quantized CPU and optional GPU experiments. Keep app visible.":mode==6?L"Benchmark running. Keep this app in foreground. Please wait.":mode==5?L"Profiling system features and memory. Keep this app visible for 15 seconds.":mode>=2?L"Running memory test. Keep app visible, debugger running, no breakpoints.":monitor?L"Running bounded resource monitor. Keep this app in foreground...":L"Running CPU, memory and GPU tests. Please keep this app open...";
    ThreadPool::RunAsync(ref new WorkItemHandler([this,monitor,mode](Windows::Foundation::IAsyncAction^){
        std::wostringstream report;report<<std::fixed<<std::setprecision(3);
        report<<L"ConsoleGrid Advanced v0.32.0 | x64 | FP32/INT8/INT4\n";
#ifdef CG_PROFILE_BUILD
        report<<L"Build: Profile (optimized)\n";
#else
        report<<L"Build: Release diagnostics (unoptimized); timing not representative\n";
#endif
        const bool initialDebug=IsDebuggerPresent()!=FALSE;
        report<<L"Debugger detected: "<<(initialDebug?L"YES":L"NO")<<L"\n";
        try {
            if(mode==2){observeBudget(report,15);}
            else if(mode==3){requestBudget(report);}
            else if(mode==4){validateMemory(report);}
            else if(mode==9){
                memorySnapshot(report,L"Before model loading");
                uint64_t peakObserved=MemoryManager::AppMemoryUsage;
                auto go=[initialDebug,&peakObserved](){
                    if(memoryInterrupted.load()||(IsDebuggerPresent()!=FALSE)!=initialDebug)return false;
                    auto usage=MemoryManager::AppMemoryUsage,limit=MemoryManager::AppMemoryUsageLimit;
                    peakObserved=std::max<uint64_t>(peakObserved,usage);
                    auto level=MemoryManager::AppMemoryUsageLevel;
                    return limit>usage && limit-usage>=256*MiB &&
                        level!=AppMemoryUsageLevel::High && level!=AppMemoryUsageLevel::OverLimit;
                };
                auto usage=MemoryManager::AppMemoryUsage,limit=MemoryManager::AppMemoryUsageLimit;
                if(!go()||limit-usage<512*MiB)throw std::runtime_error("Need 512 MiB headroom before model loading");
                {
                    auto boundedFile=[](String^ name,uint64_t maxSize,bool optional=false)->std::vector<uint8_t>{
                        auto item=create_task(Package::Current->InstalledLocation->TryGetItemAsync(name)).get();
                        auto f=dynamic_cast<StorageFile^>(item);
                        if(!f){if(optional)return {};throw std::runtime_error("Missing packaged tokenizer or shader");}
                        auto prop=create_task(f->GetBasicPropertiesAsync()).get();
                        if(prop->Size==0||prop->Size>maxSize)throw std::runtime_error("Unexpected packaged file size");
                        auto buf=create_task(FileIO::ReadBufferAsync(f)).get();auto reader=DataReader::FromBuffer(buf);
                        auto arr=ref new Array<unsigned char>(buf->Length);reader->ReadBytes(arr);
                        return std::vector<uint8_t>(arr->Data,arr->Data+arr->Length);
                    };
                    auto partialName=initialDebug?L"advanced32-debug-partial.txt":L"advanced32-normal-partial.txt";
                    auto checkpoint=[&](const wchar_t* label){
                        report<<L"Checkpoint: "<<label<<L"\n";
                        try{
                            auto f=create_task(ApplicationData::Current->LocalFolder->CreateFileAsync(ref new String(partialName),CreationCollisionOption::ReplaceExisting)).get();
                            create_task(FileIO::WriteTextAsync(f,ref new String(report.str().c_str()))).get();
                        }catch(Exception^ e){report<<L"Checkpoint save error: "<<e->Message->Data()<<L"\n";}
                        auto status=ref new String(label);
                        dispatcher->RunAsync(CoreDispatcherPriority::Normal,ref new DispatchedHandler([this,status](){output->Text=status;}));
                    };
                    checkpoint(L"Opening model.cgq");
                    auto item=create_task(Package::Current->InstalledLocation->TryGetItemAsync(L"model.cgq")).get();
                    auto model=dynamic_cast<StorageFile^>(item);
                    if(!model)throw std::runtime_error("Missing model.cgq: prepare on Mac before building");
                    auto prop=create_task(model->GetBasicPropertiesAsync()).get();
                    auto limitNow=MemoryManager::AppMemoryUsageLimit,usedNow=MemoryManager::AppMemoryUsage;
                    if(prop->Size>2304*MiB||limitNow<=usedNow||limitNow-usedNow<prop->Size+192*MiB+256*MiB)
                        throw std::runtime_error("Insufficient bounded model + cache headroom");
                    auto stream=create_task(model->OpenAsync(FileAccessMode::Read)).get();
                    auto reader=ref new DataReader(stream->GetInputStreamAt(0));
                    cg::tiny::ReadExact read=[reader,&go](uint8_t* dest,size_t bytes){
                        while(bytes){
                            if(!go())throw std::runtime_error("Memory guard while reading compact model");
                            unsigned n=static_cast<unsigned>(std::min<size_t>(bytes,1024*1024));
                            unsigned loaded=create_task(reader->LoadAsync(n)).get();
                            if(loaded==0||loaded>n)throw std::runtime_error("Truncated model stream");
                            auto arr=ref new Array<unsigned char>(loaded);reader->ReadBytes(arr);
                            std::memcpy(dest,arr->Data,loaded);dest+=loaded;bytes-=loaded;
                        }
                    };
                    auto tokenizer=boundedFile(L"tokenizer.bin",8*MiB);
                    std::vector<uint8_t> shaderBytes,reduceBytes,ffnBytes;
                    try{shaderBytes=boundedFile(L"group32_dynamic_sm6.cso",4*MiB,true);}catch(...){}
                    try{reduceBytes=boundedFile(L"classifier_reduce_sm6.cso",4*MiB,true);}catch(...){}
                    try{ffnBytes=boundedFile(L"ffn_pack_sm6.cso",4*MiB,true);}catch(...){}
                    cg::tiny::DynamicFactory factory;cg::tiny::BatchFactory batchFactory;cg::tiny::FusedFactory fusedFactory;
                    cg::tiny::GpuBudget gpuBudget=[&]()->uint64_t{
                        if(!go())return 0;
                        uint64_t limit=MemoryManager::AppMemoryUsageLimit,used=MemoryManager::AppMemoryUsage;
                        // Reserve 512 MiB for app guard, KV/workspace and transient allocations.
                        if(limit<=used||limit-used<=512*MiB)return 0;
                        return std::min<uint64_t>(limit-used-512*MiB,cg::tiny::dynamicGpuBudget());
                    };
                    if(!shaderBytes.empty()&&!reduceBytes.empty()){
                        factory=[&](const std::map<size_t,cg::tiny::PackedMatrix>& bank,const std::vector<size_t>& selected,size_t cls,const std::function<bool()>& guard){
                            return cg::tiny::dynamicGpuBank(bank,selected,cls,shaderBytes,reduceBytes,guard,nullptr,gpuBudget());
                        };
                        batchFactory=[&](const std::map<size_t,cg::tiny::PackedMatrix>& bank,const std::vector<size_t>& selected,size_t cls,const std::function<bool()>& guard,cg::tiny::DynamicBatch* batch){
                            return cg::tiny::dynamicGpuBank(bank,selected,cls,shaderBytes,reduceBytes,guard,batch,gpuBudget());
                        };
                        if(!ffnBytes.empty())fusedFactory=[&](const std::map<size_t,cg::tiny::PackedMatrix>& bank,const std::vector<size_t>& selected,size_t cls,const std::function<bool()>& guard,cg::tiny::DynamicBatch* batch,cg::tiny::DynamicFfn* ffn){
                            return cg::tiny::dynamicGpuBank(bank,selected,cls,shaderBytes,reduceBytes,guard,batch,gpuBudget(),ffnBytes,ffn);
                        };
                        else report<<L"Fused FFN shader missing; batched paths only.\n";
                    }else report<<L"Dynamic GPU shaders missing. CPU only.\n";
                    cg::tiny::advancedReport(report,prop->Size,read,tokenizer,cg::avx2Available(),go,factory,checkpoint,batchFactory,gpuBudget,fusedFactory);
                }
                report<<L"Peak observed app usage (sampled between tokens): "<<double(peakObserved)/MiB<<L" MiB\n";
                memorySnapshot(report,L"After inference and release");
                report<<L"Debugger state at end matches initial state: "<<(((IsDebuggerPresent()!=FALSE)==initialDebug)?L"YES":L"NO")<<L"\n";
            }
            else if(mode==8){
                memorySnapshot(report,L"Before resident benchmark");
                auto go=[initialDebug](){
                    if(memoryInterrupted.load()||(IsDebuggerPresent()!=FALSE)!=initialDebug)return false;
                    auto usage=MemoryManager::AppMemoryUsage,limit=MemoryManager::AppMemoryUsageLimit;
                    auto level=MemoryManager::AppMemoryUsageLevel;
                    return limit>usage && limit-usage>=256*MiB &&
                        level!=AppMemoryUsageLevel::High && level!=AppMemoryUsageLevel::OverLimit;
                };
                try{report<<cg::persistentCpuReport(go,cg::avx2Available());}
                catch(const std::exception& e){report<<L"CPU stage failed: "<<werror(e.what())<<L"\n";}
                std::vector<uint8_t> chainShader;
                try{chainShader=shader(L"quant_chain_sm6.cso");}catch(...){}
                if(go())report<<cg::residentGpuReport(chainShader,go);
                else report<<L"GPU skipped by budget/lifecycle.\n";
                memorySnapshot(report,L"After resident benchmark");
                report<<L"Debugger state at end matches initial state: "<<(((IsDebuggerPresent()!=FALSE)==initialDebug)?L"YES":L"NO")<<L"\n";
            }
            else if(mode==7){
                memorySnapshot(report,L"Before quantized benchmark");
                auto go=[initialDebug](){
                    if(memoryInterrupted.load()||(IsDebuggerPresent()!=FALSE)!=initialDebug)return false;
                    auto usage=MemoryManager::AppMemoryUsage,limit=MemoryManager::AppMemoryUsageLimit;
                    auto level=MemoryManager::AppMemoryUsageLevel;
                    return limit>usage && limit-usage>=256*MiB &&
                        level!=AppMemoryUsageLevel::High && level!=AppMemoryUsageLevel::OverLimit;
                };
                report<<cg::quantizedReport(go,cg::avx2Available());
                std::vector<std::vector<uint8_t>> shaders;
                for(auto name:{L"quant8_sm5.cso",L"quant4_sm5.cso",L"quant8_sm6.cso",L"quant4_sm6.cso"}){
                    try{shaders.push_back(shader(ref new String(name)));}catch(...){shaders.emplace_back();}
                }
                if(go())report<<cg::gpuQuantizedReport(shaders,go);
                else report<<L"GPU skipped by budget/lifecycle.\n";
                memorySnapshot(report,L"After quantized benchmark");
                report<<L"Debugger state at end matches initial state: "<<(((IsDebuggerPresent()!=FALSE)==initialDebug)?L"YES":L"NO")<<L"\n";
            }
            else if(mode==6){
                memorySnapshot(report,L"Before performance benchmark");
                auto go=[initialDebug](){
                    if(memoryInterrupted.load()||(IsDebuggerPresent()!=FALSE)!=initialDebug)return false;
                    auto usage=MemoryManager::AppMemoryUsage,limit=MemoryManager::AppMemoryUsageLimit;
                    auto level=MemoryManager::AppMemoryUsageLevel;
                    return limit>usage && limit-usage>=256*MiB &&
                        level!=AppMemoryUsageLevel::High && level!=AppMemoryUsageLevel::OverLimit;
                };
                report<<cg::cpuPerformanceReport(go);
                if(go())report<<cg::gpuPerformanceReport(shader(L"matmul_relu.cso"),shader(L"matmul_relu_blocked.cso"),go);
                else report<<L"GPU skipped after CPU: memory/lifecycle guard.\n";
                memorySnapshot(report,L"After performance benchmark");
                report<<L"Debugger state at end matches initial state: "<<(((IsDebuggerPresent()!=FALSE)==initialDebug)?L"YES":L"NO")<<L"\n";
            }
            else if(mode==5){
                memorySnapshot(report,L"Before profiling");
                try{
                    auto vi=Windows::System::Profile::AnalyticsInfo::VersionInfo;
                    report<<L"Device family: "<<vi->DeviceFamily->Data()<<L"\n";
                    uint64_t ver=std::stoull(vi->DeviceFamilyVersion->Data());
                    report<<L"Device family version: "<<((ver>>48)&65535)<<L"."<<((ver>>32)&65535)
                          <<L"."<<((ver>>16)&65535)<<L"."<<(ver&65535)<<L"\n";
                }catch(...){report<<L"Device family/version query unavailable.\n";}
                report<<cg::cpuSystemProfile();
                auto go=[initialDebug](){
                    if(memoryInterrupted.load()||(IsDebuggerPresent()!=FALSE)!=initialDebug)return false;
                    auto usage=MemoryManager::AppMemoryUsage,limit=MemoryManager::AppMemoryUsageLimit;
                    auto level=MemoryManager::AppMemoryUsageLevel;
                    return limit>usage && limit-usage>=128*MiB &&
                        level!=AppMemoryUsageLevel::High && level!=AppMemoryUsageLevel::OverLimit;
                };
                auto snap=[](){
                    std::wostringstream m;m<<std::fixed<<std::setprecision(3);
                    memorySnapshot(m,L"Memory");
                    auto s=m.str();if(!s.empty()&&s.back()==L'\n')s.pop_back();return s;
                };
                report<<cg::gpuSystemProfile(go,snap);
                memorySnapshot(report,L"After profiling");
                report<<L"Debugger state at end matches initial state: "<<(((IsDebuggerPresent()!=FALSE)==initialDebug)?L"YES":L"NO")<<L"\n";
            }
            else if(monitor){
                auto budget=[](){
                    auto used=MemoryManager::AppMemoryUsage,limit=MemoryManager::AppMemoryUsageLimit;
                    return limit>used&&limit-used>=128*MiB;
                };
                auto snapshot=[]()->std::wstring{
                    std::wostringstream m;m<<std::fixed<<std::setprecision(3);
                    auto used=MemoryManager::AppMemoryUsage,limit=MemoryManager::AppMemoryUsageLimit;
                    m<<L"App usage "<<double(used)/MiB<<L" MiB; OS app limit "<<double(limit)/MiB<<L" MiB";
                    return m.str();
                };
                report<<cg::resourceReport(budget,snapshot)<<L"After engine destruction: "<<snapshot()<<L"\n";
            }else{
            auto usage=MemoryManager::AppMemoryUsage;auto limit=MemoryManager::AppMemoryUsageLimit;
            auto remaining=limit>usage?limit-usage:0;
            report<<L"App memory usage: "<<double(usage)/MiB<<L" MiB\n";
            report<<L"OS-reported app limit: "<<double(limit)/MiB<<L" MiB\n";
            report<<L"Remaining reported budget: "<<double(remaining)/MiB<<L" MiB\n";
            unsigned probeMiB=static_cast<unsigned>(std::min<uint64_t>(64,remaining/MiB/8));
            if(probeMiB>=8){
                try{
                    std::vector<uint8_t> block(size_t(probeMiB)*MiB,0x5a);
                    volatile uint8_t* pages=block.data();
                    unsigned checksum=0;
                    for(size_t offset=0;offset<block.size();offset+=4096){pages[offset]=0x6b;checksum+=pages[offset];}
                    report<<L"Bounded touched allocation: "<<probeMiB<<L" MiB; observed app usage "<<double(MemoryManager::AppMemoryUsage)/MiB<<L" MiB; page checksum "<<checksum<<L" (not maximum)\n";
                }catch(const std::bad_alloc&){report<<L"Bounded memory allocation failed\n";}
            }else report<<L"Bounded allocation skipped: low budget\n";
            if(remaining>=128*MiB){
                try {report<<cg::cpuReport();}catch(const std::exception& e){report<<L"CPU error: "<<werror(e.what())<<L"\n";}
                auto current=MemoryManager::AppMemoryUsage;auto cap=MemoryManager::AppMemoryUsageLimit;
                auto headroom=cap>current?cap-current:0;
                unsigned mib=static_cast<unsigned>(std::min<uint64_t>(32,headroom/MiB/16));
                if(mib>=4){
                    try{auto r=cg::memory(mib);report<<L"CPU memcpy: "<<r.mib<<L" MiB per buffer; "<<r.gbps<<L" effective read+write GB/s; PASS\n";}
                    catch(const std::exception& e){report<<L"Memory error: "<<werror(e.what())<<L"\n";}
                }else report<<L"Memory copy skipped: low budget\n";
                current=MemoryManager::AppMemoryUsage;cap=MemoryManager::AppMemoryUsageLimit;
                if(cap>current&&cap-current>=128*MiB){
                    try {report<<cg::gpuReport(shader(L"matmul.cso"),shader(L"vector_add.cso"));}
                    catch(const std::exception& e){report<<L"GPU load error: "<<werror(e.what())<<L"\n";}
                    catch(Exception^ e){report<<L"GPU load error: "<<e->Message->Data()<<L"\n";}
                }else report<<L"GPU skipped: low budget\n";
            }else report<<L"Tests skipped: remaining budget below 128 MiB.\n";
            }
        }catch(Exception^ e){report<<L"WinRT error: "<<e->Message->Data()<<L"\n";}
        catch(const std::exception& e){report<<L"Error: "<<werror(e.what())<<L"\n";}
        catch(...){report<<L"Unknown error\n";}
        auto content=ref new String(report.str().c_str());
        try {
            auto name=mode==9?(initialDebug?L"advanced32-debug-report.txt":L"advanced32-normal-report.txt"):mode==8?(initialDebug?L"resident-int4-debug-report.txt":L"resident-int4-normal-report.txt"):mode==7?(initialDebug?L"quantized-debug-report.txt":L"quantized-normal-report.txt"):mode==6?(initialDebug?L"high-performance-debug-report.txt":L"high-performance-normal-report.txt"):mode==5?(initialDebug?L"system-profile-debug-report.txt":L"system-profile-normal-report.txt"):mode==2?L"memory-observation-report.txt":mode==3?L"memory-request-report.txt":mode==4?L"memory-validation-report.txt":monitor?L"resource-monitor-report.txt":L"benchmark-report.txt";
            auto f=create_task(ApplicationData::Current->LocalFolder->CreateFileAsync(ref new String(name),CreationCollisionOption::ReplaceExisting)).get();
            create_task(FileIO::WriteTextAsync(f,content)).get();
            report<<L"\nSaved: LocalState/"<<name;
        }catch(Exception^ e){report<<L"\nReport save failed: "<<e->Message->Data();}
        catch(...){report<<L"\nReport save failed";}
        auto finalText=ref new String(report.str().c_str());
        dispatcher->RunAsync(CoreDispatcherPriority::Normal,ref new DispatchedHandler([this,finalText](){
            output->Text=finalText;llmButton->IsEnabled=true;residentQuantButton->IsEnabled=true;quantButton->IsEnabled=true;perfButton->IsEnabled=true;profileButton->IsEnabled=true;observeButton->IsEnabled=true;requestButton->IsEnabled=true;validateButton->IsEnabled=true;monitorButton->IsEnabled=true;runButton->IsEnabled=true;lanButton->IsEnabled=true;remoteButton->IsEnabled=true;residentButton->IsEnabled=true;blockedButton->IsEnabled=true;sessionButton->IsEnabled=true;monteButton->IsEnabled=true;montePersistentButton->IsEnabled=true;monteGroupedButton->IsEnabled=true;digitsButton->IsEnabled=true;transformerButton->IsEnabled=true;blockButton->IsEnabled=true;stackButton->IsEnabled=true;forgetButton->IsEnabled=true;llmButton->Focus(FocusState::Programmatic);
        }));
    }));
}

void App::RunLan(Object^,RoutedEventArgs^){StartNetwork(0);}
void App::RunRemote(Object^,RoutedEventArgs^){StartNetwork(1);}
void App::RunResident(Object^,RoutedEventArgs^){StartNetwork(2);}
void App::RunBlocked(Object^,RoutedEventArgs^){StartNetwork(3);}
void App::RunSession(Object^,RoutedEventArgs^){StartNetwork(4);}
void App::RunMonte(Object^,RoutedEventArgs^){StartNetwork(5);}
void App::RunMontePersistent(Object^,RoutedEventArgs^){StartNetwork(6);}
void App::RunMonteGrouped(Object^,RoutedEventArgs^){StartNetwork(7);}
void App::RunDigits(Object^,RoutedEventArgs^){StartNetwork(8);}
void App::RunTransformer(Object^,RoutedEventArgs^){StartNetwork(9);}
void App::RunBlock(Object^,RoutedEventArgs^){StartNetwork(10);}
void App::RunStack(Object^,RoutedEventArgs^){StartNetwork(11);}
void App::ForgetPairing(Object^,RoutedEventArgs^){
    auto values=ApplicationData::Current->LocalSettings->Values;
    if(values->HasKey(L"PairingV2"))values->Remove(L"PairingV2");
    if(values->HasKey(L"MacAddress"))values->Remove(L"MacAddress");
    hostBox->Text=L"";codeBox->Password=L"";lanOutput->Text=L"Pairing forgotten. Run Mac helper with --pair --bind and enter the new code.";
}
void App::StartNetwork(int mode){
    bool remote=mode!=0;
    auto host=hostBox->Text;auto code=codeBox->Password;
    if(!validPrivateHost(host)||(!validCode(code)&&!(code->Length()==0&&savedSecret(host)))){lanOutput->Text=L"Enter Mac private IPv4 and pairing code, or leave code blank if already paired.";return;}
    llmButton->IsEnabled=false;residentQuantButton->IsEnabled=false;quantButton->IsEnabled=false;perfButton->IsEnabled=false;profileButton->IsEnabled=false;observeButton->IsEnabled=false;requestButton->IsEnabled=false;validateButton->IsEnabled=false;monitorButton->IsEnabled=false;runButton->IsEnabled=false;lanButton->IsEnabled=false;remoteButton->IsEnabled=false;residentButton->IsEnabled=false;blockedButton->IsEnabled=false;sessionButton->IsEnabled=false;monteButton->IsEnabled=false;montePersistentButton->IsEnabled=false;monteGroupedButton->IsEnabled=false;digitsButton->IsEnabled=false;transformerButton->IsEnabled=false;blockButton->IsEnabled=false;stackButton->IsEnabled=false;forgetButton->IsEnabled=false;hostBox->IsEnabled=false;codeBox->IsEnabled=false;
    codeBox->Password=L"";lanOutput->Text=remote?L"Remote GPU job (up to 60 seconds)...":L"Connecting to Mac (up to 40 seconds)...";
    ThreadPool::RunAsync(ref new WorkItemHandler([this,host,code,remote,mode](Windows::Foundation::IAsyncAction^){
        std::wstring result;
        try{result=remote?cg::traceGpuWork([&](){return lanProbe(host,code,mode);}):lanProbe(host,code,mode);}
        catch(Exception^ e){result=remote?L"Remote GPU job failed: ":L"LAN probe failed: ";result+=e->Message->Data();}
        catch(const std::exception& e){result=remote?L"Remote GPU job failed: ":L"LAN probe failed: ";result+=werror(e.what());}
        catch(...){result=remote?L"Remote GPU job failed: unknown error":L"LAN probe failed: unknown error";}
        auto content=ref new String(result.c_str());
        try{
            auto f=create_task(ApplicationData::Current->LocalFolder->CreateFileAsync(mode==11?L"transformer-stack-report.txt":mode==10?L"transformer-block-report.txt":mode==9?L"transformer-operators-report.txt":mode==8?L"digits-inference-report.txt":mode==7?L"monte-group-report.txt":mode==6?L"monte-session-report.txt":mode==5?L"monte-carlo-report.txt":(mode==4?L"persistent-report.txt":(mode==3?L"blocked-gemm-report.txt":(mode==2?L"resident-gemm-report.txt":(remote?L"remote-gemm-report.txt":L"lan-report.txt")))),CreationCollisionOption::ReplaceExisting)).get();
            create_task(FileIO::WriteTextAsync(f,content)).get();
        }catch(...){}
        dispatcher->RunAsync(CoreDispatcherPriority::Normal,ref new DispatchedHandler([this,content](){
            lanOutput->Text=content;llmButton->IsEnabled=true;residentQuantButton->IsEnabled=true;quantButton->IsEnabled=true;perfButton->IsEnabled=true;profileButton->IsEnabled=true;observeButton->IsEnabled=true;requestButton->IsEnabled=true;validateButton->IsEnabled=true;monitorButton->IsEnabled=true;runButton->IsEnabled=true;lanButton->IsEnabled=true;remoteButton->IsEnabled=true;residentButton->IsEnabled=true;blockedButton->IsEnabled=true;sessionButton->IsEnabled=true;monteButton->IsEnabled=true;montePersistentButton->IsEnabled=true;monteGroupedButton->IsEnabled=true;digitsButton->IsEnabled=true;transformerButton->IsEnabled=true;blockButton->IsEnabled=true;stackButton->IsEnabled=true;forgetButton->IsEnabled=true;hostBox->IsEnabled=true;codeBox->IsEnabled=true;
        }));
    }));
}
}

