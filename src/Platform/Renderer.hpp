#pragma once

#include "Core/PortModel.hpp"
#include "Platform/WinRT.hpp"
#include <d3d11.h>
#include <dxgi1_3.h>
#include <d2d1_1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <string>

namespace jsrf::port {

inline void CheckHr(HRESULT hr) {
    if (FAILED(hr)) throw ref new Platform::COMException(hr);
}

class Renderer {
public:
    void Initialize(Windows::UI::Core::CoreWindow^ window, unsigned width, unsigned height);
    void Resize(unsigned width, unsigned height);
    HRESULT Render(const UiSnapshot& snapshot);
    void Trim();
    void Release();
private:
    template <typename T> using ComPtr = Microsoft::WRL::ComPtr<T>;
    void CreateDeviceResources();
    void CreateSizeResources();
    void ReleaseSizeResources();
    void Panel(float x, float y, float width, float height);
    void Text(const std::wstring& text, float x, float y, float width, float height,
              IDWriteTextFormat* format, const D2D1_COLOR_F& color);
    void DrawHeader(const UiSnapshot& snapshot);
    void DrawOverview(const UiSnapshot& snapshot);
    void DrawAssets(const UiSnapshot& snapshot);
    void DrawInput(const UiSnapshot& snapshot);
    void DrawRoadmap(const UiSnapshot& snapshot);
    void DrawStick(float centerX, float centerY, const Stick& stick);

    ComPtr<ID3D11Device> m_device;
    ComPtr<ID3D11DeviceContext> m_context;
    ComPtr<IDXGISwapChain1> m_swapChain;
    ComPtr<ID3D11RenderTargetView> m_targetView;
    ComPtr<ID3D11Texture2D> m_backBuffer;
    ComPtr<ID2D1Factory1> m_d2dFactory;
    ComPtr<ID2D1Device> m_d2dDevice;
    ComPtr<ID2D1DeviceContext> m_d2d;
    ComPtr<ID2D1Bitmap1> m_d2dTarget;
    ComPtr<ID2D1SolidColorBrush> m_ink;
    ComPtr<IDWriteFactory> m_writeFactory;
    ComPtr<IDWriteTextFormat> m_title;
    ComPtr<IDWriteTextFormat> m_heading;
    ComPtr<IDWriteTextFormat> m_body;
    ComPtr<IDWriteTextFormat> m_small;
    ComPtr<IDWriteTextFormat> m_mono;
    unsigned m_width = 1920;
    unsigned m_height = 1080;
};

} // namespace jsrf::port
