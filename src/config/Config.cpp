#include "config/Config.h"

#include <windows.h>

#include <cerrno>
#include <cwchar>

namespace StreetStats {
namespace {

bool WriteDefaultValue(
    const wchar_t* section,
    const wchar_t* key,
    const wchar_t* value,
    const std::wstring& filePath) noexcept {
    return WritePrivateProfileStringW(section, key, value, filePath.c_str()) != 0;
}

bool ParseUnsigned(const wchar_t* text, unsigned long& value) noexcept {
    if (text == nullptr || *text == L'\0' || *text == L'-' || *text == L'+') {
        return false;
    }

    errno = 0;
    wchar_t* end = nullptr;
    const unsigned long parsed = std::wcstoul(text, &end, 0);
    if (errno == ERANGE || end == text || *end != L'\0') {
        return false;
    }

    value = parsed;
    return true;
}

bool ParseBoolean(const wchar_t* text, bool& value) noexcept {
    if (text == nullptr) {
        return false;
    }

    if (std::wcscmp(text, L"1") == 0 || _wcsicmp(text, L"true") == 0) {
        value = true;
        return true;
    }

    if (std::wcscmp(text, L"0") == 0 || _wcsicmp(text, L"false") == 0) {
        value = false;
        return true;
    }

    return false;
}

} // namespace

bool Config::Load(const std::wstring& filePath) {
    *this = Config{};

    DWORD attributes = GetFileAttributesW(filePath.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        const bool defaultsWritten =
            WriteDefaultValue(L"General", L"Enabled", L"1", filePath) &&
            WriteDefaultValue(L"General", L"ToggleVirtualKey", L"121", filePath) &&
            WriteDefaultValue(L"General", L"DefaultMode", L"AUTO", filePath) &&
            WriteDefaultValue(L"General", L"ContextSwitchDelayMs", L"150", filePath);
        if (!defaultsWritten) {
            return false;
        }

        attributes = GetFileAttributesW(filePath.c_str());
    }

    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        return false;
    }

    wchar_t value[64]{};
    GetPrivateProfileStringW(L"General", L"Enabled", L"1", value, 64, filePath.c_str());
    bool parsedBoolean = true;
    if (ParseBoolean(value, parsedBoolean)) {
        enabled = parsedBoolean;
    } else {
        hasInvalidValues = true;
    }

    GetPrivateProfileStringW(
        L"General",
        L"ToggleVirtualKey",
        L"121",
        value,
        64,
        filePath.c_str());
    unsigned long parsed = 0;
    if (ParseUnsigned(value, parsed) && parsed > 0 && parsed <= 255) {
        toggleVirtualKey = static_cast<unsigned int>(parsed);
    } else {
        hasInvalidValues = true;
    }

    GetPrivateProfileStringW(L"General", L"DefaultMode", L"AUTO", value, 64, filePath.c_str());
    if (_wcsicmp(value, L"MANUAL") == 0) {
        defaultMode = DashboardMode::Manual;
    } else if (_wcsicmp(value, L"AUTO") != 0) {
        hasInvalidValues = true;
    }

    GetPrivateProfileStringW(
        L"General",
        L"ContextSwitchDelayMs",
        L"150",
        value,
        64,
        filePath.c_str());
    if (ParseUnsigned(value, parsed)) {
        if (parsed > 2000) {
            parsed = 2000;
            hasInvalidValues = true;
        }
        contextSwitchDelay = std::chrono::milliseconds(parsed);
    } else {
        hasInvalidValues = true;
    }

    attributes = GetFileAttributesW(filePath.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

} // namespace StreetStats
