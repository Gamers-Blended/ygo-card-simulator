// Tests for CardCache: saving and loading a set's raw cardinfo response on disk

#include "sync/CardCache.h"
#include "sync/SyncError.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>

using ygo::sync::CardCache;
using ygo::sync::isValidSetCode;
using ygo::sync::SyncError;

namespace fs = std::filesystem;

namespace {

// An empty folder for one test, deleted again when the TempDir goes out of scope
// This is RAII written by hand: the constructor acquires the resource (creates the folder),
// the destructor releases it (deletes it). The folder is removed even if an ASSERT fails
// halfway through a test, because leaving the test's scope always runs the destructor
class TempDir {
public:
    TempDir()
        : m_path(fs::temp_directory_path() / ("ygo_sync_tests_" + currentTestName()))
    {
        fs::remove_all(m_path); // left over from a run that crashed before cleaning up
        fs::create_directories(m_path);
    }

    ~TempDir()
    {
        // A destructor must not throw (one can run while an exception is already in flight, and a second
        // one ends the program), so this uses the error_code form and ignores a failure: a leftover temp
        // folder is harmless
        std::error_code ignored;
        fs::remove_all(m_path, ignored);
    }

    // No copies: two TempDir objects owning the same folder would both try to delete it,
    // and the first one would pull the folder out from under the second
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;

    const fs::path& path() const { return m_path; }

private:
    // Each test gets its own folder name, so tests can't see each other's files
    static std::string currentTestName()
    {
        return ::testing::UnitTest::GetInstance()->current_test_info()->name();
    }

    fs::path m_path;
};

// Shaped like a real response: several lines and a non-ASCII character,
// to check the cache keeps every byte as it was
constexpr std::string_view kResponse = "{\n  \"data\": [ { \"name\": \"Gaia The Fierce Knight\", \"desc\": \"\xC3\xA9\" } ]\n}\n";

} // namespace

TEST(CardCache, CardInfoPathLayout)
{
    const CardCache cache("cache-root");
    EXPECT_EQ(cache.cardInfoPath("LOB"), fs::path("cache-root") / "sets" / "LOB" / "cardinfo.json");
}

TEST(CardCache, LoadBeforeSaveGivesNothing)
{
    const TempDir dir;
    const CardCache cache(dir.path());
    EXPECT_EQ(cache.loadCardInfo("LOB"), std::nullopt);
}

TEST(CardCache, SaveThenLoadGivesSameText)
{
    const TempDir dir;
    CardCache cache(dir.path());
    cache.saveCardInfo("LOB", kResponse);

    const auto loaded = cache.loadCardInfo("LOB");
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(*loaded, kResponse);
}

TEST(CardCache, SavesBytesUnchanged)
{
    // A text-mode round trip on Windows turns '\n' into "\r\n" on write and back on read, so
    // SaveThenLoadGivesSameText would still pass. The file's size shows what is really on disk
    const TempDir dir;
    CardCache cache(dir.path());
    cache.saveCardInfo("LOB", kResponse);
    EXPECT_EQ(fs::file_size(cache.cardInfoPath("LOB")), kResponse.size());
}

TEST(CardCache, SaveCreatesMissingFolders)
{
    const TempDir dir;
    CardCache cache(dir.path() / "not" / "there" / "yet");
    cache.saveCardInfo("LOB", kResponse);
    EXPECT_TRUE(fs::exists(cache.cardInfoPath("LOB")));
}

TEST(CardCache, SaveReplacesEarlierCopy)
{
    const TempDir dir;
    CardCache cache(dir.path());
    cache.saveCardInfo("LOB", "a much longer first response");
    cache.saveCardInfo("LOB", "second");
    EXPECT_EQ(cache.loadCardInfo("LOB"), "second");
}

TEST(CardCache, SetsAreKeptApart)
{
    const TempDir dir;
    CardCache cache(dir.path());
    cache.saveCardInfo("LOB", "lob");
    cache.saveCardInfo("MRD", "mrd");
    EXPECT_EQ(cache.loadCardInfo("LOB"), "lob");
    EXPECT_EQ(cache.loadCardInfo("MRD"), "mrd");
}

TEST(CardCache, SaveFailsWhenFolderCantBeCreated)
{
    // A regular file where the cache root should be: no folder can be created inside it
    const TempDir dir;
    const fs::path blocker = dir.path() / "blocker";
    std::ofstream(blocker) << "not a folder";

    CardCache cache(blocker);
    EXPECT_THROW(cache.saveCardInfo("LOB", kResponse), SyncError);
}

TEST(CardCache, AcceptsRealSetCodes)
{
    for (const std::string_view code : {"LOB", "MRD", "SDK-2", "lob", "15AY"}) {
        SCOPED_TRACE(code);
        EXPECT_TRUE(isValidSetCode(code));
    }
}

TEST(CardCache, RejectsUnsafeSetCodes)
{
    // Empty, path tricks, separators for either OS, and characters Windows doesn't allow in names
    for (const std::string_view code : {"", ".", "..", "../LOB", "a/b", "a\\b", "LOB ", "C:", "LOB?"}) {
        SCOPED_TRACE(code);
        EXPECT_FALSE(isValidSetCode(code));
        const CardCache cache("cache-root");
        EXPECT_THROW(cache.cardInfoPath(code), SyncError);
    }
}
