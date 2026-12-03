#pragma once

#include <stdexcept>

namespace ygo::sync {

// Thrown when syncing card data fails: a response that isn't in the expected shape,
// and (from later increments) network or file errors
// Same pattern as odds::ConfigError, so callers can catch either one specifically, or std::exception for both
class SyncError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

} // namespace ygo::sync
