#include "render/d2d_painter.h"

#include <d2d1_1.h>

#include <objbase.h>

#include <algorithm>
#include <cmath>
#include <iterator>

#include "crui/theme.h"
#include "platform/utf8.h"

namespace crui {

namespace {

DWRITE_FONT_WEIGHT toWeight(int weight) {
    return static_cast<DWRITE_FONT_WEIGHT>(std::clamp(weight, 1, 999));
}

DWRITE_TEXT_ALIGNMENT toTextAlignment(TextAlign align) {
    switch (align) {
        case TextAlign::Center:
            return DWRITE_TEXT_ALIGNMENT_CENTER;
        case TextAlign::Right:
            return DWRITE_TEXT_ALIGNMENT_TRAILING;
        case TextAlign::Left:
        default:
            return DWRITE_TEXT_ALIGNMENT_LEADING;
    }
}

DWRITE_PARAGRAPH_ALIGNMENT toParagraphAlignment(TextVAlign align) {
    switch (align) {
        case TextVAlign::Top:
            return DWRITE_PARAGRAPH_ALIGNMENT_NEAR;
        case TextVAlign::Bottom:
            return DWRITE_PARAGRAPH_ALIGNMENT_FAR;
        case TextVAlign::Middle:
        default:
            return DWRITE_PARAGRAPH_ALIGNMENT_CENTER;
    }
}

}  // namespace

bool D2DPainter::FormatKey::operator<(const FormatKey& other) const {
    if (family != other.family) {
        return family < other.family;
    }
    if (size != other.size) {
        return size < other.size;
    }
    if (weight != other.weight) {
        return weight < other.weight;
    }
    if (italic != other.italic) {
        return italic < other.italic;
    }
    if (align != other.align) {
        return align < other.align;
    }
    if (valign != other.valign) {
        return valign < other.valign;
    }
    return wrap < other.wrap;
}

D2DPainter::D2DPainter() = default;
D2DPainter::~D2DPainter() = default;

bool D2DPainter::ensureFactories() {
    if (!d2dFactory_) {
        ID2D1Factory* factory = nullptr;
        if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &factory))) {
            return false;
        }
        d2dFactory_.Attach(factory);
    }

    if (!dwriteFactory_) {
        IDWriteFactory* factory = nullptr;
        const HRESULT hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,
                                               __uuidof(IDWriteFactory),
                                               reinterpret_cast<IUnknown**>(&factory));
        if (FAILED(hr)) {
            return false;
        }
        dwriteFactory_.Attach(factory);
    }

    if (!wicFactory_) {
        IWICImagingFactory* factory = nullptr;
        const HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory,
                                            nullptr,
                                            CLSCTX_INPROC_SERVER,
                                            __uuidof(IWICImagingFactory),
                                            reinterpret_cast<void**>(&factory));
        if (FAILED(hr)) {
            return false;
        }
        wicFactory_.Attach(factory);
    }

    return d2dFactory_ != nullptr && dwriteFactory_ != nullptr &&
           wicFactory_ != nullptr;
}

bool D2DPainter::createCompositionTargetBitmap() {
    if (!deviceContext_ || !swapChain_) {
        return false;
    }
    Microsoft::WRL::ComPtr<IDXGISurface> surface;
    if (FAILED(swapChain_->GetBuffer(0, IID_PPV_ARGS(surface.ReleaseAndGetAddressOf())))) {
        return false;
    }

    D2D1_BITMAP_PROPERTIES1 properties{};
    properties.pixelFormat =
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
    properties.dpiX = dpi_;
    properties.dpiY = dpi_;
    properties.bitmapOptions =
        D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW;

    if (FAILED(deviceContext_->CreateBitmapFromDxgiSurface(
            surface.Get(),
            &properties,
            targetBitmap_.ReleaseAndGetAddressOf()))) {
        targetBitmap_.Reset();
        return false;
    }
    deviceContext_->SetTarget(targetBitmap_.Get());
    deviceContext_->SetDpi(dpi_, dpi_);
    return true;
}

bool D2DPainter::ensureCompositionTarget() {
    const D3D_FEATURE_LEVEL levels[] = {
        D3D_FEATURE_LEVEL_11_1,
        D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_1,
        D3D_FEATURE_LEVEL_10_0,
    };
    D3D_FEATURE_LEVEL selected = D3D_FEATURE_LEVEL_11_0;
    HRESULT hr = D3D11CreateDevice(nullptr,
                                   D3D_DRIVER_TYPE_HARDWARE,
                                   nullptr,
                                   D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                                   levels,
                                   static_cast<UINT>(std::size(levels)),
                                   D3D11_SDK_VERSION,
                                   d3dDevice_.ReleaseAndGetAddressOf(),
                                   &selected,
                                   d3dContext_.ReleaseAndGetAddressOf());
    if (FAILED(hr)) {
        hr = D3D11CreateDevice(nullptr,
                               D3D_DRIVER_TYPE_WARP,
                               nullptr,
                               D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                               levels,
                               static_cast<UINT>(std::size(levels)),
                               D3D11_SDK_VERSION,
                               d3dDevice_.ReleaseAndGetAddressOf(),
                               &selected,
                               d3dContext_.ReleaseAndGetAddressOf());
    }
    if (FAILED(hr)) {
        return false;
    }

    Microsoft::WRL::ComPtr<IDXGIDevice> dxgiDevice;
    if (FAILED(d3dDevice_.As(&dxgiDevice))) {
        return false;
    }
    if (FAILED(D2D1CreateDevice(dxgiDevice.Get(),
                                nullptr,
                                d2dDevice_.ReleaseAndGetAddressOf()))) {
        return false;
    }
    if (FAILED(d2dDevice_->CreateDeviceContext(
            D2D1_DEVICE_CONTEXT_OPTIONS_NONE,
            deviceContext_.ReleaseAndGetAddressOf()))) {
        return false;
    }

    Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
    if (FAILED(dxgiDevice->GetAdapter(adapter.ReleaseAndGetAddressOf()))) {
        return false;
    }
    Microsoft::WRL::ComPtr<IDXGIFactory2> dxgiFactory;
    if (FAILED(adapter->GetParent(IID_PPV_ARGS(dxgiFactory.ReleaseAndGetAddressOf())))) {
        return false;
    }

    DXGI_SWAP_CHAIN_DESC1 description{};
    description.Width = pixelWidth_;
    description.Height = pixelHeight_;
    description.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    description.SampleDesc.Count = 1;
    description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    description.BufferCount = 2;
    description.Scaling = DXGI_SCALING_STRETCH;
    description.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    description.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
    if (FAILED(dxgiFactory->CreateSwapChainForComposition(
            d3dDevice_.Get(),
            &description,
            nullptr,
            swapChain_.ReleaseAndGetAddressOf()))) {
        return false;
    }

    if (FAILED(DCompositionCreateDevice(
            dxgiDevice.Get(),
            IID_PPV_ARGS(compositionDevice_.ReleaseAndGetAddressOf())))) {
        return false;
    }
    if (FAILED(compositionDevice_->CreateTargetForHwnd(
            hwnd_,
            TRUE,
            compositionTarget_.ReleaseAndGetAddressOf()))) {
        return false;
    }
    if (FAILED(compositionDevice_->CreateVisual(
            compositionVisual_.ReleaseAndGetAddressOf()))) {
        return false;
    }
    compositionVisual_->SetContent(swapChain_.Get());
    compositionTarget_->SetRoot(compositionVisual_.Get());
    if (FAILED(compositionDevice_->Commit())) {
        return false;
    }

    if (!createCompositionTargetBitmap()) {
        return false;
    }
    if (FAILED(deviceContext_.As(&target_))) {
        return false;
    }
    if (FAILED(target_->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f),
                                              brush_.ReleaseAndGetAddressOf()))) {
        return false;
    }
    composition_ = true;
    return true;
}

bool D2DPainter::ensureHwndTarget() {
    const D2D1_RENDER_TARGET_PROPERTIES properties = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
        dpi_,
        dpi_,
        D2D1_RENDER_TARGET_USAGE_NONE,
        D2D1_FEATURE_LEVEL_DEFAULT);

    const D2D1_HWND_RENDER_TARGET_PROPERTIES hwndProperties =
        D2D1::HwndRenderTargetProperties(hwnd_,
                                         D2D1::SizeU(pixelWidth_, pixelHeight_),
                                         D2D1_PRESENT_OPTIONS_NONE);

    if (FAILED(d2dFactory_->CreateHwndRenderTarget(
            properties, hwndProperties, hwndTarget_.ReleaseAndGetAddressOf()))) {
        hwndTarget_.Reset();
        return false;
    }
    if (FAILED(hwndTarget_.As(&target_))) {
        return false;
    }
    target_->SetDpi(dpi_, dpi_);
    if (FAILED(target_->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f),
                                              brush_.ReleaseAndGetAddressOf()))) {
        target_.Reset();
        hwndTarget_.Reset();
        brush_.Reset();
        return false;
    }
    return true;
}

bool D2DPainter::ensureTarget() {
    if (target_) {
        return true;
    }
    if (!ensureFactories() || hwnd_ == nullptr || pixelWidth_ == 0 || pixelHeight_ == 0) {
        return false;
    }

    // Composition is the primary target: it gives the window a real alpha
    // channel so the DWM backdrop can show through transparent pixels.
    if (ensureCompositionTarget()) {
        return true;
    }
    // Fallback for hosts without WS_EX_NOREDIRECTIONBITMAP composition.
    return ensureHwndTarget();
}

bool D2DPainter::attach(HWND hwnd, UINT pixelWidth, UINT pixelHeight, float dpi) {
    if (hwnd == nullptr || pixelWidth == 0 || pixelHeight == 0) {
        detach();
        return false;
    }

    if (hwnd_ == hwnd && target_) {
        return resize(pixelWidth, pixelHeight, dpi);
    }

    hwnd_ = hwnd;
    pixelWidth_ = pixelWidth;
    pixelHeight_ = pixelHeight;
    dpi_ = dpi > 0.0f ? dpi : 96.0f;
    discardDeviceResources();
    return ensureTarget();
}

void D2DPainter::detach() {
    discardDeviceResources();
    hwnd_ = nullptr;
    pixelWidth_ = 0;
    pixelHeight_ = 0;
}

void D2DPainter::setTransparentBackground(bool transparent) {
    transparentBackground_ = transparent;
}

bool D2DPainter::resize(UINT pixelWidth, UINT pixelHeight, float dpi) {
    if (pixelWidth == 0 || pixelHeight == 0) {
        return false;
    }

    pixelWidth_ = pixelWidth;
    pixelHeight_ = pixelHeight;
    dpi_ = dpi > 0.0f ? dpi : 96.0f;

    if (!target_) {
        return ensureTarget();
    }

    if (composition_) {
        deviceContext_->SetTarget(nullptr);
        targetBitmap_.Reset();
        if (FAILED(swapChain_->ResizeBuffers(
                0, pixelWidth_, pixelHeight_, DXGI_FORMAT_UNKNOWN, 0))) {
            discardDeviceResources();
            return ensureTarget();
        }
        if (!createCompositionTargetBitmap()) {
            discardDeviceResources();
            return ensureTarget();
        }
        target_->SetDpi(dpi_, dpi_);
        return true;
    }

    if (hwndTarget_ &&
        FAILED(hwndTarget_->Resize(D2D1::SizeU(pixelWidth_, pixelHeight_)))) {
        discardDeviceResources();
        return ensureTarget();
    }
    target_->SetDpi(dpi_, dpi_);
    return true;
}

void D2DPainter::discardDeviceResources() {
    inFrame_ = false;
    composition_ = false;
    brush_.Reset();
    themeSnapshotPending_ = false;
    themeSnapshot_.Reset();
    iconCache_.clear();
    imageCache_.clear();
    target_.Reset();
    targetBitmap_.Reset();
    compositionVisual_.Reset();
    compositionTarget_.Reset();
    compositionDevice_.Reset();
    swapChain_.Reset();
    d3dContext_.Reset();
    d3dDevice_.Reset();
    deviceContext_.Reset();
    d2dDevice_.Reset();
    hwndTarget_.Reset();
    resetFrameState();
}

void D2DPainter::resetFrameState() {
    translateX_ = 0.0f;
    translateY_ = 0.0f;
    states_.clear();
    clipStack_.clear();
    clip_ = Rect{0.0f, 0.0f, 0.0f, 0.0f};
    hasFrame_ = false;
}

bool D2DPainter::beginFrame(const Color& clearColor) {
    return beginFrame(clearColor, nullptr);
}

bool D2DPainter::beginFrame(const Color& clearColor, const Rect* dirty) {
    if (!ensureTarget() || !target_) {
        return false;
    }

    target_->BeginDraw();

    dpi_ = dpi_ > 0.0f ? dpi_ : 96.0f;
    const float dipWidth = static_cast<float>(pixelWidth_) * 96.0f / dpi_;
    const float dipHeight = static_cast<float>(pixelHeight_) * 96.0f / dpi_;
    const Rect full{0.0f, 0.0f, dipWidth, dipHeight};
    const Rect clip = dirty != nullptr ? dirty->intersect(full) : full;
    const bool partial = hasFrame_ && dirty != nullptr &&
                         (clip.x > 0.0f || clip.y > 0.0f ||
                          clip.width < dipWidth || clip.height < dipHeight);

    translateX_ = 0.0f;
    translateY_ = 0.0f;
    states_.clear();
    clipStack_.clear();
    clip_ = clip;

    target_->SetDpi(dpi_, dpi_);
    setTransform();
    if (!partial) {
        target_->Clear(toColor(transparentBackground_
                                   ? Color{0.0f, 0.0f, 0.0f, 0.0f}
                                   : clearColor));
    }
    inFrame_ = true;
    return true;
}

bool D2DPainter::endFrame() {
    if (!inFrame_ || !target_) {
        return true;
    }

    const HRESULT hr = target_->EndDraw();
    inFrame_ = false;
    if (hr == D2DERR_RECREATE_TARGET) {
        hasFrame_ = false;
        discardDeviceResources();
        return false;
    }
    if (FAILED(hr)) {
        return false;
    }
    if (themeSnapshotPending_) {
        themeSnapshotPending_ = false;
        copyThemeSnapshot();
    }
    if (composition_ && swapChain_ && compositionDevice_) {
        // DwmFlush in the animation loop already paces us to the monitor.
        // Waiting on Present(1) as well would effectively halve the refresh
        // rate (two vsync waits per frame).
        if (FAILED(swapChain_->Present(0, 0))) {
            return false;
        }
        if (FAILED(compositionDevice_->Commit())) {
            return false;
        }
    }
    return true;
}

void D2DPainter::save() {
    states_.push_back(State{translateX_, translateY_, clip_, clipStack_.size()});
}

void D2DPainter::restore() {
    if (states_.empty()) {
        return;
    }

    const State state = states_.back();
    states_.pop_back();

    if (target_) {
        target_->SetTransform(D2D1::Matrix3x2F::Identity());
        while (clipStack_.size() > state.clipDepth) {
            target_->PopAxisAlignedClip();
            clipStack_.pop_back();
        }
    } else {
        while (clipStack_.size() > state.clipDepth) {
            clipStack_.pop_back();
        }
    }

    translateX_ = state.translateX;
    translateY_ = state.translateY;
    clip_ = state.clip;
    setTransform();
}

void D2DPainter::translate(float dx, float dy) {
    translateX_ += dx;
    translateY_ += dy;
    setTransform();
}

bool D2DPainter::clipRect(const Rect& rect) {
    if (!target_ || !inFrame_ || rect.empty()) {
        return false;
    }

    Rect deviceRect{rect.x + translateX_, rect.y + translateY_, rect.width, rect.height};
    deviceRect = deviceRect.intersect(clip_);
    if (deviceRect.empty()) {
        return false;
    }

    // PushAxisAlignedClip is interpreted in render-target space, but D2D
    // applies the current world transform to it. Push in identity space with
    // an already-translated rectangle so nested clips stay predictable.
    target_->SetTransform(D2D1::Matrix3x2F::Identity());
    target_->PushAxisAlignedClip(toRect(deviceRect), D2D1_ANTIALIAS_MODE_ALIASED);
    setTransform();
    clipStack_.push_back(clip_);
    clip_ = deviceRect;
    return true;
}

void D2DPainter::setTransform() {
    if (target_) {
        target_->SetTransform(D2D1::Matrix3x2F::Translation(translateX_, translateY_));
    }
}

void D2DPainter::setBrush(const Color& color) {
    if (brush_) {
        brush_->SetColor(toColor(color));
    }
}

void D2DPainter::setThemeColorMapping(bool enabled) {
    themeColorMapping_ = enabled;
}

bool D2DPainter::captureThemeSnapshot() {
    if (!target_ || !inFrame_) {
        return false;
    }
    themeSnapshot_.Reset();
    themeSnapshotPending_ = true;
    return true;
}

void D2DPainter::copyThemeSnapshot() {
    if (!target_) {
        return;
    }
    const D2D1_SIZE_U pixels = target_->GetPixelSize();
    if (pixels.width == 0 || pixels.height == 0) {
        return;
    }
    float dpiX = 96.0f;
    float dpiY = 96.0f;
    target_->GetDpi(&dpiX, &dpiY);
    D2D1_BITMAP_PROPERTIES properties =
        D2D1::BitmapProperties(target_->GetPixelFormat(), dpiX, dpiY);
    Microsoft::WRL::ComPtr<ID2D1Bitmap> snapshot;
    if (FAILED(target_->CreateBitmap(pixels, nullptr, 0, properties, &snapshot))) {
        return;
    }
    if (FAILED(snapshot->CopyFromRenderTarget(nullptr, target_.Get(), nullptr))) {
        return;
    }
    themeSnapshot_ = std::move(snapshot);
}

void D2DPainter::drawThemeSnapshotOutsideCircle(Point center, float radius) {
    if (!target_ || !inFrame_ || !themeSnapshot_ || dpi_ <= 0.0f ||
        pixelWidth_ == 0 || pixelHeight_ == 0) {
        return;
    }
    const float width = static_cast<float>(pixelWidth_) * 96.0f / dpi_;
    const float height = static_cast<float>(pixelHeight_) * 96.0f / dpi_;
    const D2D1_RECT_F dest = D2D1::RectF(0.0f, 0.0f, width, height);
    radius = std::max(0.0f, radius);

    // The layer geometric mask is not honored consistently by the
    // DirectComposition device context, so clip the stale frame in thin
    // horizontal bands. Rows fully above/below the circle are one full-width
    // blit; only the vertical span of the circle needs left/right strips.
    constexpr float kBandHeight = 2.0f;
    target_->SetTransform(D2D1::Matrix3x2F::Identity());

    auto drawBand = [&](float top, float bottom, float left, float right) {
        if (bottom <= top || right <= left) {
            return;
        }
        target_->PushAxisAlignedClip(D2D1::RectF(left, top, right, bottom),
                                     D2D1_ANTIALIAS_MODE_ALIASED);
        target_->DrawBitmap(themeSnapshot_.Get(), dest, 1.0f,
                            D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        target_->PopAxisAlignedClip();
    };

    if (radius <= 0.0f) {
        drawBand(0.0f, height, 0.0f, width);
        setTransform();
        return;
    }

    const float circleTop = std::max(0.0f, center.y - radius);
    const float circleBottom = std::min(height, center.y + radius);
    if (circleTop > 0.0f) {
        drawBand(0.0f, circleTop, 0.0f, width);
    }
    if (circleBottom < height) {
        drawBand(circleBottom, height, 0.0f, width);
    }

    for (float top = circleTop; top < circleBottom; top += kBandHeight) {
        const float bottom = std::min(circleBottom, top + kBandHeight);
        const float middle = (top + bottom) * 0.5f;
        const float dy = middle - center.y;
        const float halfWidth =
            std::sqrt(std::max(0.0f, radius * radius - dy * dy));
        drawBand(top, bottom, 0.0f, center.x - halfWidth);
        drawBand(top, bottom, center.x + halfWidth, width);
    }
    setTransform();
}

D2D1_COLOR_F D2DPainter::toColor(const Color& color) const {
    const Color mapped = themeColorMapping_ ? Theme::mapColor(color) : color;
    return D2D1::ColorF(mapped.r, mapped.g, mapped.b, mapped.a);
}

D2D1_RECT_F D2DPainter::toRect(const Rect& rect) {
    return D2D1::RectF(rect.x, rect.y, rect.right(), rect.bottom());
}

void D2DPainter::fillRect(const Rect& rect, const Color& color) {
    if (!target_ || !brush_ || !inFrame_ || rect.empty() || !color.visible()) {
        return;
    }
    setBrush(color);
    target_->FillRectangle(toRect(rect), brush_.Get());
}

void D2DPainter::fillRoundRect(const Rect& rect, float radius, const Color& color) {
    if (!target_ || !brush_ || !inFrame_ || rect.empty() || !color.visible()) {
        return;
    }
    const float clamped = std::clamp(radius, 0.0f, std::min(rect.width, rect.height) * 0.5f);
    setBrush(color);
    target_->FillRoundedRectangle(D2D1::RoundedRect(toRect(rect), clamped, clamped), brush_.Get());
}

void D2DPainter::strokeRoundRect(const Rect& rect,
                                 float radius,
                                 const Color& color,
                                 float width) {
    if (!target_ || !brush_ || !inFrame_ || rect.empty() || !color.visible() || width <= 0.0f) {
        return;
    }
    const float clamped = std::clamp(radius, 0.0f, std::min(rect.width, rect.height) * 0.5f);
    setBrush(color);
    target_->DrawRoundedRectangle(D2D1::RoundedRect(toRect(rect), clamped, clamped),
                                  brush_.Get(),
                                  width);
}

void D2DPainter::fillCircle(const Point& center, float radius, const Color& color) {
    if (!target_ || !brush_ || !inFrame_ || radius <= 0.0f || !color.visible()) {
        return;
    }
    setBrush(color);
    target_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(center.x, center.y), radius, radius),
                         brush_.Get());
}

void D2DPainter::strokeCircle(const Point& center,
                              float radius,
                              const Color& color,
                              float width) {
    if (!target_ || !brush_ || !inFrame_ || radius <= 0.0f || !color.visible() || width <= 0.0f) {
        return;
    }
    setBrush(color);
    target_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(center.x, center.y), radius, radius),
                         brush_.Get(),
                         width);
}

void D2DPainter::drawLine(const Point& from, const Point& to, const Color& color, float width) {
    if (!target_ || !brush_ || !inFrame_ || !color.visible() || width <= 0.0f) {
        return;
    }
    setBrush(color);
    target_->DrawLine(D2D1::Point2F(from.x, from.y), D2D1::Point2F(to.x, to.y), brush_.Get(), width);
}

void D2DPainter::fillLinearGradient(
    const Rect& rect,
    const std::vector<std::pair<float, Color>>& stops,
    bool horizontal) {
    if (!target_ || !inFrame_ || rect.empty() || stops.empty()) {
        return;
    }

    std::vector<std::pair<float, Color>> ordered = stops;
    std::sort(ordered.begin(), ordered.end(), [](const auto& a, const auto& b) {
        return a.first < b.first;
    });

    std::vector<D2D1_GRADIENT_STOP> d2dStops;
    d2dStops.reserve(ordered.size());
    for (const auto& stop : ordered) {
        d2dStops.push_back(
            {std::clamp(stop.first, 0.0f, 1.0f), toColor(stop.second)});
    }
    if (d2dStops.size() == 1) {
        d2dStops.push_back({1.0f, d2dStops.front().color});
    }

    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> collection;
    if (FAILED(target_->CreateGradientStopCollection(d2dStops.data(),
                                                     static_cast<UINT32>(d2dStops.size()),
                                                     D2D1_GAMMA_2_2,
                                                     D2D1_EXTEND_MODE_CLAMP,
                                                     collection.ReleaseAndGetAddressOf()))) {
        return;
    }

    const D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES properties =
        horizontal
            ? D2D1::LinearGradientBrushProperties(
                  D2D1::Point2F(rect.x, rect.y),
                  D2D1::Point2F(rect.x + rect.width, rect.y))
            : D2D1::LinearGradientBrushProperties(
                  D2D1::Point2F(rect.x, rect.y),
                  D2D1::Point2F(rect.x, rect.y + rect.height));

    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> gradient;
    if (FAILED(target_->CreateLinearGradientBrush(properties,
                                                  collection.Get(),
                                                  gradient.ReleaseAndGetAddressOf()))) {
        return;
    }

    target_->FillRectangle(toRect(rect), gradient.Get());
}

IDWriteTextFormat* D2DPainter::textFormat(const TextStyle& style) {
    if (!ensureFactories()) {
        return nullptr;
    }

    FormatKey key;
    key.family = style.font.family.empty() ? std::string("Segoe UI") : style.font.family;
    key.size = std::max(1.0f, style.font.size);
    key.weight = style.font.weight;
    key.italic = style.font.italic;
    key.align = static_cast<int>(style.align);
    key.valign = static_cast<int>(style.valign);
    key.wrap = style.wrap;

    const auto found = textFormats_.find(key);
    if (found != textFormats_.end()) {
        return found->second.Get();
    }

    const std::wstring family = utf8ToWide(key.family);
    IDWriteTextFormat* format = nullptr;
    const HRESULT hr = dwriteFactory_->CreateTextFormat(family.c_str(),
                                                        nullptr,
                                                        toWeight(key.weight),
                                                        key.italic ? DWRITE_FONT_STYLE_ITALIC
                                                                   : DWRITE_FONT_STYLE_NORMAL,
                                                        DWRITE_FONT_STRETCH_NORMAL,
                                                        key.size,
                                                        L"",
                                                        &format);
    if (FAILED(hr) || format == nullptr) {
        return nullptr;
    }

    format->SetTextAlignment(toTextAlignment(style.align));
    format->SetParagraphAlignment(toParagraphAlignment(style.valign));
    format->SetWordWrapping(style.wrap ? DWRITE_WORD_WRAPPING_WRAP
                                       : DWRITE_WORD_WRAPPING_NO_WRAP);

    Microsoft::WRL::ComPtr<IDWriteTextFormat> owned;
    owned.Attach(format);
    const auto inserted = textFormats_.emplace(key, std::move(owned));
    return inserted.first->second.Get();
}

void D2DPainter::drawText(std::string_view text, const Rect& box, const TextStyle& style) {
    if (!target_ || !brush_ || !inFrame_ || text.empty() || box.empty() ||
        !style.color.visible()) {
        return;
    }

    IDWriteTextFormat* format = textFormat(style);
    if (format == nullptr) {
        return;
    }

    const std::wstring wide = utf8ToWide(text);
    if (wide.empty()) {
        return;
    }

    Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
    const HRESULT hr = dwriteFactory_->CreateTextLayout(wide.c_str(),
                                                        static_cast<UINT32>(wide.size()),
                                                        format,
                                                        std::max(1.0f, box.width),
                                                        std::max(1.0f, box.height),
                                                        layout.ReleaseAndGetAddressOf());
    if (FAILED(hr) || !layout) {
        return;
    }

    Microsoft::WRL::ComPtr<IDWriteInlineObject> ellipsis;
    if (style.ellipsis && !style.wrap) {
        if (SUCCEEDED(dwriteFactory_->CreateEllipsisTrimmingSign(format,
                                                                 ellipsis.ReleaseAndGetAddressOf()))) {
            const DWRITE_TRIMMING trimming{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
            layout->SetTrimming(&trimming, ellipsis.Get());
        }
    }

    setBrush(style.color);
    target_->DrawTextLayout(D2D1::Point2F(box.x, box.y),
                            layout.Get(),
                            brush_.Get(),
                            D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

void D2DPainter::drawIcon(std::uintptr_t nativeIcon, const Rect& rect) {
    if (!target_ || !wicFactory_ || nativeIcon == 0 || rect.empty()) {
        return;
    }

    auto cached = iconCache_.find(nativeIcon);
    if (cached == iconCache_.end()) {
        Microsoft::WRL::ComPtr<IWICBitmap> wicBitmap;
        if (FAILED(wicFactory_->CreateBitmapFromHICON(
                reinterpret_cast<HICON>(nativeIcon),
                wicBitmap.ReleaseAndGetAddressOf()))) {
            return;
        }

        Microsoft::WRL::ComPtr<IWICFormatConverter> converter;
        if (FAILED(wicFactory_->CreateFormatConverter(
                converter.ReleaseAndGetAddressOf())) ||
            FAILED(converter->Initialize(wicBitmap.Get(),
                                         GUID_WICPixelFormat32bppPBGRA,
                                         WICBitmapDitherTypeNone,
                                         nullptr,
                                         0.0,
                                         WICBitmapPaletteTypeCustom))) {
            return;
        }

        Microsoft::WRL::ComPtr<ID2D1Bitmap> bitmap;
        if (FAILED(target_->CreateBitmapFromWicBitmap(
                converter.Get(), nullptr, bitmap.ReleaseAndGetAddressOf()))) {
            return;
        }
        cached = iconCache_.emplace(nativeIcon, std::move(bitmap)).first;
    }

    target_->DrawBitmap(cached->second.Get(),
                        toRect(rect),
                        1.0f,
                        D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
}

ID2D1Bitmap* D2DPainter::imageBitmap(std::string_view path) {
    if (!target_ || !wicFactory_ || path.empty()) {
        return nullptr;
    }

    const std::string key(path);
    auto cached = imageCache_.find(key);
    if (cached != imageCache_.end()) {
        return cached->second.Get();
    }

    const std::wstring wide = utf8ToWide(path);
    if (wide.empty()) {
        return nullptr;
    }

    Microsoft::WRL::ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(wicFactory_->CreateDecoderFromFilename(
            wide.c_str(),
            nullptr,
            GENERIC_READ,
            WICDecodeMetadataCacheOnDemand,
            decoder.ReleaseAndGetAddressOf()))) {
        return nullptr;
    }

    Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, frame.ReleaseAndGetAddressOf()))) {
        return nullptr;
    }

    Microsoft::WRL::ComPtr<IWICFormatConverter> converter;
    if (FAILED(wicFactory_->CreateFormatConverter(
            converter.ReleaseAndGetAddressOf())) ||
        FAILED(converter->Initialize(frame.Get(),
                                     GUID_WICPixelFormat32bppPBGRA,
                                     WICBitmapDitherTypeNone,
                                     nullptr,
                                     0.0,
                                     WICBitmapPaletteTypeCustom))) {
        return nullptr;
    }

    Microsoft::WRL::ComPtr<ID2D1Bitmap> bitmap;
    if (FAILED(target_->CreateBitmapFromWicBitmap(
            converter.Get(), nullptr, bitmap.ReleaseAndGetAddressOf()))) {
        return nullptr;
    }
    return imageCache_.emplace(key, std::move(bitmap)).first->second.Get();
}

void D2DPainter::drawImage(std::string_view path, const Rect& rect) {
    drawImage(path, rect, ImageFit::Stretch);
}

void D2DPainter::drawImage(std::string_view path, const Rect& rect, ImageFit fit) {
    if (!target_ || rect.empty()) {
        return;
    }
    ID2D1Bitmap* bitmap = imageBitmap(path);
    if (bitmap == nullptr) {
        return;
    }

    const D2D1_SIZE_F size = bitmap->GetSize();
    if (size.width <= 0.0f || size.height <= 0.0f) {
        return;
    }

    Rect destination = rect;
    if (fit != ImageFit::Stretch) {
        const float scaleX = rect.width / size.width;
        const float scaleY = rect.height / size.height;
        const float scale = fit == ImageFit::Contain ? std::min(scaleX, scaleY)
                                                     : std::max(scaleX, scaleY);
        const float width = size.width * scale;
        const float height = size.height * scale;
        destination = {rect.x + (rect.width - width) * 0.5f,
                       rect.y + (rect.height - height) * 0.5f,
                       width,
                       height};
    }

    if (fit == ImageFit::Cover) {
        save();
        if (!clipRect(rect)) {
            restore();
            return;
        }
        target_->DrawBitmap(bitmap,
                            toRect(destination),
                            1.0f,
                            D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        restore();
        return;
    }

    target_->DrawBitmap(bitmap,
                        toRect(destination),
                        1.0f,
                        D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
}

Size D2DPainter::measureText(std::string_view text, const Font& font) {
    if (!ensureFactories() || text.empty()) {
        return {};
    }

    TextStyle style;
    style.font = font;
    style.align = TextAlign::Left;
    style.valign = TextVAlign::Top;
    style.wrap = false;
    IDWriteTextFormat* format = textFormat(style);
    if (format == nullptr) {
        return {};
    }

    const std::wstring wide = utf8ToWide(text);
    if (wide.empty()) {
        return {};
    }

    Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
    if (FAILED(dwriteFactory_->CreateTextLayout(wide.c_str(),
                                                static_cast<UINT32>(wide.size()),
                                                format,
                                                4096.0f,
                                                4096.0f,
                                                layout.ReleaseAndGetAddressOf()))) {
        return {};
    }

    DWRITE_TEXT_METRICS metrics{};
    if (FAILED(layout->GetMetrics(&metrics))) {
        return {};
    }
    // metrics.width trims trailing whitespace (a single space measures as 0),
    // which used to make TextInput fall back to a synthetic 0.6em advance.
    // Use the full advance so repeated spaces keep the caret aligned.
    return {metrics.widthIncludingTrailingWhitespace, metrics.height};
}

}  // namespace crui
