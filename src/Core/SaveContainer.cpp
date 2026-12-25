#include "SaveContainer.hpp"
#include "Crc32.hpp"

#include <cstring>
#include <stdexcept>

namespace jsrf::port {
namespace {
constexpr std::size_t kHeaderBytes = 16;
constexpr std::uint32_t kVersion = 1;
void PutU32(std::uint8_t* out, std::uint32_t value) noexcept {
    for (unsigned i = 0; i < 4; ++i) out[i] = static_cast<std::uint8_t>(value >> (8 * i));
}
std::uint32_t GetU32(const std::uint8_t* in) noexcept {
    return std::uint32_t(in[0]) | (std::uint32_t(in[1]) << 8) |
           (std::uint32_t(in[2]) << 16) | (std::uint32_t(in[3]) << 24);
}
} // namespace

std::vector<std::uint8_t> EncodeSaveContainer(const std::uint8_t* payload, std::size_t size) {
    if (size > kMaxSavePayloadBytes) throw std::length_error("Save payload exceeds 16 MiB");
    if (size != 0 && payload == nullptr) throw std::invalid_argument("Null save payload");
    std::vector<std::uint8_t> out(kHeaderBytes + size);
    out[0] = 'J'; out[1] = 'S'; out[2] = 'V'; out[3] = '1';
    PutU32(out.data() + 4, kVersion);
    PutU32(out.data() + 8, static_cast<std::uint32_t>(size));
    PutU32(out.data() + 12, Crc32(payload, size));
    if (size != 0) std::memcpy(out.data() + kHeaderBytes, payload, size);
    return out;
}

SaveDecodeResult DecodeSaveContainer(const std::uint8_t* data, std::size_t size) {
    SaveDecodeResult result;
    if (size < kHeaderBytes || data == nullptr) { result.error = "Truncated save header"; return result; }
    if (data[0] != 'J' || data[1] != 'S' || data[2] != 'V' || data[3] != '1') {
        result.error = "Invalid save magic"; return result;
    }
    result.version = GetU32(data + 4);
    if (result.version != kVersion) { result.error = "Unsupported save version"; return result; }
    const std::uint32_t payloadSize = GetU32(data + 8);
    if (payloadSize > kMaxSavePayloadBytes) { result.error = "Save payload exceeds 16 MiB"; return result; }
    if (size != kHeaderBytes + payloadSize) { result.error = "Save size mismatch"; return result; }
    const std::uint32_t expectedCrc = GetU32(data + 12);
    const std::uint32_t actualCrc = Crc32(data + kHeaderBytes, payloadSize);
    if (expectedCrc != actualCrc) { result.error = "Save CRC mismatch"; return result; }
    result.payload.assign(data + kHeaderBytes, data + kHeaderBytes + payloadSize);
    result.ok = true;
    return result;
}
} // namespace jsrf::port
