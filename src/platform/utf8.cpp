#include "platform/utf8.h"

#include <windows.h>

#include <algorithm>
#include <climits>

namespace crui {

std::wstring utf8ToWide(std::string_view text) {
    if (text.empty()) {
        return {};
    }
    const int size = static_cast<int>(std::min<std::size_t>(text.size(), INT_MAX));
    int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), size, nullptr, 0);
    if (length <= 0) {
        length = MultiByteToWideChar(CP_UTF8, 0, text.data(), size, nullptr, 0);
    }
    if (length <= 0) {
        return {};
    }
    std::wstring result(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), size, result.data(), length);
    return result;
}

std::string wideToUtf8(std::wstring_view text) {
    if (text.empty()) {
        return {};
    }
    const int size = static_cast<int>(std::min<std::size_t>(text.size(), INT_MAX));
    int length = WideCharToMultiByte(CP_UTF8,
                                     WC_ERR_INVALID_CHARS,
                                     text.data(),
                                     size,
                                     nullptr,
                                     0,
                                     nullptr,
                                     nullptr);
    if (length <= 0) {
        length = WideCharToMultiByte(CP_UTF8,
                                     0,
                                     text.data(),
                                     size,
                                     nullptr,
                                     0,
                                     nullptr,
                                     nullptr);
    }
    if (length <= 0) {
        return {};
    }
    std::string result(static_cast<std::size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), size, result.data(), length, nullptr, nullptr);
    return result;
}

}  // namespace crui
