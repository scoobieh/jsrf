#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace jsrf::port {
inline constexpr std::size_t kMaxSavePayloadBytes = 16 * 1024 * 1024;

struct SaveDecodeResult {
    bool ok = false;
    std::uint32_t version = 0;
    std::vector<std::uint8_t> payload;
    std::string error;
};

// Host-side save envelope only. This is NOT the original JSRF save-game format.
// Layout: magic "JSV1", uint32 version, uint32 payload size, uint32 CRC32, payload.
std::vector<std::uint8_t> EncodeSaveContainer(const std::uint8_t* payload, std::size_t size);
SaveDecodeResult DecodeSaveContainer(const std::uint8_t* data, std::size_t size);
} // namespace jsrf::port
