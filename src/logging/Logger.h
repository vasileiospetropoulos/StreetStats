#pragma once

#include <string>
#include <string_view>

namespace StreetStats {

class Logger {
public:
    explicit Logger(std::wstring filePath);
    [[nodiscard]] bool Write(std::string_view message) const noexcept;

private:
    std::wstring filePath_;
};

} // namespace StreetStats
