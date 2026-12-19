// Tests for Downloader and its URL helpers, using FakeHttpClient so no test touches the network

#include "sync/Downloader.h"
#include "sync/SyncError.h"

#include "FakeHttpClient.h"

#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

using ygo::sync::cardInfoUrl;
using ygo::sync::Downloader;
using ygo::sync::HttpResponse;
using ygo::sync::percentEncode;
using ygo::sync::SyncError;
using ygo::sync::test::FakeHttpClient;

TEST(PercentEncodeTests, KeepsUnreservedCharacters)
{
    EXPECT_EQ(percentEncode("AZaz09-_.~"), "AZaz09-_.~");
}

TEST(PercentEncodeTests, EncodesSpacesAndPunctuation)
{
    EXPECT_EQ(percentEncode("Pharaoh's Servant"), "Pharaoh%27s%20Servant");
    EXPECT_EQ(percentEncode("a&b=c"), "a%26b%3Dc");
}

TEST(PercentEncodeTests, EncodesEachUtf8ByteOfNonAsciiLetters)
{
    // "é" is two bytes in UTF-8, 0xC3 0xA9. Written as \x escapes so the test doesn't depend on
    // how the compiler reads the source file's encoding
    EXPECT_EQ(percentEncode("Pok\xC3\xA9"), "Pok%C3%A9");
}

TEST(CardInfoUrlTests, BuildsQueryForSetName)
{
    EXPECT_EQ(cardInfoUrl("Legend of Blue Eyes White Dragon"),
              "https://db.ygoprodeck.com/api/v7/cardinfo.php?cardset=Legend%20of%20Blue%20Eyes%20White%20Dragon");
}

TEST(DownloaderTests, FetchCardInfoRequestsSetUrlAndReturnsBody)
{
    // The Downloader will own the fake, but the test still wants to look at it afterwards.
    // So: keep a plain (non-owning) pointer to it before handing ownership over. It stays valid as long as
    // the Downloader that owns the fake is alive, which is the rest of this test
    auto client = std::make_unique<FakeHttpClient>();
    FakeHttpClient* fake = client.get();
    fake->response = HttpResponse{.statusCode = 200, .body = R"({"data": []})"};

    Downloader downloader(std::move(client));
    const std::string body = downloader.fetchCardInfo("Legend of Blue Eyes White Dragon");

    EXPECT_EQ(body, R"({"data": []})");
    ASSERT_EQ(fake->requestedUrls.size(), 1u);
    EXPECT_EQ(fake->requestedUrls[0], cardInfoUrl("Legend of Blue Eyes White Dragon"));
}

TEST(DownloaderTests, FetchCardInfoThrowsOnErrorStatus)
{
    auto client = std::make_unique<FakeHttpClient>();
    client->response = HttpResponse{.statusCode = 400, .body = R"({"error": "No card matching your query was found"})"};

    Downloader downloader(std::move(client));
    EXPECT_THROW(downloader.fetchCardInfo("Not A Real Set"), SyncError);
}

TEST(DownloaderTests, RejectsMissingClient)
{
    EXPECT_THROW(Downloader(nullptr), std::invalid_argument);
}
