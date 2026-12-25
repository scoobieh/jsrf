#pragma once

#include <string>

namespace jsrf::port {
struct PathCheck {
    bool ok = false;
    std::string normalized;
    std::string error;
};

// Manifest paths are relative, forward-slash separated, and may not escape the game root.
PathCheck NormalizeManifestPath(const std::string& input);
} // namespace jsrf::port
