#include "App.h"
#include "Platform/StringEncoding.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

using namespace JsrfUwp;
using namespace jsrf::port;
using namespace Platform;
using namespace Windows::ApplicationModel;
using namespace Windows::ApplicationModel::Activation;
using namespace Windows::ApplicationModel::Core;
using namespace Windows::Foundation;
using namespace Windows::Gaming::Input;
using namespace Windows::Graphics::Display;
using namespace Windows::UI::Core;

namespace {
bool IsDeviceError(HRESULT hr) noexcept {
    return hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET || hr == DXGI_ERROR_DEVICE_HUNG;
}
std::wstring ErrorText(Platform::Exception^ error) {
    std::wostringstream stream;
    stream << L"Graphics error 0x" << std::hex << std::uppercase << error->HResult;
    return stream.str();
}
} // namespace

void App::Initialize(CoreApplicationView^ view) {
    m_view = view;
    m_suspendingToken = CoreApplication::Suspending += ref new EventHandler<SuspendingEventArgs^>(this, &App::OnSuspending);
    m_resumingToken = CoreApplication::Resuming += ref new EventHandler<Object^>(this, &App::OnResuming);
    m_activatedToken = view->Activated += ref new TypedEventHandler<CoreApplicationView^, IActivatedEventArgs^>(this, &App::OnActivated);
    m_renderer = std::make_unique<Renderer>();
    m_scanner = ref new AssetScanner();
}

void App::SetWindow(CoreWindow^ window) {
    m_window = window;
    m_display = DisplayInformation::GetForCurrentView();
    m_sizeToken = window->SizeChanged += ref new TypedEventHandler<CoreWindow^, WindowSizeChangedEventArgs^>(this, &App::OnSizeChanged);
    m_visibilityToken = window->VisibilityChanged += ref new TypedEventHandler<CoreWindow^, VisibilityChangedEventArgs^>(this, &App::OnVisibilityChanged);
    m_windowActivatedToken = window->Activated += ref new TypedEventHandler<CoreWindow^, WindowActivatedEventArgs^>(this, &App::OnWindowActivated);
    m_closedToken = window->Closed += ref new TypedEventHandler<CoreWindow^, CoreWindowEventArgs^>(this, &App::OnClosed);
    m_keyToken = window->KeyDown += ref new TypedEventHandler<CoreWindow^, KeyEventArgs^>(this, &App::OnKeyDown);
    m_dpiToken = m_display->DpiChanged += ref new TypedEventHandler<DisplayInformation^, Object^>(this, &App::OnDisplayChanged);
    m_orientationToken = m_display->OrientationChanged += ref new TypedEventHandler<DisplayInformation^, Object^>(this, &App::OnDisplayChanged);
    m_window->PointerCursor = nullptr; // Controller-first UI; no desktop cursor on Xbox.
}

void App::Load(String^) {
    m_snapshot.width = PixelWidth();
    m_snapshot.height = PixelHeight();
    m_renderer->Initialize(m_window, m_snapshot.width, m_snapshot.height);
    m_snapshot.assetPath = ToWide(m_scanner->Path());
    m_scanner->Start();
}

unsigned App::PixelWidth() const {
    const double scale = m_display ? m_display->RawPixelsPerViewPixel : 1.0;
    return static_cast<unsigned>(std::clamp(std::ceil(m_window->Bounds.Width * scale), 1.0, 16384.0));
}
unsigned App::PixelHeight() const {
    const double scale = m_display ? m_display->RawPixelsPerViewPixel : 1.0;
    return static_cast<unsigned>(std::clamp(std::ceil(m_window->Bounds.Height * scale), 1.0, 16384.0));
}

void App::ApplyActions(const InputActions& actions) {
    if (actions.pageDelta != 0) m_snapshot.page = AdvancePage(m_snapshot.page, actions.pageDelta);
    if (actions.toggleDetails) m_snapshot.details = !m_snapshot.details;
    if (actions.refreshAssets) {
        m_scanner->Start();
        m_snapshot.assetPath = ToWide(m_scanner->Path());
    }
}

void App::PollGamepad() {
    const auto pads = Gamepad::Gamepads;
    if (pads->Size == 0) {
        if (m_snapshot.gamepad.connected) m_mapper.Reset();
        m_snapshot.gamepad = GamepadSnapshot{};
        return;
    }
    const auto reading = pads->GetAt(0)->GetCurrentReading();
    GamepadSnapshot sample;
    sample.connected = true;
    sample.buttons = static_cast<std::uint32_t>(reading.Buttons);
    sample.left = NormalizeStick(static_cast<float>(reading.LeftThumbstickX), static_cast<float>(reading.LeftThumbstickY));
    sample.right = NormalizeStick(static_cast<float>(reading.RightThumbstickX), static_cast<float>(reading.RightThumbstickY));
    sample.leftTrigger = std::clamp(static_cast<float>(reading.LeftTrigger), 0.0f, 1.0f);
    sample.rightTrigger = std::clamp(static_cast<float>(reading.RightTrigger), 0.0f, 1.0f);
    m_snapshot.gamepad = sample;
    // Keep edge state current while inactive, but discard actions until focus returns.
    const auto actions = m_mapper.Poll(sample);
    if (m_active) ApplyActions(actions);
}

void App::Run() {
    m_window->Activate();
    LARGE_INTEGER frequency{}, previous{}, now{};
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&previous);
    unsigned frames = 0;
    unsigned consecutiveErrors = 0;
    while (!m_closed) {
        m_window->Dispatcher->ProcessEvents(CoreProcessEventsOption::ProcessAllIfPresent);
        if (m_closed) break;
        if (!m_visible) {
            m_mapper.Reset();
            m_pendingKeys.clear();
            Sleep(16);
            QueryPerformanceCounter(&previous);
            frames = 0;
            continue;
        }
        m_scanner->Tick();
        m_snapshot.assets = m_scanner->Report();
        PollGamepad();
        for (const auto& action : m_pendingKeys) ApplyActions(action);
        m_pendingKeys.clear();
        try {
            if (m_resizeRequested) {
                m_snapshot.width = PixelWidth();
                m_snapshot.height = PixelHeight();
                m_renderer->Resize(m_snapshot.width, m_snapshot.height);
                m_resizeRequested = false;
            }
            const HRESULT result = m_renderer->Render(m_snapshot);
            if (IsDeviceError(result)) {
                m_snapshot.width = PixelWidth();
                m_snapshot.height = PixelHeight();
                m_renderer->Initialize(m_window, m_snapshot.width, m_snapshot.height);
                m_snapshot.lastError = L"Graphics device reset; shell resources recreated.";
            } else {
                consecutiveErrors = 0;
            }
        } catch (Platform::Exception^ error) {
            m_snapshot.lastError = ErrorText(error);
            if (IsDeviceError(error->HResult)) {
                m_renderer->Initialize(m_window, PixelWidth(), PixelHeight());
            } else if (++consecutiveErrors >= 3) {
                throw;
            }
            Sleep(16);
        }
        ++frames;
        QueryPerformanceCounter(&now);
        const double elapsed = static_cast<double>(now.QuadPart - previous.QuadPart) / static_cast<double>(frequency.QuadPart);
        if (elapsed >= 0.5) {
            m_snapshot.framesPerSecond = static_cast<double>(frames) / elapsed;
            frames = 0;
            previous = now;
        }
    }
}

void App::Uninitialize() {
    if (m_scanner) m_scanner->Cancel();
    if (m_renderer) m_renderer->Release();
    CoreApplication::Suspending -= m_suspendingToken;
    CoreApplication::Resuming -= m_resumingToken;
    if (m_view) m_view->Activated -= m_activatedToken;
    if (m_display) {
        m_display->DpiChanged -= m_dpiToken;
        m_display->OrientationChanged -= m_orientationToken;
    }
    if (m_window) {
        m_window->SizeChanged -= m_sizeToken;
        m_window->VisibilityChanged -= m_visibilityToken;
        m_window->Activated -= m_windowActivatedToken;
        m_window->Closed -= m_closedToken;
        m_window->KeyDown -= m_keyToken;
    }
    m_view = nullptr;
    m_window = nullptr;
    m_display = nullptr;
    m_scanner = nullptr;
    m_renderer.reset();
}

void App::OnActivated(CoreApplicationView^, IActivatedEventArgs^) { m_window->Activate(); }
void App::OnSizeChanged(CoreWindow^, WindowSizeChangedEventArgs^) { m_resizeRequested = true; }
void App::OnDisplayChanged(DisplayInformation^, Object^) { m_resizeRequested = true; }
void App::OnClosed(CoreWindow^, CoreWindowEventArgs^) { m_closed = true; }
void App::OnVisibilityChanged(CoreWindow^, VisibilityChangedEventArgs^ args) {
    m_visible = args->Visible;
    m_mapper.Reset();
    m_pendingKeys.clear();
}
void App::OnWindowActivated(CoreWindow^, WindowActivatedEventArgs^ args) {
    m_active = args->WindowActivationState != CoreWindowActivationState::Deactivated;
    if (!m_active) {
        m_mapper.Reset();
        m_pendingKeys.clear();
    }
}
void App::OnKeyDown(CoreWindow^, KeyEventArgs^ args) {
    if (!m_active) return;
    KeyCode key = KeyCode::Unknown;
    switch (args->VirtualKey) {
        case Windows::System::VirtualKey::Enter:
        case Windows::System::VirtualKey::Space: key = KeyCode::Refresh; break;
        case Windows::System::VirtualKey::Tab: {
            const bool shift = (m_window->GetKeyState(Windows::System::VirtualKey::Shift) & CoreVirtualKeyStates::Down)
                               == CoreVirtualKeyStates::Down;
            key = shift ? KeyCode::Previous : KeyCode::Next;
            break;
        }
        case Windows::System::VirtualKey::Right: key = KeyCode::Next; break;
        case Windows::System::VirtualKey::Left:
        case Windows::System::VirtualKey::Escape: key = KeyCode::Previous; break;
        case Windows::System::VirtualKey::D: key = KeyCode::Details; break;
        default: break;
    }
    if (key != KeyCode::Unknown) {
        m_pendingKeys.push_back(InputMapper::FromKey(key));
        args->Handled = true;
    }
}
void App::OnSuspending(Object^, SuspendingEventArgs^ args) {
    const auto deferral = args->SuspendingOperation->GetDeferral();
    // No game state exists yet. Stop file reads and release optional GPU memory.
    m_scanner->Cancel();
    m_renderer->Trim();
    m_mapper.Reset();
    deferral->Complete();
}
void App::OnResuming(Object^, Object^) {
    m_resizeRequested = true;
    m_mapper.Reset();
    m_scanner->Start();
}

ref class AppSource sealed : public IFrameworkViewSource {
public:
    virtual IFrameworkView^ CreateView() { return ref new App(); }
};

[Platform::MTAThread]
int main(Platform::Array<Platform::String^>^) {
    CoreApplication::Run(ref new AppSource());
    return 0;
}
