#include "platform/LocalPaths.h"

#include <windows.h>

#include <utility>

namespace StreetStats {

bool GetDataDirectory(std::wstring& directory) {
    const DWORD requiredLength = GetEnvironmentVariableW(L"LOCALAPPDATA", nullptr, 0);
    if (requiredLength == 0) {
        return false;
    }

    std::wstring localAppData(requiredLength, L'\0');
    const DWORD copiedLength = GetEnvironmentVariableW(
        L"LOCALAPPDATA",
        localAppData.data(),
        requiredLength);
    if (copiedLength == 0 || copiedLength >= requiredLength) {
        return false;
    }
    localAppData.resize(copiedLength);

    directory = std::move(localAppData);
    directory += L"\\StreetStats";

    if (CreateDirectoryW(directory.c_str(), nullptr) != 0) {
        return true;
    }

    if (GetLastError() != ERROR_ALREADY_EXISTS) {
        return false;
    }

    const DWORD attributes = GetFileAttributesW(directory.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

} // namespace StreetStats
