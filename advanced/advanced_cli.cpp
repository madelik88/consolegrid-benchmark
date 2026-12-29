// Offline native Mac CPU benchmark on the exact same compact file.
#include "src/tiny_llm_quant.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <stdexcept>
using namespace cg::tiny;
int main(int argc,char** argv){
    if(argc!=3){std::cerr<<"Usage: ./consolegrid-mac model.cgq tokenizer.bin\n";return 2;}
    std::wostringstream report;
    auto save=[&](const wchar_t* label){
        report<<L"Checkpoint: "<<label<<L"\n";
        std::wofstream f("advanced32-mac-report.txt",std::ios::trunc);f<<report.str();f.flush();
        if(!f)throw std::runtime_error("Report write failed");
        std::wcout<<label<<std::endl;
    };
    try{
        std::ifstream f(argv[1],std::ios::binary|std::ios::ate);if(!f)throw std::runtime_error("Could not open model");
        auto size=f.tellg();if(size<0||size>2304ll*1048576)throw std::runtime_error("Model size limit");
        f.seekg(0);
        std::ifstream t(argv[2],std::ios::binary|std::ios::ate);if(!t)throw std::runtime_error("Could not open tokenizer");
        auto ts=t.tellg();if(ts<=0||ts>8ll*1048576)throw std::runtime_error("Tokenizer size limit");
        Bytes tok(static_cast<size_t>(ts));t.seekg(0);t.read(reinterpret_cast<char*>(tok.data()),ts);if(!t)throw std::runtime_error("Tokenizer read");
        auto read=[&](uint8_t* out,size_t n){f.read(reinterpret_cast<char*>(out),n);if(!f)throw std::runtime_error("Truncated model");};
        report<<L"ConsoleGrid v0.32 native CPU baseline; no GPU or network inference\n";
        advancedReport(report,uint64_t(size),read,tok,true,[]{return true;},{},save);std::wcout<<report.str();return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
