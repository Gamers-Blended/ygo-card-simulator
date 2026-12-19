#include "sync/Downloader.h"

#include "sync/SyncError.h"

#include <format>
#include <stdexcept>
#include <utility>

namespace ygo::sync {

namespace {

constexpr std::string_view kCardInfoEndpoint = "https://db.ygoprodeck.com/api/v7/cardinfo.php";

} // namespace

// std::move hands the pointer over to the member; `client` is left empty (nullptr) afterwards
// Copying wouldn't compile: two unique_ptrs owning the same object would both try to delete it
Downloader::Downloader(std::unique_ptr<HttpClient> client)
    : m_client(std::move(client))
{
    // unique_ptr can be empty, like raw pointer
    if (!m_client) {
        throw std::invalid_argument("Downloader needs an HttpClient, got nullptr");
    }
}

std::string Downloader::fetchCardInfo(std::string_view setName)
{
    const std::string url = cardInfoUrl(setName);

    // -> on a unique_ptr reaches the object it owns
    // m_client's type says HttpClient, but get() is virtual, so this runs CprHttpClient::get() or
    // FakeHttpClient::get(), whichever object it really points at
    HttpResponse response = m_client->get(url);

    if (response.statusCode != 200) {
        throw SyncError(std::format("{}: server answered HTTP {}", url, response.statusCode));
    }
    // Move body out instead of copying it:
    // Response is about to be destroyed anyway
    // and a set's response can be a few hundred KB
    return std::move(response.body);
}

std::string percentEncode(std::string_view text)
{
    constexpr std::string_view kHexDigits = "0123456789ABCDEF";

    std::string encoded;
    encoded.reserve(text.size());
    for (const char c : text) {
        const bool isLetter = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
        const bool isDigit = c >= '0' && c <= '9';
        if (isLetter || isDigit || c == '-' || c == '_' || c == '.' || c == '~') {
            encoded += c;
            continue;
        }
        // char may be signed, so a non-ASCII byte like 0xC3 (the first byte of "é" in UTF-8) would be negative
        // As unsigned char it's 0..255, and the two hex digits are its high and low 4 bits
        const auto byte = static_cast<unsigned char>(c);
        encoded += '%';
        encoded += kHexDigits[byte >> 4];
        encoded += kHexDigits[byte & 0x0F];
    }
    return encoded;
}

std::string cardInfoUrl(std::string_view setName)
{
    return std::format("{}?cardset={}", kCardInfoEndpoint, percentEncode(setName));
}

} // namespace ygo::sync
