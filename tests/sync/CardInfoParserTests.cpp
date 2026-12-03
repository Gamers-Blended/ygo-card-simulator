// Tests for parseCardInfo(): ygoprodeck cardinfo.php response -> catalog::Card values

#include "sync/CardInfoParser.h"
#include "sync/SyncError.h"

#include <gtest/gtest.h>

#include <string>
#include <string_view>

// using-declarations, not `namespace sync = ygo::sync;`: POSIX already has a global function called sync()
// (it flushes disk writes), which gtest's headers pull in, so a namespace alias named sync won't compile on Linux
using ygo::sync::parseCardInfo;
using ygo::sync::SyncError;

namespace {

// Trimmed from a real response for the LOB set, keeping the shape and the awkward parts:
// - fields we don't read (typeline, atk, card_prices...), which must be ignored
// - several printings of one card in the same set, with different set codes
// - alternate artworks in card_images (only the first should be kept)
// - a Spell Card, which has no atk/def/level
// R"json( ... )json" is a raw string with a custom delimiter: the text contains "(UR)", and in a plain R"( ... )"
// the )" in (UR)" would end the string early. The delimiter can be any short word that isn't in the text
constexpr std::string_view kSampleResponse = R"json(
{
  "data": [
    {
      "id": 89631139,
      "name": "Blue-Eyes White Dragon",
      "typeline": ["Dragon", "Normal"],
      "type": "Normal Monster",
      "desc": "This legendary dragon is a powerful engine of destruction.",
      "atk": 3000, "def": 2500, "level": 8,
      "card_sets": [
        { "set_name": "Legend of Blue Eyes White Dragon", "set_code": "LOB-001",
          "set_rarity": "Ultra Rare", "set_rarity_code": "(UR)", "set_price": "0" },
        { "set_name": "Legend of Blue Eyes White Dragon", "set_code": "LOB-EN001",
          "set_rarity": "Ultra Rare", "set_rarity_code": "(UR)", "set_price": "0" }
      ],
      "card_images": [
        { "id": 89631139, "image_url": "https://images.ygoprodeck.com/images/cards/89631139.jpg" },
        { "id": 89631140, "image_url": "https://images.ygoprodeck.com/images/cards/89631140.jpg" }
      ],
      "card_prices": [ { "tcgplayer_price": "0" } ]
    },
    {
      "id": 46009906,
      "name": "Beast Fangs",
      "type": "Spell Card",
      "desc": "A Beast-Type monster equipped with this card increases its ATK and DEF by 300 points.",
      "card_sets": [
        { "set_name": "Legend of Blue Eyes White Dragon", "set_code": "LOB-041", "set_rarity": "Short Print" }
      ],
      "card_images": [
        { "id": 46009906, "image_url": "https://images.ygoprodeck.com/images/cards/46009906.jpg" }
      ]
    }
  ]
}
)json";

// A response with one card built from the given fields, so a test only spells out what it's about
// cardFields is the inside of the card object, e.g. R"("id": 1, "name": "X")"
std::string responseWithCard(std::string_view cardFields)
{
    return std::string(R"({ "data": [ {)") + std::string(cardFields) + "} ] }";
}

// Every field a card needs, valid; tests start from this and change or drop one thing
constexpr std::string_view kValidFields = R"(
  "id": 1, "name": "Test Card", "type": "Normal Monster", "desc": "text",
  "card_images": [ { "image_url": "https://example.invalid/1.jpg" } ]
)";

// Parses json, expects a SyncError, and checks its message contains `expected`
void expectErrorContaining(const std::string& json, std::string_view expected)
{
    try {
        parseCardInfo(json);
        FAIL() << "expected SyncError for: " << json;
    } catch (const SyncError& error) {
        const std::string errorMessage = error.what();
        EXPECT_NE(errorMessage.find(expected), std::string::npos) << errorMessage;
    }
}

} // namespace

TEST(CardInfoParser, ParsesSampleResponse)
{
    const auto cards = parseCardInfo(kSampleResponse);
    // ASSERT, not EXPECT: the lines below index cards[0] and cards[1], which is UB if they don't exist
    ASSERT_EQ(cards.size(), 2u);

    const auto& blueEyes = cards[0];
    EXPECT_EQ(blueEyes.id, 89631139);
    EXPECT_EQ(blueEyes.name, "Blue-Eyes White Dragon");
    EXPECT_EQ(blueEyes.type, "Normal Monster");
    EXPECT_EQ(blueEyes.description, "This legendary dragon is a powerful engine of destruction.");
    // The first image is the main art; 89631140 is an alternate artwork and must not be picked
    EXPECT_EQ(blueEyes.imageUrl, "https://images.ygoprodeck.com/images/cards/89631139.jpg");

    ASSERT_EQ(blueEyes.printings.size(), 2u);
    EXPECT_EQ(blueEyes.printings[0].setName, "Legend of Blue Eyes White Dragon");
    EXPECT_EQ(blueEyes.printings[0].setCode, "LOB-001");
    EXPECT_EQ(blueEyes.printings[0].rarity, "Ultra Rare");
    EXPECT_EQ(blueEyes.printings[1].setCode, "LOB-EN001");

    const auto& beastFangs = cards[1];
    EXPECT_EQ(beastFangs.id, 46009906);
    EXPECT_EQ(beastFangs.type, "Spell Card");
    ASSERT_EQ(beastFangs.printings.size(), 1u);
    EXPECT_EQ(beastFangs.printings[0].rarity, "Short Print");
}

TEST(CardInfoParser, EmptyDataGivesNoCards)
{
    EXPECT_TRUE(parseCardInfo(R"({ "data": [] })").empty());
}

TEST(CardInfoParser, AllowsEmptyDescription)
{
    // Real data: at least one LOB card has "desc": ""
    const auto cards = parseCardInfo(responseWithCard(R"(
      "id": 1, "name": "X", "type": "Normal Monster", "desc": "",
      "card_images": [ { "image_url": "https://example.invalid/1.jpg" } ]
    )"));
    ASSERT_EQ(cards.size(), 1u);
    EXPECT_EQ(cards[0].description, "");
}

TEST(CardInfoParser, MissingCardSetsGivesNoPrintings)
{
    const auto cards = parseCardInfo(responseWithCard(kValidFields));
    ASSERT_EQ(cards.size(), 1u);
    EXPECT_TRUE(cards[0].printings.empty());
}

TEST(CardInfoParser, RejectsInvalidJson)
{
    expectErrorContaining("{ not json", "not valid JSON");
}

TEST(CardInfoParser, RejectsMissingData)
{
    // What the API sends for an unknown set is an error object, not a "data" array
    expectErrorContaining(R"({ "error": "No card matching your query was found in the database." })",
                          "missing field \"data\"");
}

TEST(CardInfoParser, RejectsMissingRequiredField)
{
    expectErrorContaining(responseWithCard(R"(
      "id": 1, "type": "Normal Monster", "desc": "text",
      "card_images": [ { "image_url": "https://example.invalid/1.jpg" } ]
    )"), "data[0]: missing field \"name\"");
}

TEST(CardInfoParser, RejectsEmptyName)
{
    expectErrorContaining(responseWithCard(R"(
      "id": 1, "name": "", "type": "Normal Monster", "desc": "text",
      "card_images": [ { "image_url": "https://example.invalid/1.jpg" } ]
    )"), "\"name\" must not be empty");
}

TEST(CardInfoParser, RejectsBadIds)
{
    // Each case is checked separately; SCOPED_TRACE says which one failed
    for (const std::string_view id : {"\"89631139\"", "1.5", "0", "-5", "99999999999"}) {
        SCOPED_TRACE(id);
        expectErrorContaining(responseWithCard(std::string(R"("id": )") + std::string(id) + R"(,
          "name": "X", "type": "Normal Monster", "desc": "text",
          "card_images": [ { "image_url": "https://example.invalid/1.jpg" } ]
        )"), "\"id\"");
    }
}

TEST(CardInfoParser, RejectsNoImages)
{
    expectErrorContaining(responseWithCard(R"(
      "id": 1, "name": "X", "type": "Normal Monster", "desc": "text", "card_images": []
    )"), "\"card_images\" must not be empty");
}

TEST(CardInfoParser, ErrorNamesThePrinting)
{
    expectErrorContaining(responseWithCard(std::string(kValidFields) + R"(,
      "card_sets": [
        { "set_name": "S", "set_code": "S-001", "set_rarity": "Common" },
        { "set_name": "S", "set_code": "S-002" }
      ]
    )"), "data[0].card_sets[1]: missing field \"set_rarity\"");
}
