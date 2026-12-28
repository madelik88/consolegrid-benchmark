#include "App.xaml.h"
#include "core.h"
#include "gpu.h"
#include <ppltasks.h>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <vector>
#include <cstdint>
#include <stdexcept>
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
std::vector<uint8_t> shader(String^ name){
    auto f=create_task(Package::Current->InstalledLocation->GetFileAsync(name)).get();
    auto buf=create_task(FileIO::ReadBufferAsync(f)).get();
    auto reader=DataReader::FromBuffer(buf);
    auto arr=ref new Array<unsigned char>(buf->Length);
    reader->ReadBytes(arr);
    return std::vector<uint8_t>(arr->Data,arr->Data+arr->Length);
}
std::wstring werror(const char* x){std::string s(x);return std::wstring(s.begin(),s.end());}
}
namespace ConsoleGrid {
App::App(){InitializeComponent();}
void App::OnLaunched(Windows::ApplicationModel::Activation::LaunchActivatedEventArgs^){
    auto panel=ref new StackPanel();
    panel->Margin=Thickness(48);
    auto title=ref new TextBlock();title->Text=L"ConsoleGrid Benchmark 0.1.0";title->FontSize=36;
    title->TextWrapping=TextWrapping::Wrap;
    panel->Children->Append(title);
    auto subtitle=ref new TextBlock();subtitle->Text=L"CPU, memory and Direct3D compute | Press A on Run benchmark.";
    subtitle->FontSize=20;subtitle->TextWrapping=TextWrapping::Wrap;subtitle->Margin=Thickness(0,12,0,20);
    panel->Children->Append(subtitle);
    runButton=ref new Button();runButton->Content=L"Run benchmark";runButton->FontSize=26;
    runButton->Click+=ref new RoutedEventHandler(this,&App::Run);
    panel->Children->Append(runButton);
    output=ref new TextBlock();output->Text=L"Ready. Keep this app in the foreground.";output->FontSize=20;
    output->IsTextSelectionEnabled=false;output->TextWrapping=TextWrapping::Wrap;output->Margin=Thickness(0,20,0,0);
    panel->Children->Append(output);
    auto scroll=ref new ScrollViewer();scroll->Content=panel;
    scroll->VerticalScrollBarVisibility=ScrollBarVisibility::Auto;
    Window::Current->Content=scroll;dispatcher=Window::Current->Dispatcher;
    Window::Current->Activate();runButton->Focus(FocusState::Programmatic);
}
void App::Run(Object^,RoutedEventArgs^){
    runButton->IsEnabled=false;output->Text=L"Running CPU, memory and GPU tests. Please keep this app open...";
    ThreadPool::RunAsync(ref new WorkItemHandler([this](Windows::Foundation::IAsyncAction^){
        std::wostringstream report;report<<std::fixed<<std::setprecision(3);
        report<<L"ConsoleGrid Benchmark v0.1.0 | Release x64 | FP32\n";
        try {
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
        }catch(Exception^ e){report<<L"WinRT error: "<<e->Message->Data()<<L"\n";}
        catch(const std::exception& e){report<<L"Error: "<<werror(e.what())<<L"\n";}
        catch(...){report<<L"Unknown error\n";}
        auto content=ref new String(report.str().c_str());
        try {
            auto f=create_task(ApplicationData::Current->LocalFolder->CreateFileAsync(L"benchmark-report.txt",CreationCollisionOption::ReplaceExisting)).get();
            create_task(FileIO::WriteTextAsync(f,content)).get();
            report<<L"\nSaved: LocalState/benchmark-report.txt";
        }catch(Exception^ e){report<<L"\nReport save failed: "<<e->Message->Data();}
        catch(...){report<<L"\nReport save failed";}
        auto finalText=ref new String(report.str().c_str());
        dispatcher->RunAsync(CoreDispatcherPriority::Normal,ref new DispatchedHandler([this,finalText](){
            output->Text=finalText;runButton->IsEnabled=true;runButton->Focus(FocusState::Programmatic);
        }));
    }));
}
}
