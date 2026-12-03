#include "sync/CardCache.h"

#include "sync/SyncError.h"

#include <format>
#include <fstream>
#include <sstream>
#include <system_error>
#include <utility>

namespace ygo::sync {

namespace fs = std::filesystem;

// Take by value, then move into the member: a caller passing a temporary path pays no copy (Stage 1 pattern)
CardCache::CardCache(fs::path root)
    : m_root(std::move(root))
{
}

const fs::path& CardCache::root() const
{
    return m_root;
}

bool isValidSetCode(std::string_view setCode)
{
    if (setCode.empty()) {
        return false;
    }
    for (const char c : setCode) {
        // Spelled out rather than std::isalnum, which depends on the C locale
        // and has undefined behaviour for negative char values (any non-ASCII byte)
        const bool isLetter = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
        const bool isDigit = c >= '0' && c <= '9';
        if (!isLetter && !isDigit && c != '-') {
            return false;
        }
    }
    return true;
}

fs::path CardCache::cardInfoPath(std::string_view setCode) const
{
    if (!isValidSetCode(setCode)) {
        throw SyncError(std::format("invalid set code \"{}\": use only letters, digits and '-'", setCode));
    }
    return m_root / "sets" / setCode / "cardinfo.json";
}

void CardCache::saveCardInfo(std::string_view setCode, std::string_view jsonText)
{
    const fs::path path = cardInfoPath(setCode);

    // std::filesystem functions come in two forms: one throws fs::filesystem_error, the other fills in
    // a std::error_code. The error_code form lets us turn a failure into our own SyncError with the
    // folder in the message, without a try/catch. Creating a folder that already exists is not an error.
    std::error_code error;
    fs::create_directories(path.parent_path(), error);
    if (error) {
        throw SyncError(std::format("{}: can't create folder: {}", path.parent_path().string(), error.message()));
    }

    // std::ios::binary writes the bytes exactly as given. In the default text mode, Windows turns every
    // '\n' into "\r\n", so the cached file would differ from what the server sent.
    // Opening for output also empties an existing file, so a new save replaces the old one
    std::ofstream file(path, std::ios::binary);
    if (!file) {
        throw SyncError(std::format("{}: can't open file for writing", path.string()));
    }
    // write() takes a pointer and a byte count, so it works for any data, not only text
    file.write(jsonText.data(), static_cast<std::streamsize>(jsonText.size()));

    // The destructor would close the file anyway (RAII), but it has no way to report an error,
    // and the last bytes are often only written to disk at close. Closing here lets us check
    file.close();
    if (!file) {
        throw SyncError(std::format("{}: can't write file", path.string()));
    }
}

std::optional<std::string> CardCache::loadCardInfo(std::string_view setCode) const
{
    const fs::path path = cardInfoPath(setCode);

    // "Not saved yet" is a normal state (first run), so it's an empty optional, not an error
    std::error_code error;
    const bool found = fs::exists(path, error);
    if (error) {
        throw SyncError(std::format("{}: can't check file: {}", path.string(), error.message()));
    }
    if (!found) {
        return std::nullopt;
    }

    std::ifstream file(path, std::ios::binary);
    if (!file) {
        throw SyncError(std::format("{}: can't open file for reading", path.string()));
    }
    std::ostringstream text;
    text << file.rdbuf();
    return text.str();
}

} // namespace ygo::sync
