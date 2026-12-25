#include "Core/AssetManifest.hpp"
#include "Core/Crc32.hpp"
#include "Core/FrameClock.hpp"
#include "Core/PathSafety.hpp"
#include "Core/SaveContainer.hpp"
#include "Core/Sha256.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace jsrf::port;
namespace {
int checks = 0;
void Check(bool condition, const char* expression, int line) {
    ++checks;
    if (!condition) throw std::runtime_error("Line " + std::to_string(line) + ": " + expression);
}
#define CHECK(x) Check(static_cast<bool>(x), #x, __LINE__)

std::string Hash(const std::string& text, std::size_t chunkSize) {
    Sha256 hash;
    for (std::size_t i = 0; i < text.size(); i += chunkSize) {
        const auto count = std::min(chunkSize, text.size() - i);
        hash.Update(reinterpret_cast<const std::uint8_t*>(text.data() + i), count);
    }
    return hash.Finish();
}
void TestSha256() {
    CHECK(Hash("", 64) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(Hash("abc", 64) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(Hash("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 64)
          == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    const std::string million(1000000, 'a');
    CHECK(Hash(million, 4096) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    for (std::size_t length : {0u, 1u, 55u, 56u, 57u, 63u, 64u, 65u, 119u, 120u, 127u, 128u, 129u, 1024u}) {
        std::string input(length, '\0');
        for (std::size_t i = 0; i < length; ++i) input[i] = static_cast<char>(i % 251);
        const auto expected = Hash(input, length + 1);
        for (std::size_t chunk : {1u, 7u, 63u, 64u, 65u, 127u}) CHECK(Hash(input, chunk) == expected);
    }
    bool rejected = false;
    try { Sha256 hash; hash.Finish(); hash.Finish(); } catch (const std::logic_error&) { rejected = true; }
    CHECK(rejected);
}
void TestPathSafety() {
    CHECK(NormalizeManifestPath("media/track01.adx").ok);
    CHECK(NormalizeManifestPath("a/b/c.bin").normalized == "a/b/c.bin");
    CHECK(!NormalizeManifestPath("").ok);
    CHECK(!NormalizeManifestPath("/absolute").ok);
    CHECK(!NormalizeManifestPath("../escape").ok);
    CHECK(!NormalizeManifestPath("a/../b").ok);
    CHECK(!NormalizeManifestPath("a//b").ok);
    CHECK(!NormalizeManifestPath("a/./b").ok);
    CHECK(!NormalizeManifestPath("C:/windows").ok);
    CHECK(!NormalizeManifestPath("a\\b").ok);
    CHECK(!NormalizeManifestPath("a/b/").ok);
    CHECK(!NormalizeManifestPath(std::string(1025, 'a')).ok);
    CHECK(!NormalizeManifestPath(std::string(256, 'a')).ok);
    CHECK(NormalizeManifestPath("file with spaces.bin").ok);
}
void TestManifest() {
    const std::string hash(64, 'a');
    const std::string valid = "JSRF-ASSETS\t1\n# comment\nmedia/a.bin\t12\t" + hash + "\n";
    auto parsed = ParseAssetManifest(valid);
    CHECK(parsed.ok);
    CHECK(parsed.entries.size() == 1);
    CHECK(parsed.entries[0].path == "media/a.bin");
    CHECK(parsed.entries[0].size == 12);
    CHECK(parsed.entries[0].sha256 == hash);
    CHECK(ParseAssetManifest("JSRF-ASSETS\t1\r\na\t0\t" + hash + "\r\n").ok);
    CHECK(!ParseAssetManifest("").ok);
    CHECK(!ParseAssetManifest("wrong\t1\n").ok);
    CHECK(!ParseAssetManifest("JSRF-ASSETS\t1\na\t0\t" + hash + "\na\t0\t" + hash + "\n").ok);
    CHECK(!ParseAssetManifest("JSRF-ASSETS\t1\n../a\t0\t" + hash + "\n").ok);
    CHECK(!ParseAssetManifest("JSRF-ASSETS\t1\na\tx\t" + hash + "\n").ok);
    CHECK(!ParseAssetManifest("JSRF-ASSETS\t1\na\t0\tzz\n").ok);
    CHECK(!ParseAssetManifest("JSRF-ASSETS\t1\na\t18446744073709551616\t" + hash + "\n").ok);
    CHECK(!ParseAssetManifest("JSRF-ASSETS\t1\na\t0\t" + hash + "\textra\n").ok);
    std::string uppercaseHash(64, 'A');
    auto upper = ParseAssetManifest("JSRF-ASSETS\t1\na\t0\t" + uppercaseHash + "\n");
    CHECK(upper.ok && upper.entries[0].sha256 == hash);
}
void TestFrameClock() {
    FrameClock clock(1.0 / 60.0, 0.25);
    auto r = clock.Advance(1.0 / 60.0);
    CHECK(r.steps == 1);
    CHECK(std::abs(r.alpha) < 1e-9);
    r = clock.Advance(0.5);
    CHECK(r.steps <= 16);
    CHECK(r.alpha >= 0.0 && r.alpha < 1.0);
    r = clock.Advance(-1.0);
    CHECK(r.steps == 0);
    r = clock.Advance(std::nan(""));
    CHECK(r.steps == 0);
    clock.Reset();
    r = clock.Advance(1.0 / 120.0);
    CHECK(r.steps == 0);
    CHECK(std::abs(r.alpha - 0.5) < 1e-9);
    bool rejected = false;
    try { FrameClock bad(0.0); } catch (const std::invalid_argument&) { rejected = true; }
    CHECK(rejected);
}
void TestCrc32() {
    const std::string text = "123456789";
    CHECK(Crc32(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()) == 0xcbf43926u);
    Crc32Stream stream;
    stream.Update(reinterpret_cast<const std::uint8_t*>(text.data()), 4);
    stream.Update(reinterpret_cast<const std::uint8_t*>(text.data() + 4), 5);
    CHECK(stream.Value() == 0xcbf43926u);
    CHECK(Crc32(nullptr, 0) == 0u);
}
void TestSaveContainer() {
    const std::vector<std::uint8_t> payload{1, 2, 3, 4, 5};
    auto encoded = EncodeSaveContainer(payload.data(), payload.size());
    auto decoded = DecodeSaveContainer(encoded.data(), encoded.size());
    CHECK(decoded.ok);
    CHECK(decoded.version == 1);
    CHECK(decoded.payload == payload);
    auto empty = EncodeSaveContainer(nullptr, 0);
    CHECK(DecodeSaveContainer(empty.data(), empty.size()).ok);
    CHECK(!DecodeSaveContainer(encoded.data(), encoded.size() - 1).ok);
    auto corrupt = encoded;
    corrupt.back() ^= 0xff;
    CHECK(!DecodeSaveContainer(corrupt.data(), corrupt.size()).ok);
    auto badMagic = encoded;
    badMagic[0] = 'X';
    CHECK(!DecodeSaveContainer(badMagic.data(), badMagic.size()).ok);
    auto badVersion = encoded;
    badVersion[4] = 2;
    CHECK(!DecodeSaveContainer(badVersion.data(), badVersion.size()).ok);
    CHECK(!DecodeSaveContainer(nullptr, 0).ok);
    bool rejected = false;
    try { EncodeSaveContainer(nullptr, kMaxSavePayloadBytes + 1); } catch (const std::length_error&) { rejected = true; }
    CHECK(rejected);
}
} // namespace
int main() {
    try {
        TestSha256(); TestPathSafety(); TestManifest(); TestFrameClock(); TestCrc32(); TestSaveContainer();
        std::cout << "PASS: " << checks << " port checks (SHA-256, paths, manifest, clock, CRC32, save envelope)\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
