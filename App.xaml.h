#pragma once
#include "App.g.h"
namespace ConsoleGrid {
ref class App sealed {
public:
    App();
    virtual void OnLaunched(Windows::ApplicationModel::Activation::LaunchActivatedEventArgs^ e) override;
private:
    Windows::UI::Xaml::Controls::Button^ runButton;
    Windows::UI::Xaml::Controls::TextBlock^ output;
    Windows::UI::Core::CoreDispatcher^ dispatcher;
    void Run(Platform::Object^ sender, Windows::UI::Xaml::RoutedEventArgs^ e);
};
}
