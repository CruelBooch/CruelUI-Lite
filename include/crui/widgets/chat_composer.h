#pragma once

#include <string>
#include <vector>

#include "crui/signal.h"
#include "crui/widgets/button.h"
#include "crui/widgets/combo_box.h"
#include "crui/widgets/panel.h"
#include "crui/widgets/text_input.h"

namespace crui {

// A composed chat input: multiline editor, attach button, permission and
// model selectors, and a circular send button.
class ChatComposer final : public Panel {
public:
    ChatComposer();

    Signal<std::string> submitted;
    Signal<> attachClicked;

    void setPlaceholder(std::string text);
    void setPermissions(std::vector<std::string> items, int current = 0);
    void setModels(std::vector<std::string> items, int current = 0);

    TextEdit* editor() const { return editor_; }
    ComboBox* permission() const { return permission_; }
    ComboBox* model() const { return model_; }
    Button* attachButton() const { return attach_; }
    Button* sendButton() const { return send_; }

    std::string text() const;
    void clear();

private:
    void submit();

    TextEdit* editor_ = nullptr;
    ComboBox* permission_ = nullptr;
    ComboBox* model_ = nullptr;
    Button* attach_ = nullptr;
    Button* send_ = nullptr;
};

}  // namespace crui
