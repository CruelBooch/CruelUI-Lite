#pragma once

#include <algorithm>
#include <functional>
#include <utility>
#include <vector>

namespace crui {

// A deliberately small signal. Connections are identified by an integer so
// owners can disconnect long-lived callbacks; the signal does not observe the
// lifetime of captured objects.
template <typename... Args>
class Signal {
public:
    using Slot = std::function<void(Args...)>;

    int connect(Slot slot) {
        const int id = nextId_++;
        slots_.emplace_back(id, std::move(slot));
        return id;
    }

    void disconnect(int id) {
        slots_.erase(std::remove_if(slots_.begin(),
                                    slots_.end(),
                                    [id](const auto& item) { return item.first == id; }),
                     slots_.end());
    }

    void clear() { slots_.clear(); }
    bool empty() const { return slots_.empty(); }

    void emit(Args... args) const {
        // Copy so a slot may safely disconnect itself (or others) during emit.
        const auto snapshot = slots_;
        for (const auto& item : snapshot) {
            if (item.second) {
                item.second(args...);
            }
        }
    }

    void operator()(Args... args) const { emit(args...); }

private:
    std::vector<std::pair<int, Slot>> slots_;
    int nextId_ = 1;
};

}  // namespace crui
