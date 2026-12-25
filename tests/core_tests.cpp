#include "Core/Md5.hpp"
#include "Core/PortModel.hpp"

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
    Md5 hash;
    for (std::size_t i = 0; i < text.size(); i += chunkSize) {
        const auto count = std::min(chunkSize, text.size() - i);
        hash.Update(reinterpret_cast<const std::uint8_t*>(text.data() + i), count);
    }
    return hash.Finish();
}
void TestMd5() {
    CHECK(Hash("", 64) == "d41d8cd98f00b204e9800998ecf8427e");
    CHECK(Hash("abc", 64) == "900150983cd24fb0d6963f7d28e17f72");
    CHECK(Hash("message digest", 64) == "f96b697d7cb7938d525a2f31aaf161d0");
    CHECK(Hash("abcdefghijklmnopqrstuvwxyz", 64) == "c3fcd3d76192e4007dfb496cca67e13b");
    CHECK(Hash("12345678901234567890123456789012345678901234567890123456789012345678901234567890", 64)
          == "57edf4a22be3c955ac49da2e2107b67a");
    const std::string million(1000000, 'a');
    CHECK(Hash(million, 4096) == "7707d6ae4e027c70eea2a935c2296f21");
    for (std::size_t length : {0u, 1u, 55u, 56u, 57u, 63u, 64u, 65u, 119u, 120u, 127u, 128u, 129u, 1024u}) {
        std::string input(length, '\0');
        for (std::size_t i = 0; i < length; ++i) input[i] = static_cast<char>(i % 251);
        const auto expected = Hash(input, length + 1);
        for (std::size_t chunk : {1u, 7u, 63u, 64u, 65u, 127u}) CHECK(Hash(input, chunk) == expected);
    }
    bool rejected = false;
    try { Md5 hash; hash.Finish(); hash.Finish(); } catch (const std::logic_error&) { rejected = true; }
    CHECK(rejected);
}
void TestInput() {
    InputMapper mapper;
    GamepadSnapshot pad;
    pad.connected = true;
    pad.buttons = buttons::A;
    CHECK(mapper.Poll(pad).refreshAssets);
    CHECK(!mapper.Poll(pad).refreshAssets);
    pad.buttons = 0;
    mapper.Poll(pad);
    pad.buttons = buttons::X;
    CHECK(mapper.Poll(pad).pageDelta == 1);
    pad.buttons |= buttons::B;
    CHECK(mapper.Poll(pad).pageDelta == -1); // A new Back press wins over held Next.
    pad.buttons = 0;
    mapper.Poll(pad);
    pad.buttons = buttons::X | buttons::B;
    CHECK(mapper.Poll(pad).pageDelta == -1);
    pad.connected = false;
    CHECK(mapper.Poll(pad).pageDelta == 0);
    pad.connected = true;
    CHECK(mapper.Poll(pad).pageDelta == -1);
    CHECK(InputMapper::FromKey(KeyCode::Refresh).refreshAssets);
    CHECK(InputMapper::FromKey(KeyCode::Details).toggleDetails);
    CHECK(InputMapper::FromKey(KeyCode::Unknown).pageDelta == 0);
    CHECK(NormalizeStick(0.1f, 0.0f).x == 0.0f);
    CHECK(NormalizeStick(1.0f, 0.0f).x == 1.0f);
    CHECK(NormalizeStick(0.0f, -1.0f).y == -1.0f);
    CHECK(std::abs(NormalizeStick(0.6f, 0.0f).x - 0.5f) < 0.00001f);
    const auto diagonal = NormalizeStick(1.0f, 1.0f);
    CHECK(std::abs(std::sqrt(diagonal.x * diagonal.x + diagonal.y * diagonal.y) - 1.0f) < 0.00001f);
    CHECK(NormalizeStick(2.0f, 0.0f).x == 1.0f);
    CHECK(NormalizeStick(std::nanf(""), 0.0f).x == 0.0f);
}
void TestModel() {
    CHECK(AdvancePage(Page::Overview, -1) == Page::Roadmap);
    CHECK(AdvancePage(Page::Roadmap, 1) == Page::Overview);
    CHECK(AdvancePage(Page::Assets, 1) == Page::Input);
    CHECK(std::string(PageName(Page::Input)) == "INPUT");
    CHECK(std::string(kExpectedExecutableMd5) == "f4e366bfdceee551a09f42219c90d84e");
    CHECK(!AssetReport{}.gameplayReady);
    CHECK(std::string(DescribeExecutable(ExecutableState::Match)).find("identified") != std::string::npos);
    CHECK(std::string(DescribeManifest(ManifestState::Valid)).find("matched") != std::string::npos);
}
} // namespace
int main() {
    try {
        TestMd5(); TestInput(); TestModel();
        std::cout << "PASS: " << checks << " core checks (MD5, input mapping, port state)\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
