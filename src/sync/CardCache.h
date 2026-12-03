#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace ygo::sync {

// Files the Sync Service downloads, kept on disk so the app works offline after one sync (design doc Section 2)
//
// Layout under the root folder:
//   sets/<set code>/cardinfo.json   the raw cardinfo.php response for one set
//   images/<card id>.jpg            card images (added in a later increment)
//
// The response is stored exactly as received, not rebuilt from parsed Cards, so a parser fix
// (like the artwork item in design doc Section 12) can re-read it without downloading again
//
// The root is passed in rather than worked out here: the app passes its per-OS data folder,
// and tests pass a temporary folder so they never touch real data
class CardCache {
public:
    explicit CardCache(std::filesystem::path root);

    const std::filesystem::path& root() const;

    // Where a set's response lives, whether or not it has been saved yet
    // Throws SyncError if setCode isn't a safe folder name (see isValidSetCode below)
    std::filesystem::path cardInfoPath(std::string_view setCode) const;

    // Writes the response, creating folders as needed and replacing any earlier copy
    // Not const: it changes what the cache holds, even though no member of this object changes
    // Throws SyncError if setCode is invalid, or a folder or the file can't be written
    void saveCardInfo(std::string_view setCode, std::string_view jsonText);

    // The saved response, or std::nullopt if this set hasn't been saved yet
    // Throws SyncError if setCode is invalid, or the file exists but can't be read
    std::optional<std::string> loadCardInfo(std::string_view setCode) const;

private:
    std::filesystem::path m_root;
};

// A set code becomes a folder name, so it's limited to letters, digits and '-' (e.g. "LOB", "SDK-2").
// Anything else could escape the cache folder ("../x", "a/b") or be a name Windows rejects
bool isValidSetCode(std::string_view setCode);

} // namespace ygo::sync
