#include "crui/layout.h"

#include <algorithm>
#include <utility>
#include <vector>

#include "crui/widget.h"

namespace crui {

GridLayout::GridLayout(int columns, float spacing, Insets margin)
    : columns_(std::max(1, columns)),
      spacing_(std::max(0.0f, spacing)),
      margin_(margin) {}

void GridLayout::add(Widget& widget,
                     int row,
                     int column,
                     int rowSpan,
                     int columnSpan) {
    row = std::max(0, row);
    column = std::max(0, column);
    columns_ = std::max(columns_, column + 1);

    const Item item{&widget,
                    row,
                    column,
                    std::max(1, rowSpan),
                    std::max(1, columnSpan)};
    for (Item& existing : items_) {
        if (existing.widget == &widget) {
            existing = item;
            if (host_ != nullptr) {
                host_->relayout();
            }
            return;
        }
    }
    items_.push_back(item);
    if (host_ != nullptr) {
        host_->relayout();
    }
}

void GridLayout::remove(Widget& widget) {
    items_.erase(std::remove_if(items_.begin(),
                                items_.end(),
                                [&widget](const Item& item) {
                                    return item.widget == &widget;
                                }),
                 items_.end());
    if (host_ != nullptr) {
        host_->relayout();
    }
}

void GridLayout::clear() {
    items_.clear();
    if (host_ != nullptr) {
        host_->invalidateSizeHint();
        host_->relayout();
    }
}

void GridLayout::setColumns(int columns) {
    columns_ = std::max(1, columns);
    if (host_ != nullptr) {
        host_->invalidateSizeHint();
        host_->relayout();
    }
}

void GridLayout::setColumnStretch(std::vector<float> stretch) {
    columnStretch_ = std::move(stretch);
    for (float& value : columnStretch_) {
        value = std::max(0.0f, value);
    }
    if (host_ != nullptr) {
        host_->invalidateSizeHint();
        host_->relayout();
    }
}

void GridLayout::setSpacing(float spacing) {
    spacing_ = std::max(0.0f, spacing);
    if (host_ != nullptr) {
        host_->invalidateSizeHint();
        host_->relayout();
    }
}

void GridLayout::setMargin(Insets margin) {
    margin_ = margin;
    if (host_ != nullptr) {
        host_->invalidateSizeHint();
        host_->relayout();
    }
}

void GridLayout::apply(Widget& parent, const Rect& content) {
    host_ = &parent;
    const Rect inner = content.inset(margin_);
    if (items_.empty()) {
        return;
    }

    int rowCount = 0;
    int columnCount = columns_;
    for (const Item& item : items_) {
        if (item.widget == nullptr || item.widget->parent() != &parent ||
            !item.widget->visible()) {
            continue;
        }
        rowCount = std::max(rowCount, item.row + item.rowSpan);
        columnCount = std::max(columnCount, item.column + item.columnSpan);
    }
    if (rowCount == 0) {
        return;
    }

    const float totalColumnSpacing =
        spacing_ * static_cast<float>(std::max(0, columnCount - 1));
    std::vector<float> columnWidths(static_cast<std::size_t>(columnCount), 0.0f);
    float totalWeight = 0.0f;
    for (int column = 0; column < columnCount; ++column) {
        const float weight = column < static_cast<int>(columnStretch_.size())
                                 ? columnStretch_[static_cast<std::size_t>(column)]
                                 : 1.0f;
        totalWeight += weight;
    }
    const float availableWidth = std::max(0.0f, inner.width - totalColumnSpacing);
    for (int column = 0; column < columnCount; ++column) {
        const float weight = column < static_cast<int>(columnStretch_.size())
                                 ? columnStretch_[static_cast<std::size_t>(column)]
                                 : 1.0f;
        columnWidths[static_cast<std::size_t>(column)] =
            totalWeight > 0.0f ? availableWidth * weight / totalWeight : 0.0f;
    }

    std::vector<float> rowHeights(static_cast<std::size_t>(rowCount), 0.0f);
    for (const Item& item : items_) {
        if (item.widget == nullptr || item.widget->parent() != &parent ||
            !item.widget->visible() || item.rowSpan != 1) {
            continue;
        }
        const auto row = static_cast<std::size_t>(item.row);
        rowHeights[row] =
            std::max(rowHeights[row], item.widget->sizeHint().height);
    }

    // Spans larger than one row get any remaining height they need from their
    // last row, which keeps ordinary single-row forms compact.
    for (const Item& item : items_) {
        if (item.widget == nullptr || item.widget->parent() != &parent ||
            !item.widget->visible() || item.rowSpan <= 1) {
            continue;
        }
        float current = spacing_ * static_cast<float>(item.rowSpan - 1);
        for (int row = item.row; row < item.row + item.rowSpan; ++row) {
            current += rowHeights[static_cast<std::size_t>(row)];
        }
        const float needed = item.widget->sizeHint().height;
        if (needed > current) {
            rowHeights[static_cast<std::size_t>(item.row + item.rowSpan - 1)] +=
                needed - current;
        }
    }

    for (const Item& item : items_) {
        Widget* widget = item.widget;
        if (widget == nullptr || widget->parent() != &parent || !widget->visible()) {
            continue;
        }

        float x = inner.x;
        for (int column = 0; column < item.column; ++column) {
            x += columnWidths[static_cast<std::size_t>(column)] + spacing_;
        }

        float y = inner.y;
        for (int row = 0; row < item.row; ++row) {
            y += rowHeights[static_cast<std::size_t>(row)] + spacing_;
        }

        float width = spacing_ * static_cast<float>(item.columnSpan - 1);
        for (int column = item.column; column < item.column + item.columnSpan; ++column) {
            width += columnWidths[static_cast<std::size_t>(column)];
        }
        float height = spacing_ * static_cast<float>(item.rowSpan - 1);
        for (int row = item.row; row < item.row + item.rowSpan; ++row) {
            height += rowHeights[static_cast<std::size_t>(row)];
        }

        widget->setBounds(x, y, std::max(0.0f, width), std::max(0.0f, height));
    }
}

Size GridLayout::measure(const Widget& parent) const {
    int rowCount = 0;
    int columnCount = columns_;
    for (const Item& item : items_) {
        if (item.widget == nullptr || item.widget->parent() != &parent ||
            !item.widget->visible()) {
            continue;
        }
        rowCount = std::max(rowCount, item.row + item.rowSpan);
        columnCount = std::max(columnCount, item.column + item.columnSpan);
    }
    if (rowCount == 0) {
        return {margin_.horizontal(), margin_.vertical()};
    }

    std::vector<float> columnWidths(static_cast<std::size_t>(columnCount), 0.0f);
    std::vector<float> rowHeights(static_cast<std::size_t>(rowCount), 0.0f);
    for (const Item& item : items_) {
        if (item.widget == nullptr || item.widget->parent() != &parent ||
            !item.widget->visible()) {
            continue;
        }
        const Size hint = item.widget->sizeHint();
        const float share = hint.width / static_cast<float>(item.columnSpan);
        for (int column = item.column; column < item.column + item.columnSpan; ++column) {
            columnWidths[static_cast<std::size_t>(column)] =
                std::max(columnWidths[static_cast<std::size_t>(column)], share);
        }
        if (item.rowSpan == 1) {
            rowHeights[static_cast<std::size_t>(item.row)] =
                std::max(rowHeights[static_cast<std::size_t>(item.row)], hint.height);
        }
    }

    for (const Item& item : items_) {
        if (item.widget == nullptr || item.widget->parent() != &parent ||
            !item.widget->visible() || item.rowSpan <= 1) {
            continue;
        }
        float current = spacing_ * static_cast<float>(item.rowSpan - 1);
        for (int row = item.row; row < item.row + item.rowSpan; ++row) {
            current += rowHeights[static_cast<std::size_t>(row)];
        }
        const float needed = item.widget->sizeHint().height;
        if (needed > current) {
            rowHeights[static_cast<std::size_t>(item.row + item.rowSpan - 1)] +=
                needed - current;
        }
    }

    float width = margin_.horizontal();
    float height = margin_.vertical();
    for (float columnWidth : columnWidths) {
        width += columnWidth;
    }
    for (float rowHeight : rowHeights) {
        height += rowHeight;
    }
    width += spacing_ * static_cast<float>(std::max(0, columnCount - 1));
    height += spacing_ * static_cast<float>(std::max(0, rowCount - 1));
    return {width, height};
}

void GridLayout::onChildRemoved(Widget& child) {
    remove(child);
}

}  // namespace crui
