#include "persistence/DataFolder.h"

#include <cstdlib>
#include <stdexcept>
#include <string>

namespace ygo::persistence {

namespace fs = std::filesystem;

namespace {

// True for a path that starts from the root, like "/home/me"; false if not set, empty or relative
// On Linux has_root_directory() means the same as is_absolute()
// On Windows is_absolute() also wants a drive letter,
// which would make "/home/me" relative and the Linux tests fail there
bool isSetAndRooted(const std::optional<fs::path>& path)
{
    // path. reaches optional's functions
    // path-> reaches fs::path inside it
    return path.has_value() && path->has_root_directory();
}

// Reads one environment variable, or std::nullopt if it isn't set
// #ifdef is resolved before compiling: each OS's compiler only ever sees its own version
#ifdef _WIN32

// Windows stores variables as UTF-16
// This uses wide-character (wchar_t) function
// Plain one converts to older 8-bit encoding first,
// which can garble a user name with accented letters and give a path that doesn't exist
std::optional<fs::path> readEnv(const wchar_t* name)
{
    // First call: no buffer, just asks for size, counting '\0' at the end
    // size = 0 -> variable not set
    std::size_t size = 0;

    // Write length needed at &size, including '\0' at the end
    // No buffer (buffer = nullptr, bufferSize = 0), so nothing is copied, only size is filled in
    if (_wgetenv_s(&size, nullptr, 0, name) != 0 || size == 0) {
        return std::nullopt;
    }


    // Second call: fills a buffer of that size
    // Make string (value) with size characters of '\0'
    std::wstring value(size, L'\0');

    // Write into value string (value.data() is a pointer to its 1st character)
    if (_wgetenv_s(&size, value.data(), value.size(), name) != 0 || size == 0) {
        return std::nullopt;
    }
    value.resize(size - 1); // drop the '\0', std::wstring keeps its own
    return fs::path(value);
}

#else

std::optional<fs::path> readEnv(const char* name)
{
    // getenv returns a null pointer if the variable isn't set, and building a path from null is undefined behaviour
    const char* value = std::getenv(name);
    if (value == nullptr) {
        return std::nullopt;
    }
    return fs::path(value);
}

#endif

} // namespace

fs::path linuxDataFolder(const std::optional<fs::path>& xdgDataHome, const std::optional<fs::path>& home)
{
    if (isSetAndRooted(xdgDataHome)) {
        return *xdgDataHome / "ygo-booster-sim";
    }
    if (isSetAndRooted(home)) {
        return *home / ".local" / "share" / "ygo-booster-sim";
    }
    throw std::runtime_error("can't find the data folder: set HOME or XDG_DATA_HOME to an absolute path");
}

fs::path windowsDataFolder(const std::optional<fs::path>& appData)
{
    if (!appData.has_value() || appData->empty()) {
        throw std::runtime_error("can't find the data folder: APPDATA is not set");
    }
    return *appData / "YgoBoosterSim";
}

fs::path dataFolder()
{
#ifdef _WIN32
    return windowsDataFolder(readEnv(L"APPDATA"));
#else
    return linuxDataFolder(readEnv("XDG_DATA_HOME"), readEnv("HOME"));
#endif
}

} // namespace ygo::persistence
