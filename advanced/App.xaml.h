#pragma once
#include "App.g.h"
namespace ConsoleGrid {
ref class App sealed {
public:
    App();
    virtual void OnLaunched(Windows::ApplicationModel::Activation::LaunchActivatedEventArgs^ e) override;
private:
    Windows::UI::Xaml::Controls::Button^ runButton;
    Windows::UI::Xaml::Controls::Button^ monitorButton;
    void RunMonitor(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    Windows::UI::Xaml::Controls::Button^ observeButton;
    Windows::UI::Xaml::Controls::Button^ requestButton;
    Windows::UI::Xaml::Controls::Button^ validateButton;
    void RunObserve(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    void RunRequest(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    void RunValidate(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    Windows::UI::Xaml::Controls::Button^ profileButton;
    void RunProfile(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    Windows::UI::Xaml::Controls::Button^ perfButton;
    Windows::UI::Xaml::Controls::Button^ quantButton;
    Windows::UI::Xaml::Controls::Button^ residentQuantButton;
    void RunResidentQuant(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    void RunQuantized(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    void RunPerformance(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    Windows::UI::Xaml::Controls::Button^ llmButton;
    void RunLLM(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    void StartLocal(int mode);
    Windows::UI::Xaml::Controls::Button^ lanButton;
    Windows::UI::Xaml::Controls::Button^ remoteButton;
    Windows::UI::Xaml::Controls::Button^ residentButton;
    Windows::UI::Xaml::Controls::Button^ blockedButton;
    Windows::UI::Xaml::Controls::Button^ sessionButton;
    Windows::UI::Xaml::Controls::Button^ monteButton;
    Windows::UI::Xaml::Controls::Button^ montePersistentButton;
    Windows::UI::Xaml::Controls::Button^ monteGroupedButton;
    Windows::UI::Xaml::Controls::Button^ digitsButton;
    Windows::UI::Xaml::Controls::Button^ transformerButton;
    Windows::UI::Xaml::Controls::Button^ blockButton;
    Windows::UI::Xaml::Controls::Button^ stackButton;
    Windows::UI::Xaml::Controls::TextBox^ hostBox;
    Windows::UI::Xaml::Controls::PasswordBox^ codeBox;
    Windows::UI::Xaml::Controls::TextBlock^ lanOutput;
    Windows::UI::Xaml::Controls::TextBlock^ output;
    Windows::UI::Core::CoreDispatcher^ dispatcher;
    Windows::UI::Xaml::Controls::Button^ forgetButton;
    void ForgetPairing(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    void StartNetwork(int mode);
    void RunStack(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    void RunBlock(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    void RunTransformer(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    void RunDigits(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    void RunMonteGrouped(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    void RunMontePersistent(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    void RunMonte(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    void RunSession(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    void RunBlocked(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    void RunResident(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    void RunRemote(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    void RunLan(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    void Run(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
};
}

