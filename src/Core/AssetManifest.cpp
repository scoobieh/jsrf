#include "AssetManifest.hpp"
#include "PathSafety.hpp"

#include <set>
#include <sstream>

namespace jsrf::port {
namespace {
bool ParseSize(const std::string& text, std::uint64_t& value) {
    if (text.empty()) return false;
    value = 0;
    for (char c : text) {
        if (c < '0' || c > '9') return false;
        const unsigned digit = static_cast<unsigned>(c - '0');
        if (value > (UINT64_MAX - digit) / 10) return false;
        value = value * 10 + digit;
    }
    return true;
}
bool NormalizeHash(const std::string& text, std::string& value) {
    if (text.size() != 64) return false;
    value.clear();
    value.reserve(64);
    for (char c : text) {
        if (c >= '0' && c <= '9') value.push_back(c);
        else if (c >= 'a' && c <= 'f') value.push_back(c);
        else if (c >= 'A' && c <= 'F') value.push_back(static_cast<char>(c - 'A' + 'a'));
        else return false;
    }
    return true;
}
std::string LineError(std::size_t line, const std::string& message) {
    return "Line " + std::to_string(line) + ": " + message;
}
} // namespace

ManifestParseResult ParseAssetManifest(const std::string& text) {
    ManifestParseResult result;
    if (text.size() > kMaxManifestBytes) {
        result.error = "Manifest exceeds 1 MiB";
        return result;
    }
    std::istringstream stream(text);
    std::string line;
    std::size_t lineNumber = 0;
    bool headerSeen = false;
    std::set<std::string> seen;
    while (std::getline(stream, line)) {
        ++lineNumber;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        if (!headerSeen) {
            if (line != "JSRF-ASSETS\t1") {
                result.error = LineError(lineNumber, "Expected header JSRF-ASSETS<TAB>1");
                result.line = lineNumber;
                return result;
            }
            headerSeen = true;
            continue;
        }
        const auto firstTab = line.find('\t');
        const auto secondTab = (firstTab == std::string::npos) ? std::string::npos : line.find('\t', firstTab + 1);
        if (firstTab == std::string::npos || secondTab == std::string::npos ||
            line.find('\t', secondTab + 1) != std::string::npos) {
            result.error = LineError(lineNumber, "Expected path<TAB>size<TAB>sha256");
            result.line = lineNumber;
            return result;
        }
        const auto pathText = line.substr(0, firstTab);
        const auto sizeText = line.substr(firstTab + 1, secondTab - firstTab - 1);
        const auto hashText = line.substr(secondTab + 1);
        const auto path = NormalizeManifestPath(pathText);
        if (!path.ok) {
            result.error = LineError(lineNumber, path.error);
            result.line = lineNumber;
            return result;
        }
        AssetEntry entry;
        entry.path = path.normalized;
        if (!ParseSize(sizeText, entry.size)) {
            result.error = LineError(lineNumber, "Invalid size");
            result.line = lineNumber;
            return result;
        }
        if (!NormalizeHash(hashText, entry.sha256)) {
            result.error = LineError(lineNumber, "Invalid SHA-256");
            result.line = lineNumber;
            return result;
        }
        if (!seen.insert(entry.path).second) {
            result.error = LineError(lineNumber, "Duplicate path: " + entry.path);
            result.line = lineNumber;
            return result;
        }
        if (result.entries.size() >= kMaxManifestEntries) {
            result.error = LineError(lineNumber, "Too many manifest entries");
            result.line = lineNumber;
            return result;
        }
        result.entries.push_back(std::move(entry));
    }
    if (!headerSeen) {
        result.error = "Missing manifest header";
        return result;
    }
    result.ok = true;
    return result;
}
} // namespace jsrf::port
