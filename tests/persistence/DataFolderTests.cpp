// Tests for the data folder rules (design doc Section 8)
// Both OSes' rules run on both OSes. Paths are compared as paths, not strings, and written with '/',
// which Windows accepts too, so the same expected value works everywhere

#include "persistence/DataFolder.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <optional>
#include <stdexcept>

using ygo::persistence::dataFolder;
using ygo::persistence::linuxDataFolder;
using ygo::persistence::windowsDataFolder;

namespace fs = std::filesystem;

TEST(DataFolder, LinuxUsesXdgDataHomeWhenSet)
{
    EXPECT_EQ(linuxDataFolder("/data", "/home/me"), fs::path("/data/ygo-booster-sim"));
}

TEST(DataFolder, LinuxFallsBackToHome)
{
    EXPECT_EQ(linuxDataFolder(std::nullopt, "/home/me"), fs::path("/home/me/.local/share/ygo-booster-sim"));
}

TEST(DataFolder, LinuxIgnoresEmptyOrRelativeXdgDataHome)
{
    const fs::path expected = "/home/me/.local/share/ygo-booster-sim";
    EXPECT_EQ(linuxDataFolder("", "/home/me"), expected);
    EXPECT_EQ(linuxDataFolder("some/folder", "/home/me"), expected);
}

TEST(DataFolder, LinuxThrowsWhenNothingIsUsable)
{
    EXPECT_THROW(linuxDataFolder(std::nullopt, std::nullopt), std::runtime_error);
    EXPECT_THROW(linuxDataFolder("", ""), std::runtime_error);
}

TEST(DataFolder, WindowsUsesAppData)
{
    EXPECT_EQ(windowsDataFolder("C:/Users/me/AppData/Roaming"),
              fs::path("C:/Users/me/AppData/Roaming/YgoBoosterSim"));
}

TEST(DataFolder, WindowsThrowsWithoutAppData)
{
    EXPECT_THROW(windowsDataFolder(std::nullopt), std::runtime_error);
    EXPECT_THROW(windowsDataFolder(""), std::runtime_error);
}

// The only test that reads the real environment, so it runs the #ifdef code for whichever OS it's built on
TEST(DataFolder, FindsAnAbsoluteFolderOnThisComputer)
{
    EXPECT_TRUE(dataFolder().is_absolute());
}
