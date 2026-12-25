#pragma once

#include "Platform/WinRT.hpp"
#include "Platform/AssetScanner.hpp"
#include "Platform/Renderer.hpp"
#include <memory>
#include <vector>

namespace JsrfUwp {

ref class App sealed : public Windows::ApplicationModel::Core::IFrameworkView {
public:
    virtual void Initialize(Windows::ApplicationModel::Core::CoreApplicationView^ view);
    virtual void SetWindow(Windows::UI::Core::CoreWindow^ window);
    virtual void Load(Platform::String^ entryPoint);
    virtual void Run();
    virtual void Uninitialize();
private:
    void OnSuspending(Platform::Object^ sender, Windows::ApplicationModel::SuspendingEventArgs^ args);
    void OnResuming(Platform::Object^ sender, Platform::Object^ args);
    void OnActivated(Windows::ApplicationModel::Core::CoreApplicationView^ view,
                     Windows::ApplicationModel::Activation::IActivatedEventArgs^ args);
    void OnSizeChanged(Windows::UI::Core::CoreWindow^ sender, Windows::UI::Core::WindowSizeChangedEventArgs^ args);
    void OnVisibilityChanged(Windows::UI::Core::CoreWindow^ sender, Windows::UI::Core::VisibilityChangedEventArgs^ args);
    void OnWindowActivated(Windows::UI::Core::CoreWindow^ sender, Windows::UI::Core::WindowActivatedEventArgs^ args);
    void OnClosed(Windows::UI::Core::CoreWindow^ sender, Windows::UI::Core::CoreWindowEventArgs^ args);
    void OnKeyDown(Windows::UI::Core::CoreWindow^ sender, Windows::UI::Core::KeyEventArgs^ args);
    void OnDisplayChanged(Windows::Graphics::Display::DisplayInformation^ sender, Platform::Object^ args);
    void PollGamepad();
    void ApplyActions(const jsrf::port::InputActions& actions);
    unsigned PixelWidth() const;
    unsigned PixelHeight() const;

    Windows::ApplicationModel::Core::CoreApplicationView^ m_view;
    Windows::UI::Core::CoreWindow^ m_window;
    Windows::Graphics::Display::DisplayInformation^ m_display;
    AssetScanner^ m_scanner;
    std::unique_ptr<jsrf::port::Renderer> m_renderer;
    jsrf::port::InputMapper m_mapper;
    jsrf::port::UiSnapshot m_snapshot;
    std::vector<jsrf::port::InputActions> m_pendingKeys;
    Windows::Foundation::EventRegistrationToken m_suspendingToken{};
    Windows::Foundation::EventRegistrationToken m_resumingToken{};
    Windows::Foundation::EventRegistrationToken m_activatedToken{};
    Windows::Foundation::EventRegistrationToken m_sizeToken{};
    Windows::Foundation::EventRegistrationToken m_visibilityToken{};
    Windows::Foundation::EventRegistrationToken m_windowActivatedToken{};
    Windows::Foundation::EventRegistrationToken m_closedToken{};
    Windows::Foundation::EventRegistrationToken m_keyToken{};
    Windows::Foundation::EventRegistrationToken m_dpiToken{};
    Windows::Foundation::EventRegistrationToken m_orientationToken{};
    bool m_resizeRequested = false;
    bool m_visible = true;
    bool m_active = true;
    bool m_closed = false;
};

} // namespace JsrfUwp
