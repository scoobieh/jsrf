#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace jsrf::port {
inline constexpr std::size_t kMaxManifestBytes = 1024 * 1024;
inline constexpr std::size_t kMaxManifestEntries = 100000;

struct AssetEntry {
    std::string path;
    std::uint64_t size = 0;
    std::string sha256;
};
struct ManifestParseResult {
    bool ok = false;
    std::vector<AssetEntry> entries;
    std::string error;
    std::size_t line = 0;
};

// Text format: first non-comment line is "JSRF-ASSETS\t1".
// Entry lines are "relative/path\tsizeBytes\tsha256hex". Comments start with '#'.
ManifestParseResult ParseAssetManifest(const std::string& text);
} // namespace jsrf::port
