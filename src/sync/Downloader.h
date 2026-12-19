#pragma once

#include "sync/HttpClient.h"

#include <memory>
#include <string>
#include <string_view>

namespace ygo::sync {

// Fetches data from ygoprodeck through an HttpClient
// Later increments add image downloads (2f) and the 20 requests/second limit (2e) here
// so every request the app makes goes through one place
class Downloader {
public:
    // Downloader owns its client: std::unique_ptr means
    // "this object, and only this one, owns what the pointer points at, and deletes it when Downloader is destroyed"
    // No manual delete anywhere
    // Taken by value so caller has to hand ownership over with std::move
    // Throws std::invalid_argument if client is empty (nullptr)
    explicit Downloader(std::unique_ptr<HttpClient> client);

    // Raw cardinfo.php response for one set, e.g. setName = "Legend of Blue Eyes White Dragon"
    // Throws SyncError if server doesn't answer 200 OK
    std::string fetchCardInfo(std::string_view setName);

private:
    std::unique_ptr<HttpClient> m_client;
};

// Percent-encoding for a URL query value: letters, digits and - _ . ~ stay as they are
// Every other byte becomes %XX in hex (space -> %20, ' -> %27)
// Set names have spaces, apostrophes and '&'
// Which would otherwise break URL or be read as start of another parameter
std::string percentEncode(std::string_view text);

// cardinfo.php URL that lists every card printed in one set
std::string cardInfoUrl(std::string_view setName);

} // namespace ygo::sync
