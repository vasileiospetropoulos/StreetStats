#include "logging/Logger.h"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <utility>

namespace StreetStats {

Logger::Logger(std::wstring filePath)
    : filePath_(std::move(filePath)) {}

bool Logger::Write(const std::string_view message) const noexcept {
    const HANDLE file = CreateFileW(
        filePath_.c_str(),
        FILE_APPEND_DATA,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr,
        OPEN_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }

    SYSTEMTIME time{};
    GetLocalTime(&time);

    char line[1024]{};
    const int prefixLength = sprintf_s(
        line,
        sizeof(line),
        "%04u-%02u-%02u %02u:%02u:%02u.%03u ",
        static_cast<unsigned int>(time.wYear),
        static_cast<unsigned int>(time.wMonth),
        static_cast<unsigned int>(time.wDay),
        static_cast<unsigned int>(time.wHour),
        static_cast<unsigned int>(time.wMinute),
        static_cast<unsigned int>(time.wSecond),
        static_cast<unsigned int>(time.wMilliseconds));
    if (prefixLength < 0) {
        CloseHandle(file);
        return false;
    }

    const size_t availableLength = sizeof(line) - static_cast<size_t>(prefixLength) - 3;
    const size_t messageLength = (message.size() < availableLength)
        ? message.size()
        : availableLength;
    if (messageLength != 0) {
        std::memcpy(line + prefixLength, message.data(), messageLength);
    }
    line[prefixLength + messageLength] = '\r';
    line[prefixLength + messageLength + 1] = '\n';

    DWORD written = 0;
    const BOOL succeeded = WriteFile(
        file,
        line,
        static_cast<DWORD>(prefixLength + messageLength + 2),
        &written,
        nullptr);
    CloseHandle(file);
    return succeeded != 0 && written == static_cast<DWORD>(prefixLength + messageLength + 2);
}

} // namespace StreetStats
