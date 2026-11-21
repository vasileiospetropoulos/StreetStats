#include "plugin/Application.h"

#include "config/Config.h"
#include "logging/Logger.h"
#include "platform/LocalPaths.h"

#include <windows.h>

#include <string>

namespace StreetStats {

void RunInitialization() {
    std::wstring directory;
    if (!GetDataDirectory(directory)) {
        OutputDebugStringA("StreetStats could not create or access its local data directory.\n");
        return;
    }

    const Logger logger(directory + L"\\StreetStats.log");
    const auto writeLog = [&logger](const char* message) {
        if (!logger.Write(message)) {
            OutputDebugStringA("StreetStats could not write its diagnostic log.\n");
        }
    };
    writeLog("StreetStats plugin initialization started.");

    Config config;
    if (!config.Load(directory + L"\\StreetStats.ini")) {
        writeLog("Configuration could not be loaded.");
        return;
    }

    writeLog("Configuration loaded.");
    if (config.hasInvalidValues) {
        writeLog("One or more invalid configuration values were replaced with defaults.");
    }
    if (!config.enabled) {
        writeLog("Plugin features are disabled by configuration.");
        return;
    }

    writeLog("StreetStats loaded. Game rendering and live game data are not connected.");
}

} // namespace StreetStats
