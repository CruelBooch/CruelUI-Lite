#pragma once

#include <string>
#include <utility>

#include "crui/painter.h"
#include "crui/widget.h"

namespace crui {

class Image final : public Widget {
public:
    explicit Image(std::string path = {}, ImageFit fit = ImageFit::Contain);

    void setPath(std::string path);
    const std::string& path() const { return path_; }

    void setFit(ImageFit fit);
    ImageFit fit() const { return fit_; }

    void onPaint(Painter& painter) override;

private:
    std::string path_;
    ImageFit fit_ = ImageFit::Contain;
};

}  // namespace crui
