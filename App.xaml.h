#pragma once
#include "App.g.h"
namespace ConsoleGrid {
ref class App sealed {
public:
    App();
    virtual void OnLaunched(Windows::ApplicationModel::Activation::LaunchActivatedEventArgs^ e) override;
private:
    Windows::UI::Xaml::Controls::Button^ runButton;
    Windows::UI::Xaml::Controls::Button^ lanButton;
    Windows::UI::Xaml::Controls::Button^ remoteButton;
    Windows::UI::Xaml::Controls::TextBox^ hostBox;
    Windows::UI::Xaml::Controls::PasswordBox^ codeBox;
    Windows::UI::Xaml::Controls::TextBlock^ lanOutput;
    Windows::UI::Xaml::Controls::TextBlock^ output;
    Windows::UI::Core::CoreDispatcher^ dispatcher;
    void StartNetwork(bool remote);
    void RunRemote(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    void RunLan(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
    void Run(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
};
}
