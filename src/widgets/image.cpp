#include "crui/widgets/image.h"

#include <utility>

namespace crui {

Image::Image(std::string path, ImageFit fit)
    : path_(std::move(path)), fit_(fit) {
    setPreferredSize({220.0f, 140.0f});
}

void Image::setPath(std::string path) {
    if (path_ == path) {
        return;
    }
    path_ = std::move(path);
    invalidate();
}

void Image::setFit(ImageFit fit) {
    if (fit_ == fit) {
        return;
    }
    fit_ = fit;
    invalidate();
}

void Image::onPaint(Painter& painter) {
    if (path_.empty()) {
        return;
    }
    painter.drawImage(path_, {0.0f, 0.0f, width(), height()}, fit_);
}

}  // namespace crui
