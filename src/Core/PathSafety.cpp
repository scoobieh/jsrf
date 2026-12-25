#include "PathSafety.hpp"

#include <vector>

namespace jsrf::port {
namespace {
bool IsForbiddenCharacter(char c) noexcept {
    const unsigned char u = static_cast<unsigned char>(c);
    if (u < 0x20 || u == 0x7f) return true;
    switch (c) {
        case '\\': case ':': case '<': case '>': case '"': case '|': case '?': case '*':
            return true;
        default:
            return false;
    }
}
std::vector<std::string> Split(const std::string& text, char delimiter) {
    std::vector<std::string> parts;
    std::size_t start = 0;
    while (true) {
        const auto end = text.find(delimiter, start);
        parts.push_back(text.substr(start, end == std::string::npos ? std::string::npos : end - start));
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return parts;
}
} // namespace

PathCheck NormalizeManifestPath(const std::string& input) {
    PathCheck result;
    if (input.empty()) { result.error = "Empty path"; return result; }
    if (input.size() > 1024) { result.error = "Path exceeds 1024 bytes"; return result; }
    if (input.front() == '/') { result.error = "Absolute path is not allowed"; return result; }
    for (char c : input) {
        if (IsForbiddenCharacter(c)) { result.error = "Path contains a forbidden character"; return result; }
    }
    const auto parts = Split(input, '/');
    std::string normalized;
    for (const auto& part : parts) {
        if (part.empty()) { result.error = "Empty path segment"; return result; }
        if (part == ".") { result.error = "Current-directory segment is not allowed"; return result; }
        if (part == "..") { result.error = "Parent-directory segment is not allowed"; return result; }
        if (part.size() > 255) { result.error = "Path segment exceeds 255 bytes"; return result; }
        if (!normalized.empty()) normalized += '/';
        normalized += part;
    }
    result.ok = true;
    result.normalized = normalized;
    return result;
}
} // namespace jsrf::port
