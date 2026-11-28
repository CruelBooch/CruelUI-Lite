#pragma once

#include <string>
#include <string_view>

namespace crui {

std::wstring utf8ToWide(std::string_view text);
std::string wideToUtf8(std::wstring_view text);

}  // namespace crui
