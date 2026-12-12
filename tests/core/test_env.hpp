#pragma once

#include <cstdlib>

namespace resintinker::test {

// True on CI runners (GitHub Actions sets CI): speed budgets are checked locally only. MSVC deprecates
// std::getenv (C4996, an error with warnings as errors), so it uses getenv_s.
[[maybe_unused]] inline bool onCi()
{
#ifdef _MSC_VER
    std::size_t size = 0;
    return getenv_s(&size, nullptr, 0, "CI") == 0 && size > 0;
#else
    return std::getenv("CI") != nullptr;
#endif
}

} // namespace resintinker::test
