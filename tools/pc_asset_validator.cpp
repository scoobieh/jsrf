// PC-side asset manifest validator. Uses the same portable path/hash/manifest code
// intended for the UWP asset pipeline. It never executes game files.
#include "Core/AssetManifest.hpp"
#include "Core/PathSafety.hpp"
#include "Core/Sha256.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace fs = std::filesystem;
using namespace jsrf::port;
namespace {
constexpr std::uint64_t kMaxAssetBytes = 1024ull * 1024 * 1024;

std::string JsonEscape(const std::string& text) {
    std::ostringstream out;
    for (unsigned char c : text) {
        switch (c) {
            case '"': out << "\\\""; break;
            case '\\': out << "\\\\"; break;
            case '\b': out << "\\b"; break;
            case '\f': out << "\\f"; break;
            case '\n': out << "\\n"; break;
            case '\r': out << "\\r"; break;
            case '\t': out << "\\t"; break;
            default:
                if (c < 0x20) {
                    static constexpr char hex[] = "0123456789abcdef";
                    out << "\\u00" << hex[c >> 4] << hex[c & 15];
                } else out << static_cast<char>(c);
        }
    }
    return out.str();
}
std::string ReadSmallFile(const fs::path& path, std::size_t maxBytes) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("Cannot open file: " + path.string());
    file.seekg(0, std::ios::end);
    const auto end = file.tellg();
    if (end < 0) throw std::runtime_error("Cannot size file: " + path.string());
    const auto size = static_cast<std::size_t>(end);
    if (size > maxBytes) throw std::runtime_error("File exceeds limit: " + path.string());
    file.seekg(0, std::ios::beg);
    std::string data(size, '\0');
    if (size != 0) file.read(data.data(), static_cast<std::streamsize>(size));
    if (!file) throw std::runtime_error("Cannot read file: " + path.string());
    return data;
}
bool HasSymlinkComponent(const fs::path& root, const std::string& relative) {
    fs::path current = root;
    for (const auto& part : fs::path(relative)) {
        current /= part;
        std::error_code ec;
        const auto status = fs::symlink_status(current, ec);
        if (ec) return false; // Missing path is reported later as missing.
        if (fs::is_symlink(status)) return true;
#ifdef _WIN32
        // Some Windows toolchains (e.g. MinGW libstdc++) do not report symlinks or
        // junctions through std::filesystem; treat any reparse point as unsafe.
        const DWORD attributes = GetFileAttributesW(current.wstring().c_str());
        if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0) return true;
#endif
    }
    return false;
}
bool IsInsideRoot(const fs::path& root, const fs::path& candidate) {
    std::error_code ec;
    const auto canonicalRoot = fs::canonical(root, ec);
    if (ec) return false;
    const auto canonicalCandidate = fs::weakly_canonical(candidate, ec);
    if (ec) return false;
    const auto relative = canonicalCandidate.lexically_relative(canonicalRoot);
    if (relative.empty()) return false;
    return *relative.begin() != "..";
}
std::string HashFile(const fs::path& path, std::uint64_t& bytesRead) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("Cannot open asset");
    Sha256 hash;
    std::vector<char> buffer(64 * 1024);
    bytesRead = 0;
    while (file) {
        file.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const auto count = static_cast<std::size_t>(file.gcount());
        if (count != 0) {
            bytesRead += count;
            if (bytesRead > kMaxAssetBytes) throw std::runtime_error("Asset exceeds 1 GiB check limit");
            hash.Update(reinterpret_cast<const std::uint8_t*>(buffer.data()), count);
        }
    }
    if (file.bad()) throw std::runtime_error("Asset read error");
    return hash.Finish();
}
struct EntryReport {
    std::string path;
    std::string status;
    std::uint64_t expectedSize = 0;
    std::uint64_t actualSize = 0;
    std::string expectedHash;
    std::string actualHash;
    std::string message;
};
EntryReport ValidateEntry(const fs::path& root, const AssetEntry& entry) {
    EntryReport report;
    report.path = entry.path;
    report.expectedSize = entry.size;
    report.expectedHash = entry.sha256;
    const fs::path candidate = root / fs::path(entry.path);
    try {
        if (HasSymlinkComponent(root, entry.path) || !IsInsideRoot(root, candidate)) {
            report.status = "unsafe";
            report.message = "Symlink or path escape rejected";
            return report;
        }
        std::error_code ec;
        if (!fs::exists(candidate, ec) || ec) {
            report.status = "missing";
            report.message = "File not found";
            return report;
        }
        if (!fs::is_regular_file(candidate, ec) || ec) {
            report.status = "error";
            report.message = "Not a regular file";
            return report;
        }
        report.actualHash = HashFile(candidate, report.actualSize);
        if (report.actualSize != entry.size) {
            report.status = "mismatch";
            report.message = "Size mismatch";
        } else if (report.actualHash != entry.sha256) {
            report.status = "mismatch";
            report.message = "SHA-256 mismatch";
        } else {
            report.status = "ok";
        }
    } catch (const std::exception& error) {
        report.status = "error";
        report.message = error.what();
    }
    return report;
}
void PrintJson(const fs::path& root, const fs::path& manifest, const std::vector<EntryReport>& reports) {
    std::size_t ok = 0, missing = 0, mismatch = 0, unsafe = 0, error = 0;
    for (const auto& r : reports) {
        if (r.status == "ok") ++ok;
        else if (r.status == "missing") ++missing;
        else if (r.status == "mismatch") ++mismatch;
        else if (r.status == "unsafe") ++unsafe;
        else ++error;
    }
    std::cout << "{\n  \"root\": \"" << JsonEscape(root.string()) << "\",\n"
              << "  \"manifest\": \"" << JsonEscape(manifest.string()) << "\",\n"
              << "  \"summary\": {\"ok\":" << ok << ",\"missing\":" << missing
              << ",\"mismatch\":" << mismatch << ",\"unsafe\":" << unsafe
              << ",\"error\":" << error << "},\n  \"entries\": [\n";
    for (std::size_t i = 0; i < reports.size(); ++i) {
        const auto& r = reports[i];
        std::cout << "    {\"path\":\"" << JsonEscape(r.path) << "\",\"status\":\"" << r.status
                  << "\",\"expectedSize\":" << r.expectedSize << ",\"actualSize\":" << r.actualSize
                  << ",\"expectedSha256\":\"" << r.expectedHash << "\",\"actualSha256\":\"" << r.actualHash
                  << "\",\"message\":\"" << JsonEscape(r.message) << "\"}"
                  << (i + 1 == reports.size() ? "\n" : ",\n");
    }
    std::cout << "  ]\n}\n";
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "Usage: asset_validator <game-root> <assets.manifest>\n"
                  << "Exit codes: 0 all assets match, 1 asset failures, 2 usage/manifest error.\n";
        return 2;
    }
    try {
        const fs::path root = fs::path(argv[1]);
        const fs::path manifestPath = fs::path(argv[2]);
        std::error_code ec;
        if (!fs::is_directory(root, ec) || ec) {
            std::cerr << "Game root is not a directory\n";
            return 2;
        }
        const auto manifestText = ReadSmallFile(manifestPath, kMaxManifestBytes);
        const auto manifest = ParseAssetManifest(manifestText);
        if (!manifest.ok) {
            std::cerr << "Manifest error: " << manifest.error << '\n';
            return 2;
        }
        std::vector<EntryReport> reports;
        reports.reserve(manifest.entries.size());
        bool allOk = true;
        for (const auto& entry : manifest.entries) {
            auto report = ValidateEntry(root, entry);
            if (report.status != "ok") allOk = false;
            reports.push_back(std::move(report));
        }
        PrintJson(root, manifestPath, reports);
        return allOk ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << "Validator error: " << error.what() << '\n';
        return 2;
    }
}
