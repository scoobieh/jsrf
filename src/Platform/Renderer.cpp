#include "Renderer.hpp"
#include "Platform/StringEncoding.hpp"

#include <algorithm>
#include <array>
#include <iomanip>
#include <locale>
#include <sstream>
#include <utility>

using namespace jsrf::port;
using namespace Microsoft::WRL;

namespace {
constexpr float kDesignWidth = 1920.0f;
constexpr float kDesignHeight = 1080.0f;
D2D1_COLOR_F Color(unsigned rgb, float alpha = 1.0f) {
    return D2D1::ColorF(((rgb >> 16) & 255) / 255.0f, ((rgb >> 8) & 255) / 255.0f,
                        (rgb & 255) / 255.0f, alpha);
}
const auto kBackground = Color(0x0B121B);
const auto kPanel = Color(0x142231);
const auto kPanelLight = Color(0x1C3042);
const auto kWhite = Color(0xF3F7FB);
const auto kMuted = Color(0xA8BACB);
const auto kAccent = Color(0xFFAE45);
const auto kGreen = Color(0x8BE0AE);
const auto kRed = Color(0xFF9999);

std::wstring Hex32(std::uint32_t value) {
    std::wostringstream stream;
    stream << L"0x" << std::hex << std::uppercase << std::setw(8) << std::setfill(L'0') << value;
    return stream.str();
}
std::wstring FloatText(float value) {
    std::wostringstream stream;
    stream << std::fixed << std::setprecision(2) << value;
    return stream.str();
}
std::wstring BytesText(std::uint64_t bytes) {
    std::wostringstream stream;
    stream.imbue(std::locale(""));
    stream << bytes << L" bytes";
    return stream.str();
}
} // namespace

void Renderer::Initialize(Windows::UI::Core::CoreWindow^ window, unsigned width, unsigned height) {
    Release();
    m_width = std::max(1u, width);
    m_height = std::max(1u, height);
    CreateDeviceResources();
    DXGI_SWAP_CHAIN_DESC1 description{};
    description.Width = m_width;
    description.Height = m_height;
    description.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    description.SampleDesc.Count = 1;
    description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    description.BufferCount = 2;
    description.Scaling = DXGI_SCALING_NONE;
    description.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    description.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
    ComPtr<IDXGIDevice> dxgiDevice;
    CheckHr(m_device.As(&dxgiDevice));
    ComPtr<IDXGIAdapter> adapter;
    CheckHr(dxgiDevice->GetAdapter(&adapter));
    ComPtr<IDXGIFactory2> factory;
    CheckHr(adapter->GetParent(IID_PPV_ARGS(&factory)));
    CheckHr(factory->CreateSwapChainForCoreWindow(m_device.Get(), reinterpret_cast<IUnknown*>(window),
                                                  &description, nullptr, &m_swapChain));
    ComPtr<IDXGIDevice1> dxgiDevice1;
    CheckHr(m_device.As(&dxgiDevice1));
    CheckHr(dxgiDevice1->SetMaximumFrameLatency(1));
    CreateSizeResources();
}

void Renderer::CreateDeviceResources() {
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
#if defined(_DEBUG)
    flags |= D3D11_CREATE_DEVICE_DEBUG;
#endif
    const std::array<D3D_FEATURE_LEVEL, 3> levels{D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1,
                                                  D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL selectedLevel{};
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, levels.data(),
                                   static_cast<UINT>(levels.size()), D3D11_SDK_VERSION,
                                   &m_device, &selectedLevel, &m_context);
#if defined(_DEBUG)
    if (hr == DXGI_ERROR_SDK_COMPONENT_MISSING) {
        flags &= ~D3D11_CREATE_DEVICE_DEBUG;
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, levels.data(),
                               static_cast<UINT>(levels.size()), D3D11_SDK_VERSION,
                               &m_device, &selectedLevel, &m_context);
    }
#endif
    CheckHr(hr);
    D2D1_FACTORY_OPTIONS options{};
    CheckHr(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), &options,
                              reinterpret_cast<void**>(m_d2dFactory.GetAddressOf())));
    ComPtr<IDXGIDevice> dxgiDevice;
    CheckHr(m_device.As(&dxgiDevice));
    CheckHr(m_d2dFactory->CreateDevice(dxgiDevice.Get(), &m_d2dDevice));
    CheckHr(m_d2dDevice->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &m_d2d));
    CheckHr(m_d2d->CreateSolidColorBrush(kWhite, &m_ink));
    CheckHr(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                reinterpret_cast<IUnknown**>(m_writeFactory.GetAddressOf())));
    const auto format = [&](float size, DWRITE_FONT_WEIGHT weight, ComPtr<IDWriteTextFormat>& result) {
        CheckHr(m_writeFactory->CreateTextFormat(L"Segoe UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
                                                 DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", &result));
        result->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
    };
    format(64.0f, DWRITE_FONT_WEIGHT_BOLD, m_title);
    format(30.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, m_heading);
    format(25.0f, DWRITE_FONT_WEIGHT_NORMAL, m_body);
    format(21.0f, DWRITE_FONT_WEIGHT_NORMAL, m_small);
    CheckHr(m_writeFactory->CreateTextFormat(L"Consolas", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                                             DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                             23.0f, L"en-us", &m_mono));
}

void Renderer::ReleaseSizeResources() {
    if (m_d2d) m_d2d->SetTarget(nullptr);
    m_d2dTarget.Reset();
    m_targetView.Reset();
    m_backBuffer.Reset();
}

void Renderer::CreateSizeResources() {
    CheckHr(m_swapChain->GetBuffer(0, IID_PPV_ARGS(&m_backBuffer)));
    CheckHr(m_device->CreateRenderTargetView(m_backBuffer.Get(), nullptr, &m_targetView));
    ComPtr<IDXGISurface> surface;
    CheckHr(m_backBuffer.As(&surface));
    const auto properties = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                                                   D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,
                                                                     D2D1_ALPHA_MODE_PREMULTIPLIED));
    CheckHr(m_d2d->CreateBitmapFromDxgiSurface(surface.Get(), &properties, &m_d2dTarget));
    m_d2d->SetTarget(m_d2dTarget.Get());
    m_d2d->SetDpi(96.0f, 96.0f);
}

void Renderer::Resize(unsigned width, unsigned height) {
    if (!m_swapChain) return;
    width = std::max(1u, width);
    height = std::max(1u, height);
    if (width == m_width && height == m_height) return;
    ReleaseSizeResources();
    if (m_context) m_context->Flush();
    CheckHr(m_swapChain->ResizeBuffers(2, width, height, DXGI_FORMAT_B8G8R8A8_UNORM, 0));
    m_width = width;
    m_height = height;
    CreateSizeResources();
}

void Renderer::Release() {
    ReleaseSizeResources();
    m_ink.Reset(); m_writeFactory.Reset();
    m_title.Reset(); m_heading.Reset(); m_body.Reset(); m_small.Reset(); m_mono.Reset();
    m_d2d.Reset(); m_d2dDevice.Reset(); m_d2dFactory.Reset();
    m_swapChain.Reset(); m_context.Reset(); m_device.Reset();
}

void Renderer::Trim() {
    ComPtr<IDXGIDevice3> device;
    if (SUCCEEDED(m_device.As(&device)) && device) device->Trim();
}

void Renderer::Panel(float x, float y, float width, float height) {
    const auto rect = D2D1::RectF(x, y, x + width, y + height);
    m_ink->SetColor(kPanel);
    m_d2d->FillRoundedRectangle(D2D1::RoundedRect(rect, 14.0f, 14.0f), m_ink.Get());
}

void Renderer::Text(const std::wstring& text, float x, float y, float width, float height,
                    IDWriteTextFormat* format, const D2D1_COLOR_F& color) {
    if (text.empty() || width <= 0.0f || height <= 0.0f) return;
    ComPtr<IDWriteTextLayout> layout;
    CheckHr(m_writeFactory->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()), format,
                                             width, height, &layout));
    m_ink->SetColor(color);
    m_d2d->DrawTextLayout(D2D1::Point2F(x, y), layout.Get(), m_ink.Get());
}

void Renderer::DrawHeader(const UiSnapshot& snapshot) {
    Text(L"JSRF  /  XBOX UWP", 80, 48, 1000, 32, m_small.Get(), kAccent);
    Text(L"Port foundation", 76, 88, 1300, 88, m_title.Get(), kWhite);
    Text(L"Native shell prepared. Gameplay has not been ported.", 80, 180, 1500, 42, m_body.Get(), kMuted);
    std::wostringstream stats;
    stats << snapshot.width << L" x " << snapshot.height << L"  |  " << std::fixed << std::setprecision(0)
          << snapshot.framesPerSecond << L" FPS";
    Text(stats.str(), 1460, 60, 380, 34, m_small.Get(), kMuted);
    Text(L"x64  /  DirectX 11", 1460, 96, 380, 34, m_small.Get(), kMuted);
    constexpr std::array<Page, 4> pages{Page::Overview, Page::Assets, Page::Input, Page::Roadmap};
    for (std::size_t i = 0; i < pages.size(); ++i) {
        const float x = 80.0f + static_cast<float>(i) * 330.0f;
        const bool active = pages[i] == snapshot.page;
        if (active) {
            m_ink->SetColor(kPanelLight);
            m_d2d->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x, 248, x + 308, 300), 8, 8), m_ink.Get());
            m_ink->SetColor(kAccent);
            m_d2d->FillRectangle(D2D1::RectF(x + 16, 294, x + 292, 298), m_ink.Get());
        }
        std::wstring label = std::to_wstring(i + 1) + L"   ";
        const std::string name = PageName(pages[i]);
        label.append(name.begin(), name.end());
        Text(label, x + 18, 257, 278, 34, m_small.Get(), active ? kWhite : kMuted);
    }
    Text(L"A  Rescan assets     X / D-pad  Change screen     Y  Details     B  Back",
         80, 988, 1700, 38, m_small.Get(), kMuted);
    if (!snapshot.lastError.empty())
        Text(snapshot.lastError, 80, 936, 1740, 42, m_small.Get(), kRed);
    else if (snapshot.details && snapshot.page != Page::Assets)
        Text(L"Reference snapshot 09ccc65. No original executable, disc assets, or upstream XBE patch is linked into this app.",
             80, 936, 1740, 42, m_small.Get(), kAccent);
}

void Renderer::DrawOverview(const UiSnapshot& snapshot) {
    Panel(80, 328, 1080, 574);
    Text(L"An honest starting point", 116, 360, 1000, 48, m_heading.Get(), kWhite);
    Text(L"The upstream repository patches an original Xbox executable. It is not a standalone source port.",
         116, 430, 990, 92, m_body.Get(), kMuted);
    Text(L"This project supplies the Xbox-compatible application shell and a place to add replacement subsystems.",
         116, 540, 990, 92, m_body.Get(), kMuted);
    Text(L"Upstream reference", 116, 674, 470, 34, m_small.Get(), kAccent);
    Text(L"dplewis/jsrf  @  09ccc65", 116, 716, 960, 42, m_mono.Get(), kWhite);
    Text(L"Two game translation units. Seven known symbols.\nThe original game loop still calls original Xbox code.",
         116, 782, 970, 86, m_body.Get(), kMuted);

    Panel(1190, 328, 650, 574);
    Text(L"BUILD CONTENTS", 1226, 360, 570, 36, m_small.Get(), kAccent);
    const std::array<std::pair<const wchar_t*, const wchar_t*>, 5> rows{{
        {L"UWP application shell", L"Prepared"},
        {L"Renderer + controller input", L"Prepared"},
        {L"Executable identity check", L"Prepared"},
        {L"Gameplay / audio / assets", L"Not ported"},
        {L"Console build validation", L"Run on Windows"}
    }};
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const float y = 430.0f + static_cast<float>(i) * 84.0f;
        Text(rows[i].first, 1226, y, 570, 34, m_body.Get(), kWhite);
        Text(rows[i].second, 1226, y + 36, 570, 30, m_small.Get(), i < 3 ? kGreen : kAccent);
    }
    (void)snapshot;
}

void Renderer::DrawAssets(const UiSnapshot& snapshot) {
    const auto& assets = snapshot.assets;
    Panel(80, 328, 1080, 574);
    Text(L"Original executable + asset manifest", 116, 360, 990, 46, m_heading.Get(), kWhite);
    const bool match = assets.executable == ExecutableState::Match;
    Text(ToWide(DescribeExecutable(assets.executable)), 116, 420, 990, 44, m_body.Get(), match ? kGreen : kAccent);
    Text(L"Expected MD5 (US release)", 116, 474, 980, 28, m_small.Get(), kMuted);
    Text(ToWide(kExpectedExecutableMd5), 116, 506, 990, 36, m_mono.Get(), kWhite);
    Text(L"Observed MD5", 116, 552, 980, 28, m_small.Get(), kMuted);
    const auto digest = assets.observedMd5.empty() ? std::string("Not available") : assets.observedMd5;
    Text(ToWide(digest), 116, 584, 990, 36, m_mono.Get(), assets.observedMd5.empty() ? kMuted : kWhite);
    Text(L"Size: " + BytesText(assets.executableBytes), 116, 632, 980, 34, m_body.Get(), kMuted);

    const bool manifestOk = assets.manifest == ManifestState::Valid;
    std::wstring manifestLine = ToWide(DescribeManifest(assets.manifest));
    if (assets.manifestEntries != 0)
        manifestLine += L"  (" + std::to_wstring(assets.manifestValidated) + L"/" + std::to_wstring(assets.manifestEntries) + L" matched)";
    Text(manifestLine, 116, 680, 980, 38, m_body.Get(), manifestOk ? kGreen : kAccent);
    Text(L"Missing: " + std::to_wstring(assets.manifestMissing) +
         L"   Mismatch: " + std::to_wstring(assets.manifestMismatch) +
         L"   Errors: " + std::to_wstring(assets.manifestErrors),
         116, 724, 980, 34, m_small.Get(), kMuted);
    const auto manifestMessage = assets.manifestMessage.empty() ? std::string("Optional manifest validation is available.") : assets.manifestMessage;
    Text(ToWide(manifestMessage), 116, 768, 980, 70, m_small.Get(), manifestOk ? kGreen : kMuted);
    const auto message = assets.message.empty() ? std::string("Press A to start a scan.") : assets.message;
    Text(ToWide(message), 116, 846, 980, 48, m_small.Get(), kAccent);

    Panel(1190, 328, 650, 574);
    Text(L"BRING YOUR OWN FILES", 1226, 360, 570, 38, m_small.Get(), kAccent);
    Text(L"1. Deploy and launch this app once.", 1226, 428, 570, 70, m_body.Get(), kWhite);
    Text(L"2. Use Xbox Device Portal to place base.xbe in this app's LocalState\\Game folder.",
         1226, 510, 570, 112, m_body.Get(), kMuted);
    Text(L"3. Optional: add assets.manifest plus the files it lists, preserving relative paths.",
         1226, 642, 570, 112, m_body.Get(), kWhite);
    Text(L"Press A to rescan. Validation checks identity and listed file hashes only; it does not load or run game code.",
         1226, 782, 570, 104, m_small.Get(), kAccent);
    if (snapshot.details)
        Text(L"Folder: " + snapshot.assetPath, 80, 912, 1740, 56, m_small.Get(), kMuted);
}

void Renderer::DrawStick(float centerX, float centerY, const Stick& stick) {
    m_ink->SetColor(kPanelLight);
    m_d2d->FillEllipse(D2D1::Ellipse(D2D1::Point2F(centerX, centerY), 92, 92), m_ink.Get());
    m_ink->SetColor(kMuted);
    m_d2d->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(centerX, centerY), 92, 92), m_ink.Get(), 2);
    m_d2d->DrawLine(D2D1::Point2F(centerX - 104, centerY), D2D1::Point2F(centerX + 104, centerY), m_ink.Get(), 1);
    m_d2d->DrawLine(D2D1::Point2F(centerX, centerY - 104), D2D1::Point2F(centerX, centerY + 104), m_ink.Get(), 1);
    m_ink->SetColor(kAccent);
    m_d2d->FillEllipse(D2D1::Ellipse(D2D1::Point2F(centerX + stick.x * 78, centerY - stick.y * 78), 13, 13), m_ink.Get());
}

void Renderer::DrawInput(const UiSnapshot& snapshot) {
    const auto& pad = snapshot.gamepad;
    Panel(80, 328, 1000, 574);
    Text(L"Controller 1", 116, 360, 900, 46, m_heading.Get(), kWhite);
    Text(pad.connected ? L"Connected - move the sticks or press a button" : L"No controller detected - connect a gamepad",
         116, 426, 910, 68, m_body.Get(), pad.connected ? kGreen : kAccent);
    Text(L"Button mask", 116, 518, 420, 32, m_small.Get(), kMuted);
    Text(Hex32(pad.buttons), 116, 556, 850, 42, m_mono.Get(), kWhite);
    const std::array<std::pair<const wchar_t*, std::uint32_t>, 8> labels{{
        {L"A", buttons::A}, {L"B", buttons::B}, {L"X", buttons::X}, {L"Y", buttons::Y},
        {L"LB", buttons::LeftShoulder}, {L"RB", buttons::RightShoulder}, {L"VIEW", buttons::View}, {L"MENU", buttons::Menu}
    }};
    for (std::size_t i = 0; i < labels.size(); ++i) {
        const float x = 116.0f + static_cast<float>(i) * 112.0f;
        m_ink->SetColor((pad.buttons & labels[i].second) ? kAccent : kPanelLight);
        m_d2d->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x, 642, x + 98, 706), 8, 8), m_ink.Get());
        Text(labels[i].first, x + 12, 660, 80, 32, m_small.Get(), (pad.buttons & labels[i].second) ? kBackground : kMuted);
    }
    Text(L"Left trigger   " + FloatText(pad.leftTrigger), 116, 760, 420, 38, m_body.Get(), kMuted);
    Text(L"Right trigger  " + FloatText(pad.rightTrigger), 570, 760, 440, 38, m_body.Get(), kMuted);
    Text(L"Radial deadzone: 20%. Input is shown here; no player or game simulation is connected.",
         116, 834, 900, 60, m_small.Get(), kMuted);

    Panel(1110, 328, 730, 574);
    Text(L"LEFT STICK", 1170, 366, 280, 34, m_small.Get(), kAccent);
    Text(L"RIGHT STICK", 1500, 366, 300, 34, m_small.Get(), kAccent);
    DrawStick(1290, 566, pad.left);
    DrawStick(1650, 566, pad.right);
    Text(L"X " + FloatText(pad.left.x) + L"   Y " + FloatText(pad.left.y), 1150, 718, 310, 40, m_mono.Get(), kWhite);
    Text(L"X " + FloatText(pad.right.x) + L"   Y " + FloatText(pad.right.y), 1500, 718, 310, 40, m_mono.Get(), kWhite);
    Text(L"Keyboard on PC: Enter = rescan, Tab = next, Shift+Tab = previous, D = details.",
         1150, 810, 640, 80, m_small.Get(), kMuted);
}

void Renderer::DrawRoadmap(const UiSnapshot& snapshot) {
    Panel(80, 328, 1760, 574);
    Text(L"What must be replaced before gameplay", 116, 360, 1650, 48, m_heading.Get(), kWhite);
    const std::array<std::pair<const wchar_t*, const wchar_t*>, 4> rows{{
        {L"01  GAME LOGIC", L"Continue decompilation and remove calls into fixed original-Xbox addresses."},
        {L"02  GRAPHICS", L"Translate original Direct3D 8 / push-buffer rendering to a native UWP backend."},
        {L"03  AUDIO + INPUT", L"Replace Xbox audio and input APIs; connect the new host services to game state."},
        {L"04  DATA + MEMORY", L"Port asset formats, file I/O, save data, and 32-bit memory-layout assumptions."}
    }};
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const float y = 446.0f + static_cast<float>(i) * 106.0f;
        Text(rows[i].first, 116, y, 360, 38, m_small.Get(), kAccent);
        Text(rows[i].second, 500, y - 4, 1280, 76, m_body.Get(), kWhite);
    }
    (void)snapshot;
}

HRESULT Renderer::Render(const UiSnapshot& snapshot) {
    if (!m_swapChain || !m_d2d) return E_UNEXPECTED;
    const float clear[4] = {kBackground.r, kBackground.g, kBackground.b, 1.0f};
    m_context->OMSetRenderTargets(1, m_targetView.GetAddressOf(), nullptr);
    m_context->ClearRenderTargetView(m_targetView.Get(), clear);
    const float scale = std::min(static_cast<float>(m_width) / kDesignWidth,
                                 static_cast<float>(m_height) / kDesignHeight);
    const auto transform = D2D1::Matrix3x2F::Scale(scale, scale) *
        D2D1::Matrix3x2F::Translation((static_cast<float>(m_width) - kDesignWidth * scale) * 0.5f,
                                     (static_cast<float>(m_height) - kDesignHeight * scale) * 0.5f);
    m_d2d->BeginDraw();
    m_d2d->SetTransform(transform);
    DrawHeader(snapshot);
    switch (snapshot.page) {
        case Page::Assets: DrawAssets(snapshot); break;
        case Page::Input: DrawInput(snapshot); break;
        case Page::Roadmap: DrawRoadmap(snapshot); break;
        default: DrawOverview(snapshot); break;
    }
    const HRESULT drawResult = m_d2d->EndDraw();
    if (drawResult == D2DERR_RECREATE_TARGET) return DXGI_ERROR_DEVICE_RESET;
    CheckHr(drawResult);
    const HRESULT present = m_swapChain->Present(1, 0);
    if (present == DXGI_ERROR_DEVICE_REMOVED || present == DXGI_ERROR_DEVICE_RESET) return present;
    CheckHr(present);
    return present;
}
