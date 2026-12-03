#include "sync/CardInfoParser.h"

#include "sync/SyncError.h"

#include <nlohmann/json.hpp>

#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <string>

namespace ygo::sync {

namespace {

using json = nlohmann::json;

// Same approach as odds/ConfigLoader.cpp: every helper takes `where`, the path to the value being read,
// so an error says which card and field broke
// Throw SyncError instead of ConfigError

void requireObject(const json& value, std::string_view where)
{
    if (!value.is_object()) {
        throw SyncError(std::format("{}: must be an object (got {})", where, value.type_name()));
    }
}

const json& requireField(const json& object, std::string_view key, std::string_view where)
{
    if (!object.contains(key)) {
        throw SyncError(std::format("{}: missing field \"{}\"", where, key));
    }
    return object.at(key);
}

// Any string, including "" (used for card text, which a few real cards don't have)
std::string getText(const json& object, std::string_view key, std::string_view where)
{
    const json& value = requireField(object, key, where);
    if (!value.is_string()) {
        throw SyncError(std::format("{}: \"{}\" must be a string (got {})", where, key, value.type_name()));
    }
    return value.get<std::string>();
}

// A string that names or points at something (name, set code, URL...), so "" is an error
std::string getString(const json& object, std::string_view key, std::string_view where)
{
    std::string text = getText(object, key, where);
    if (text.empty()) {
        throw SyncError(std::format("{}: \"{}\" must not be empty", where, key));
    }
    return text;
}

// require... checks a value and hands back the same json; get... checks it and converts it to a C++ type
const json& requireArray(const json& object, std::string_view key, std::string_view where)
{
    const json& value = requireField(object, key, where);
    if (!value.is_array()) {
        throw SyncError(std::format("{}: \"{}\" must be an array (got {})", where, key, value.type_name()));
    }
    return value;
}

// A card id: a positive whole number that fits in an int
// Range check matters here and not in ConfigLoader: this data comes from another server,
// and get<int>() on a number too big for int would silently give a wrong id instead of failing
int getCardId(const json& object, std::string_view where)
{
    const json& value = requireField(object, "id", where);
    if (!value.is_number_integer()) {
        throw SyncError(std::format("{}: \"id\" must be a whole number (got {})", where, value.type_name()));
    }
    // int64 holds any id the API could plausibly send, so the comparison itself can't overflow
    const auto id = value.get<std::int64_t>();
    if (id <= 0 || id > std::numeric_limits<int>::max()) {
        throw SyncError(std::format("{}: \"id\" out of range (got {})", where, id));
    }
    return static_cast<int>(id);
}

// The first entry of "card_images": usually the card's main art, though a set query can list
// an alternate artwork first (design doc Section 12)
std::string parseMainImageUrl(const json& card, std::string_view where)
{
    // Step 1: get card_images json
    const json& images = requireArray(card, "card_images", where);
    if (images.empty()) {
        throw SyncError(std::format("{}: \"card_images\" must not be empty", where));
    }

    // Step 2: get string value of only first entry
    const std::string imageWhere = std::format("{}.card_images[0]", where);
    requireObject(images[0], imageWhere);
    return getString(images[0], "image_url", imageWhere);
}

// One entry of "card_sets"
catalog::Printing parsePrinting(const json& printing, std::string_view where)
{
    requireObject(printing, where);
    return catalog::Printing{
        .setName = getString(printing, "set_name", where),
        .setCode = getString(printing, "set_code", where),
        .rarity = getString(printing, "set_rarity", where),
    };
}

// All of "card_sets"; a missing field is normal for a card that was never in a set, so it's not an error
std::vector<catalog::Printing> parsePrintings(const json& card, std::string_view where)
{
    std::vector<catalog::Printing> printings;
    if (!card.contains("card_sets")) {
        return printings;
    }
    const json& sets = requireArray(card, "card_sets", where);
    printings.reserve(sets.size());
    for (std::size_t i = 0; i < sets.size(); ++i) {
        printings.push_back(parsePrinting(sets[i], std::format("{}.card_sets[{}]", where, i)));
    }
    return printings;
}

// One element of "data"
catalog::Card parseCard(const json& card, std::string_view where)
{
    requireObject(card, where);

    // Every member named, in declaration order (order designated initializers require);
    // they're evaluated top to bottom, so the first bad field is the one reported
    return catalog::Card{
        .id = getCardId(card, where),
        .name = getString(card, "name", where),
        .type = getString(card, "type", where),
        .description = getText(card, "desc", where), // Can be empty
        .imageUrl = parseMainImageUrl(card, where),
        .printings = parsePrintings(card, where),
    };
}

} // namespace

std::vector<catalog::Card> parseCardInfo(std::string_view jsonText)
{
    json root;
    try {
        root = json::parse(jsonText);
    } catch (const json::parse_error& error) {
        throw SyncError(std::format("not valid JSON: {}", error.what()));
    }

    constexpr std::string_view kRoot = "cardinfo response";
    requireObject(root, kRoot);
    const json& data = requireArray(root, "data", kRoot);

    std::vector<catalog::Card> cards;
    cards.reserve(data.size());
    for (std::size_t i = 0; i < data.size(); ++i) {
        cards.push_back(parseCard(data[i], std::format("data[{}]", i)));
    }
    return cards;
}

} // namespace ygo::sync
