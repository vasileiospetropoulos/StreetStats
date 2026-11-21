#include "plugin/Application.h"

#include <windows.h>

#include <atomic>

namespace {

std::atomic_flag initializationStarted = ATOMIC_FLAG_INIT;

DWORD WINAPI InitializationThread(void*) noexcept {
    try {
        StreetStats::RunInitialization();
    } catch (...) {
        OutputDebugStringA("StreetStats initialization failed unexpectedly.\n");
    }
    return 0;
}

} // namespace

extern "C" __declspec(dllexport) void InitializeASI() noexcept {
    if (initializationStarted.test_and_set()) {
        return;
    }

    const HANDLE thread = CreateThread(nullptr, 0, InitializationThread, nullptr, 0, nullptr);
    if (thread != nullptr) {
        CloseHandle(thread);
    } else {
        OutputDebugStringA("StreetStats could not start its initialization worker.\n");
    }
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
    }
    return TRUE;
}
