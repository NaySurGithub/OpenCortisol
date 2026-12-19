#include "platform/Log.hpp"

#ifdef CORTISOL_DEBUG_LOGS

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdlib>
#include <fstream>
#include <mutex>
#include <string>

namespace cortisol::platform::log {

// the debugger output is what Blockintosh's launch log shows; the file in %TEMP% outlives a crash
void write(std::string_view channel, std::string_view text) {
    static std::mutex mutex;
    const std::string line = "[Cortisol] [" + std::string(channel) + "] " + std::string(text) + "\n";
    OutputDebugStringA(line.c_str());
    std::lock_guard lock(mutex);
    if (const char* temp = std::getenv("TEMP"); temp != nullptr && *temp != '\0') {
        std::ofstream(std::string(temp) + "\\Cortisol-Debug.log", std::ios::app) << line;
    }
}

}

#endif
