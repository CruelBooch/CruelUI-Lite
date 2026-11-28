#pragma once

#include <windows.h>

#include <d2d1.h>
#include <d3d11.h>
#include <dcomp.h>
#include <dwrite.h>
#include <dxgi1_2.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "crui/painter.h"

namespace crui {

class D2DPainter final : public Painter {
public:
    D2DPainter();
    ~D2DPainter() override;

    bool attach(HWND hwnd, UINT pixelWidth, UINT pixelHeight, float dpi);
    void setTransparentBackground(bool transparent);
    void detach();
    bool resize(UINT pixelWidth, UINT pixelHeight, float dpi);
    bool beginFrame(const Color& clearColor);
    // When dirty is non-null, the frame keeps the buffer outside that DIP
    // rectangle intact and clips subsequent drawing to it.
    bool beginFrame(const Color& clearColor, const Rect* dirty);
    bool endFrame();
    void discardDeviceResources();
    bool ready() const { return target_ != nullptr; }

    void save() override;
    void restore() override;
    void translate(float dx, float dy) override;
    bool clipRect(const Rect& rect) override;

    void fillRect(const Rect& rect, const Color& color) override;
    void fillRoundRect(const Rect& rect, float radius, const Color& color) override;
    void strokeRoundRect(const Rect& rect,
                         float radius,
                         const Color& color,
                         float width) override;
    void fillCircle(const Point& center, float radius, const Color& color) override;
    void strokeCircle(const Point& center,
                      float radius,
                      const Color& color,
                      float width) override;
    void drawLine(const Point& from,
                  const Point& to,
                  const Color& color,
                  float width) override;
    void fillLinearGradient(
        const Rect& rect,
        const std::vector<std::pair<float, Color>>& stops,
        bool horizontal) override;

    void drawText(std::string_view text, const Rect& box, const TextStyle& style) override;
    Size measureText(std::string_view text, const Font& font) override;
    void drawIcon(std::uintptr_t nativeIcon, const Rect& rect) override;
    void drawImage(std::string_view path, const Rect& rect) override;
    void drawImage(std::string_view path, const Rect& rect, ImageFit fit) override;
    void setThemeColorMapping(bool enabled) override;
    bool captureThemeSnapshot() override;
    bool hasThemeSnapshot() const override { return themeSnapshot_ != nullptr; }
    void drawThemeSnapshotOutsideCircle(Point center, float radius) override;

private:
    struct State {
        float translateX = 0.0f;
        float translateY = 0.0f;
        Rect clip;
        std::size_t clipDepth = 0;
    };

    struct FormatKey {
        std::string family;
        float size = 14.0f;
        int weight = 400;
        bool italic = false;
        int align = 0;
        int valign = 0;
        bool wrap = false;

        bool operator<(const FormatKey& other) const;
    };

    bool ensureFactories();
    bool ensureTarget();
    bool ensureCompositionTarget();
    bool ensureHwndTarget();
    bool createCompositionTargetBitmap();
    void copyThemeSnapshot();
    ID2D1Bitmap* imageBitmap(std::string_view path);
    void resetFrameState();
    void setTransform();
    void setBrush(const Color& color);
    IDWriteTextFormat* textFormat(const TextStyle& style);
    static D2D1_RECT_F toRect(const Rect& rect);
    D2D1_COLOR_F toColor(const Color& color) const;

    Microsoft::WRL::ComPtr<ID2D1Factory> d2dFactory_;
    Microsoft::WRL::ComPtr<IDWriteFactory> dwriteFactory_;
    Microsoft::WRL::ComPtr<IWICImagingFactory> wicFactory_;
    Microsoft::WRL::ComPtr<ID2D1RenderTarget> target_;
    Microsoft::WRL::ComPtr<ID2D1HwndRenderTarget> hwndTarget_;
    Microsoft::WRL::ComPtr<ID2D1Device> d2dDevice_;
    Microsoft::WRL::ComPtr<ID2D1DeviceContext> deviceContext_;
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> targetBitmap_;
    Microsoft::WRL::ComPtr<ID3D11Device> d3dDevice_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> d3dContext_;
    Microsoft::WRL::ComPtr<IDXGISwapChain1> swapChain_;
    Microsoft::WRL::ComPtr<IDCompositionDevice> compositionDevice_;
    Microsoft::WRL::ComPtr<IDCompositionTarget> compositionTarget_;
    Microsoft::WRL::ComPtr<IDCompositionVisual> compositionVisual_;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_;
    Microsoft::WRL::ComPtr<ID2D1Bitmap> themeSnapshot_;
    std::map<FormatKey, Microsoft::WRL::ComPtr<IDWriteTextFormat>> textFormats_;
    std::map<std::uintptr_t, Microsoft::WRL::ComPtr<ID2D1Bitmap>> iconCache_;
    std::map<std::string, Microsoft::WRL::ComPtr<ID2D1Bitmap>> imageCache_;

    HWND hwnd_ = nullptr;
    float dpi_ = 96.0f;
    bool themeColorMapping_ = true;
    bool themeSnapshotPending_ = false;
    UINT pixelWidth_ = 0;
    UINT pixelHeight_ = 0;
    bool transparentBackground_ = false;
    bool composition_ = false;

    float translateX_ = 0.0f;
    float translateY_ = 0.0f;
    Rect clip_;
    std::vector<State> states_;
    std::vector<Rect> clipStack_;
    bool inFrame_ = false;
    bool hasFrame_ = false;
};

}  // namespace crui
