// Console demo for odds engine
// No Qt, no UI: just prints what engine sees
// Loads a set's config from path given on the command line
// e.g.
// ./build/cli/odds_demo data/LOB.json
// ./build/cli/odds_demo data/LOB.json 20         (open 20 packs)
// ./build/cli/odds_demo data/LOB.json 20 12345   (same 20 packs every time)

#include "odds/ConfigError.h"
#include "odds/ConfigLoader.h"
#include "odds/PackConfig.h"
#include "odds/PackOpener.h"

#include <charconv>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <iostream>
#include <limits>
#include <map>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

// Alias for engine's namespace, only in this file (never put in a header)
namespace odds = ygo::odds;

namespace {

constexpr int kDefaultPacks = 5;

// Reads a whole command-line word as a number of type T (int, std::uint32_t, ...)
// Returns std::nullopt ("no value") if it isn't one: not a number, trailing junk like "12abc",
// a minus sign for an unsigned type, or too big for T
// A template, so one function works for every number type; T is worked out from the call, e.g. parseNumber<int>(...)
template <typename T>
std::optional<T> parseNumber(std::string_view text)
{
    T value{};
    const char* first = text.data();
    const char* last = text.data() + text.size();

    // from_chars parses as much of [first, last) as it can, and reports where it stopped and why
    const auto [stoppedAt, error] = std::from_chars(first, last, value);
    if (error != std::errc{} || stoppedAt != last) {
        return std::nullopt;
    }
    return value;
}

// Prints a slot's probabilities, plus each as "1 in N" so it can be checked against printed odds
void printSlot(const odds::SlotTable& slot)
{
    std::cout << "  Slot " << slot.slotIndex << ":\n";
    for (const auto& entry : slot.entries) {
        std::cout << std::format("    {}: {:.2f}%", entry.rarity, entry.probability * 100);
        // A remainder can come out as exactly 0; 1 / 0 would print "inf"
        if (entry.probability > 0.0) {
            std::cout << std::format(" (1 in {:.2f})", 1.0 / entry.probability);
        }
        std::cout << '\n';
    }
}

// Everything the demo shows for one loaded set
void runDemo(const odds::PackConfig& config, int packCount, std::uint32_t seed)
{
    std::cout << "Set " << config.setCode << ": " << config.totalCardsPerPack << " cards per pack, "
              << config.fillerSlots << " filler (" << config.fillerPool << ")\n";
    for (const auto& slot : config.guaranteeSlots) {
        printSlot(slot);
    }

    // Roll each guarantee slot many times and compare how often each rarity came up with its odds
    // One PackOpener for the whole run: it's seeded once, never per roll
    // Same seed, same config and same compiler give exactly the same output
    std::cout << "\nSeed: " << seed << " (pass it as the last argument to repeat this run)\n";
    odds::PackOpener opener{seed};
    constexpr int kRolls = 36000;

    for (const auto& slot : config.guaranteeSlots) {
        std::map<std::string, int> counts; // rarity -> how many times it was rolled
        for (int i = 0; i < kRolls; ++i) {
            ++counts[opener.rollSlot(slot)];
        }

        std::cout << "\nRolled slot " << slot.slotIndex << " " << kRolls << " times:\n";
        for (const auto& entry : slot.entries) {
            const int count = counts[entry.rarity];
            const double observed = 100.0 * count / kRolls;
            std::cout << std::format("    {}: {} ({:.2f}%, expected {:.2f}%)\n", entry.rarity, count, observed,
                                     entry.probability * 100);
        }
    }

    // Open whole packs with the same opener, so the RNG carries on from the rolls above
    std::cout << "\nOpening " << packCount << " " << config.setCode << " packs:\n";
    for (int i = 1; i <= packCount; ++i) {
        const std::vector<std::string> pack = opener.openPack(config);

        std::cout << "  Pack " << i << ":";
        for (const auto& rarity : pack) {
            std::cout << " [" << rarity << "]";
        }
        std::cout << '\n';
    }
}

} // namespace

// argc = how many command-line words there are, counting the program's own name
// argv = those words as C strings: argv[0] is the program, argv[1] the first argument, ...
int main(int argc, char* argv[])
{
    // 1 required argument (config) + up to 2 optional ones (packs, seed), plus the program name
    if (argc < 2 || argc > 4) {
        // argv[0] can be missing (argc == 0) if the program was started in an unusual way
        const char* programName = argc > 0 ? argv[0] : "odds_demo";
        // Errors go to std::cerr, not std::cout, so they still show if normal output is redirected to a file
        std::cerr << "Usage: " << programName << " <set config, e.g. data/LOB.json> [packs, default "
                  << kDefaultPacks << "] [seed]\n";
        return EXIT_FAILURE;
    }

    const std::filesystem::path configPath = argv[1];

    int packCount = kDefaultPacks;
    if (argc >= 3) {
        const std::optional<int> parsed = parseNumber<int>(argv[2]);
        if (!parsed || *parsed < 1) { // !parsed: "no value"; *parsed: the value inside
            std::cerr << "Error: packs must be a whole number >= 1 (got \"" << argv[2] << "\")\n";
            return EXIT_FAILURE;
        }
        packCount = *parsed;
    }

    // No seed given: pick a random one, which runDemo prints so the run can be repeated
    std::uint32_t seed = 0;
    if (argc >= 4) {
        const std::optional<std::uint32_t> parsed = parseNumber<std::uint32_t>(argv[3]);
        if (!parsed) {
            std::cerr << "Error: seed must be a whole number from 0 to "
                      << std::numeric_limits<std::uint32_t>::max() << " (got \"" << argv[3] << "\")\n";
            return EXIT_FAILURE;
        }
        seed = *parsed;
    } else {
        seed = std::random_device{}();
    }

    // A bad config is the user's mistake, not a bug: report it and exit cleanly instead of crashing
    try {
        runDemo(odds::loadPackConfig(configPath), packCount, seed);
    } catch (const odds::ConfigError& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
