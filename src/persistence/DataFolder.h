#pragma once

#include <filesystem>
#include <optional>

// Where the app keeps its files: downloaded card data now, save files from Stage 3 (design doc Section 8)

namespace ygo::persistence {

// This computer's data folder, worked out from environment variables:
//   Windows: %APPDATA%\YgoBoosterSim
//   Linux:   $XDG_DATA_HOME/ygo-booster-sim, or ~/.local/share/ygo-booster-sim
// Only works out the path; whoever writes a file there creates the folder
// Throws std::runtime_error if the variables it needs aren't set
std::filesystem::path dataFolder();

// The rules behind dataFolder(), one function per OS. They take the variables' values (std::nullopt = not set)
// instead of reading them, so tests can try any values, and check both OSes' rules on either OS

// A relative or empty XDG_DATA_HOME is ignored, as the XDG Base Directory spec requires
std::filesystem::path linuxDataFolder(const std::optional<std::filesystem::path>& xdgDataHome,
                                      const std::optional<std::filesystem::path>& home);

std::filesystem::path windowsDataFolder(const std::optional<std::filesystem::path>& appData);

} // namespace ygo::persistence
